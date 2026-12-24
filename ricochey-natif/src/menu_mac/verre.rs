//! Cadre du dialogue de verre posé sur le vol (`VerreUI.hpp`). Le menu le
//! dessine, le rendu y diffuse la scène : les deux lisent les mêmes mesures.

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Cadre {
    pub x: f32,
    pub y: f32,
    pub w: f32,
    pub h: f32,
    pub rayon: f32,
}
/// Dialogue centré, en coordonnées virtuelles du tableau de bord.
pub fn dialogue(portrait: bool) -> Cadre {
    let (w, h) = if portrait { (440., 956.) } else { (956., 440.) };
    let (pw, ph) = if portrait { (398., 292.) } else { (574., 266.) };
    Cadre {
        x: (w - pw) * 0.5,
        y: (h - ph) * 0.5,
        w: pw,
        h: ph,
        rayon: if portrait { 25. } else { 29. },
    }
}
/// Vrai si la scène doit être diffusée derrière le dialogue.
pub fn diffusion(dialogue_visible: bool, confort: bool, reduire_transparence: bool) -> bool {
    dialogue_visible && !confort && !reduire_transparence
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn dialogue_centre() {
        let c = dialogue(false);
        assert_eq!((c.x, c.y, c.w, c.h, c.rayon), (191., 87., 574., 266., 29.));
        let c = dialogue(true);
        assert_eq!((c.x, c.y, c.w, c.h, c.rayon), (21., 332., 398., 292., 25.));
        assert!(diffusion(true, false, false));
        assert!(!diffusion(true, true, false) && !diffusion(true, false, true));
        assert!(!diffusion(false, false, false));
    }
}
