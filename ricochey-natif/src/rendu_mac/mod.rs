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
use ferro_rendu::V4;
use ricochey::decors::vitrail::Collecte;
use ricochey::effets::Effets;
use ricochey::nombres::{lerp_std, min_std};
use ricochey::partie::Partie;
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

impl Vol {
    /// Lit la partie au moment du dessin.
    pub fn lire(p: &Partie) -> Self {
        let e = p.etat();
        let section = p.section();
        let lumiere = &section.theme.lumiere;
        Self {
            tick: e.tick,
            trajet: e.travel,
            secteur: e.stage,
            raquette: e.paddle.into(),
            jumelle: e.twin_active.then(|| e.twin_paddle.into()),
            demi_raquette: p.demi_raquette(),
            temps: p.temps(),
            arcade: p.arcade(),
            clair: lumiere == "bright",
            sombre: lumiere == "dark",
            reacteur: p.ancre_ici(REACTEUR),
            reacteur_suivant: p.suivante().is_some() && p.ancre(REACTEUR, p.indice_suivant()),
            portee: section.longueur,
        }
    }
}
/// Chapitre du Voyage dont le sas porte les prismes d'une vision.
const REACTEUR: i32 = 5;

/// Phase musicale du dernier tampon de son achevé (`son::phaseMusicale`).
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Phase {
    pub temps: f32,
    pub mesure: f32,
    pub basses: f32,
    pub audible: bool,
}
/// Rythme du décor, lissé d'une image à l'autre. La caméra, le tableau de
/// bord et les collisions ne le reçoivent jamais.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Rythme {
    temps: f32,
    mesure: f32,
    tempo: f32,
    basses: f32,
}
impl Rythme {
    /// Avance d'une image de `dt` secondes et rend le rythme à poser dans
    /// `reflet.rythme` de la scène. `en_musique` : la musique est active et
    /// le vaisseau vole (partie, ou présentation de la démonstration).
    pub fn avancer(&mut self, phase: Phase, en_musique: bool, confort: bool, dt: f64) -> V4 {
        let vibre = phase.audible && en_musique && !confort;
        if vibre {
            self.temps = phase.temps;
            self.mesure = phase.mesure;
        }
        let vers = |actuel: f32, cible: f32, vitesse: f64| {
            if confort {
                0.
            } else {
                lerp_std(actuel, cible, min_std(1., dt * vitesse) as f32)
            }
        };
        self.tempo = vers(self.tempo, if vibre { 1. } else { 0. }, 8.);
        self.basses = vers(self.basses, if vibre { phase.basses } else { 0. }, 22.);
        V4([self.temps, self.mesure, self.tempo, self.basses])
    }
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
    /// L'hôte a posé le [`Rythme`] de l'image dans `reflet.rythme`.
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

#[cfg(test)]
mod tests {
    use super::*;
    use ricochey::decors::Plateforme;
    use ricochey::simulation::Commandes;

    #[test]
    fn options_d_un_essai() {
        assert!(Options::default().reflets && !Options::default().synchrone);
        let o = Options::essai(|nom| match nom {
            "RICOCHEY_QA_REFLET" | "RICOCHEY_QA_GLYPHES" => Some("non".into()),
            "RICOCHEY_QA_AA" => Some("oui".into()),
            "RICOCHEY_QA_GPU_SYNC" => Some("oui".into()),
            _ => None,
        });
        assert!(!o.reflets && !o.glyphes && o.anticrenelage && o.synchrone);
        assert_eq!(
            Options {
                reflets: true,
                glyphes: true,
                synchrone: false,
                ..o
            },
            Options::default()
        );
    }
    #[test]
    fn rythme_lisse() {
        let mut r = Rythme::default();
        let phase = Phase {
            temps: 0.25,
            mesure: 0.5,
            basses: 0.8,
            audible: true,
        };
        // Un soixantième de seconde : 8/60 du chemin pour le tempo, 22/60 pour les basses.
        let v = r.avancer(phase, true, false, 1. / 60.);
        assert_eq!(
            v,
            V4([0.25, 0.5, (8. / 60.) as f32, 0.8 * (22. / 60.) as f32])
        );
        // Sans musique, la phase reste et l'intensité retombe.
        let muet = Phase {
            temps: 0.9,
            ..phase
        };
        let w = r.avancer(muet, false, false, 1. / 60.);
        assert_eq!((w.0[0], w.0[1]), (0.25, 0.5));
        assert!(w.0[2] < v.0[2] && w.0[3] < v.0[3]);
        // Une longue image atteint la cible, sans la dépasser.
        assert_eq!(r.avancer(phase, true, false, 0.5).0[2..], [1., 0.8]);
        // Le Confort coupe tout de suite, en gardant la dernière phase.
        assert_eq!(
            r.avancer(phase, true, true, 1. / 60.),
            V4([0.25, 0.5, 0., 0.])
        );
    }
    #[test]
    fn vol_lu_dans_la_partie() {
        let mut p = Partie::new(true, Plateforme::Mac);
        assert!(p.demarrer_voyage(5, 0));
        let v = Vol::lire(&p);
        assert!(v.arcade && v.reacteur && !v.reacteur_suivant);
        assert_eq!(v.secteur, p.etat().stage);
        assert_eq!(v.portee, p.section().longueur);
        assert_eq!(v.jumelle, None);
        for _ in 0..30 {
            p.pas(&Commandes::default());
        }
        let v = Vol::lire(&p);
        assert_eq!((v.tick, v.temps), (30, 0.25));
        assert_eq!(v.demi_raquette, p.demi_raquette());
    }
}
