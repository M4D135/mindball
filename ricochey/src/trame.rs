//! Trois cloisons du début du Voyage redécoupées (`TrameAmiga.hpp`).
use crate::types::*;

pub fn decoupe(x: f32, y: f32, largeur: f32, hauteur: f32) -> Trou {
    Trou {
        x,
        y,
        largeur,
        hauteur,
        ..Trou::default()
    }
}
pub fn est_habillee(p: &Porte) -> bool {
    matches!(
        &*p.habillage,
        "amiga-dalle" | "amiga-volets" | "amiga-pilier"
    )
}
/// `prochain` est le rang de la section dans le Voyage. Seules les sections
/// 2 à 4 changent.
pub fn adapter(s: &mut Section, prochain: usize) {
    for p in &mut s.portes {
        let (habillage, trous) = match (prochain, &*p.id) {
            // Dalle attachée au plafond ou au sol.
            (2, "l02_g00") => ("amiga-dalle", vec![decoupe(166., 520., 636., 361.)]),
            (2, "l02_g01") => ("amiga-dalle", vec![decoupe(-166., -520., 587., 361.)]),
            // Deux vantaux sur toute la largeur.
            (3, "l03_g01") => {
                let mut t = decoupe(0., 0., 1590., 318.);
                t.mode = "double_guillotine".into();
                t.axe = "y".into();
                t.periode = 5.8;
                t.phase = 0.71;
                ("amiga-volets", vec![t])
            }
            // Montant vertical entre deux ouvertures.
            (4, "l04_g01") => {
                let cote = |x| decoupe(x, 0., 302., 1120.);
                ("amiga-pilier", vec![cote(-247.), cote(247.)])
            }
            _ => continue,
        };
        p.habillage = habillage.into();
        p.trous = trous;
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::niveaux::PackNiveaux;
    #[test]
    fn quatre_portes_habillees() {
        let pack = PackNiveaux::charger(1).expect("épisode livré");
        // Le Voyage intercale une section avant celles de l'épisode 1.
        let habillees = (1..8).map(|prochain| {
            let mut s = pack.sections[prochain - 1].clone();
            assert!(!s.portes.iter().any(est_habillee));
            adapter(&mut s, prochain);
            s.portes.iter().filter(|p| est_habillee(p)).count()
        });
        assert_eq!(habillees.collect::<Vec<_>>(), [0, 2, 1, 1, 0, 0, 0]);
    }
}
