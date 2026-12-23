//! Taille de la fenêtre et cadrage en hauteur (`FormatFenetre.hpp`).
use crate::nombres::{max_std, min_std};

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Taille {
    pub largeur: f64,
    pub hauteur: f64,
}
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Origine {
    pub x: f64,
    pub y: f64,
}
/// Origine d'un cadre centré dans un écran.
pub fn centrer(origine: Origine, ecran: Taille, cadre: Taille) -> Origine {
    Origine {
        x: origine.x + (ecran.largeur - cadre.largeur) * 0.5,
        y: origine.y + (ecran.hauteur - cadre.hauteur) * 0.5,
    }
}
/// Taille proposée du contenu, et la plus petite permise.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Format {
    pub contenu: Taille,
    pub minimum: Taille,
}
pub fn portrait(t: Taille) -> bool {
    t.largeur < t.hauteur
}
/// Le couloir garde ses dimensions pendant le vol, le bilan et l'aide.
pub const fn fige_monde(vol_ou_bilan: bool, aide_en_pause: bool) -> bool {
    vol_ou_bilan || aide_en_pause
}
/// Réduit `cible` pour tenir dans `disponible`, sans jamais l'agrandir.
pub fn ajuster(cible: Taille, disponible: Taille) -> Taille {
    let en_large = disponible.largeur / cible.largeur;
    let en_haut = disponible.hauteur / cible.hauteur;
    let k = min_std(min_std(1., en_large), en_haut);
    Taille {
        largeur: (cible.largeur * k).floor(),
        hauteur: (cible.hauteur * k).floor(),
    }
}
/// Fenêtre couchée ou debout à partir de la fenêtre actuelle. Sans place
/// connue, rien n'est proposé.
pub fn proposer(actuelle: Taille, disponible: Taille, vertical: bool) -> Format {
    let utile = |x: f64| x.is_finite() && x >= 4.;
    if !utile(disponible.largeur) || !utile(disponible.hauteur) {
        return Format::default();
    }
    let petit = min_std(actuelle.largeur, actuelle.hauteur);
    let grand = max_std(actuelle.largeur, actuelle.hauteur);
    let mut cible = if vertical {
        Taille {
            largeur: max_std(440., petit),
            hauteur: max_std(680., grand),
        }
    } else {
        Taille {
            largeur: max_std(720., grand),
            hauteur: max_std(440., petit),
        }
    };
    // Le côté court reste distinct, même après la mise à l'échelle du système.
    if vertical {
        cible.hauteur = max_std(cible.hauteur, cible.largeur * 1.17);
    } else {
        cible.largeur = max_std(cible.largeur, cible.hauteur * 1.17);
    }
    let contenu = ajuster(cible, disponible);
    let plancher = if vertical {
        Taille {
            largeur: 320.,
            hauteur: 410.,
        }
    } else {
        Taille {
            largeur: 400.,
            hauteur: 330.,
        }
    };
    Format {
        contenu,
        minimum: ajuster(plancher, contenu),
    }
}
/// Focale d'une fenêtre en hauteur : une limite de projection, jamais un
/// déplacement de l'œil. Elle garde l'enveloppe de jeu entière à la profondeur
/// de la raquette, quels que soient la souris et la bille.
pub fn focale_affichee(
    base: f32,
    aspect: f64,
    [demi_largeur, demi_hauteur]: [f64; 2],
    [oeil_x, oeil_y]: [f64; 2],
    raquette: f64,
) -> f32 {
    let debout = aspect > 0. && aspect < 1.;
    if !(debout && demi_largeur > 0. && demi_hauteur > 0. && raquette > 2.) {
        return base;
    }
    let x = 0.89 * aspect * demi_hauteur * raquette / (demi_largeur + oeil_x.abs());
    let y = 0.89 * demi_hauteur * raquette / (demi_hauteur + oeil_y.abs());
    min_std(min_std(f64::from(base), x), y) as f32
}

#[cfg(test)]
mod tests {
    use super::*;
    const fn taille(largeur: f64, hauteur: f64) -> Taille {
        Taille { largeur, hauteur }
    }
    #[test]
    fn fenetres_proposees() {
        let ecran = taille(1440., 900.);
        let f = proposer(taille(1280., 720.), ecran, false);
        assert_eq!(
            (f.contenu, f.minimum),
            (taille(1280., 720.), taille(400., 330.))
        );
        let f = proposer(taille(1280., 720.), ecran, true);
        assert_eq!(f.contenu, taille(506., 900.));
        assert!(portrait(f.contenu) && f.minimum == taille(320., 410.));
        for sans_place in [
            taille(f64::NAN, 900.),
            taille(1440., 3.9),
            taille(f64::INFINITY, 9.),
        ] {
            assert_eq!(
                proposer(taille(1280., 720.), sans_place, false),
                Format::default()
            );
        }
        let centre = centrer(Origine { x: 10., y: 20. }, ecran, taille(1280., 720.));
        assert_eq!(centre, Origine { x: 90., y: 110. });
        assert!(fige_monde(false, true) && !fige_monde(false, false));
    }
    #[test]
    fn focale_d_une_fenetre_debout() {
        let demi = [360., 480.];
        assert_eq!(focale_affichee(500., 1.2, demi, [0.; 2], 600.), 500.);
        assert_eq!(focale_affichee(500., 0.6, demi, [0.; 2], 1.), 500.);
        assert_eq!(focale_affichee(500., f64::NAN, demi, [0.; 2], 600.), 500.);
        let f = focale_affichee(500., 0.6, demi, [40., 0.], 600.);
        assert!(f < 500. && f == (0.89f64 * 0.6 * 480. * 600. / 400.) as f32);
    }
}
