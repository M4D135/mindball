//! Cloisons de briques du Voyage (`CloisonBriques.hpp`) : une ouverture fermée
//! par des briques cassables, et des capsules retenues derrière elles.
use crate::types::*;

pub const Z: f32 = 3100.;
pub const EPAISSEUR: f32 = 103.;
pub const LARGEUR: f32 = 622.;
pub const HAUTEUR: f32 = 468.;
pub const CASES: usize = 9;
pub const NB_CAPSULES: usize = 2;
/// Brique qui retient chaque capsule.
pub const CIBLES: [usize; NB_CAPSULES] = [4, 1];
/// Section du Voyage remplacée par l'alternateur.
pub const SECTION_PRISME: usize = 138;
pub const Z_PRISME: f32 = 3200.;
pub const Y_PRISME: f32 = 119.;
pub const PAS_PRISME: f32 = 150.;
pub const CASES_PRISME: usize = 4;

pub fn est_prisme(s: &Section) -> bool {
    s.statut == "prisme-briques" && s.portes.first().is_some_and(|p| p.id == "alternateur")
}
pub fn presente(s: &Section) -> bool {
    est_prisme(s)
        || s.statut == "cloison-briques"
            && s.portes.last().is_some_and(|p| p.id == "dephaseur-sortie")
}
pub fn est_brique(o: &Obstacle) -> bool {
    o.genre == "brique-prisme"
}
/// Obstacle à casser pour dévoiler une capsule, négatif s'il n'y en a pas :
/// -1 hors de ces cloisons, moins encore s'il manque des briques.
pub fn dependance(s: &Section, capsule: i32) -> i32 {
    let cible = usize::try_from(capsule).ok().and_then(|i| CIBLES.get(i));
    let (Some(cible), true) = (cible, presente(s)) else {
        return -1;
    };
    let nombre = s.obstacles.len() as i32;
    if est_prisme(s) {
        nombre - CASES_PRISME as i32 + capsule + 1
    } else {
        nombre - CASES as i32 + *cible as i32
    }
}

fn brique(id: String, teinte: &'static str, solide: bool) -> Obstacle {
    Obstacle {
        id: id.into(),
        genre: "brique-prisme".into(),
        forme: "box".into(),
        mode: "fixed".into(),
        couleur: teinte.into(),
        cassable: true,
        vies: if solide { 2 } else { 1 },
        profondeur: EPAISSEUR - 10.,
        ..Obstacle::default()
    }
}

/// Ferme la dernière porte par neuf briques. Sans porte percée en dernier,
/// cas que l'original ne prévoit pas, seule la cloison n'est pas recadrée.
pub fn ajouter(s: &mut Section) {
    s.statut = "cloison-briques".into();
    if let Some(cadre) = s.portes.last_mut() {
        cadre.epaisseur = EPAISSEUR;
        if let Some(t) = cadre.trous.first_mut() {
            t.largeur = LARGEUR;
            t.hauteur = HAUTEUR;
        }
    }
    const TEINTES: [&str; CASES] = [
        "8759bd", "796ada", "a771bd", "5875bd", "69d1ca", "a776c8", "5b77be", "8970c2", "aa775f",
    ];
    const PAS: (f32, f32) = (LARGEUR / 3., HAUTEUR / 3.);
    let centre = |i: usize| (i as f32 - 1.) * PAS.1;
    for (i, teinte) in TEINTES.into_iter().enumerate() {
        s.obstacles.push(Obstacle {
            x: ((i % 3) as f32 - 1.) * PAS.0,
            y: centre(i / 3),
            // Joints de 2 cm, trop étroits pour la bille.
            largeur: PAS.0 - 2.,
            hauteur: PAS.1 - 2.,
            z: Z + 5.,
            ..brique(format!("cellule-prisme-{i}"), teinte, i == 1 || i == 7)
        });
    }
    let capsules = [
        ("cellule-capsule-bouclier", "shield"),
        ("cellule-capsule-multi", "multi"),
    ];
    for (i, (id, genre)) in capsules.into_iter().enumerate() {
        s.bonus.push(Bonus {
            id: id.into(),
            genre: genre.into(),
            x: 0.,
            y: centre(CIBLES[i] / 3),
            z: Z + EPAISSEUR + 195. + i as f32 * 120.,
        });
    }
}

/// Alternateur : voie haute ouverte, voie basse fermée par quatre briques.
/// Remplace tout le contenu de la section ; longueur, temps d'auteur et reste du
/// thème sont gardés.
pub fn ajouter_prisme(s: &mut Section) {
    s.nom = "ALTERNATEUR".into();
    s.statut = "prisme-briques".into();
    let t = &mut s.theme;
    t.teinte = 0.115;
    t.saturation = 0.71;
    t.lumiere = "dark".into();
    t.mur = "brushed_steel".into();
    t.sol = "grid".into();
    s.aimants.clear();
    s.arrivees.clear();

    let trou = |forme: &'static str, largeur, hauteur, y| Trou {
        forme: forme.into(),
        largeur,
        hauteur,
        y,
        ..Trou::default()
    };
    s.portes = vec![Porte {
        id: "alternateur".into(),
        z: Z_PRISME,
        epaisseur: EPAISSEUR,
        trous: vec![
            trou("rect", 360., 154., -125.),
            trou("rect", PAS_PRISME * CASES_PRISME as f32, 202., Y_PRISME),
        ],
        ..Porte::default()
    }];
    s.portes.extend((0..3).map(|i| {
        let rang = i as f32;
        let galbe = trou(
            "round",
            694. - 26. * rang,
            435. + 12. * rang,
            (rang - 1.) * 32.,
        );
        Porte {
            id: format!("alternateur-diffuseur-{i}").into(),
            z: 4700. + 2270. * rang,
            epaisseur: 132.,
            trous: vec![galbe],
            ..Porte::default()
        }
    }));
    const TEINTES: [&str; CASES_PRISME] = ["c05b34", "e69357", "f8ce77", "e0873d"];
    let briques = TEINTES.into_iter().enumerate().map(|(i, teinte)| Obstacle {
        x: (i as f32 - 1.5) * PAS_PRISME,
        y: Y_PRISME,
        largeur: PAS_PRISME - 2.,
        hauteur: 200.,
        z: Z_PRISME + 5.,
        ..brique(format!("cellule-alternateur-{i}"), teinte, i == 0 || i == 3)
    });
    s.obstacles = briques.collect();
    let capsule = |id: &'static str, genre: &'static str, rang: f32| Bonus {
        id: id.into(),
        genre: genre.into(),
        x: (rang - 0.5) * PAS_PRISME,
        y: Y_PRISME,
        z: Z_PRISME + EPAISSEUR + 195.,
    };
    s.bonus = vec![
        capsule("alternateur-multi", "multi", 0.),
        capsule("alternateur-double", "x2", 1.),
    ];
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn capsules_retenues() {
        let mut s = Section::default();
        assert_eq!(dependance(&s, 0), -1);
        ajouter_prisme(&mut s);
        assert_eq!([0, 1, 2].map(|i| dependance(&s, i)), [1, 2, -1]);
        assert!(s.obstacles.iter().all(est_brique));

        let mut s = Section::default();
        ajouter(&mut s);
        assert!(!presente(&s), "aucune porte à fermer");
        s.portes.push(Porte {
            id: "dephaseur-sortie".into(),
            ..Porte::default()
        });
        assert_eq!([0, 1].map(|i| dependance(&s, i)), [4, 1]);
        s.obstacles.truncate(3);
        assert_eq!(dependance(&s, 1), -5, "briques manquantes");
    }
}
