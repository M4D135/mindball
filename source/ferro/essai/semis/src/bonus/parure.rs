//! Présentation des trouvailles sur la bille et son enveloppe translucide.
//! Le contact en arène et le rendu suivent le même fondu de la grosse boule.
use super::{Etat, FEU, GROSSE_BOULE, K_LOOTS, MINUSCULE, PLUIE, TRIPLE};

#[derive(Debug, Clone, Copy, PartialEq)]
#[repr(C)]
pub struct Parure {
    pub forces: [f32; K_LOOTS],
    pub maximum: f32,
    pub diametre: f32,
}

const _: () = {
    assert!(core::mem::size_of::<Parure>() == 72);
    assert!(core::mem::align_of::<Parure>() == 4);
};

pub(super) fn poids(x: f32) -> f32 {
    if x.is_finite() {
        (x * 2.0).clamp(0.0, 1.0)
    } else {
        0.0
    }
}

pub(super) fn diametre(force: f32, miniature: f32) -> f32 {
    // Une armure géante a priorité pendant le chevauchement des deux pouvoirs.
    1.0 + 0.75 * force - 0.26 * miniature * (1.0 - force)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_parure(
    b: &Etat,
    plusieurs: bool,
    feu: bool,
    pluie: bool,
    age: f32,
) -> Parure {
    let mut forces = b.loots.map(poids);
    if plusieurs {
        forces[TRIPLE as usize] = 1.0;
    }
    if feu {
        forces[FEU as usize] = forces[FEU as usize].max(0.48);
    }
    if pluie && age.is_finite() && age >= 0.0 {
        let prolongation = poids(1.8 - age);
        forces[PLUIE as usize] = forces[PLUIE as usize].max(prolongation);
    }
    let maximum = forces.iter().copied().fold(0.0f32, f32::max);
    let diametre = diametre(forces[GROSSE_BOULE as usize], forces[MINUSCULE as usize]);
    Parure {
        forces,
        maximum,
        diametre,
    }
}

/// Un bonus déjà ramassé continue à payer après un changement de décor.
/// Son satellite multicolore disparaît pendant tout le passage en Enfer.
#[unsafe(no_mangle)]
pub extern "C" fn trip_parure_decor(
    b: &Etat,
    plusieurs: bool,
    feu: bool,
    pluie: bool,
    age: f32,
    genre: i32,
) -> Parure {
    let mut p = trip_bonus_parure(b, plusieurs, feu, pluie, age);
    if genre == crate::progression::ENFER {
        p.forces[super::DISCO as usize] = 0.;
        p.forces[super::ARC_EN_CIEL as usize] = 0.;
        p.maximum = p.forces.iter().copied().fold(0., f32::max);
    }
    p
}

#[cfg(test)]
mod tests {
    #[test]
    fn pouvoir_conserve_sans_satellite_colore_en_enfer() {
        let mut b = etat();
        b.loots[crate::bonus::DISCO as usize] = 4.;
        b.loots[crate::bonus::ARC_EN_CIEL as usize] = 4.;
        let image = |genre| trip_parure_decor(&b, false, false, false, 0., genre);
        assert_eq!(image(crate::progression::ENFER).maximum, 0.);
        assert_eq!(image(crate::progression::PRISME).maximum, 1.);
        assert_eq!(b.loots[crate::bonus::DISCO as usize], 4.);
    }

    use super::*;

    fn etat() -> Etat {
        Etat::default()
    }

    fn avec(l: i32, reste: f32) -> Etat {
        let mut b = etat();
        b.loots[l as usize] = reste;
        b
    }

    #[test]
    fn absence_d_effets() {
        let p = trip_bonus_parure(&etat(), false, false, false, 0.0);
        assert_eq!(p.forces, [0.0; K_LOOTS]);
        assert_eq!(p.maximum, 0.0);
        assert_eq!(p.diametre, 1.0);
    }

    #[test]
    fn fondu() {
        for (reste, attendu) in [(0.25, 0.5), (0.5, 1.0), (2.0, 1.0), (-1.0, 0.0)] {
            let p = trip_bonus_parure(&avec(TRIPLE, reste), false, false, false, 0.0);
            assert_eq!(p.forces[TRIPLE as usize], attendu);
        }
    }

    #[test]
    fn isolation_des_16_indices() {
        for i in 0..K_LOOTS as i32 {
            let p = trip_bonus_parure(&avec(i, 0.3), false, false, false, 0.0);
            assert_eq!(p.forces[i as usize], 0.6, "indice {i}");
            for j in 0..K_LOOTS {
                if j != i as usize {
                    assert_eq!(p.forces[j], 0.0, "indice {i} fuite vers {j}");
                }
            }
            assert_eq!(p.maximum, 0.6);
            assert_eq!(
                p.diametre,
                if i == GROSSE_BOULE {
                    1.0 + 0.75 * 0.6
                } else if i == MINUSCULE {
                    1.0 - 0.26 * 0.6
                } else {
                    1.0
                }
            );
        }
    }

    #[test]
    fn simultaneite() {
        let mut b = avec(TRIPLE, 0.25);
        b.loots[FEU as usize] = 1.0;
        b.loots[GROSSE_BOULE as usize] = 0.5;
        let p = trip_bonus_parure(&b, false, false, false, 0.0);
        assert_eq!(p.forces[TRIPLE as usize], 0.5);
        assert_eq!(p.forces[FEU as usize], 1.0);
        assert_eq!(p.forces[GROSSE_BOULE as usize], 1.0);
        assert_eq!(p.maximum, 1.0);
        assert_eq!(p.diametre, 1.75);
    }

    #[test]
    fn plusieurs_force_triple_a_un() {
        assert_eq!(
            trip_bonus_parure(&etat(), true, false, false, 0.0).forces[TRIPLE as usize],
            1.0
        );
        assert_eq!(
            trip_bonus_parure(&avec(TRIPLE, 0.1), true, false, false, 0.0).forces[TRIPLE as usize],
            1.0
        );
    }

    #[test]
    fn feu_du_charme_ou_de_la_trouvaille() {
        assert_eq!(
            trip_bonus_parure(&etat(), false, true, false, 0.0).forces[FEU as usize],
            0.48
        );
        assert_eq!(
            trip_bonus_parure(&avec(FEU, 0.1), false, true, false, 0.0).forces[FEU as usize],
            0.48
        );
        assert_eq!(
            trip_bonus_parure(&avec(FEU, 0.4), false, true, false, 0.0).forces[FEU as usize],
            0.8
        );
    }

    #[test]
    fn pluie_ramassage() {
        assert_eq!(
            trip_bonus_parure(&etat(), false, false, true, 0.0).forces[PLUIE as usize],
            1.0
        );
        assert_eq!(
            trip_bonus_parure(&etat(), false, false, true, 0.9).forces[PLUIE as usize],
            1.0
        );
        let p = trip_bonus_parure(&etat(), false, false, true, 1.4);
        assert!((p.forces[PLUIE as usize] - 0.8).abs() <= f32::EPSILON);
        assert_eq!(
            trip_bonus_parure(&etat(), false, false, true, 1.8).forces[PLUIE as usize],
            0.0
        );
        assert_eq!(
            trip_bonus_parure(&etat(), false, false, true, 3.0).forces[PLUIE as usize],
            0.0
        );
        assert_eq!(
            trip_bonus_parure(&avec(PLUIE, 0.4), false, false, true, 1.6).forces[PLUIE as usize],
            0.8
        );
        assert_eq!(
            trip_bonus_parure(&etat(), false, false, false, 0.0).forces[PLUIE as usize],
            0.0
        );
    }

    #[test]
    fn non_finis_inactifs() {
        for v in [f32::NAN, f32::INFINITY, f32::NEG_INFINITY] {
            let p = trip_bonus_parure(&avec(TRIPLE, v), false, false, false, 0.0);
            assert_eq!(p.forces[TRIPLE as usize], 0.0);
            assert_eq!(p.maximum, 0.0);
            let p = trip_bonus_parure(&avec(GROSSE_BOULE, v), false, false, false, 0.0);
            assert_eq!(p.diametre, 1.0);
            let p = trip_bonus_parure(&etat(), false, false, true, v);
            assert_eq!(p.forces[PLUIE as usize], 0.0);
        }
        assert_eq!(
            trip_bonus_parure(&etat(), false, false, true, -0.1).forces[PLUIE as usize],
            0.0
        );
    }

    #[test]
    fn diametre_lie_aux_reglages_reels() {
        for reste in [0.0f32, 0.25, 0.5, 1.0, 3.0] {
            let b = avec(GROSSE_BOULE, reste);
            let r = super::super::reglages(&b);
            assert_eq!(
                trip_bonus_parure(&b, false, false, false, 0.0).diametre,
                r.boule
            );
        }
    }

    #[test]
    fn miniature_et_armure() {
        let mut b = avec(MINUSCULE, 4.0);
        for (g, taille) in [(0.0, 0.74), (0.25, 1.245), (1.0, 1.75)] {
            b.loots[GROSSE_BOULE as usize] = g;
            let p = trip_bonus_parure(&b, false, false, false, 0.0);
            assert!((p.diametre - taille).abs() < 0.00001);
            assert_eq!(super::super::reglages(&b).boule, p.diametre);
        }
    }

    #[test]
    fn non_mutation() {
        let mut b = avec(GROSSE_BOULE, 0.4);
        b.loots[TRIPLE as usize] = 0.2;
        let avant = b;
        let _ = trip_bonus_parure(&b, true, true, true, 0.5);
        assert_eq!(b, avant);
    }
}
