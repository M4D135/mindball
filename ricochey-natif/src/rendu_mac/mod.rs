//! Ressources et enchaînement des passes Metal du client Mac de C1
//! (`Mac.mm` : chargement dans `initAvecGPU:` et `charger:`, dessin dans
//! `dessinerViragesOuJeu:`).
//! Preuve : `controles/comparer-rendu-mac.sh`.
//!
//! Une image suit l'ordre du client d'origine : miroir du sol à demi-taille,
//! scène HDR (anticrénelée si le GPU le permet), halo, puis dans la cible
//! l'étalonnage, le verre du dialogue et le tableau de bord.
//!
//! [`passes`] décide de ce qui se trace, sans Metal ; le [`Moteur`] possède
//! les ressources et encode les commandes.
use ricochey::decors::vitrail::Collecte;
use ricochey::effets::Effets;
use ricochey::scene::Scene;
use ricochey::types::V;

pub mod image;
mod moteur;
pub mod passes;
pub mod ressources;

pub use image::Capture;
pub use moteur::{Cible, Moteur, Tableau, envoyer};

/// Ce que le rendu lit de la partie.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Vol {
    pub tick: i64,
    pub trajet: f64,
    pub secteur: i32,
    pub raquette: V,
    /// Seconde raquette, si le bonus est en cours.
    pub jumelle: Option<V>,
    pub demi_raquette: f32,
    /// Temps de jeu, en secondes.
    pub temps: f32,
    /// Salle d'arcade du Voyage.
    pub arcade: bool,
    /// Éclairage du thème de la section : « bright » ou « dark ».
    pub clair: bool,
    pub sombre: bool,
    /// La section jouée, ou sinon la suivante, est le réacteur du Voyage.
    pub reacteur: bool,
    pub reacteur_suivant: bool,
    /// Longueur de la section jouée.
    pub portee: f32,
}

/// Vue extérieure de la navette pendant la démonstration.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Navette {
    pub lacet: f32,
    pub tangage: f32,
    /// Position de la navette le long du couloir.
    pub position: f32,
}

/// Ce que l'hôte fournit pour une image.
#[derive(Clone, Copy, Debug)]
pub struct Image<'a> {
    /// Taille de la vue, en points.
    pub largeur: f64,
    pub hauteur: f64,
    /// Scène, effets et partie : absents hors d'un vol (titre, options).
    pub jeu: Option<Jeu<'a>>,
    pub confort: bool,
    /// La scène est diffusée derrière le dialogue (`menu_mac::verre::diffusion`).
    pub panneau: bool,
}
#[derive(Clone, Copy, Debug)]
pub struct Jeu<'a> {
    pub scene: &'a Scene,
    pub effets: &'a Effets,
    pub collecte: &'a Collecte,
    pub vol: Vol,
    /// Présente si la navette est montrée : l'hôte a déjà placé l'œil et la
    /// focale du plan dans la vue de la scène.
    pub navette: Option<Navette>,
}

/// Réglages des essais (`--essai` et variables `RICOCHEY_QA_…` à « non »).
/// En jeu, tout est vrai, sauf l'attente du GPU.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Options {
    pub reflets: bool,
    pub tableau: bool,
    pub anticrenelage: bool,
    pub variantes_matiere: bool,
    pub relief: bool,
    pub cockpit: bool,
    pub eclairage_cockpit: bool,
    pub prismes_sas: bool,
    pub illusion_sol: bool,
    pub reliefs_precoces: bool,
    pub dub_visuel: bool,
    pub teinte_volume: bool,
    pub glyphes: bool,
    pub ecran: bool,
    pub masques_multiples: bool,
    pub refraction: bool,
    /// Attend la fin des commandes de chaque image (`RICOCHEY_QA_GPU_SYNC=oui`).
    pub synchrone: bool,
}
impl Default for Options {
    fn default() -> Self {
        Self::essai(|_| None)
    }
}
impl Options {
    /// Réglages d'un essai, d'après son environnement.
    pub fn essai(variable: impl Fn(&str) -> Option<String>) -> Self {
        let actif = |nom: &str| variable(nom).as_deref() != Some("non");
        Self {
            reflets: actif("RICOCHEY_QA_REFLET"),
            tableau: actif("RICOCHEY_QA_TABLEAU"),
            anticrenelage: actif("RICOCHEY_QA_AA"),
            variantes_matiere: actif("RICOCHEY_QA_VARIANTES_MATIERE"),
            relief: actif("RICOCHEY_QA_RELIEF_3D"),
            cockpit: actif("RICOCHEY_QA_COCKPIT_3D"),
            eclairage_cockpit: actif("RICOCHEY_QA_COCKPIT_LUMIERE"),
            prismes_sas: actif("RICOCHEY_QA_PRISMES_SAS"),
            illusion_sol: actif("RICOCHEY_QA_ILLUSION_SOL"),
            reliefs_precoces: actif("RICOCHEY_QA_RELIEFS_PRECOCES"),
            dub_visuel: actif("RICOCHEY_QA_DUB_VISUEL"),
            teinte_volume: actif("RICOCHEY_QA_VOLUME_TEINTE"),
            glyphes: actif("RICOCHEY_QA_GLYPHES"),
            ecran: actif("RICOCHEY_QA_ECRAN"),
            masques_multiples: actif("RICOCHEY_QA_MASQUE_MULTI"),
            refraction: actif("RICOCHEY_QA_REFRACTION"),
            synchrone: variable("RICOCHEY_QA_GPU_SYNC").as_deref() == Some("oui"),
        }
    }
}
