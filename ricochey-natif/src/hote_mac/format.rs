//! Formats de la fenêtre (`FormatFenetre.hpp`) et passage du paysage au
//! portrait (`dimensionnerFenetre:` de `Mac.mm`).
use super::etats::Application;
use super::systeme::Systeme;
use ricochey::nombres::{max_std, min_std};

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Rect {
    pub x: f64,
    pub y: f64,
    pub largeur: f64,
    pub hauteur: f64,
}
impl Rect {
    pub const fn new(x: f64, y: f64, largeur: f64, hauteur: f64) -> Self {
        Self {
            x,
            y,
            largeur,
            hauteur,
        }
    }
    /// `NSIsEmptyRect`.
    fn vide(&self) -> bool {
        !(self.largeur > 0. && self.hauteur > 0.)
    }
    /// `NSContainsRect`, pour des rectangles non vides.
    fn contient(&self, r: &Self) -> bool {
        self.x <= r.x
            && self.y <= r.y
            && r.x + r.largeur <= self.x + self.largeur
            && r.y + r.hauteur <= self.y + self.hauteur
    }
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Format {
    pub contenu: [f64; 2],
    pub minimum: [f64; 2],
}
/// Le gabarit du vol ne suit pas la fenêtre pendant une partie ou son bilan.
pub const fn fige_monde(vol_ou_bilan: bool, aide_en_pause: bool) -> bool {
    vol_ou_bilan || aide_en_pause
}
/// Réduit la cible dans la place disponible, sans l'agrandir.
pub fn ajuster([l, h]: [f64; 2], [dl, dh]: [f64; 2]) -> [f64; 2] {
    let k = min_std(min_std(1., dl / l), dh / h);
    [(l * k).floor(), (h * k).floor()]
}
pub fn proposer(actuelle: [f64; 2], disponible: [f64; 2], vertical: bool) -> Format {
    if disponible.iter().any(|x| !x.is_finite() || *x < 4.) {
        return Format::default();
    }
    let petit = min_std(actuelle[0], actuelle[1]);
    let grand = max_std(actuelle[0], actuelle[1]);
    let mut cible = if vertical {
        [max_std(440., petit), max_std(680., grand)]
    } else {
        [max_std(720., grand), max_std(440., petit)]
    };
    // Le côté court reste distinct même après la mise à l'échelle par AppKit.
    if vertical {
        cible[1] = max_std(cible[1], cible[0] * 1.17);
    } else {
        cible[0] = max_std(cible[0], cible[1] * 1.17);
    }
    let contenu = ajuster(cible, disponible);
    let minimum = if vertical { [320., 410.] } else { [400., 330.] };
    Format {
        contenu,
        minimum: ajuster(minimum, contenu),
    }
}

impl<S: Systeme> Application<S> {
    /// Met la fenêtre en portrait ou en paysage, centrée dans l'écran. Le
    /// retour au paysage reprend le cadre d'avant s'il y tient toujours.
    pub fn dimensionner(&self, portrait: bool) {
        let s = &self.systeme;
        let Some(visible) = s.ecran_visible() else {
            return;
        };
        let (largeur, hauteur) = s.taille();
        if portrait && largeur > hauteur {
            self.cadre_large.set(s.cadre());
        }
        let large = self.cadre_large.get();
        if !portrait && !large.vide() && visible.contient(&large) {
            let restaure = s.contenu_du_cadre(large);
            if restaure.largeur > restaure.hauteur {
                let [l, h] = ajuster([400., 330.], [restaure.largeur, restaure.hauteur]);
                s.poser_minimum(l, h);
                s.poser_cadre(large);
                return;
            }
        }
        // La barre de titre compte dans le cadre : seul le contenu est limité.
        let disponible = s.contenu_du_cadre(Rect::new(
            visible.x + 10.,
            visible.y + 10.,
            visible.largeur - 20.,
            visible.hauteur - 20.,
        ));
        let cible = proposer(
            [largeur, hauteur],
            [disponible.largeur, disponible.hauteur],
            portrait,
        );
        let [l, h] = cible.contenu;
        if l < 2. || h < 2. {
            return;
        }
        s.poser_minimum(cible.minimum[0], cible.minimum[1]);
        let cadre = s.cadre_du_contenu(Rect::new(0., 0., l, h));
        s.poser_cadre(Rect {
            x: visible.x + (visible.largeur - cadre.largeur) * 0.5,
            y: visible.y + (visible.hauteur - cadre.hauteur) * 0.5,
            ..cadre
        });
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    // Contrôles de tests/FormatFenetre.cpp.
    #[test]
    fn formats_proposes() {
        let p = proposer([1100., 690.], [1492., 900.], true);
        assert!(p.contenu[0] < p.contenu[1] && p.contenu[1] <= 900.);
        assert!(p.minimum[0] <= p.contenu[0] && p.minimum[1] <= p.contenu[1]);
        let l = proposer(p.contenu, [1492., 900.], false);
        assert!(l.contenu[0] > l.contenu[1]);
        // Écran trop petit ou absurde : rien à proposer.
        for d in [[3., 900.], [f64::NAN, 900.], [900., f64::INFINITY]] {
            assert_eq!(proposer([1100., 690.], d, true), Format::default());
        }
        assert_eq!(ajuster([400., 330.], [200., 1000.]), [200., 165.]);
        assert_eq!(ajuster([400., 330.], [4000., 1000.]), [400., 330.]);
        assert!(fige_monde(false, true) && !fige_monde(false, false));
    }
    #[test]
    fn rectangles() {
        let ecran = Rect::new(0., 25., 1512., 890.);
        assert!(ecran.contient(&ecran) && !ecran.vide());
        assert!(!ecran.contient(&Rect::new(-1., 25., 100., 100.)));
        assert!(!ecran.contient(&Rect::new(1500., 25., 100., 100.)));
        assert!(Rect::default().vide() && Rect::new(0., 0., f64::NAN, 2.).vide());
    }
}
