//! Découpes de traversée : portes, blocs et entraînement par les trous.
//! Les positions restent en double précision jusqu'au repère de l'ouverture.

use super::{Contact, RAYON, Trajet};
use crate::passages::cordes::{Trou, admet, admet_position, position, tranche_trous};
use crate::passages::{Obstacle, trip_centre_obstacle, trip_touche_obstacle};

#[repr(C)]
#[derive(Clone, Copy, PartialEq, Debug)]
pub struct Bord {
    pub depart: [f64; 2],
    pub arrivee: [f64; 2],
    pub vitesse: [f64; 2],
    pub effet: [f64; 2],
    pub echelle: [f64; 2],
    pub monde: [f32; 2],
    pub temps: [f32; 2],
}

#[repr(C)]
pub struct Cible {
    pub face: f64,
    pub dos: f64,
    pub monde: [f32; 2],
    pub apercu: bool,
    pub etat: u8,
    pub cassable: bool,
}

const _: () = {
    use std::mem::{offset_of, size_of};
    assert!(size_of::<Bord>() == 96 && offset_of!(Bord, temps) == 88);
    assert!(size_of::<Cible>() == 32 && offset_of!(Cible, etat) == 25);
};

/// Traite le premier trou éligible d'un bord entre deux pas.
///
/// # Safety
///
/// Si `n` est différent de zéro, `trous` doit pointer sur `n` valeurs
/// `Trou` valides, alignées et lisibles pendant l'appel.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_bord(b: &mut Bord, trous: *const Trou, n: usize) -> bool {
    // SAFETY: la tranche emprunte uniquement les découpes fournies pour cet appel.
    let trous = unsafe { tranche_trous(trous, n) };
    rebond(b, trous)
}

fn libre(trous: &[Trou], point: [f64; 2], monde: [f32; 2], temps: f32) -> bool {
    trous
        .iter()
        .any(|trou| admet(trou, point, monde, temps, RAYON as f32))
}

fn rebond(b: &mut Bord, trous: &[Trou]) -> bool {
    let w = b.echelle[0];
    let h = b.echelle[1];
    let p0 = [b.depart[0] * w, -b.depart[1] * h];
    let p1 = [b.arrivee[0] * w, -b.arrivee[1] * h];
    let t0 = b.temps[0];
    let t1 = b.temps[1];
    let monde = b.monde;
    let rayon = RAYON as f32;
    if libre(trous, p1, monde, t1) {
        return false;
    }
    for trou in trous {
        let ici = position(trou, monde, t0);
        if !admet_position(trou, &ici, p0, rayon) {
            continue;
        }
        let la = position(trou, monde, t1);
        // Additionner le déplacement dans le repère du jeu avant tout arrondi.
        let base = [
            p0[0] + f64::from(la.x) - f64::from(ici.x),
            p0[1] + f64::from(la.y) - f64::from(ici.y),
        ];
        if !admet_position(trou, &la, base, rayon) {
            return false;
        }
        let cx = [p1[0], base[1]];
        let cy = [base[0], p1[1]];
        let garder_x = admet_position(trou, &la, cx, rayon);
        let garder_y = !garder_x && admet_position(trou, &la, cy, rayon);
        let q = if garder_x {
            cx
        } else if garder_y {
            cy
        } else {
            base
        };
        if !garder_x {
            b.vitesse[0] = -b.vitesse[0];
            b.effet[0] = 0.;
        }
        if !garder_y {
            b.vitesse[1] = -b.vitesse[1];
            b.effet[1] = 0.;
        }
        b.arrivee = [
            (q[0] / w).clamp(-0.92, 0.92),
            (-q[1] / h).clamp(-0.78, 0.78),
        ];
        return true;
    }
    false
}

/// Sans aucune sonde, la seule modification possible est celle de l'état
/// de passage (y compris les points d'une sortie). La première demande de
/// sonde suffit à passer la main au test complet de la géométrie.
#[unsafe(no_mangle)]
pub extern "C" fn trip_sans_sonde(t: &Trajet, c: &Cible, porte: bool, etat: &mut u8) -> bool {
    let mut simple = true;
    let r = t.passage(c.face, c.dos, porte, c.apercu, c.etat, |_, _| {
        simple = false;
        true
    });
    if simple {
        *etat = r.etat;
    }
    simple
}

/// Teste un trajet contre une porte percée de trous.
///
/// # Safety
///
/// Si `n` est différent de zéro, `trous` doit pointer sur `n` valeurs
/// `Trou` valides, alignées et lisibles pendant l'appel.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_porte(
    t: &Trajet,
    c: &Cible,
    trous: *const Trou,
    n: usize,
) -> Contact {
    // SAFETY: la tranche emprunte uniquement les découpes fournies pour cet appel.
    let trous = unsafe { tranche_trous(trous, n) };
    t.passage(c.face, c.dos, true, c.apercu, c.etat, |point, temps| {
        if trous.is_empty() {
            return !c.cassable;
        }
        !libre(trous, point, c.monde, temps)
    })
}

/// Teste un trajet contre un obstacle.
#[unsafe(no_mangle)]
pub extern "C" fn trip_bloc(
    t: &Trajet,
    c: &Cible,
    o: &Obstacle,
    angle: f32,
    rond: bool,
) -> Contact {
    let [w, h] = c.monde;
    t.passage(c.face, c.dos, false, c.apercu, c.etat, |point, temps| {
        let centre = trip_centre_obstacle(o, w, h, temps);
        trip_touche_obstacle(
            rond,
            o.largeur,
            o.hauteur,
            angle,
            (point[0] - centre.x) as f32,
            (point[1] - centre.y) as f32,
            RAYON as f32,
        )
    })
}

/// Indique si `point` est admis par au moins un trou.
///
/// # Safety
///
/// Si `n` est différent de zéro, `trous` doit pointer sur `n` valeurs
/// `Trou` valides, alignées et lisibles pendant l'appel.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_libre(
    point: &[f64; 2],
    monde: &[f32; 2],
    temps: f32,
    trous: *const Trou,
    n: usize,
) -> bool {
    // SAFETY: la tranche emprunte uniquement les découpes fournies pour cet appel.
    let trous = unsafe { tranche_trous(trous, n) };
    libre(trous, *point, *monde, temps)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::ptr::null;
    fn bord() -> Bord {
        Bord {
            depart: [0., 0.],
            arrivee: [0.5, 0.],
            vitesse: [10., 20.],
            effet: [1., 2.],
            echelle: [320., 440.],
            monde: [360., 480.],
            temps: [0., 1.],
        }
    }
    fn trajet() -> Trajet {
        Trajet {
            depart: [0., 0.],
            arrivee: [0., 0.],
            z0: 510.,
            z1: 590.,
            echelle: [320., 440.],
            avant: 0,
            apres: 1,
            libre: true,
            extra: false,
        }
    }
    fn cible() -> Cible {
        Cible {
            face: 600.,
            dos: 800.,
            monde: [360., 480.],
            apercu: false,
            etat: 0,
            cassable: false,
        }
    }
    #[test]
    fn porte_pleine_et_porte_cassable() {
        // SAFETY: le pointeur nul n’est utilisé qu’avec zéro découpe.
        unsafe {
            let mut c = cible();
            let t = trajet();
            assert!(!trip_libre(&[0., 0.], &c.monde, 0., null(), 0));
            let choc = trip_porte(&t, &c, null(), 0);
            assert!(choc.touche);
            assert_eq!(choc.profondeur, 559.5);
            c.cassable = true;
            assert!(!trip_porte(&t, &c, null(), 0).touche);
        }
    }
    #[test]
    fn porte_ouverte_en_fin_de_pas() {
        let mut b = bord();
        b.arrivee = [0., 0.];
        let avant = b;
        assert!(!rebond(&mut b, &[Trou::exemple(0., 0.)]));
        assert_eq!(b, avant);
    }
    #[test]
    fn suit_ouverture_et_ne_perd_que_effet_x() {
        let mut b = bord();
        assert!(rebond(&mut b, &[Trou::exemple(0., 48.)]));
        assert_eq!(b.arrivee, [48. / 320., 0.]);
        assert_eq!(b.vitesse, [-10., 20.]);
        assert_eq!(b.effet, [0., 2.]);
    }
    #[test]
    fn renverse_seulement_y() {
        let mut b = bord();
        b.arrivee = [0.1, 0.8];
        assert!(rebond(&mut b, &[Trou::exemple(0., 0.)]));
        assert_eq!(b.arrivee, [0.1, 0.]);
        assert_eq!(b.vitesse, [10., -20.]);
        assert_eq!(b.effet, [1., 0.]);
    }
    #[test]
    fn coin_mobile_et_premier_trou_admissible() {
        let mut b = bord();
        b.arrivee = [0.9, 0.9];
        assert!(rebond(
            &mut b,
            &[
                Trou::exemple(180., 0.),
                Trou::exemple(0., 32.),
                Trou::exemple(0., 12.)
            ]
        ));
        assert_eq!(b.arrivee, [0.1, 0.]);
        assert_eq!(b.vitesse, [-10., -20.]);
        assert_eq!(b.effet, [0., 0.]);
    }
    #[test]
    fn les_autres_trous_restent_accessibles() {
        let mut b = bord();
        let avant = b;
        let mut trous = [Trou::exemple(0., 0.); 5];
        trous[4].source.x = 160.;
        assert!(!rebond(&mut b, &trous));
        assert_eq!(b, avant);
    }
    #[test]
    fn obstacle_dans_le_repere_du_monde() {
        let mut o = Obstacle {
            x: 110.,
            largeur: 130.,
            hauteur: 100.,
            ..Obstacle::default()
        };
        // Dans un demi-couloir de 360 cm, le bloc est à 110. Le réduire aux 320 cm
        // accessibles au centre de la boule créerait un faux contact.
        assert!(!trip_bloc(&trajet(), &cible(), &o, 0., false).touche);
        o.x = 0.;
        let c = trip_bloc(&trajet(), &cible(), &o, 0., false);
        assert!(c.touche);
        assert_eq!(c.profondeur, 559.5);
    }
    #[test]
    fn billes_supplementaires_et_sorties_sans_geometrie() {
        let mut t = trajet();
        let mut c = cible();
        let mut etat = 255;
        t.extra = true;
        assert!(!trip_sans_sonde(&t, &c, true, &mut etat));
        assert_eq!(etat, 255);
        t.z0 = 590.;
        t.z1 = 610.;
        assert!(trip_sans_sonde(&t, &c, true, &mut etat));
        assert_eq!(etat, c.etat);
        t.extra = false;
        t.libre = false;
        t.z0 = 799.;
        t.z1 = 841.;
        c.etat = super::super::ALLER;
        assert!(trip_sans_sonde(&t, &c, true, &mut etat));
        assert_eq!(etat, super::super::APRES | super::super::FRANCHIE);
        assert!(trip_sans_sonde(&t, &c, false, &mut etat));
        assert_eq!(etat, super::super::APRES);
        // Il faut consulter la porte sur son dernier plan intérieur.
        t.z0 = 755.;
        assert!(!trip_sans_sonde(&t, &c, true, &mut etat));
    }

    #[test]
    fn filtre_et_sonde_d_origine_sont_d_accord_aux_limites() {
        let plans = [559., 560., 600., 640., 735., 760., 800., 840., 841.];
        for z0 in plans {
            for z1 in plans {
                if z0 == z1 {
                    continue;
                }
                for flags in 0..128 {
                    let mut t = trajet();
                    let mut c = cible();
                    t.z0 = z0;
                    t.z1 = z1;
                    t.extra = flags & 1 != 0;
                    t.libre = flags & 2 != 0;
                    c.apercu = flags & 4 != 0;
                    c.etat = (flags >> 3) & 3 | (flags & 32) << 2;
                    let porte = flags & 64 != 0;
                    let mut sonde = false;
                    let r = t.passage(c.face, c.dos, porte, c.apercu, c.etat, |_, _| {
                        sonde = true;
                        false
                    });
                    let mut etat = 255;
                    let simple = trip_sans_sonde(&t, &c, porte, &mut etat);
                    assert_eq!(simple, !sonde);
                    assert_eq!(etat, if simple { r.etat } else { 255 });
                }
            }
        }
    }
}
