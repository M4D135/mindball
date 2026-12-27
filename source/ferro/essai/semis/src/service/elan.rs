//! Tirages de la physique. Les écarts de palier sont calculés en simple précision.
//! La déviation périodique multiplie en double, après les deux tirages.
use super::Bille;
use crate::physique::Vecteur;

fn prochain_hasard(graine: &mut u32) -> u32 {
    *graine = graine.wrapping_add(0x6d2b79f5);
    let mut valeur = *graine;
    valeur = (valeur ^ (valeur >> 15)).wrapping_mul(valeur | 1);
    let mixte = (valeur ^ (valeur >> 7)).wrapping_mul(valeur | 61);
    valeur ^= valeur.wrapping_add(mixte);
    valeur ^ (valeur >> 14)
}

fn unite(graine: &mut u32) -> f32 {
    let brut = (prochain_hasard(graine) & 0x00ff_ffff) as f32;
    brut / 8_388_607.5_f32 - 1.0_f32
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_premier_elan(b: &mut Bille, graine: &mut u32) {
    let x = unite(graine) * 0.35_f32;
    let y = unite(graine) * 0.28_f32;
    let vitesse_x = 0.44_f32 + unite(graine).abs() * 0.18_f32;
    let vitesse_y = 0.32_f32 + unite(graine).abs() * 0.16_f32;
    b.position = Vecteur {
        x: f64::from(x),
        y: f64::from(y),
    };
    b.vitesse = Vecteur {
        x: f64::from(vitesse_x),
        y: f64::from(vitesse_y),
    };
    b.profondeur = 0.0_f32;
    b.avance = 1120.0_f32;
}

#[must_use]
#[unsafe(no_mangle)]
pub extern "C" fn trip_ecart_palier(graine: &mut u32) -> Vecteur {
    let x = unite(graine) * 0.22_f32;
    let y = unite(graine) * 0.18_f32;
    Vecteur {
        x: f64::from(x),
        y: f64::from(y),
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_inflechir(vitesse: &mut Vecteur, graine: &mut u32, virage: bool) {
    let variation_x = f64::from(unite(graine)) * f64::from(0.035_f32);
    let variation_y = f64::from(unite(graine)) * f64::from(0.035_f32);
    if virage {
        return;
    }
    vitesse.x = (vitesse.x + variation_x).clamp(f64::from(-0.72_f32), f64::from(0.72_f32));
    vitesse.y = (vitesse.y + variation_y).clamp(f64::from(-0.62_f32), f64::from(0.62_f32));
}

#[cfg(test)]
mod tests {
    use super::{Bille, trip_ecart_palier, trip_inflechir, trip_premier_elan, unite};
    use crate::physique::Vecteur;

    fn avancer(graine: &mut u32, fois: u32) {
        for _ in 0..fois {
            *graine = graine.wrapping_add(0x6d2b79f5);
        }
    }

    #[test]
    fn premier_elan_deterministe_continu() {
        let mut graine_a = 42_u32;
        let mut graine_b = 42_u32;
        let mut a = Bille::default();
        let mut b = Bille::default();
        trip_premier_elan(&mut a, &mut graine_a);
        trip_premier_elan(&mut b, &mut graine_b);
        assert_eq!(a, b);
        assert_eq!(graine_a, graine_b);
        let ecart_a = trip_ecart_palier(&mut graine_a);
        let ecart_b = trip_ecart_palier(&mut graine_b);
        assert_eq!(ecart_a, ecart_b);
        assert_eq!(graine_a, graine_b);
        assert_ne!(ecart_a, Vecteur::default());
    }

    #[test]
    fn premier_elan_ordre_x_puis_y() {
        let mut reference = 0x1234_5678_u32;
        let x = unite(&mut reference) * 0.35_f32;
        let y = unite(&mut reference) * 0.28_f32;
        let vitesse_x = 0.44_f32 + unite(&mut reference).abs() * 0.18_f32;
        let vitesse_y = 0.32_f32 + unite(&mut reference).abs() * 0.16_f32;
        let mut graine = 0x1234_5678_u32;
        let mut bille = Bille::default();
        trip_premier_elan(&mut bille, &mut graine);
        assert_eq!(
            bille.position,
            Vecteur {
                x: f64::from(x),
                y: f64::from(y)
            }
        );
        assert_eq!(
            bille.vitesse,
            Vecteur {
                x: f64::from(vitesse_x),
                y: f64::from(vitesse_y)
            }
        );
        assert_eq!(graine, reference);
    }

    #[test]
    fn premier_elan_champs_inchanges() {
        let mut bille = Bille {
            effet: Vecteur { x: 1.5, y: -2.5 },
            duree: 3.25_f32,
            collee: true,
            differee: true,
            avance_tenue: true,
            ..Bille::default()
        };
        let mut graine = 7_u32;
        trip_premier_elan(&mut bille, &mut graine);
        assert_eq!(bille.effet, Vecteur { x: 1.5, y: -2.5 });
        assert_eq!(bille.duree.to_bits(), 3.25_f32.to_bits());
        assert!(bille.collee);
        assert!(bille.differee);
        assert!(bille.avance_tenue);
        assert_eq!(bille.profondeur.to_bits(), 0.0_f32.to_bits());
        assert_eq!(bille.avance.to_bits(), 1120.0_f32.to_bits());
    }

    #[test]
    fn ecart_palier_ordre_x_puis_y() {
        let mut reference = 0x9e37_79b9_u32;
        let x = unite(&mut reference) * 0.22_f32;
        let y = unite(&mut reference) * 0.18_f32;
        let mut graine = 0x9e37_79b9_u32;
        let ecart = trip_ecart_palier(&mut graine);
        assert_eq!(
            ecart,
            Vecteur {
                x: f64::from(x),
                y: f64::from(y)
            }
        );
        assert_eq!(graine, reference);
    }

    #[test]
    fn bornes() {
        for graine_initiale in 0..1_000_u32 {
            let mut graine = graine_initiale;
            let mut bille = Bille::default();
            trip_premier_elan(&mut bille, &mut graine);
            assert!(bille.position.x >= f64::from(-0.35_f32));
            assert!(bille.position.x <= f64::from(0.35_f32));
            assert!(bille.position.y >= f64::from(-0.28_f32));
            assert!(bille.position.y <= f64::from(0.28_f32));
            assert!(bille.vitesse.x >= f64::from(0.44_f32));
            assert!(bille.vitesse.x <= f64::from(0.62_f32));
            assert!(bille.vitesse.y >= f64::from(0.32_f32));
            assert!(bille.vitesse.y <= f64::from(0.48_f32));
            let ecart = trip_ecart_palier(&mut graine);
            assert!(ecart.x >= f64::from(-0.22_f32));
            assert!(ecart.x <= f64::from(0.22_f32));
            assert!(ecart.y >= f64::from(-0.18_f32));
            assert!(ecart.y <= f64::from(0.18_f32));
            let mut vitesse = Vecteur::default();
            trip_inflechir(&mut vitesse, &mut graine, false);
            assert!(vitesse.x >= f64::from(-0.72_f32));
            assert!(vitesse.x <= f64::from(0.72_f32));
            assert!(vitesse.y >= f64::from(-0.62_f32));
            assert!(vitesse.y <= f64::from(0.62_f32));
        }
    }

    #[test]
    fn inflechir_virage_conserve_vitesse_mais_consomme() {
        let mut vitesse = Vecteur { x: 0.1, y: -0.2 };
        let mut graine = 0x9e37_79b9_u32;
        let avant = graine;
        trip_inflechir(&mut vitesse, &mut graine, true);
        assert_eq!(vitesse, Vecteur { x: 0.1, y: -0.2 });
        let mut attendu = avant;
        avancer(&mut attendu, 2);
        assert_eq!(graine, attendu);
        let ecart_apres_virage = trip_ecart_palier(&mut graine);
        let mut graine_sans_virage = attendu;
        let ecart_direct = trip_ecart_palier(&mut graine_sans_virage);
        assert_eq!(ecart_apres_virage, ecart_direct);
        assert_eq!(graine, graine_sans_virage);
    }

    #[test]
    fn inflechir_borne() {
        let mut vitesse = Vecteur { x: 10.0, y: -10.0 };
        let mut graine = 1_u32;
        trip_inflechir(&mut vitesse, &mut graine, false);
        assert_eq!(vitesse.x.to_bits(), f64::from(0.72_f32).to_bits());
        assert_eq!(vitesse.y.to_bits(), f64::from(-0.62_f32).to_bits());
    }
}
