//! Bris au contact d’une seconde brique et dégagement de la vitre.
//! Garder les coordonnées de la bille en double jusqu’à la soustraction.
//! Renvoyer le centre uniquement au moment de lancer les éclats.
use crate::passages::{Obstacle, Point, trip_centre_obstacle, trip_touche_obstacle};

#[repr(C)]
pub struct Monde {
    pub x: f32,
    pub y: f32,
    pub temps: f32,
}

#[repr(C)]
pub struct Bille {
    pub x: f64,
    pub y: f64,
    pub largeur: f32,
    pub hauteur: f32,
    pub angle: f32,
    pub arrondi: bool,
}

#[repr(C)]
pub struct Vitre {
    pub x: f32,
    pub y: f32,
    pub demi: f32,
}

const _: () = {
    use std::mem::{offset_of, size_of};
    assert!(size_of::<Monde>() == 12 && size_of::<Vitre>() == 12 && size_of::<Point>() == 16);
    assert!(
        size_of::<Bille>() == 32
            && offset_of!(Bille, largeur) == 16
            && offset_of!(Bille, arrondi) == 28
    );
};

const RAYON_BILLE: f32 = 40.0;

#[unsafe(no_mangle)]
pub extern "C" fn trip_casse_bille(
    o: &Obstacle,
    monde: &Monde,
    bille: &Bille,
    centre: &mut Point,
) -> bool {
    let centre_obstacle = trip_centre_obstacle(o, monde.x, monde.y, monde.temps);
    let dx = (bille.x * f64::from(bille.largeur) - centre_obstacle.x) as f32;
    let dy = (-bille.y * f64::from(bille.hauteur) - centre_obstacle.y) as f32;
    if trip_touche_obstacle(
        bille.arrondi,
        o.largeur,
        o.hauteur,
        bille.angle,
        dx,
        dy,
        RAYON_BILLE,
    ) {
        *centre = centre_obstacle;
        true
    } else {
        false
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_casse_vitre(
    o: &Obstacle,
    monde: &Monde,
    vitre: &Vitre,
    centre: &mut Point,
) -> bool {
    let centre_obstacle = trip_centre_obstacle(o, monde.x, monde.y, monde.temps);
    let qx = centre_obstacle.x as f32;
    let qy = centre_obstacle.y as f32;
    let sur_vitre = (qx - vitre.x).abs() <= vitre.demi + 0.40 * o.largeur
        && (qy - vitre.y).abs() <= vitre.demi + 0.40 * o.hauteur;
    let sur_axe =
        qx.abs() < 0.5 * o.largeur + RAYON_BILLE && qy.abs() < 0.5 * o.hauteur + RAYON_BILLE;
    if sur_vitre || sur_axe {
        *centre = centre_obstacle;
        true
    } else {
        false
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::f32::consts::FRAC_PI_2;

    fn sentinelle() -> Point {
        Point {
            x: -12_345.0,
            y: 6_789.0,
        }
    }

    fn obstacle(x: f32, y: f32) -> Obstacle {
        Obstacle {
            x,
            y,
            largeur: 100.0,
            hauteur: 80.0,
            brique: true,
            ..Default::default()
        }
    }

    fn monde(temps: f32) -> Monde {
        Monde {
            x: 1_000.0,
            y: 1_000.0,
            temps,
        }
    }

    fn bille(x: f64, y: f64) -> Bille {
        Bille {
            x,
            y,
            largeur: 1_000.0,
            hauteur: 1_000.0,
            angle: 0.0,
            arrondi: false,
        }
    }

    #[test]
    fn bille_limite_inclusive_et_hors() {
        let o = obstacle(0.0, 0.0);
        let m = monde(0.0);
        let mut centre = sentinelle();
        assert!(trip_casse_bille(&o, &m, &bille(0.09, 0.0), &mut centre));
        assert_eq!(centre, Point { x: 0.0, y: 0.0 });

        centre = sentinelle();
        assert!(!trip_casse_bille(
            &o,
            &m,
            &bille(0.090001, 0.0),
            &mut centre
        ));
        assert_eq!(centre, sentinelle());
    }

    #[test]
    fn bille_arrondi_change_la_decision() {
        let o = obstacle(0.0, 0.0);
        let m = monde(0.0);
        let mut carre = bille(0.09, -0.079);
        let mut centre = sentinelle();
        assert!(trip_casse_bille(&o, &m, &carre, &mut centre));

        carre.arrondi = true;
        centre = sentinelle();
        assert!(!trip_casse_bille(&o, &m, &carre, &mut centre));
        assert_eq!(centre, sentinelle());
    }

    #[test]
    fn bille_delta_en_double_precision() {
        let o = obstacle(10_000.0, 0.0);
        let m = Monde {
            x: 20_000.0,
            y: 1_000.0,
            temps: 0.0,
        };
        let mut hors = Bille {
            x: 0.100_900_000_1,
            y: 0.0,
            largeur: 100_000.0,
            hauteur: 1_000.0,
            angle: 0.0,
            arrondi: false,
        };
        let mut centre = sentinelle();
        assert!(!trip_casse_bille(&o, &m, &hors, &mut centre));
        assert_eq!(centre, sentinelle());

        hors.x = 0.100_899_999_9;
        assert!(trip_casse_bille(&o, &m, &hors, &mut centre));
        assert_eq!(
            centre,
            Point {
                x: 10_000.0,
                y: 0.0
            }
        );
    }

    #[test]
    fn bille_animee_retourne_le_centre_de_l_obstacle() {
        let mut o = obstacle(0.0, 0.0);
        o.mode = 2;
        o.amplitude = 100.0;
        o.vitesse = 1.0;

        let mut centre = sentinelle();
        assert!(trip_casse_bille(
            &o,
            &monde(FRAC_PI_2),
            &bille(0.1, 0.0),
            &mut centre
        ));
        assert_eq!(centre, Point { x: 100.0, y: 0.0 });

        centre = sentinelle();
        assert!(!trip_casse_bille(
            &o,
            &monde(0.0),
            &bille(0.1, 0.0),
            &mut centre
        ));
        assert_eq!(centre, sentinelle());
    }

    // La vitre accepte un contact tangent. L’axe de vue reste strict sur les deux dimensions.
    #[test]
    fn vitre_inclusive_et_axe_strict() {
        let vitre_loin = Vitre {
            x: 1_000.0,
            y: 1_000.0,
            demi: 0.0,
        };
        let vitre = Vitre {
            x: 200.0,
            y: 0.0,
            demi: 10.0,
        };
        let mut centre = sentinelle();
        assert!(trip_casse_vitre(
            &obstacle(250.0, 0.0),
            &monde(0.0),
            &vitre,
            &mut centre
        ));
        assert_eq!(centre, Point { x: 250.0, y: 0.0 });

        centre = sentinelle();
        assert!(!trip_casse_vitre(
            &obstacle(250.01, 0.0),
            &monde(0.0),
            &vitre,
            &mut centre
        ));
        assert_eq!(centre, sentinelle());

        centre = sentinelle();
        assert!(!trip_casse_vitre(
            &obstacle(90.0, 0.0),
            &monde(0.0),
            &vitre_loin,
            &mut centre
        ));
        assert_eq!(centre, sentinelle());
        assert!(trip_casse_vitre(
            &obstacle(89.0, 0.0),
            &monde(0.0),
            &vitre_loin,
            &mut centre
        ));
        assert_eq!(centre, Point { x: 89.0, y: 0.0 });

        centre = sentinelle();
        assert!(!trip_casse_vitre(
            &obstacle(0.0, 80.0),
            &monde(0.0),
            &vitre_loin,
            &mut centre
        ));
        assert_eq!(centre, sentinelle());
        assert!(trip_casse_vitre(
            &obstacle(0.0, 79.0),
            &monde(0.0),
            &vitre_loin,
            &mut centre
        ));
        assert_eq!(centre, Point { x: 0.0, y: 79.0 });
    }

    #[test]
    fn vitre_animee_retourne_le_centre_de_l_obstacle() {
        let mut o = obstacle(0.0, 0.0);
        o.mode = 2;
        o.amplitude = 200.0;
        o.vitesse = 1.0;

        let mut centre = sentinelle();
        assert!(trip_casse_vitre(
            &o,
            &monde(FRAC_PI_2),
            &Vitre {
                x: 250.0,
                y: 0.0,
                demi: 10.0
            },
            &mut centre
        ));
        assert_eq!(centre, Point { x: 200.0, y: 0.0 });
    }
}
