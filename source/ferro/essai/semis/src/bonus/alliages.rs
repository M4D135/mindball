//! Alliages : second effet d'un bonus ou d'un malus.
//!
//! Appliqué après `trip_bonus_commandes` et avant `trip_bonus_vol`.
//! Seuls `r.vitre`, `r.boule`, `r.rythme`, `r.avance`, `r.attraction`,
//! `r.gravite` et `c.vitre` peuvent être modifiés.

use super::effets::Commandes;
use super::{Etat, Reglages};

/// Masques des 16 signatures, dans l'ordre du HUD.
/// Bit 1 : vitre, bit 2 : boule, bit 4 : rythme,
/// bit 8 : avance, bit 16 : attraction / gravité.
const MASQUES: [u8; 16] = [1, 2, 4, 8, 16, 3, 5, 9, 17, 6, 10, 18, 12, 20, 24, 31];

/// Facteur de force selon le nombre de bits actifs du masque.
fn facteur_nombre_bits(nombre: u32) -> f32 {
    match nombre {
        2 => 0.75,
        5 => 0.55,
        _ => 1.0,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_alliage(
    b: &Etat,
    r: &mut Reglages,
    c: &mut Commandes,
    indice: i32,
    intensite: f32,
) {
    // Invalide, nul ou non fini : aucun effet.
    if !(0..16).contains(&indice) || !intensite.is_finite() || intensite == 0.0 {
        return;
    }
    // Un malus est neutralisé tant qu'un appui subsiste.
    if intensite < 0.0 && b.appui > 0 {
        return;
    }

    let intensite = intensite.clamp(-1.0, 1.0);
    let masque = MASQUES[indice as usize];
    let facteur = facteur_nombre_bits(masque.count_ones());
    // Intensité signée, déjà réduite pour les masques multi-bits.
    let force = intensite * facteur;
    let magnitude = force.abs();

    // Bit 1 : largeur de la vitre.
    if masque & 1 != 0 {
        let ancienne = r.vitre;
        let mut nouvelle = ancienne * (1.0 + 0.15 * force);
        // Conserver le plancher d'appui, même si la réduction l'atteignait.
        if b.appui > 0 {
            nouvelle = nouvelle.max(1.0 + 0.07 * (b.appui as f32));
        }
        r.vitre = nouvelle;
        // La commande a déjà avancé vers l'ancienne cible pendant ce pas.
        // Corriger seulement sa cible, jamais la position de départ.
        c.vitre += (nouvelle - ancienne) * (1.0 - (-c.dt / 0.12).exp());
    }

    // Bit 2 : diamètre de la bille de combat.
    if masque & 2 != 0 {
        r.boule *= 1.0 + 0.18 * force;
    }

    // Bit 4 : cadence. Bonus = plus lent, malus = plus rapide.
    if masque & 4 != 0 {
        r.rythme *= 1.0 - 0.10 * force;
    }

    // Bit 8 : vitesse de croisière.
    if masque & 8 != 0 {
        r.avance *= 1.0 + 0.12 * force;
    }

    // Bit 16 : assistance en bonus, gravité en malus.
    if masque & 16 != 0 {
        if intensite > 0.0 {
            r.attraction += 0.48 * magnitude;
        } else {
            r.gravite += 0.32 * magnitude;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn etat_base() -> Etat {
        Etat::default()
    }

    fn reglages_base() -> Reglages {
        Reglages {
            vitre: 1.0,
            rythme: 1.0,
            avance: 1.0,
            attraction: 0.0,
            gravite: 0.0,
            boule: 1.0,
            envers: false,
            colle: false,
            feu: false,
            attire: false,
            oeil_lent: false,
            force: 1,
        }
    }

    fn commandes_base() -> Commandes {
        Commandes {
            dt: 0.12,
            vitre: 1.0,
            envers: 0.0,
            x: 1.0,
            y: 1.0,
            robot: false,
            filet: false,
        }
    }

    fn proche(a: f32, b: f32) {
        assert!((a - b).abs() <= 1e-6, "{a} != {b}");
    }

    #[test]
    fn masques_sont_les_16_signatures_distinctes() {
        assert_eq!(
            MASQUES,
            [1, 2, 4, 8, 16, 3, 5, 9, 17, 6, 10, 18, 12, 20, 24, 31]
        );
        let mut tries = MASQUES.to_vec();
        tries.sort_unstable();
        tries.dedup();
        assert_eq!(tries.len(), 16);
    }

    #[test]
    fn les_16_signatures_dans_les_deux_sens() {
        for (indice, &masque) in MASQUES.iter().enumerate() {
            let facteur = match masque.count_ones() {
                2 => 0.75,
                5 => 0.55,
                _ => 1.0,
            };
            for intensite in [1.0_f32, -1.0] {
                let b = etat_base();
                let mut r = reglages_base();
                let mut c = commandes_base();
                trip_bonus_alliage(&b, &mut r, &mut c, indice as i32, intensite);
                let force = intensite * facteur;

                if masque & 1 != 0 {
                    proche(r.vitre, 1.0 + 0.15 * force);
                    proche(c.vitre, 1.0 + 0.15 * force * (1.0 - (-1.0_f32).exp()));
                } else {
                    assert_eq!((r.vitre, c.vitre), (1.0, 1.0));
                }
                if masque & 2 != 0 {
                    proche(r.boule, 1.0 + 0.18 * force);
                } else {
                    assert_eq!(r.boule, 1.0);
                }
                if masque & 4 != 0 {
                    proche(r.rythme, 1.0 - 0.10 * force);
                } else {
                    assert_eq!(r.rythme, 1.0);
                }
                if masque & 8 != 0 {
                    proche(r.avance, 1.0 + 0.12 * force);
                } else {
                    assert_eq!(r.avance, 1.0);
                }
                if masque & 16 != 0 {
                    if intensite > 0.0 {
                        proche(r.attraction, 0.48 * facteur);
                        assert_eq!(r.gravite, 0.0);
                    } else {
                        assert_eq!(r.attraction, 0.0);
                        proche(r.gravite, 0.32 * facteur);
                    }
                } else {
                    assert_eq!((r.attraction, r.gravite), (0.0, 0.0));
                }
                // Aucun autre champ n'est touché.
                assert!(!r.envers && !r.colle && !r.feu && !r.attire && !r.oeil_lent);
                assert_eq!(r.force, 1);
                assert_eq!(
                    (c.dt, c.envers, c.x, c.y, c.robot, c.filet),
                    (0.12, 0.0, 1.0, 1.0, false, false)
                );
            }
        }
    }

    #[test]
    fn bornes_et_interpolation_a_demi() {
        // Intensité 0.5 : chaque effet vaut la moitié de son maximum.
        let mut r = reglages_base();
        let mut c = commandes_base();
        trip_bonus_alliage(&etat_base(), &mut r, &mut c, 15, 0.5); // 31, facteur 0.55
        proche(r.vitre, 1.0 + 0.15 * 0.5 * 0.55);
        proche(r.boule, 1.0 + 0.18 * 0.5 * 0.55);
        proche(r.rythme, 1.0 - 0.10 * 0.5 * 0.55);
        proche(r.avance, 1.0 + 0.12 * 0.5 * 0.55);
        proche(r.attraction, 0.48 * 0.5 * 0.55);

        // Au-delà de ±1, l'intensité est bornée.
        let mut r = reglages_base();
        let mut c = commandes_base();
        trip_bonus_alliage(&etat_base(), &mut r, &mut c, 0, 2.0);
        proche(r.vitre, 1.15);
        let mut r = reglages_base();
        let mut c = commandes_base();
        trip_bonus_alliage(&etat_base(), &mut r, &mut c, 0, -3.0);
        proche(r.vitre, 0.85);

        // Masque à 2 bits : facteur 0.75.
        let mut r = reglages_base();
        let mut c = commandes_base();
        trip_bonus_alliage(&etat_base(), &mut r, &mut c, 5, 1.0); // masque 3
        proche(r.vitre, 1.0 + 0.15 * 0.75);
        proche(r.boule, 1.0 + 0.18 * 0.75);
    }

    #[test]
    fn malus_neutralises_par_appui_et_plancher_conserve() {
        for appui in [1, 2] {
            let mut b = etat_base();
            b.appui = appui;
            let mut r = reglages_base();
            r.vitre = 1.0 + 0.07 * appui as f32; // plancher d'appui
            let mut c = commandes_base();
            c.vitre = r.vitre;
            let avant_r = r;
            let avant_c = c;
            trip_bonus_alliage(&b, &mut r, &mut c, 15, -1.0);
            assert_eq!(r, avant_r);
            assert_eq!(c, avant_c);
        }
        // Sans appui, le malus de vitre s'applique sans plancher.
        let mut r = reglages_base();
        let mut c = commandes_base();
        trip_bonus_alliage(&etat_base(), &mut r, &mut c, 0, -1.0);
        proche(r.vitre, 0.85);
        proche(c.vitre, 1.0 - 0.15 * (1.0 - (-1.0_f32).exp()));
    }

    #[test]
    fn correction_de_vitre_preserve_le_lissage() {
        // Quatre secondes à 120 Hz, sans accumulation ni dépassement.
        let b = etat_base();
        let mut r = reglages_base();
        let mut c = commandes_base();
        c.dt = 1.0 / 120.0;
        for i in 1..=480 {
            super::super::effets::trip_bonus_commandes(&b, &mut r, &mut c);
            trip_bonus_alliage(&b, &mut r, &mut c, 0, 1.0);
            let cible = 1.15 - 0.15 * (-(i as f32) * c.dt / 0.12).exp();
            // Deux additions arrondies par pas sur la constante de temps de 14,4 pas.
            assert!((c.vitre - cible).abs() <= 16.0 * f32::EPSILON);
            assert!((1.0..=1.15).contains(&c.vitre));
        }
    }

    #[test]
    fn invalides_nuls_et_non_finies_ne_changent_rien() {
        for (indice, intensite) in [
            (-1, 1.0),
            (16, 1.0),
            (100, -1.0),
            (0, 0.0),
            (15, 0.0),
            (0, f32::NAN),
            (0, f32::INFINITY),
            (0, f32::NEG_INFINITY),
        ] {
            let mut r = reglages_base();
            let mut c = commandes_base();
            let avant_r = r;
            let avant_c = c;
            trip_bonus_alliage(&etat_base(), &mut r, &mut c, indice, intensite);
            assert_eq!((r, c), (avant_r, avant_c));
        }
    }
}
