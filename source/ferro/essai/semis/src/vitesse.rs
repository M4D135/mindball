//! Vitesses de la boule selon la section et la difficulté.
//! Quand Trip fixe une vitesse, elle s'applique au départ comme au retour.

#[unsafe(no_mangle)]
pub extern "C" fn trip_plafond(palier: i32, difficulte: i32, vitesse: f32) -> f32 {
    if vitesse > 0. {
        return vitesse;
    }
    let niveau = palier.saturating_add(1);
    let base = match niveau {
        ..=3 => 1300. + (niveau - 1) as f32 * 50.,
        4..=8 => 1400. + (niveau - 3) as f32 * 60.,
        9..=20 => 1700. + (niveau - 8) as f32 * 40.,
        _ => 2180. + (niveau - 20) as f32 * 15.,
    };
    let facteur = match difficulte {
        0 => 0.90,
        2 => 1.08,
        _ => 1.,
    };
    (base * facteur).clamp(1012.5, 2950.)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_lancement(palier: i32, difficulte: i32, vitesse: f32) -> f32 {
    if vitesse > 0. {
        return vitesse;
    }
    let niveau = palier.saturating_add(1);
    let base = match niveau {
        ..=3 => 1120. + (niveau - 1) as f32 * 40.,
        4..=8 => 1240. + (niveau - 3) as f32 * 40.,
        _ => (1500. + (niveau - 8) as f32 * 20.).min(1900.),
    };
    let facteur = match difficulte {
        0 => 0.8,
        2 => 1.2,
        _ => 1.,
    };
    // Au-delà du niveau 28, cette hausse tous les dix niveaux reste active.
    let dizaine = 1. + 0.01 * (niveau as f32 / 10.).floor();
    (base * facteur * dizaine).min(trip_plafond(palier, difficulte, 0.))
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_duree_palier(palier: i32) -> f32 {
    match palier.saturating_add(1) {
        ..=1 => 140.,
        2..=3 => 135.,
        4..=8 => 130.,
        niveau => (135. - ((niveau - 8) as f32 / 4.).floor()).max(120.),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn vitesse_de_trip_hors_des_bornes_de_la_progression() {
        for vitesse in [380., 1150., 3100.] {
            assert_eq!(trip_lancement(42, 2, vitesse), vitesse);
            assert_eq!(trip_plafond(42, 0, vitesse), vitesse);
        }
    }
    #[test]
    fn changements_de_pente() {
        for (niveau, plafond, lancement) in [
            (1, 1300., 1120.),
            (3, 1400., 1200.),
            (4, 1460., 1280.),
            (8, 1700., 1440.),
            (9, 1740., 1520.),
            (20, 2180., 1740. * 1.02),
            (21, 2195., 1760. * 1.02),
        ] {
            assert_eq!(trip_plafond(niveau - 1, 1, 0.), plafond);
            assert_eq!(trip_lancement(niveau - 1, 1, 0.), lancement);
        }
    }
    #[test]
    fn vitesse_de_depart_augmente_apres_le_plateau() {
        assert_eq!(trip_lancement(28, 1, 0.), 1900. * 1.02);
        assert_eq!(trip_lancement(29, 1, 0.), 1900. * 1.03);
        assert!(trip_lancement(49, 1, 0.) > trip_lancement(39, 1, 0.));
    }
    #[test]
    fn aucun_service_au_dela_du_plafond() {
        for difficulte in 0..=2 {
            for palier in 0..=400 {
                let cap = trip_plafond(palier, difficulte, 0.);
                assert!((1012.5..=2950.).contains(&cap));
                assert!(trip_lancement(palier, difficulte, 0.) <= cap);
            }
        }
        assert_eq!(trip_plafond(100, 2, 0.), 2950.);
    }
    #[test]
    fn duree_historique_des_paliers() {
        for (niveau, duree) in [
            (1, 140.),
            (2, 135.),
            (3, 135.),
            (4, 130.),
            (8, 130.),
            (9, 135.),
            (11, 135.),
            (12, 134.),
            (67, 121.),
            (68, 120.),
            (99, 120.),
        ] {
            assert_eq!(trip_duree_palier(niveau - 1), duree);
        }
    }
}
