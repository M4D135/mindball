//! Déplacement rectiligne, rebonds et renvois pour toutes les boules.
//! L'ordre des opérations f32 et f64 vient des trajectoires du moteur d'origine.
const RAYON: f32 = 40.;
const PAS_FIXE: f64 = 1. / 120.;

fn presque_zero(effet: &Vecteur) -> bool {
    let tolerance: f64 = 0.0001f32 as f64;
    effet.x.abs() <= tolerance && effet.y.abs() <= tolerance
}

fn portage(avance: f32) -> f32 {
    (0.35 * avance).min(330.)
}

fn pas_libre(profondeur: f32, pas: f32) -> f32 {
    if pas <= 0.0f32 {
        return pas;
    }
    // Quand la caméra suit le tir, la boule continue toujours d'avancer.
    let k = ((profondeur - 1100.) / (2060. - 1100.)).max(0.);
    pas / (1. + k * k)
}

fn profondeur_impact(choc: &Choc) -> f32 {
    let fond = if choc.actif { f32::INFINITY } else { 3400. };
    (choc.distance as f32).clamp(0., fond)
}

#[repr(C)]
#[derive(Copy, Clone, Default, PartialEq, Debug)]
pub struct Vecteur {
    pub x: f64,
    pub y: f64,
}

#[repr(C)]
#[derive(Copy, Clone, Default, PartialEq, Debug)]
pub struct Pas {
    pub monde: Vecteur,
    pub depuis_renvoi: f64,
    pub dt: f32,
    pub vitesse: f32,
    pub rythme: f32,
    pub actif: bool,
    pub seule: bool,
}

#[repr(C)]
#[derive(Copy, Clone, Default, PartialEq, Debug)]
pub struct Choc {
    pub monde: Vecteur,
    pub distance: f64,
    pub plafond: f32,
    pub allure: f32,
    pub rebonds: i32,
    pub renvois: i32,
    pub actif: bool,
    pub fond: bool,
}

const _: () = {
    use std::mem::{offset_of, size_of};
    assert!(size_of::<Vecteur>() == 16 && offset_of!(Vecteur, y) == 8);
    assert!(size_of::<Pas>() == 40 && offset_of!(Pas, actif) == 36);
    assert!(size_of::<Choc>() == 48 && offset_of!(Choc, actif) == 40);
};

fn rebond(position: &mut f64, v: &mut f64, limite: f32) -> bool {
    let bord = f64::from(limite);
    if position.abs() <= bord {
        return false;
    }
    *position = position.clamp(-bord, bord);
    *v = -*v;
    true
}

fn derive(v: f64, effet: f64, demi: f64, dt: f32) -> f64 {
    // Pour la dérive seule, le moteur divise en double puis arrondit la limite.
    let largeur = (demi - f64::from(RAYON)).max(f64::from(RAYON));
    let limite = f64::from((1300. / largeur) as f32);
    (v + effet * f64::from(dt)).clamp(-limite, limite)
}

fn echelle(demi: f64) -> f32 {
    (demi as f32 - RAYON).max(RAYON)
}

mod virage;

fn appliquer_effet(v: &mut Vecteur, effet: &mut Vecteur, p: &Pas, dt_boule: f32) {
    if !presque_zero(effet) {
        v.x = derive(v.x, effet.x, p.monde.x, dt_boule);
        v.y = derive(v.y, effet.y, p.monde.y, dt_boule);
        let facteur: f32 = if dt_boule == p.dt {
            0.965f32
        } else {
            0.965f32.powf(dt_boule / p.dt)
        };
        effet.x *= f64::from(facteur);
        effet.y *= f64::from(facteur);
    } else {
        *effet = Vecteur::default();
    }
}

fn depart_retour(z: &mut f32, vz: f32, p: &Pas) {
    // La face d'une porte qui rejoint la vitre peut ramener la profondeur à
    // zéro au pas même du renvoi. Reprendre le jeu de 1 cm du service :
    // le temps minimal de retour reste applicable à ce contact simultané.
    if p.actif && p.seule && vz < 0. && *z == 0. && p.depuis_renvoi * PAS_FIXE < 0.315 {
        *z = 1.;
    }
}

fn profondeur_libre(z: f32, vz: f32, p: &Pas, dt_boule: f32) -> f32 {
    let mut pas: f32 = vz * dt_boule - portage(p.vitesse) * p.dt;
    if vz > 0.0f32 {
        pas = pas.max(90_f32.min(vz) * p.dt);
    }
    if vz < 0.0f32 {
        // En pleine ruée, une même paroi ne peut pas renvoyer la
        // boule à chaque pas. Préserver le délai des renvois courts.
        pas = pas.min(-(p.vitesse + 60.) * p.dt);
        if p.seule && z > 0.0f32 {
            let reste: f64 = 0.315f64 - p.depuis_renvoi * PAS_FIXE;
            if reste > (p.dt as f64) {
                pas = pas.max(-z * ((f64::from(p.dt) / reste) as f32));
            }
        }
    }
    pas_libre(z, pas)
}

/// Renvoie le masque des axes touchés. Un coin vaut un seul choc.
#[unsafe(no_mangle)]
pub extern "C" fn trip_vol(
    b: &mut Vecteur,
    v: &mut Vecteur,
    z: &mut f32,
    vz: f32,
    effet: &mut Vecteur,
    p: &Pas,
) -> i32 {
    depart_retour(z, vz, p);
    let dt_boule = if p.actif { p.dt * p.rythme } else { p.dt };
    appliquer_effet(v, effet, p, dt_boule);
    let vitesse_base = if p.actif {
        p.vitesse.min(500.)
    } else {
        p.vitesse
    };
    let allure: f32 = 0.52f32 + vitesse_base * 0.00022f32;
    let deplacement: f64 = (allure * dt_boule) as f64;
    b.x += v.x * deplacement;
    b.y += v.y * deplacement;
    let x = rebond(&mut b.x, &mut v.x, 0.92);
    let y = rebond(&mut b.y, &mut v.y, 0.78);
    let axes = i32::from(x) | (i32::from(y) << 1);
    if p.actif {
        *z += profondeur_libre(*z, vz, p, dt_boule);
        return axes;
    }
    *z += (vz - p.vitesse) * p.dt;
    axes
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_renvoi_simple(
    v: &mut Vecteur,
    vz: &mut f32,
    monde: Vecteur,
    decalage: Vecteur,
    plafond: f32,
    lancement: f32,
) {
    let cote =
        |d: f64, demi: f64| f64::from(((d as f32) * 10.).clamp(-1300., 1300.) / echelle(demi));
    v.x = cote(decalage.x, monde.x);
    v.y = cote(decalage.y, monde.y);
    *vz = lancement.max(vz.abs()).min(plafond);
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_cloison(v: &mut Vecteur, z: &mut f32, vz: &mut f32, c: &Choc) {
    *z = profondeur_impact(c);
    let magnitude: f32 = if c.actif && c.allure > 0.0f32 {
        c.allure
    } else {
        1120_f32.max(vz.abs())
    };
    *vz = if c.fond { magnitude } else { -magnitude };
    if !c.fond && *z < 60.0f32 {
        // Contre la vitre, un petit écart latéral évite de répéter
        // indéfiniment le même renvoi au même endroit.
        let devier = |v: f64, demi: f64, n: i32, force: f32| {
            let largeur = echelle(demi);
            let limite = f64::from(1300. / largeur);
            let coup = if n % 2 == 0 { force } else { -force };
            (v + f64::from(coup / largeur)).clamp(-limite, limite)
        };
        v.x = devier(v.x, c.monde.x, c.rebonds, 320.);
        v.y = devier(v.y, c.monde.y, c.renvois, 192.);
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_obstacle(z: &mut f32, vz: &mut f32, c: &Choc, bumper: bool, extra: bool) {
    *z = profondeur_impact(c);
    // Seules les supplémentaires ont un plancher. Une surface ordinaire
    // n'accélère la principale que sur le trajet de retour vers la vitre.
    let vitesse = if extra { vz.abs().max(1120.) } else { vz.abs() };
    let sortie = if bumper {
        (vitesse * 1.12 + 150.).min(c.plafond)
    } else if extra {
        vitesse
    } else if c.fond {
        vitesse.min(c.plafond)
    } else {
        trip_proximite(vitesse, c.distance, c.plafond)
    };
    *vz = if c.fond { sortie } else { -sortie };
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_proximite(vitesse: f32, distance: f64, plafond: f32) -> f32 {
    let devant: f32 = distance as f32;
    if devant <= 0.0f32 {
        return vitesse.min(plafond);
    }
    let proximite = (1. - devant / 950.).max(0.);
    (vitesse * (1. + 0.32 * proximite)).min(plafond)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn pas_base() -> Pas {
        Pas {
            monde: Vecteur {
                x: 1040.0,
                y: 1040.0,
            },
            depuis_renvoi: 0.0,
            dt: 0.1,
            vitesse: 0.0,
            rythme: 1.0,
            actif: false,
            seule: true,
        }
    }

    fn choc_base() -> Choc {
        Choc {
            monde: Vecteur {
                x: 1040.0,
                y: 1040.0,
            },
            distance: 0.0,
            plafond: 2000.0,
            allure: 0.0,
            rebonds: 0,
            renvois: 0,
            actif: false,
            fond: false,
        }
    }

    #[test]
    fn decalages_abi() {
        assert_eq!(std::mem::offset_of!(Vecteur, x), 0);
        assert_eq!(std::mem::offset_of!(Vecteur, y), 8);
        assert_eq!(std::mem::offset_of!(Pas, monde), 0);
        assert_eq!(std::mem::offset_of!(Pas, depuis_renvoi), 16);
        assert_eq!(std::mem::offset_of!(Pas, dt), 24);
        assert_eq!(std::mem::offset_of!(Pas, vitesse), 28);
        assert_eq!(std::mem::offset_of!(Pas, rythme), 32);
        assert_eq!(std::mem::offset_of!(Pas, actif), 36);
        assert_eq!(std::mem::offset_of!(Pas, seule), 37);
        assert_eq!(std::mem::offset_of!(Choc, monde), 0);
        assert_eq!(std::mem::offset_of!(Choc, distance), 16);
        assert_eq!(std::mem::offset_of!(Choc, plafond), 24);
        assert_eq!(std::mem::offset_of!(Choc, allure), 28);
        assert_eq!(std::mem::offset_of!(Choc, rebonds), 32);
        assert_eq!(std::mem::offset_of!(Choc, renvois), 36);
        assert_eq!(std::mem::offset_of!(Choc, actif), 40);
        assert_eq!(std::mem::offset_of!(Choc, fond), 41);
        assert_eq!(std::mem::size_of::<Pas>(), 40);
        assert_eq!(std::mem::size_of::<Choc>(), 48);
    }

    #[test]
    fn vol_sans_actif_et_sans_spin() {
        let mut p = pas_base();
        p.vitesse = 20.0;
        let mut b = Vecteur::default();
        let mut v = Vecteur { x: 1.0, y: 0.0 };
        let mut z = 100.0f32;
        let mut effet = Vecteur::default();
        assert_eq!(trip_vol(&mut b, &mut v, &mut z, 120.0, &mut effet, &p), 0);
        assert!((b.x - 0.05244).abs() < 1e-6);
        assert!((z - 110.0f32).abs() < 1e-5f32);
    }

    #[test]
    fn vol_mur_x_strict() {
        let p = pas_base();
        let mut b = Vecteur { x: 0.91, y: 0.0 };
        let mut v = Vecteur { x: 1.0, y: 0.0 };
        let mut z = 0.0f32;
        let mut effet = Vecteur::default();
        assert_eq!(trip_vol(&mut b, &mut v, &mut z, 0.0, &mut effet, &p), 1);
        assert_eq!(b.x, 0.92f32 as f64);
        assert_eq!(v.x, -1.0);
        b = Vecteur { x: 0.92, y: 0.0 };
        v = Vecteur::default();
        assert_eq!(trip_vol(&mut b, &mut v, &mut z, 0.0, &mut effet, &p), 0);
    }

    #[test]
    fn vol_mur_y() {
        let p = pas_base();
        let mut b = Vecteur { x: 0.0, y: 0.79 };
        let mut v = Vecteur::default();
        let mut z = 0.0f32;
        let mut effet = Vecteur::default();
        assert_eq!(trip_vol(&mut b, &mut v, &mut z, 0.0, &mut effet, &p), 2);
        assert_eq!(b.y, 0.78f32 as f64);
        assert_eq!(v.y.to_bits(), (-0.0f64).to_bits());
    }

    #[test]
    fn amortissement_et_deplacement() {
        let p = pas_base();
        let mut b = Vecteur::default();
        let mut v = Vecteur::default();
        let mut z = 0.0f32;
        let mut effet = Vecteur { x: 10.0, y: 0.0 };
        assert_eq!(trip_vol(&mut b, &mut v, &mut z, 0.0, &mut effet, &p), 0);
        assert_eq!(v.x, 10. * f64::from(p.dt));
        assert!((effet.x - 9.65).abs() < 1e-5);
        assert_eq!(b.x, v.x * f64::from(0.52 * p.dt));
    }

    #[test]
    fn vol_spin_presque_nul_a_la_borne() {
        let p = pas_base();
        let mut b = Vecteur::default();
        let mut v = Vecteur::default();
        let mut z = 0.0f32;
        let mut effet = Vecteur {
            x: 0.0001f32 as f64,
            y: 0.0,
        };
        assert_eq!(trip_vol(&mut b, &mut v, &mut z, 0.0, &mut effet, &p), 0);
        assert_eq!(effet, Vecteur::default());
        assert_eq!(v, Vecteur::default());
    }

    #[test]
    fn effet_borne_par_la_vitesse_laterale() {
        let p = pas_base();
        let mut b = Vecteur::default();
        let mut v = Vecteur::default();
        let mut z = 0.0f32;
        let mut effet = Vecteur { x: 100.0, y: 0.0 };
        assert_eq!(trip_vol(&mut b, &mut v, &mut z, 0.0, &mut effet, &p), 0);
        assert_eq!(v.x, 1.3f32 as f64);
    }

    #[test]
    fn effet_en_accelere_et_limite_du_deplacement() {
        let mut p = pas_base();
        p.actif = true;
        p.rythme = 2.0;
        p.vitesse = 1000.0;
        let mut b = Vecteur::default();
        let mut v = Vecteur::default();
        let mut z = 0.0f32;
        let mut effet = Vecteur { x: 10.0, y: 0.0 };
        assert_eq!(trip_vol(&mut b, &mut v, &mut z, 200.0, &mut effet, &p), 0);
        assert_eq!(v.x, 1.3f32 as f64);
        assert!((effet.x - 9.31225).abs() < 1e-4);
        assert!((b.x - 0.1638).abs() < 1e-4);
        assert!((z - 9.0f32).abs() < 1e-6f32);
    }

    #[test]
    fn vol_actif_avance_minimale() {
        let mut p = pas_base();
        p.actif = true;
        p.vitesse = 1000.0;
        let mut b = Vecteur::default();
        let mut v = Vecteur::default();
        let mut z = 100.0f32;
        let mut effet = Vecteur::default();
        assert_eq!(trip_vol(&mut b, &mut v, &mut z, 10.0, &mut effet, &p), 0);
        assert!((z - 101.0f32).abs() < 1e-6f32);
    }

    #[test]
    fn vol_actif_pas_libre_centre() {
        let mut p = pas_base();
        p.actif = true;
        let mut b = Vecteur::default();
        let mut v = Vecteur::default();
        let mut z = 2060.0f32;
        let mut effet = Vecteur::default();
        assert_eq!(trip_vol(&mut b, &mut v, &mut z, 2000.0, &mut effet, &p), 0);
        assert!((z - 2160.0f32).abs() < 1e-5f32);
    }

    #[test]
    fn vol_actif_retour_plafond_vitesse() {
        let mut p = pas_base();
        p.actif = true;
        p.seule = false;
        p.vitesse = 100.0;
        let mut b = Vecteur::default();
        let mut v = Vecteur::default();
        let mut z = 100.0f32;
        let mut effet = Vecteur::default();
        assert_eq!(trip_vol(&mut b, &mut v, &mut z, -100.0, &mut effet, &p), 0);
        assert!((z - 84.0f32).abs() < 1e-6f32);
    }

    #[test]
    fn vol_actif_renvoi_court_protege() {
        let mut p = pas_base();
        p.actif = true;
        let mut b = Vecteur::default();
        let mut v = Vecteur::default();
        let mut z = 10.0f32;
        let mut effet = Vecteur::default();
        assert_eq!(trip_vol(&mut b, &mut v, &mut z, -1000.0, &mut effet, &p), 0);
        assert!((z - 6.8254f32).abs() < 0.0001f32);
    }

    #[test]
    fn renvoi_simple() {
        let mut v = Vecteur::default();
        let mut vz = 800.0f32;
        trip_renvoi_simple(
            &mut v,
            &mut vz,
            Vecteur {
                x: 1040.0,
                y: 1040.0,
            },
            Vecteur {
                x: 100.0,
                y: -200.0,
            },
            2000.0,
            1200.0,
        );
        assert_eq!(v.x, 1.0);
        assert_eq!(v.y, -1.3f32 as f64);
        assert_eq!(vz, 1200.0);
    }

    #[test]
    fn renvoi_simple_echelle_minimale() {
        let mut v = Vecteur::default();
        let mut vz = 0.0f32;
        trip_renvoi_simple(
            &mut v,
            &mut vz,
            Vecteur { x: 30.0, y: 30.0 },
            Vecteur { x: 10.0, y: 10.0 },
            2000.0,
            1200.0,
        );
        assert_eq!(v.x, 2.5f32 as f64);
        assert_eq!(v.y, 2.5f32 as f64);
    }

    #[test]
    fn cloison_actif_allure_sans_coup() {
        let mut c = choc_base();
        c.actif = true;
        c.allure = 900.0;
        c.distance = 100.0;
        let mut v = Vecteur::default();
        let mut z = 0.0f32;
        let mut vz = -500.0f32;
        trip_cloison(&mut v, &mut z, &mut vz, &c);
        assert_eq!(z, 100.0);
        assert_eq!(vz, -900.0);
        assert_eq!(v, Vecteur::default());
    }

    #[test]
    fn cloison_coup_parite() {
        let mut c = choc_base();
        c.distance = 30.0;
        c.rebonds = 0;
        c.renvois = 1;
        let mut v = Vecteur::default();
        let mut z = 0.0f32;
        let mut vz = 500.0f32;
        trip_cloison(&mut v, &mut z, &mut vz, &c);
        assert_eq!(z, 30.0);
        assert_eq!(vz, -1120.0);
        assert!((v.x - 0.32).abs() < 1e-6);
        assert!((v.y + 0.192).abs() < 1e-6);
    }

    #[test]
    fn cloison_profondeur_bornee_hors_actif() {
        let mut c = choc_base();
        c.distance = 5000.0;
        c.fond = true;
        let mut v = Vecteur::default();
        let mut z = 0.0f32;
        let mut vz = 500.0f32;
        trip_cloison(&mut v, &mut z, &mut vz, &c);
        assert_eq!(z, 3400.0);
        assert_eq!(vz, 1120.0);
        c.distance = -50.0;
        trip_cloison(&mut v, &mut z, &mut vz, &c);
        assert_eq!(z, 0.0);
        assert_eq!(vz, 1120.0);
    }

    #[test]
    fn obstacle_primaire_fond_plafonne() {
        let mut c = choc_base();
        c.fond = true;
        c.distance = 100.0;
        let mut z = 0.0f32;
        let mut vz = 1000.0f32;
        trip_obstacle(&mut z, &mut vz, &c, false, false);
        assert_eq!(vz, 1000.0);
        c.plafond = 1500.0;
        vz = -2000.0;
        trip_obstacle(&mut z, &mut vz, &c, false, false);
        assert_eq!(vz, 1500.0);
    }

    #[test]
    fn obstacle_primaire_retour_proximite() {
        let mut c = choc_base();
        c.distance = 95.0;
        let mut z = 0.0f32;
        let mut vz = 1000.0f32;
        trip_obstacle(&mut z, &mut vz, &c, false, false);
        assert!((vz + 1288.0).abs() < 0.001);
    }

    #[test]
    fn obstacle_primaire_bumper() {
        let mut c = choc_base();
        c.fond = true;
        c.distance = 100.0;
        let mut z = 0.0f32;
        let mut vz = 1000.0f32;
        trip_obstacle(&mut z, &mut vz, &c, true, false);
        assert_eq!(vz, 1270.0);
    }

    #[test]
    fn obstacle_extra_plancher_et_bumper() {
        let mut c = choc_base();
        c.distance = 10.0;
        let mut z = 0.0f32;
        let mut vz = 500.0f32;
        trip_obstacle(&mut z, &mut vz, &c, false, true);
        assert_eq!(vz, -1120.0);
        c.fond = true;
        vz = 1000.0;
        trip_obstacle(&mut z, &mut vz, &c, true, true);
        assert!((vz - 1404.4).abs() < 0.01);
    }

    #[test]
    fn proximite_bornes() {
        assert_eq!(trip_proximite(1000.0, -10.0, 1500.0), 1000.0);
        assert_eq!(trip_proximite(1000.0, 0.0, 1500.0), 1000.0);
        assert_eq!(trip_proximite(1000.0, 950.0, 2000.0), 1000.0);
        assert_eq!(trip_proximite(1000.0, 2000.0, 2000.0), 1000.0);
        assert_eq!(trip_proximite(2000.0, 95.0, 2000.0), 2000.0);
    }
}
