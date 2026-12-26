//! Boules supplémentaires, placement des vitres et déviation par les aimants.
//! Le bonus classique arrondit les dimensions avant de retirer le rayon.
//! En rencontre, on retire le rayon avant de passer en simple précision.

use crate::commandes::Mouvement;
use crate::physique::Vecteur;

#[repr(C)]
#[derive(Copy, Clone, Default, PartialEq, Debug)]
pub struct Projectile {
    pub position: Vecteur,
    pub vitesse: Vecteur,
    pub profondeur: f32,
    pub avance: f32,
}

#[repr(C)]
#[derive(Copy, Clone, Default, PartialEq, Debug)]
pub struct Source {
    pub monde: Vecteur,
    pub principale: Projectile,
    pub plafond: f32,
    pub lancement: f32,
    pub renvois: i32,
    pub presentes: i32,
    pub demandee: i32,
    pub tenue: bool,
    pub differee: bool,
    pub abri: bool,
}

#[repr(C)]
#[derive(Copy, Clone, Default, PartialEq, Debug)]
pub struct Cible {
    pub position: Vecteur,
    pub profondeur: f32,
}

#[repr(C)]
#[derive(Copy, Clone, Default, PartialEq, Debug)]
pub struct Aimant {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub cote: i32,
    pub portee: f32,
    pub force: f32,
}

#[repr(C)]
#[derive(Copy, Clone, Default, PartialEq, Debug)]
pub struct Champ {
    pub monde: Vecteur,
    pub balle: Vecteur,
    pub z: f64,
    pub dt: f32,
}

/// Eventail historique : au plus deux supplémentaires, en préfixe.
#[unsafe(no_mangle)]
pub extern "C" fn trip_eventail(s: &Source, sortie: &mut [Projectile; 5]) -> i32 {
    if s.tenue {
        return 0;
    }
    let ajoute = (5 - s.presentes.clamp(0, 5)).min(2);
    if ajoute <= 0 {
        return 0;
    }
    let echelle_x = f32::max(40.0, s.monde.x as f32 - 40.0);
    let echelle_y = f32::max(40.0, s.monde.y as f32 - 40.0);
    let max_x = 1300.0f32 / echelle_x;
    let max_y = 1300.0f32 / echelle_y;
    for k in 0..ajoute {
        let angle = (k + 1) as f32 * 0.6f32;
        let signe = if k % 2 == 0 { 1.0f32 } else { -1.0f32 };
        sortie[k as usize] = Projectile {
            position: s.principale.position,
            vitesse: Vecteur {
                x: ((s.principale.vitesse.x as f32 + angle.cos() * 200.0f32 * signe / echelle_x)
                    .clamp(-max_x, max_x)) as f64,
                y: ((s.principale.vitesse.y as f32 + angle.sin() * 200.0f32 / echelle_y)
                    .clamp(-max_y, max_y)) as f64,
            },
            profondeur: s.principale.profondeur,
            avance: f32::min(
                s.plafond,
                f32::max(s.lancement * 0.6f32, s.principale.avance.abs()),
            ),
        };
    }
    ajoute
}

/// Variante Trip : `demandee` supplémentaires, sans plafond latéral.
#[unsafe(no_mangle)]
pub extern "C" fn trip_eventail_rencontre(s: &Source, sortie: &mut [Projectile; 5]) -> i32 {
    if s.tenue || s.differee || s.abri {
        return 0;
    }
    let ajoute = s.demandee.min(5 - s.presentes.clamp(0, 5)).max(0);
    if ajoute <= 0 {
        return 0;
    }
    let echelle_x = f64::max(40.0, s.monde.x - 40.0) as f32;
    let echelle_y = f64::max(40.0, s.monde.y - 40.0) as f32;
    for k in 0..ajoute {
        let signe_x = if (k ^ s.renvois) & 1 != 0 {
            -1.0f32
        } else {
            1.0f32
        };
        let signe_y = if k == 0 { 1.0f32 } else { -1.0f32 };
        sortie[k as usize] = Projectile {
            position: s.principale.position,
            vitesse: Vecteur {
                x: s.principale.vitesse.x + (signe_x * 210.0f32 / echelle_x) as f64,
                y: s.principale.vitesse.y + (signe_y * 120.0f32 / echelle_y) as f64,
            },
            profondeur: f32::max(20.0f32, s.principale.profondeur),
            avance: f32::max(s.lancement, s.principale.avance.abs()),
        };
    }
    ajoute
}

/// Position monde d'une balle normalisée, en double.
#[unsafe(no_mangle)]
pub extern "C" fn trip_position_boule(balle: Vecteur, monde: Vecteur) -> Vecteur {
    Vecteur {
        x: balle.x * f64::max(40.0, monde.x - 40.0),
        y: balle.y * f64::max(40.0, monde.y - 40.0),
    }
}

/// Position monde d'une vitre normalisée, en double.
#[unsafe(no_mangle)]
pub extern "C" fn trip_position_vitre(vitre: Vecteur, monde: Vecteur, demi: f32) -> Vecteur {
    Vecteur {
        x: vitre.x * f64::max(0.0, monde.x - demi as f64),
        y: vitre.y * f64::max(0.0, monde.y - demi as f64),
    }
}

/// Couverture d'un point monde par une vitre monde.
#[unsafe(no_mangle)]
pub extern "C" fn trip_couvre(vitre: Vecteur, balle: Vecteur, demi: f32) -> bool {
    let couverture = (demi + 40.0f32) as f64;
    (balle.x - vitre.x).abs() <= couverture && (balle.y - vitre.y).abs() <= couverture
}

fn jumelle_interne(j: &mut Mouvement, monde: Vecteur, demi: f32, dt: f32, cibles: &[Cible]) {
    if !j.jumelle {
        return;
    }
    j.duree_jumelle -= dt;
    if j.duree_jumelle <= 0.0 {
        j.jumelle = false;
        j.duree_jumelle = 0.0;
        return;
    }
    let mut cible: Option<Cible> = None;
    let mut meilleure: f32 = 0.0;
    for c in cibles {
        if c.profondeur >= 0.0 && (cible.is_none() || c.profondeur < meilleure) {
            cible = Some(*c);
            meilleure = c.profondeur;
        }
    }
    let cible_normale = match cible {
        Some(c) => {
            let monde_cible = trip_position_boule(c.position, monde);
            let denom_x = f32::max(1.0f32, monde.x as f32 - demi);
            let denom_y = f32::max(1.0f32, monde.y as f32 - demi);
            Vecteur {
                x: (monde_cible.x / denom_x as f64).clamp(-1.0, 1.0),
                y: (monde_cible.y / denom_y as f64).clamp(-1.0, 1.0),
            }
        }
        None => Vecteur::default(),
    };
    let k = f32::min(1.0f32, dt * 5.0f32) as f64;
    j.vitre_jumelle.x += (cible_normale.x - j.vitre_jumelle.x) * k;
    j.vitre_jumelle.y += (cible_normale.y - j.vitre_jumelle.y) * k;
}

/// Met à jour la vitre jumelle.
///
/// # Safety
///
/// `cibles` doit être nul ou désigner `n` éléments `Cible` valides,
/// alignés et lisibles pendant l'appel. `n == 0` autorise un pointeur
/// nul. Cette tranche ne doit pas recouvrir l’état modifié.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_jumelle(
    j: &mut Mouvement,
    monde: Vecteur,
    demi: f32,
    dt: f32,
    cibles: *const Cible,
    n: usize,
) {
    let tranche: &[Cible] = if cibles.is_null() || n == 0 {
        &[]
    } else {
        unsafe { std::slice::from_raw_parts(cibles, n) }
    };
    jumelle_interne(j, monde, demi, dt, tranche);
}

fn aimants_interne(vitesse: &mut Vecteur, champ: &Champ, aimants: &[Aimant]) {
    if aimants.is_empty() {
        return;
    }
    let echelle_x = f64::max(40.0, champ.monde.x - 40.0) as f32;
    let echelle_y = f64::max(40.0, champ.monde.y - 40.0) as f32;
    let mut touche = false;
    for a in aimants {
        let distance_profondeur = (champ.z - a.z as f64) as f32;
        let distance_profondeur = distance_profondeur.abs();
        if distance_profondeur > a.portee || a.portee <= 1.0f32 {
            continue;
        }
        touche = true;
        let traction = (1.0f32 - distance_profondeur / a.portee) * a.force * champ.dt;
        let balle_x = (champ.balle.x * echelle_x as f64) as f32;
        let balle_y = (-champ.balle.y * echelle_y as f64) as f32;
        if a.cote < 0 {
            let aimant_x = (a.x as f64 * (champ.monde.x / 360.0)) as f32;
            let delta_x = aimant_x - balle_x;
            let delta_y = a.y - balle_y;
            let longueur = (delta_x * delta_x + delta_y * delta_y).sqrt();
            if longueur > 1.0f32 {
                vitesse.x += (traction * (delta_x / longueur) / echelle_x) as f64;
                vitesse.y += (traction * (-delta_y / longueur) / echelle_y) as f64;
            }
        } else if a.cote == 0 {
            vitesse.x -= (traction / echelle_x) as f64;
        } else if a.cote == 1 {
            vitesse.x += (traction / echelle_x) as f64;
        } else if a.cote == 2 {
            vitesse.y += (traction / echelle_y) as f64;
        } else {
            vitesse.y -= (traction / echelle_y) as f64;
        }
    }
    if touche {
        vitesse.x = vitesse.x.clamp(-0.72f32 as f64, 0.72f32 as f64);
        vitesse.y = vitesse.y.clamp(-0.62f32 as f64, 0.62f32 as f64);
    }
}

/// Applique les aimants à la vitesse latérale.
///
/// # Safety
///
/// `aimants` doit être nul ou désigner `n` éléments `Aimant` valides,
/// alignés et lisibles pendant l'appel. `n == 0` autorise un pointeur
/// nul. Cette tranche ne doit pas recouvrir l’état modifié.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_aimants(
    vitesse: &mut Vecteur,
    champ: &Champ,
    aimants: *const Aimant,
    n: usize,
) {
    let tranche: &[Aimant] = if aimants.is_null() || n == 0 {
        &[]
    } else {
        unsafe { std::slice::from_raw_parts(aimants, n) }
    };
    aimants_interne(vitesse, champ, tranche);
}

#[cfg(test)]
mod tests {
    use super::*;

    fn vecteur(x: f64, y: f64) -> Vecteur {
        Vecteur { x, y }
    }

    fn source_base() -> Source {
        Source {
            monde: vecteur(360.0, 360.0),
            principale: Projectile {
                position: vecteur(0.1, -0.2),
                vitesse: vecteur(0.25, -0.5),
                profondeur: 10.0,
                avance: 30.0,
            },
            plafond: 200.0,
            lancement: 100.0,
            renvois: 0,
            presentes: 0,
            demandee: 0,
            tenue: false,
            differee: false,
            abri: false,
        }
    }

    fn sortie_sentinelle() -> [Projectile; 5] {
        std::array::from_fn(|i| Projectile {
            position: vecteur(10.0 + i as f64, 20.0),
            vitesse: vecteur(1.0, 2.0),
            profondeur: 3.0,
            avance: 4.0,
        })
    }

    fn mouvement_base() -> Mouvement {
        Mouvement {
            points: 7,
            serie: 2,
            jumelle: true,
            duree_jumelle: 2.0,
            ..Mouvement::default()
        }
    }

    #[test]
    fn disposition_native() {
        use std::mem::{offset_of, size_of};
        assert_eq!((size_of::<Source>(), offset_of!(Source, tenue)), (80, 76));
        assert_eq!(
            (size_of::<Projectile>(), offset_of!(Projectile, profondeur)),
            (40, 32)
        );
        assert_eq!((size_of::<Champ>(), offset_of!(Champ, dt)), (48, 40));
        assert_eq!(
            (size_of::<Cible>(), offset_of!(Cible, profondeur)),
            (24, 16)
        );
        assert_eq!((size_of::<Aimant>(), offset_of!(Aimant, cote)), (24, 12));
    }

    fn champ_base() -> Champ {
        Champ {
            monde: vecteur(440.0, 440.0),
            balle: vecteur(0.0, 0.0),
            z: 0.0,
            dt: 1.0,
        }
    }

    fn aimant(cote: i32, portee: f32, force: f32) -> Aimant {
        Aimant {
            x: 0.0,
            y: 0.0,
            z: 0.0,
            cote,
            portee,
            force,
        }
    }

    #[test]
    fn eventail_tenue_zero_preserve() {
        let mut s = source_base();
        s.tenue = true;
        let sentinelle = sortie_sentinelle();
        let mut sortie = sentinelle;
        assert_eq!(trip_eventail(&s, &mut sortie), 0);
        assert_eq!(sortie, sentinelle);
    }

    #[test]
    fn eventail_deux_premiers_preserve_reste() {
        let mut s = source_base();
        s.monde = vecteur(80.0, 80.0);
        s.principale = Projectile {
            position: vecteur(0.1, -0.2),
            vitesse: vecteur(0.0, 0.0),
            profondeur: 12.0,
            avance: 30.0,
        };
        let sentinelle = sortie_sentinelle();
        let mut sortie = sentinelle;
        assert_eq!(trip_eventail(&s, &mut sortie), 2);
        assert_eq!(sortie[0].position, vecteur(0.1, -0.2));
        assert_eq!(
            sortie[0].vitesse.x,
            (0.6f32.cos() * 200.0f32 / 40.0f32) as f64
        );
        assert_eq!(
            sortie[0].vitesse.y,
            (0.6f32.sin() * 200.0f32 / 40.0f32) as f64
        );
        assert_eq!(sortie[0].profondeur, 12.0);
        assert_eq!(sortie[0].avance.to_bits(), 0x4270_0001);
        assert_eq!(
            sortie[1].vitesse.x,
            ((2.0f32 * 0.6f32).cos() * -200.0f32 / 40.0f32) as f64
        );
        assert_eq!(
            sortie[1].vitesse.y,
            ((2.0f32 * 0.6f32).sin() * 200.0f32 / 40.0f32) as f64
        );
        assert_eq!(sortie[1].avance.to_bits(), 0x4270_0001);
        for i in 2..5 {
            assert_eq!(sortie[i], sentinelle[i]);
        }
    }

    #[test]
    fn eventail_caps_lateraux() {
        let mut s = source_base();
        s.monde = vecteur(80.0, 80.0);
        s.principale.vitesse = vecteur(100.0, -100.0);
        let mut sortie = sortie_sentinelle();
        assert_eq!(trip_eventail(&s, &mut sortie), 2);
        assert_eq!(sortie[0].vitesse, vecteur(32.5, -32.5));
        assert_eq!(sortie[1].vitesse, vecteur(32.5, -32.5));
    }

    #[test]
    fn eventail_avance_plafond_abs() {
        let mut s = source_base();
        s.plafond = 80.0;
        s.principale.avance = -150.0;
        let mut sortie = sortie_sentinelle();
        assert_eq!(trip_eventail(&s, &mut sortie), 2);
        assert_eq!(sortie[0].avance, 80.0);
        let mut s2 = source_base();
        s2.plafond = 300.0;
        s2.lancement = 200.0;
        s2.principale.avance = 10.0;
        assert_eq!(trip_eventail(&s2, &mut sortie), 2);
        assert_eq!(sortie[0].avance.to_bits(), 0x42f0_0001);
    }

    #[test]
    fn eventail_presentes_limites() {
        for (presentes, attendu) in [(4, 1), (5, 0), (6, 0), (3, 2)] {
            let mut s = source_base();
            s.presentes = presentes;
            let sentinelle = sortie_sentinelle();
            let mut sortie = sentinelle;
            assert_eq!(trip_eventail(&s, &mut sortie), attendu);
            if attendu == 1 {
                assert_eq!(sortie[1], sentinelle[1]);
            }
        }
    }

    #[test]
    fn eventail_ignore_flags_et_echelle_min() {
        let mut s = source_base();
        s.monde = vecteur(10.0, 10.0);
        s.abri = true;
        s.differee = true;
        s.demandee = 99;
        s.principale.vitesse = vecteur(0.0, 0.0);
        let mut sortie = sortie_sentinelle();
        assert_eq!(trip_eventail(&s, &mut sortie), 2);
        assert_eq!(
            sortie[0].vitesse.x,
            (0.6f32.cos() * 200.0f32 / 40.0f32) as f64
        );
    }

    #[test]
    fn rencontre_conditions_retour_zero() {
        for flag in 0..3 {
            let mut s = source_base();
            s.demandee = 2;
            match flag {
                0 => s.tenue = true,
                1 => s.differee = true,
                _ => s.abri = true,
            }
            let sentinelle = sortie_sentinelle();
            let mut sortie = sentinelle;
            assert_eq!(trip_eventail_rencontre(&s, &mut sortie), 0);
            assert_eq!(sortie, sentinelle);
        }
    }

    #[test]
    fn rencontre_deux_parite_zero() {
        let mut s = source_base();
        s.monde = vecteur(400.0, 240.0);
        s.lancement = 50.0;
        s.demandee = 2;
        s.principale.profondeur = 5.0;
        s.principale.avance = -10.0;
        let sentinelle = sortie_sentinelle();
        let mut sortie = sentinelle;
        assert_eq!(trip_eventail_rencontre(&s, &mut sortie), 2);
        assert_eq!(sortie[0].vitesse.x, 0.25 + (210.0f32 / 360.0f32) as f64);
        assert_eq!(sortie[0].vitesse.y, -0.5 + (120.0f32 / 200.0f32) as f64);
        assert_eq!(sortie[0].profondeur, 20.0);
        assert_eq!(sortie[0].avance, 50.0);
        assert_eq!(sortie[1].vitesse.x, 0.25 + (-210.0f32 / 360.0f32) as f64);
        assert_eq!(sortie[1].vitesse.y, -0.5 + (-120.0f32 / 200.0f32) as f64);
        assert_eq!(sortie[0].position, vecteur(0.1, -0.2));
        assert_eq!(sortie[2], sentinelle[2]);
    }

    #[test]
    fn rencontre_parite_renvois_impair() {
        let mut s = source_base();
        s.monde = vecteur(400.0, 240.0);
        s.renvois = 1;
        s.demandee = 2;
        let mut sortie = sortie_sentinelle();
        assert_eq!(trip_eventail_rencontre(&s, &mut sortie), 2);
        assert_eq!(sortie[0].vitesse.x, 0.25 + (-210.0f32 / 360.0f32) as f64);
        assert_eq!(sortie[1].vitesse.x, 0.25 + (210.0f32 / 360.0f32) as f64);
    }

    #[test]
    fn rencontre_limites_et_avance() {
        let mut s = source_base();
        s.presentes = 4;
        s.demandee = 5;
        let mut sortie = sortie_sentinelle();
        assert_eq!(trip_eventail_rencontre(&s, &mut sortie), 1);
        s.presentes = 5;
        assert_eq!(trip_eventail_rencontre(&s, &mut sortie), 0);
        s.presentes = 2;
        s.demandee = -3;
        assert_eq!(trip_eventail_rencontre(&s, &mut sortie), 0);
        let mut s2 = source_base();
        s2.demandee = 1;
        s2.lancement = 10.0;
        s2.plafond = 999.0;
        s2.principale.avance = -77.0;
        assert_eq!(trip_eventail_rencontre(&s2, &mut sortie), 1);
        assert_eq!(sortie[0].avance, 77.0);
        s2.lancement = 90.0;
        s2.principale.avance = 10.0;
        assert_eq!(trip_eventail_rencontre(&s2, &mut sortie), 1);
        assert_eq!(sortie[0].avance, 90.0);
    }

    #[test]
    fn position_boule_double_zero_signe() {
        assert_eq!(
            trip_position_boule(vecteur(2.0, -3.0), vecteur(100.5, 20.0)),
            vecteur(121.0, -120.0)
        );
        let r = trip_position_boule(vecteur(-0.0, 0.0), vecteur(100.0, 100.0));
        assert_eq!(r.x.to_bits(), (-0.0f64).to_bits());
        assert_eq!(r.y.to_bits(), 0.0f64.to_bits());
        assert_eq!(
            trip_position_boule(vecteur(1.0, 1.0), vecteur(10.0, 10.0)),
            vecteur(40.0, 40.0)
        );
    }

    #[test]
    fn position_vitre_max_zero() {
        assert_eq!(
            trip_position_vitre(vecteur(1.0, -1.0), vecteur(30.0, 100.0), 50.0),
            vecteur(0.0, -50.0)
        );
        assert_eq!(
            trip_position_vitre(vecteur(2.0, -2.0), vecteur(110.0, 90.0), 10.0),
            vecteur(200.0, -160.0)
        );
    }

    #[test]
    fn couvre_limites_axe() {
        assert!(trip_couvre(vecteur(0.0, 0.0), vecteur(50.0, 0.0), 10.0));
        assert!(trip_couvre(vecteur(0.0, 0.0), vecteur(0.0, -50.0), 10.0));
        assert!(!trip_couvre(vecteur(0.0, 0.0), vecteur(50.1, 0.0), 10.0));
        assert!(trip_couvre(vecteur(10.0, 10.0), vecteur(60.0, 10.0), 10.0));
        assert!(!trip_couvre(vecteur(10.0, 10.0), vecteur(61.0, 10.0), 10.0));
        assert!(trip_couvre(vecteur(0.0, 0.0), vecteur(40.0, 0.0), 0.0));
        assert!(!trip_couvre(vecteur(0.0, 0.0), vecteur(40.5, 0.0), 0.0));
    }

    #[test]
    fn jumelle_expiration_et_inactive() {
        let cibles = [Cible {
            position: vecteur(1.0, 0.0),
            profondeur: 0.0,
        }];
        let mut m = mouvement_base();
        m.jumelle = false;
        m.duree_jumelle = 5.0;
        m.vitre_jumelle = vecteur(1.0, 2.0);
        jumelle_interne(&mut m, vecteur(440.0, 440.0), 40.0, 1.0, &cibles);
        assert_eq!(m.duree_jumelle, 5.0);
        assert_eq!(m.vitre_jumelle, vecteur(1.0, 2.0));
        let mut m2 = mouvement_base();
        m2.duree_jumelle = 0.05;
        m2.vitre_jumelle = vecteur(1.0, 2.0);
        jumelle_interne(&mut m2, vecteur(440.0, 440.0), 40.0, 0.1, &cibles);
        assert!(!m2.jumelle);
        assert_eq!(m2.duree_jumelle, 0.0);
        assert_eq!(m2.vitre_jumelle, vecteur(1.0, 2.0));
        let mut m3 = mouvement_base();
        m3.duree_jumelle = 0.1;
        jumelle_interne(&mut m3, vecteur(440.0, 440.0), 40.0, 0.1, &cibles);
        assert!(!m3.jumelle);
        assert_eq!(m3.duree_jumelle, 0.0);
    }

    #[test]
    fn jumelle_plus_proche_puis_egalite() {
        let cibles = [
            Cible {
                position: vecteur(1.0, 0.0),
                profondeur: 2.0,
            },
            Cible {
                position: vecteur(0.0, 1.0),
                profondeur: 1.0,
            },
            Cible {
                position: vecteur(-1.0, 0.0),
                profondeur: 2.0,
            },
        ];
        let mut m = mouvement_base();
        jumelle_interne(&mut m, vecteur(440.0, 440.0), 40.0, 0.1, &cibles);
        assert_eq!(m.vitre_jumelle, vecteur(0.0, 0.5));
        assert_eq!(m.duree_jumelle, 1.9);
        let egalite = [
            Cible {
                position: vecteur(1.0, 0.0),
                profondeur: 2.0,
            },
            Cible {
                position: vecteur(0.0, 1.0),
                profondeur: 2.0,
            },
        ];
        let mut m2 = mouvement_base();
        jumelle_interne(&mut m2, vecteur(440.0, 440.0), 40.0, 0.1, &egalite);
        assert_eq!(m2.vitre_jumelle, vecteur(0.5, 0.0));
    }

    #[test]
    fn jumelle_sans_cible_recentrage_null() {
        let negatives = [
            Cible {
                position: vecteur(1.0, 0.0),
                profondeur: -1.0,
            },
            Cible {
                position: vecteur(0.0, 1.0),
                profondeur: -0.5,
            },
        ];
        let mut m = mouvement_base();
        m.vitre_jumelle = vecteur(1.0, 1.0);
        jumelle_interne(&mut m, vecteur(440.0, 440.0), 40.0, 0.1, &negatives);
        assert_eq!(m.vitre_jumelle, vecteur(0.5, 0.5));
        let mut m2 = mouvement_base();
        m2.vitre_jumelle = vecteur(2.0, -2.0);
        unsafe {
            trip_jumelle(
                &mut m2,
                vecteur(440.0, 440.0),
                40.0,
                0.1,
                std::ptr::null(),
                0,
            );
        }
        assert_eq!(m2.vitre_jumelle, vecteur(1.0, -1.0));
    }

    #[test]
    fn jumelle_k_clamp_duree() {
        let cibles = [Cible {
            position: vecteur(10.0, 0.0),
            profondeur: 0.0,
        }];
        let mut m = mouvement_base();
        jumelle_interne(&mut m, vecteur(440.0, 440.0), 40.0, 0.25, &cibles);
        assert_eq!(m.vitre_jumelle, vecteur(1.0, 0.0));
        assert_eq!(m.duree_jumelle, 1.75);
        assert_eq!(m.points, 7);
        assert!(m.jumelle);
    }

    #[test]
    fn aimants_vide_sans_cap() {
        let mut v = vecteur(10.0, -10.0);
        let c = champ_base();
        aimants_interne(&mut v, &c, &[]);
        assert_eq!(v, vecteur(10.0, -10.0));
        unsafe {
            trip_aimants(&mut v, &c, std::ptr::null(), 0);
        }
        assert_eq!(v, vecteur(10.0, -10.0));
    }

    #[test]
    fn aimants_contact_cap_portee() {
        let c = champ_base();
        let mut v = vecteur(10.0, -10.0);
        aimants_interne(&mut v, &c, &[aimant(1, 10.0, 0.0)]);
        assert_eq!(v, vecteur(0.72f32 as f64, -0.62f32 as f64));
        let mut v2 = vecteur(10.0, -10.0);
        aimants_interne(&mut v2, &c, &[aimant(1, 1.0, 10.0)]);
        assert_eq!(v2, vecteur(10.0, -10.0));
        let mut c2 = champ_base();
        c2.z = 10.0;
        let mut v3 = vecteur(10.0, -10.0);
        aimants_interne(&mut v3, &c2, &[aimant(1, 5.0, 10.0)]);
        assert_eq!(v3, vecteur(10.0, -10.0));
        let mut v4 = vecteur(10.0, -10.0);
        aimants_interne(&mut v4, &c2, &[aimant(1, 10.0, 1.0)]);
        assert_eq!(v4, vecteur(0.72f32 as f64, -0.62f32 as f64));
    }

    #[test]
    fn aimants_cotes_degradation_attraction() {
        let c = champ_base();
        let attendu = (1.0f32 / 400.0f32) as f64;
        let mut v = vecteur(0.0, 0.0);
        aimants_interne(&mut v, &c, &[aimant(1, 10.0, 1.0)]);
        assert_eq!(v, vecteur(attendu, 0.0));
        let mut v = vecteur(0.0, 0.0);
        aimants_interne(&mut v, &c, &[aimant(0, 10.0, 1.0)]);
        assert_eq!(v, vecteur(-attendu, 0.0));
        let mut v = vecteur(0.0, 0.0);
        aimants_interne(&mut v, &c, &[aimant(2, 10.0, 1.0)]);
        assert_eq!(v, vecteur(0.0, attendu));
        let mut v = vecteur(0.0, 0.0);
        aimants_interne(&mut v, &c, &[aimant(3, 10.0, 1.0)]);
        assert_eq!(v, vecteur(0.0, -attendu));
        let mut c2 = champ_base();
        c2.z = 5.0;
        c2.dt = 0.5;
        let mut v = vecteur(0.0, 0.0);
        aimants_interne(&mut v, &c2, &[aimant(0, 10.0, 2.0)]);
        assert_eq!(v, vecteur(-(0.5f32 / 400.0f32) as f64, 0.0));
        let attraction = Aimant {
            x: 360.0,
            y: 0.0,
            z: 0.0,
            cote: -1,
            portee: 10.0,
            force: 1.0,
        };
        let mut v = vecteur(0.0, 0.0);
        aimants_interne(&mut v, &c, &[attraction]);
        assert_eq!(v, vecteur(attendu, 0.0));
    }
}
