//! Contrat entre le mélangeur et la sortie audio du système.
//! AudioQueue sur Mac, waveOut sous Windows : la taille des tampons et la
//! date de publication des marqueurs règlent le décor, donc pas de cpal ici.
#[cfg(target_os = "macos")]
pub use crate::sortie_mac::Sortie;
#[cfg(windows)]
pub use crate::sortie_win::Sortie;

pub const FREQUENCE: u32 = 48_000;
pub const TAMPONS: usize = 3;

/// Son à jouer, partagé entre le fil du jeu et le fil de sortie.
pub trait Source: Send + Sync + 'static {
    /// État réservé au fil de sortie. La sortie le garde d'une ouverture à
    /// l'autre : `demarrer` décide de ce qui repart de zéro.
    type Lecteur: Send + 'static;
    /// Fil du jeu, une fois le périphérique obtenu et avant le premier bloc.
    fn demarrer(&self, lecteur: &mut Self::Lecteur);
    /// Fil du jeu. Peut suivre un arrêt, ou venir sans démarrage sur Mac.
    fn arreter(&self);
    /// Écrit tout le bloc, en stéréo entrelacée, et rend le marqueur du dernier
    /// échantillon. Ni verrou, ni allocation, ni panique.
    fn melanger(&self, lecteur: &mut Self::Lecteur, sortie: &mut [f32]) -> u64;
    /// Reçoit le marqueur d'un bloc quand le système a fini de le jouer.
    fn publier_phase_jouee(&self, marqueur: u64);
}

#[cfg(all(test, target_os = "macos"))]
pub(crate) mod essai {
    use super::Source;
    use std::sync::Mutex;

    /// Note chaque appel reçu ; le marqueur est le rang du bloc.
    #[derive(Default)]
    pub struct Carnet(pub Mutex<Vec<(&'static str, u64)>>);
    impl Carnet {
        fn noter(&self, appel: &'static str, valeur: u64) {
            self.0.lock().unwrap().push((appel, valeur));
        }
        pub fn vider(&self) -> Vec<(&'static str, u64)> {
            std::mem::take(&mut *self.0.lock().unwrap())
        }
    }
    impl Source for Carnet {
        type Lecteur = u64;
        fn demarrer(&self, lecteur: &mut u64) {
            self.noter("démarrer", *lecteur);
        }
        fn arreter(&self) {
            self.noter("arrêter", 0);
        }
        fn melanger(&self, lecteur: &mut u64, sortie: &mut [f32]) -> u64 {
            sortie.fill(0.5);
            *lecteur += 1;
            self.noter("mélanger", sortie.len() as u64);
            *lecteur
        }
        fn publier_phase_jouee(&self, marqueur: u64) {
            self.noter("publier", marqueur);
        }
    }
}
