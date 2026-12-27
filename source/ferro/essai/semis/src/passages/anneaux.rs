//! Réserver assez de place pour un anneau, y compris au raccord des sections.
use super::{OSCILLE_X, OSCILLE_Y, Obstacle, PORTRAIT_X, trip_centre_obstacle};
use crate::matiere::contacts::Monde;

const RAYON_ANNEAU: f32 = 162.0;
const ECART_MUR_ANNEAU: f32 = 330.0;
const DISTANCE_PROCHE_ANNEAU: f32 = 260.0;

fn distance(z: f32, debut: f32, longueur: f32) -> f32 {
    (debut - z).max(z - (debut + longueur)).max(0.0)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_mur_anneau(z: f32, origine: f32, position: f32, epaisseur: f32) -> bool {
    distance(z, origine + position, epaisseur.clamp(40., 700.)) <= ECART_MUR_ANNEAU
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_proche_anneau(z: f32, origine: f32, position: f32, profondeur: f32) -> bool {
    distance(z, origine + position, profondeur) <= DISTANCE_PROCHE_ANNEAU
}

// Le centre accepte les variantes de casse des anciens niveaux. Seules
// les graphies exactes move_x et move_y étendent la marge de mouvement.
#[unsafe(no_mangle)]
pub extern "C" fn trip_gene_anneau(
    o: &Obstacle,
    monde: &Monde,
    mode_exact: i32,
    x: f32,
    y: f32,
) -> bool {
    let centre = trip_centre_obstacle(o, monde.x, monde.y, monde.temps);
    let amp_x = if mode_exact == OSCILLE_X {
        o.amplitude * monde.x / PORTRAIT_X
    } else {
        0.0
    };
    let amp_y = if mode_exact == OSCILLE_Y {
        o.amplitude
    } else {
        0.0
    };
    (centre.x as f32 - x).abs() < 0.5 * o.largeur + amp_x + RAYON_ANNEAU
        && (centre.y as f32 - y).abs() < 0.5 * o.hauteur + amp_y + RAYON_ANNEAU
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::f32::consts::FRAC_PI_2;

    fn monde(x: f32) -> Monde {
        Monde {
            x,
            y: 480.0,
            temps: 0.0,
        }
    }

    fn fixe() -> Obstacle {
        Obstacle {
            x: 0.0,
            y: 0.0,
            largeur: 100.0,
            hauteur: 100.0,
            ..Default::default()
        }
    }

    #[test]
    fn mur_bornes_incluses_et_epaisseur_limitee() {
        // Épaisseur 10 ramenée à 40 : intervalle [100, 140].
        assert!(trip_mur_anneau(470.0, 0.0, 100.0, 10.0));
        assert!(!trip_mur_anneau(471.0, 0.0, 100.0, 10.0));
        assert!(trip_mur_anneau(-230.0, 0.0, 100.0, 10.0));
        assert!(!trip_mur_anneau(-231.0, 0.0, 100.0, 10.0));
        assert!(trip_mur_anneau(320.0, 0.0, 100.0, 40.0));
        // Épaisseur 1000 ramenée à 700 : intervalle [0, 700].
        assert!(trip_mur_anneau(1030.0, 0.0, 0.0, 1000.0));
        assert!(!trip_mur_anneau(1031.0, 0.0, 0.0, 1000.0));
    }

    #[test]
    fn proche_limite_260_et_profondeurs() {
        assert!(trip_proche_anneau(150.0, 0.0, 100.0, 100.0));
        assert!(trip_proche_anneau(460.0, 0.0, 100.0, 100.0));
        assert!(!trip_proche_anneau(461.0, 0.0, 100.0, 100.0));
        assert!(trip_proche_anneau(-160.0, 0.0, 100.0, 100.0));
        assert!(!trip_proche_anneau(-161.0, 0.0, 100.0, 100.0));
        // Profondeur nulle : l'obstacle est un point en 100.
        assert!(trip_proche_anneau(360.0, 0.0, 100.0, 0.0));
        assert!(!trip_proche_anneau(361.0, 0.0, 100.0, 0.0));
    }

    #[test]
    fn mur_et_proche_changent_de_section() {
        // Origine 200 : le mur occupe [300, 340], l'obstacle [300, 400].
        assert!(trip_mur_anneau(670.0, 200.0, 100.0, 40.0));
        assert!(!trip_mur_anneau(671.0, 200.0, 100.0, 40.0));
        assert!(trip_proche_anneau(660.0, 200.0, 100.0, 100.0));
        assert!(!trip_proche_anneau(661.0, 200.0, 100.0, 100.0));
    }

    #[test]
    fn gene_fixe_contact_tangent_strict() {
        let o = fixe();
        let m = monde(360.0);
        // Seuil : 50 + 162 = 212, comparaison stricte.
        assert!(trip_gene_anneau(&o, &m, 0, 211.0, 0.0));
        assert!(!trip_gene_anneau(&o, &m, 0, 212.0, 0.0));
        assert!(!trip_gene_anneau(&o, &m, 0, -212.0, 0.0));
        assert!(trip_gene_anneau(&o, &m, 0, 0.0, -211.0));
        assert!(!trip_gene_anneau(&o, &m, 0, 0.0, 212.0));
        assert!(trip_gene_anneau(&o, &m, 0, 211.0, 211.0));
    }

    #[test]
    fn mouvement_et_marges_sur_les_deux_axes() {
        for axe in [OSCILLE_X, OSCILLE_Y] {
            let o = Obstacle {
                mode: axe,
                amplitude: 100.,
                phase: FRAC_PI_2,
                ..fixe()
            };
            for largeur in [360., 720.] {
                let m = monde(largeur);
                let centre = if axe == OSCILLE_X {
                    100. * largeur / 360.
                } else {
                    100.
                };
                let touche = |mode, a, b| {
                    let (x, y) = if axe == OSCILLE_X { (a, b) } else { (b, a) };
                    trip_gene_anneau(&o, &m, mode, x, y)
                };
                for (mode, limite) in [(axe, centre * 2. + 212.), (-1, centre + 212.)] {
                    assert!(touche(mode, limite.next_down(), 0.));
                    assert!(!touche(mode, limite, 0.));
                    assert!(!touche(mode, centre, 212.));
                }
            }
        }
    }
}
