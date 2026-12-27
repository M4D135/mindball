//! Score du moteur pour le barème historique et celui de Trip.
//! Les points de distance, de temps et de butoir ignorent le multiplicateur.
pub mod collecte;

use crate::commandes::Mouvement;
use crate::physique::Vecteur;

fn signe_f32(x: f32) -> f32 {
    if x > 0.0 {
        1.0
    } else if x < 0.0 {
        -1.0
    } else {
        0.0
    }
}

fn gain(points: i32, multiplicateur: f32) -> i32 {
    if multiplicateur > 0.0 {
        points.saturating_mul(2)
    } else {
        points
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_temps(temps: f32, ferro: bool) -> i32 {
    let secondes = (temps.floor() as i32).max(0);
    if ferro {
        secondes.min(25) * 2
    } else {
        secondes.saturating_mul(100)
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_perdre_vie(j: &mut Mouvement) -> bool {
    if j.bouclier {
        j.bouclier = false;
        return true;
    }
    j.serie = 0;
    j.duree_serie = 0.0;
    j.vies = j.vies.saturating_sub(1).max(0);
    false
}

fn prolonger_serie(j: &mut Mouvement) {
    j.serie = j.serie.saturating_add(1);
    j.duree_serie = 3.0;
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_points_porte(j: &mut Mouvement, ferro: bool) {
    prolonger_serie(j);
    let base = if ferro {
        j.serie.min(5).saturating_mul(3).saturating_add(20)
    } else {
        j.serie.saturating_mul(25).saturating_add(100)
    };
    j.points = j.points.saturating_add(gain(base, j.multiplicateur));
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_points_frappe(j: &mut Mouvement, ferro: bool, justesse: bool) {
    prolonger_serie(j);
    let base = if ferro {
        j.serie.min(3).saturating_mul(2)
    } else {
        j.serie.min(20).saturating_mul(50)
    };
    j.points = j.points.saturating_add(gain(base, j.multiplicateur));
    if justesse {
        j.points = j
            .points
            .saturating_add(gain(if ferro { 6 } else { 120 }, j.multiplicateur));
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_points_brique(j: &mut Mouvement, ferro: bool, detruite: bool) {
    let base = if ferro {
        if detruite { 12 } else { 6 }
    } else if detruite {
        100
    } else {
        75
    };
    j.points = j.points.saturating_add(gain(base, j.multiplicateur));
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_points_butoir(j: &mut Mouvement, ferro: bool) {
    j.points = j.points.saturating_add(if ferro { 3 } else { 50 });
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_fin_palier(j: &mut Mouvement, ferro: bool, palier: i32) -> f32 {
    let temps = j.temps;
    j.points = j.points.saturating_add(trip_bonus_temps(temps, ferro));
    let reporte = (temps * 0.35).floor().clamp(0., 12.);
    let nombre = palier.saturating_add(1);
    if nombre % 4 == 0 && j.vies < 5 {
        let gain_vies = if nombre <= 10 {
            2
        } else if nombre <= 20 {
            1
        } else {
            0
        };
        j.vies = j.vies.saturating_add(gain_vies).min(5);
    }
    reporte
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_ramassage(
    j: &mut Mouvement,
    ferro: bool,
    sorte: u8,
    tenue: bool,
    plafond: f32,
    vitesse: &mut Vecteur,
    profondeur: &mut f32,
) -> bool {
    j.points = j
        .points
        .saturating_add(gain(if ferro { 10 } else { 150 }, j.multiplicateur));
    // Numéros de ERicocheyPowerUpKind, vérifiés par Physique.hpp.
    // Le gain précède l'armement du multiplicateur. Seul Multi demande
    // au moteur de créer des boules dans son tableau dynamique.
    match sorte {
        0 => j.vies = j.vies.saturating_add(1).min(9),
        1 => j.taille_bonus = (j.taille_bonus * 1.3).min(2.4),
        2 => j.taille_bonus = (j.taille_bonus * 0.75).max(0.42),
        3 => j.multiplicateur = 12.,
        4 => j.bouclier = true,
        5 => j.brume = 5.,
        6 => j.colle = 5.,
        7 | 13 if !tenue => {
            // Le facteur de ralentissement est arrondi avant sa promotion.
            let facteur = 0.6f32 as f64;
            vitesse.x *= facteur;
            vitesse.y *= facteur;
            *profondeur *= 0.6;
        }
        8 => {
            if !tenue {
                *profondeur = signe_f32(*profondeur) * plafond.min(profondeur.abs() * 1.2);
            }
            j.rapide = 4.;
        }
        9 => j.perce = 7.,
        10 => return true,
        11 => {
            j.jumelle = true;
            j.duree_jumelle = 14.;
            j.vitre_jumelle = j.vitre;
        }
        _ => {}
    }
    false
}

#[cfg(test)]
mod tests {
    use super::{
        trip_bonus_temps, trip_fin_palier, trip_perdre_vie, trip_points_brique, trip_points_butoir,
        trip_points_frappe, trip_points_porte, trip_ramassage,
    };
    use crate::commandes::Mouvement;
    use crate::physique::Vecteur;

    fn mouvement() -> Mouvement {
        Mouvement::default()
    }

    #[test]
    fn perdre_vie_bouclier_preserve_serie() {
        let mut j = mouvement();
        j.serie = 7;
        j.duree_serie = 2.5;
        j.vies = 4;
        j.bouclier = true;
        assert!(trip_perdre_vie(&mut j));
        assert!(!j.bouclier);
        assert_eq!(j.serie, 7);
        assert_eq!(j.duree_serie, 2.5);
        assert_eq!(j.vies, 4);
    }

    #[test]
    fn perdre_vie_sans_bouclier_et_plancher() {
        let mut j = mouvement();
        j.serie = 5;
        j.duree_serie = 1.0;
        j.vies = 3;
        assert!(!trip_perdre_vie(&mut j));
        assert_eq!(j.serie, 0);
        assert_eq!(j.duree_serie, 0.0);
        assert_eq!(j.vies, 2);

        let mut j = mouvement();
        j.serie = 1;
        j.vies = 0;
        assert!(!trip_perdre_vie(&mut j));
        assert_eq!(j.vies, 0);
        assert_eq!(j.serie, 0);
    }

    #[test]
    fn points_porte_ferro_normal_et_x2() {
        let mut j = mouvement();
        trip_points_porte(&mut j, true);
        assert_eq!(j.serie, 1);
        assert_eq!(j.duree_serie, 3.0);
        assert_eq!(j.points, 23);

        let mut j = mouvement();
        j.serie = 2;
        trip_points_porte(&mut j, false);
        assert_eq!(j.serie, 3);
        assert_eq!(j.points, 175);

        let mut j = mouvement();
        j.multiplicateur = 0.5;
        trip_points_porte(&mut j, false);
        assert_eq!(j.points, 250);
    }

    #[test]
    fn points_frappe_ferro() {
        let mut j = mouvement();
        trip_points_frappe(&mut j, true, true);
        assert_eq!(j.serie, 1);
        assert_eq!(j.duree_serie, 3.0);
        assert_eq!(j.points, 8);

        let mut j = mouvement();
        j.serie = 10;
        trip_points_frappe(&mut j, true, false);
        assert_eq!(j.serie, 11);
        assert_eq!(j.points, 6);
    }

    #[test]
    fn points_frappe_normal() {
        let mut j = mouvement();
        j.serie = 2;
        trip_points_frappe(&mut j, false, true);
        assert_eq!(j.serie, 3);
        assert_eq!(j.points, 270);

        let mut j = mouvement();
        j.serie = 25;
        trip_points_frappe(&mut j, false, false);
        assert_eq!(j.serie, 26);
        assert_eq!(j.points, 1000);
    }

    #[test]
    fn points_brique() {
        let mut j = mouvement();
        trip_points_brique(&mut j, true, true);
        assert_eq!(j.points, 12);

        let mut j = mouvement();
        trip_points_brique(&mut j, true, false);
        assert_eq!(j.points, 6);

        let mut j = mouvement();
        trip_points_brique(&mut j, false, true);
        assert_eq!(j.points, 100);

        let mut j = mouvement();
        trip_points_brique(&mut j, false, false);
        assert_eq!(j.points, 75);

        let mut j = mouvement();
        j.multiplicateur = 3.0;
        trip_points_brique(&mut j, true, true);
        assert_eq!(j.points, 24);
    }

    #[test]
    fn points_butoir() {
        let mut j = mouvement();
        trip_points_butoir(&mut j, true);
        assert_eq!(j.points, 3);

        let mut j = mouvement();
        trip_points_butoir(&mut j, false);
        assert_eq!(j.points, 50);

        let mut j = mouvement();
        j.multiplicateur = 12.0;
        trip_points_butoir(&mut j, false);
        assert_eq!(j.points, 50);
    }

    #[test]
    fn bonus_temps() {
        assert_eq!(trip_bonus_temps(30.9, true), 50);
        assert_eq!(trip_bonus_temps(10.5, true), 20);
        assert_eq!(trip_bonus_temps(30.9, false), 3000);
        assert_eq!(trip_bonus_temps(24.9, false), 2400);
        assert_eq!(trip_bonus_temps(-1.5, false), 0);
        assert_eq!(trip_bonus_temps(0.9, true), 0);
    }

    #[test]
    fn fin_palier_bonus_et_report() {
        let mut j = mouvement();
        j.temps = 30.0;
        j.serie = 7;
        assert_eq!(trip_fin_palier(&mut j, true, 0), 10.0);
        assert_eq!(j.points, 50);
        assert_eq!(j.temps, 30.0);
        assert_eq!(j.serie, 7);

        let mut j = mouvement();
        j.temps = 100.0;
        assert_eq!(trip_fin_palier(&mut j, false, 0), 12.0);
        assert_eq!(j.points, 10000);

        let mut j = mouvement();
        j.temps = 1.0;
        assert_eq!(trip_fin_palier(&mut j, false, 0), 0.0);
        assert_eq!(j.points, 100);

        let mut j = mouvement();
        j.temps = 10.0;
        j.multiplicateur = 12.0;
        assert_eq!(trip_fin_palier(&mut j, false, 0), 3.0);
        assert_eq!(j.points, 1000);
    }

    #[test]
    fn fin_palier_recuperation_vies() {
        for (palier, vies_avant, vies_apres) in [
            (3, 3, 5),
            (7, 4, 5),
            (9, 3, 3),
            (11, 3, 4),
            (15, 3, 4),
            (19, 3, 4),
            (20, 3, 3),
            (23, 3, 3),
            (2, 3, 3),
            (3, 6, 6),
            (3, 5, 5),
        ] {
            let mut j = mouvement();
            j.vies = vies_avant;
            trip_fin_palier(&mut j, false, palier);
            assert_eq!(j.vies, vies_apres, "palier {palier}");
        }
    }

    #[test]
    fn ramassage_prix_de_base() {
        let mut v = Vecteur::default();
        let mut z = 0.0f32;

        let mut j = mouvement();
        assert!(!trip_ramassage(
            &mut j, true, 12, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.points, 10);

        let mut j = mouvement();
        v = Vecteur { x: 1.0, y: 2.0 };
        z = 3.0;
        assert!(!trip_ramassage(
            &mut j, false, 99, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.points, 150);
        assert_eq!(v, Vecteur { x: 1.0, y: 2.0 });
        assert_eq!(z, 3.0);

        let mut j = mouvement();
        assert!(!trip_ramassage(
            &mut j, false, 14, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.points, 150);

        let mut j = mouvement();
        assert!(!trip_ramassage(
            &mut j, false, 15, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.points, 150);
    }

    #[test]
    fn ramassage_x2_apres_score() {
        let mut v = Vecteur::default();
        let mut z = 0.0f32;
        let mut j = mouvement();
        assert!(!trip_ramassage(
            &mut j, false, 3, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.points, 150);
        assert_eq!(j.multiplicateur, 12.0);
        assert!(!trip_ramassage(
            &mut j, false, 3, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.points, 450);
        assert_eq!(j.multiplicateur, 12.0);

        let mut j = mouvement();
        assert!(!trip_ramassage(
            &mut j, true, 3, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.points, 10);
        assert_eq!(j.multiplicateur, 12.0);
    }

    #[test]
    fn ramassage_vie_et_taille_plafonnes() {
        let mut v = Vecteur::default();
        let mut z = 0.0f32;
        let mut j = mouvement();
        j.vies = 8;
        assert!(!trip_ramassage(
            &mut j, false, 0, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.vies, 9);
        j.vies = 9;
        assert!(!trip_ramassage(
            &mut j, false, 0, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.vies, 9);
        j.taille_bonus = 1.0;
        assert!(!trip_ramassage(
            &mut j, false, 1, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.taille_bonus, 1.3);
        j.taille_bonus = 2.0;
        assert!(!trip_ramassage(
            &mut j, false, 1, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.taille_bonus, 2.4);
        j.taille_bonus = 1.0;
        assert!(!trip_ramassage(
            &mut j, false, 2, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.taille_bonus, 0.75);
        j.taille_bonus = 0.5;
        assert!(!trip_ramassage(
            &mut j, false, 2, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.taille_bonus, 0.42);
    }

    #[test]
    fn ramassage_durees_et_bouclier() {
        let mut v = Vecteur::default();
        let mut z = 0.0f32;
        let mut j = mouvement();
        assert!(!trip_ramassage(
            &mut j, false, 4, false, 10.0, &mut v, &mut z
        ));
        assert!(j.bouclier);
        assert_eq!(j.points, 150);
        assert!(!trip_ramassage(
            &mut j, false, 5, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.brume, 5.0);
        assert!(!trip_ramassage(
            &mut j, false, 6, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.colle, 5.0);
        assert!(!trip_ramassage(
            &mut j, false, 9, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.perce, 7.0);
    }

    #[test]
    fn ramassage_slow_et_ganja() {
        let mut j = mouvement();
        let mut v = Vecteur { x: 10.0, y: -5.0 };
        let mut z = 10.0f32;
        assert!(!trip_ramassage(
            &mut j, false, 7, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(v.x, 10.0 * (0.6f32 as f64));
        assert_eq!(v.y, -5.0 * (0.6f32 as f64));
        assert_eq!(z, 10.0f32 * 0.6f32);

        let mut j = mouvement();
        let mut v = Vecteur { x: 2.0, y: 4.0 };
        let mut z = 5.0f32;
        assert!(!trip_ramassage(
            &mut j, false, 13, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(v.x, 2.0 * (0.6f32 as f64));
        assert_eq!(v.y, 4.0 * (0.6f32 as f64));
        assert_eq!(z, 5.0f32 * 0.6f32);

        let mut j = mouvement();
        let mut v = Vecteur { x: 10.0, y: 10.0 };
        let mut z = 10.0f32;
        assert!(!trip_ramassage(
            &mut j, false, 7, true, 10.0, &mut v, &mut z
        ));
        assert_eq!(v, Vecteur { x: 10.0, y: 10.0 });
        assert_eq!(z, 10.0);
    }

    #[test]
    fn ramassage_fast() {
        let mut j = mouvement();
        let mut v = Vecteur::default();
        let mut z = 3.0f32;
        assert!(!trip_ramassage(
            &mut j, false, 8, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(z, 3.0f32 * 1.2f32);
        assert_eq!(j.rapide, 4.0);

        z = -10.0;
        assert!(!trip_ramassage(
            &mut j, false, 8, false, 5.0, &mut v, &mut z
        ));
        assert_eq!(z, -5.0);

        z = -0.0;
        assert!(!trip_ramassage(
            &mut j, false, 8, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(z.to_bits(), 0.0f32.to_bits());

        z = 10.0;
        assert!(!trip_ramassage(&mut j, false, 8, true, 5.0, &mut v, &mut z));
        assert_eq!(z, 10.0);
        assert_eq!(j.rapide, 4.0);
    }

    #[test]
    fn ramassage_multi() {
        let mut j = mouvement();
        let mut v = Vecteur { x: 1.0, y: 2.0 };
        let mut z = 3.0f32;
        assert!(trip_ramassage(
            &mut j, false, 10, true, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.points, 150);
        assert_eq!(v, Vecteur { x: 1.0, y: 2.0 });
        assert_eq!(z, 3.0);
    }

    #[test]
    fn ramassage_jumelle_et_realites() {
        let mut v = Vecteur::default();
        let mut z = 0.0f32;
        let mut j = mouvement();
        j.vitre = Vecteur { x: 1.5, y: -2.5 };
        assert!(!trip_ramassage(
            &mut j, false, 11, false, 10.0, &mut v, &mut z
        ));
        assert!(j.jumelle);
        assert_eq!(j.duree_jumelle, 14.0);
        assert_eq!(j.vitre_jumelle, Vecteur { x: 1.5, y: -2.5 });
        assert_eq!(j.points, 150);

        let mut j = mouvement();
        assert!(!trip_ramassage(
            &mut j, false, 14, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.points, 150);
        assert!(!j.bouclier);
        assert_eq!(j.brume, 0.0);

        let mut j = mouvement();
        assert!(!trip_ramassage(
            &mut j, false, 15, false, 10.0, &mut v, &mut z
        ));
        assert_eq!(j.points, 150);
        assert!(!j.bouclier);
        assert_eq!(j.brume, 0.0);
    }
}
