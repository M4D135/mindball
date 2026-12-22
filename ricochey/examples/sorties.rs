//! Côté Rust de controles/comparer-sorties.sh : les deux sorties, branchées sur
//! le mélangeur d'essai et le faux système audio du banc.
#[cfg(target_os = "macos")]
use ricochey::sortie_mac as mac;
#[cfg(any(windows, target_os = "macos"))]
use ricochey::{sortie::Source, sortie_win as win};
use std::sync::{Arc, Mutex};

unsafe extern "C" {
    fn banc_demarrer(lecteur: *mut u64);
    fn banc_arreter();
    fn banc_melanger(lecteur: *mut u64, sortie: *mut f32, trames: i32) -> u64;
    fn banc_publier(marqueur: u64);
}
struct Banc;
impl Source for Banc {
    type Lecteur = u64;
    fn demarrer(&self, lecteur: &mut u64) {
        unsafe { banc_demarrer(lecteur) }
    }
    fn arreter(&self) {
        unsafe { banc_arreter() }
    }
    fn melanger(&self, lecteur: &mut u64, sortie: &mut [f32]) -> u64 {
        unsafe { banc_melanger(lecteur, sortie.as_mut_ptr(), (sortie.len() / 2) as i32) }
    }
    fn publier_phase_jouee(&self, marqueur: u64) {
        unsafe { banc_publier(marqueur) }
    }
}
macro_rules! exporter {
    ($sortie:ident, $ouvrir:ident, $fermer:ident, $systeme:ident) => {
        static $sortie: Mutex<Option<$systeme::Sortie<Banc>>> = Mutex::new(None);
        #[unsafe(no_mangle)]
        pub extern "C" fn $ouvrir() -> bool {
            let mut s = $sortie.lock().unwrap();
            s.get_or_insert_with(|| $systeme::Sortie::nouvelle(Arc::new(Banc), 0))
                .ouvrir()
        }
        #[unsafe(no_mangle)]
        pub extern "C" fn $fermer() {
            let mut s = $sortie.lock().unwrap();
            s.get_or_insert_with(|| $systeme::Sortie::nouvelle(Arc::new(Banc), 0))
                .fermer();
        }
    };
}
#[cfg(target_os = "macos")]
exporter!(MAC, banc_ouvrir_mac, banc_fermer_mac, mac);
#[cfg(any(windows, target_os = "macos"))]
exporter!(WIN, banc_ouvrir_win, banc_fermer_win, win);
