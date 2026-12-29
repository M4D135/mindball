//! Une grappe de Semis dans le couloir de Trip. La simulation de Ferro reste
//! seule responsable du choc, la grille donne les voisins qui se détachent.
pub use ferro_arcade::contacts;
pub mod pousses;

use crate::grille::{Case, Grille};

// La première case touche le flanc. Ses voisines gagnent ensuite une rangée
// puis une colonne vers le centre. La moitié opposée reste toujours ouverte.
const GRAPPE: [Case; 3] = [[0, 0, 0], [0, 1, 0], [1, 0, 0]];

#[repr(C)]
pub struct Bloc {
    pub x: f32,
    pub y: f32,
    pub cote: f32,
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_pousse(rang: u32, age: f32, droite: bool, bas: bool) -> Bloc {
    let Some(&[col, ligne, _]) = GRAPPE.get(rang as usize) else {
        return Bloc {
            x: 0.,
            y: 0.,
            cote: 0.,
        };
    };
    let t = ((age - rang as f32 * 0.075) / 0.26).clamp(0., 1.);
    let cote = 12. + 90. * t * t * (3. - 2. * t);
    Bloc {
        x: (268. - col as f32 * 110.) * if droite { 1. } else { -1. },
        y: (68. - ligne as f32 * 110.) * if bas { 1. } else { -1. },
        cote,
    }
}

/// Masque des blocs liés au bloc touché, y compris le point d'impact.
/// Le masque de présence exclut les morceaux déjà emportés par la vitre.
#[unsafe(no_mangle)]
pub extern "C" fn trip_amas(impact: u32, presents: u32) -> u32 {
    let Some(&depart) = GRAPPE.get(impact as usize) else {
        return 0;
    };
    let mut g = Grille::vide(4);
    for (i, &case) in GRAPPE.iter().enumerate() {
        if presents & (1 << i) != 0 {
            g.poser(case, 1);
        }
    }
    g.eclater(depart)
        .cases()
        .iter()
        .fold(0, |masque, (case, _)| {
            masque | (1 << (case[0] * 2 + case[1]))
        })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn passage_libre_et_pousse_progressive() {
        for droite in [false, true] {
            for bas in [false, true] {
                for rang in 0..3 {
                    let mut cote = 0.;
                    for tick in 0..=60 {
                        let b = trip_pousse(rang, tick as f32 / 120., droite, bas);
                        assert!(b.cote >= cote && b.cote <= 102.);
                        assert!(b.x.abs() - b.cote / 2. > 100.);
                        assert!(b.x.abs() + b.cote / 2. < 360.);
                        assert!(b.y.abs() + b.cote / 2. < 260.);
                        cote = b.cote;
                    }
                    assert_eq!(cote, 102.);
                    assert_eq!(trip_amas(rang, 7), 7);
                }
            }
        }
        // Sans le coude, les deux extrémités se touchent seulement en diagonale.
        assert_eq!(trip_amas(1, 6), 2);
        assert_eq!(trip_amas(2, 6), 4);
        assert_eq!(trip_amas(0, 6), 0);
    }
}
