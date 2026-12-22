//! Catalogue des modes, traduit de RicocheyModeCatalog.cpp.
//!
//! Les textes du catalogue sont seulement en français ; les versions traduites
//! viennent de `textes::nom_mode` et `textes::genre_mode`.

/// Numéro de mode, tel que la simulation et les sauvegardes le conservent.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash)]
pub struct Mode(pub u8);

impl Mode {
    pub const EPISODE_1: Self = Self(0);
    pub const EPISODE_2: Self = Self(1);
    pub const EPISODE_3: Self = Self(2);
    pub const INFINI: Self = Self(3);
    pub const DEFI: Self = Self(4);
}

/// `UE_BUILD_SHIPPING` de l'original. Le client Mac de C1 est une version
/// d'atelier : `RICOCHEY_CANDIDAT_VOYAGE` y entraîne `UE_BUILD_SHIPPING=0`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Edition {
    Atelier,
    Publique,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Definition {
    pub mode: Mode,
    pub nom: &'static str,
    pub genre: &'static str,
    pub detail: &'static str,
    /// Rouge, vert, bleu et opacité, en valeurs linéaires.
    pub accent: [f32; 4],
    /// Nombre de niveaux ; zéro pour un mode sans fin.
    pub taille: i32,
    pub disponible: bool,
    pub procedural: bool,
}

pub const TAILLE_EPISODE: i32 = 50;

/// Modes du menu, dans l'ordre. Le défi du jour n'y figure pas.
pub static PRINCIPAUX: [Definition; 4] = [
    Definition {
        mode: Mode::EPISODE_1,
        nom: "EPISODE 1",
        genre: "PACK FIXE · 1 / 3",
        detail: "50 STAGES GENERES, RETOUCHES ET VALIDES A LA MAIN",
        accent: [0.10, 0.92, 1.00, 1.],
        taille: TAILLE_EPISODE,
        disponible: true,
        procedural: false,
    },
    Definition {
        mode: Mode::EPISODE_2,
        nom: "EPISODE 2",
        genre: "PACK FIXE · 2 / 3",
        // Verrouillé tant que David n'a pas retouché le pack à la main.
        detail: "50 STAGES GENERES · RETOUCHE A LA MAIN A FAIRE",
        accent: [0.42, 1.00, 0.28, 1.],
        taille: TAILLE_EPISODE,
        disponible: false,
        procedural: false,
    },
    Definition {
        mode: Mode::EPISODE_3,
        nom: "EPISODE 3",
        genre: "PACK FIXE · 3 / 3",
        detail: "50 STAGES · EN PREPARATION",
        accent: [1.00, 0.52, 0.12, 1.],
        taille: TAILLE_EPISODE,
        disponible: false,
        procedural: false,
    },
    Definition {
        mode: Mode::INFINI,
        nom: "INFINI",
        genre: "MODE PROCEDURAL",
        detail: "UN TUNNEL DIFFERENT A CHAQUE RUN",
        accent: [0.82, 0.30, 1.00, 1.],
        taille: 0,
        disponible: true,
        procedural: true,
    },
];

pub static DEFI_DU_JOUR: Definition = Definition {
    mode: Mode::DEFI,
    nom: "DEFI DU JOUR",
    genre: "RUN QUOTIDIEN · 5 STAGES",
    detail: "MEME SEED POUR TOUS · CHANGE DEMAIN",
    accent: [1.00, 0.72, 0.10, 1.],
    taille: 5,
    disponible: true,
    procedural: false,
};

/// Un mode inconnu reçoit la définition de l'épisode 1.
pub fn definition(mode: Mode) -> &'static Definition {
    if mode == Mode::DEFI {
        return &DEFI_DU_JOUR;
    }
    PRINCIPAUX
        .get(usize::from(mode.0))
        .unwrap_or(&PRINCIPAUX[0])
}

/// Mode voisin dans le menu, en boucle. Le défi du jour part de l'épisode 1.
pub fn voisin(mode: Mode, ecart: i32) -> Mode {
    let nombre = PRINCIPAUX.len() as i32;
    let depart = if mode == Mode::DEFI {
        0
    } else {
        i32::from(mode.0)
    };
    // Le reste est négatif pour une somme négative, d'où le second tour. La somme
    // ne déborde que pour des écarts proches de i32::MAX, indéfinis dans l'original.
    let place = (depart.wrapping_add(ecart) % nombre + nombre) % nombre;
    PRINCIPAUX[place as usize].mode
}

/// `episode_present` dit si le pack d'un épisode, compté à partir de 1, est livré.
pub fn peut_demarrer(
    mode: Mode,
    jeu_complet: bool,
    edition: Edition,
    episode_present: impl Fn(i32) -> bool,
) -> bool {
    // Sans son pack, un épisode fixe ouvrirait un couloir vide.
    if mode == Mode::EPISODE_2 && !episode_present(2)
        || mode == Mode::EPISODE_3 && !episode_present(3)
    {
        return false;
    }
    match edition {
        Edition::Atelier => true,
        Edition::Publique => definition(mode).disponible && (mode != Mode::INFINI || jeu_complet),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn tour_des_modes() {
        assert_eq!(voisin(Mode::EPISODE_1, -1), Mode::INFINI);
        assert_eq!(voisin(Mode::INFINI, 1), Mode::EPISODE_1);
        assert_eq!(voisin(Mode::DEFI, 1), Mode::EPISODE_2);
        // Le débordement ne doit pas interrompre le jeu.
        voisin(Mode(255), i32::MAX);
    }

    #[test]
    fn deverrouillage() {
        use Edition::{Atelier, Publique};
        let tous = |_| true;
        assert!(peut_demarrer(Mode::EPISODE_2, false, Atelier, tous));
        assert!(!peut_demarrer(Mode::EPISODE_2, true, Atelier, |n| n != 2));
        assert!(!peut_demarrer(Mode::EPISODE_2, true, Publique, tous));
        assert!(!peut_demarrer(Mode::INFINI, false, Publique, tous));
        assert!(peut_demarrer(Mode::INFINI, true, Publique, tous));
    }
}
