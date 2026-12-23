//! Capsules de décor de la Démo (`VitrineDemo.hpp`), à place fixe selon la
//! largeur du couloir.
use crate::loot::{P, emplacement_libre};
use crate::types::{Bonus, Section};

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Capsule {
    pub section: i32,
    pub nom: &'static str,
    pub genre: &'static str,
    pub x: f32,
    pub y: f32,
    pub z: f32,
}
const fn capsule(
    section: i32,
    nom: &'static str,
    genre: &'static str,
    [x, y, z]: [f32; 3],
) -> Capsule {
    Capsule {
        section,
        nom,
        genre,
        x,
        y,
        z,
    }
}
#[rustfmt::skip]
pub const CAPSULES: [Capsule; 3] = [
    capsule(5, "demo-vitrine-voile", "fog", [26.104, -51.682, 4846.924]),
    capsule(8, "demo-vitrine-prisme", "x2", [-8.140, -116.396, 2730.051]),
    capsule(11, "demo-vitrine-rouge", "realite-rouge", [175.505, -6.877, 2985.723]),
];
/// Demi-largeurs du couloir, en centimètres, et places propres à chacune.
#[rustfmt::skip]
const CADRAGES: [(i32, [[f32; 3]; 3]); 5] = [
    (403, [[-52.441, 95.917, 6160.375], [45.047, -125.927, 5852.868], [-54.572, 41.801, 2542.888]]),
    (407, [[-78.218, -139.754, 5898.708], [-93.482, -121.663, 7793.125], [208.944, 82.075, 5571.312]]),
    (414, [[142.794, -155.846, 5922.879], [-152.659, -157.747, 6059.703], [207.300, 12.121, 4636.559]]),
    (422, [[46.045, 125.128, 5598.18], [-6.378, 64.507, 7799.464], [84.307, 13.705, 5700.648]]),
    (427, [[-209.495, -56.440, 6704.583], [182.557, -99.532, 5886.474], [-188.258, 25.735, 2330.826]]),
];

pub fn composition(demi_largeur: i32) -> [Capsule; 3] {
    let mut plan = CAPSULES;
    if let Some((_, places)) = CADRAGES.iter().find(|(l, _)| *l == demi_largeur) {
        for (c, place) in plan.iter_mut().zip(places) {
            [c.x, c.y, c.z] = *place;
        }
    }
    plan
}
/// Ajoute la capsule prévue dans cette section si sa profondeur est dégagée.
/// L'écart à l'axe n'est pas contrôlé.
pub fn ajouter(s: &mut Section, section: i32, demi_largeur: i32) {
    for c in composition(demi_largeur) {
        let (x, y, z) = (0., 0., c.z.into());
        if c.section != section || !emplacement_libre(s, P { x, y, z }) {
            continue;
        }
        s.bonus.push(Bonus {
            id: c.nom.into(),
            genre: c.genre.into(),
            x: c.x,
            y: c.y,
            z: c.z,
        });
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn capsule_de_la_section() {
        for (largeur, z) in [(0, 4846.924), (407, 5898.708), (408, 4846.924)] {
            let mut s = Section::default();
            ajouter(&mut s, 4, largeur);
            assert!(s.bonus.is_empty());
            ajouter(&mut s, 5, largeur);
            assert_eq!((s.bonus.len(), s.bonus[0].z), (1, z));
        }
        let mut courte = Section {
            longueur: 3000.,
            ..Section::default()
        };
        ajouter(&mut courte, 5, 0);
        assert!(courte.bonus.is_empty());
    }
}
