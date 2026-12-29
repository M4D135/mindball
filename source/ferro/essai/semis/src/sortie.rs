//! Le jeu garde le mixage et les marqueurs. Ferro possède la file du périphérique.
use ferro_arcade::sortie::{Sortie, Source};
use std::sync::{Arc, Mutex};

#[derive(Clone, Copy)]
#[repr(C)]
struct Mixage {
    demarrer: extern "C" fn(),
    arreter: extern "C" fn(),
    melanger: extern "C" fn(*mut f32, i32) -> u64,
    publier: extern "C" fn(u64),
}

impl Source for Mixage {
    type Lecteur = ();

    fn demarrer(&self, _: &mut ()) {
        (self.demarrer)()
    }
    fn arreter(&self) {
        (self.arreter)()
    }
    fn melanger(&self, _: &mut (), bloc: &mut [f32]) -> u64 {
        (self.melanger)(bloc.as_mut_ptr(), (bloc.len() / 2) as i32)
    }
    fn publier_phase_jouee(&self, marqueur: u64) {
        (self.publier)(marqueur)
    }
}

// Un seul mélangeur dans Mindball. Seul le fil du jeu prend le verrou.
static SORTIE: Mutex<Option<Sortie<Mixage>>> = Mutex::new(None);

#[unsafe(no_mangle)]
extern "C" fn trip_sortie_audio(mixage: &Mixage, ouvrir: bool) -> bool {
    let mut slot = SORTIE.lock().unwrap_or_else(|e| e.into_inner());
    let sortie = slot.get_or_insert_with(|| Sortie::nouvelle(Arc::new(*mixage), ()));
    if ouvrir {
        sortie.ouvrir()
    } else {
        sortie.fermer();
        true
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::atomic::{AtomicU64, Ordering};
    static LU: AtomicU64 = AtomicU64::new(0);
    extern "C" fn vide() {}
    extern "C" fn mixer(p: *mut f32, n: i32) -> u64 {
        // Le contrat du mélangeur porte sur des trames stéréo.
        unsafe { std::slice::from_raw_parts_mut(p, 2 * n as usize) }.fill(0.25);
        (1 << 60) | n as u64
    }
    extern "C" fn publier(m: u64) {
        LU.store(m, Ordering::SeqCst);
    }
    #[test]
    fn blocs_stereo_et_marqueur_complet() {
        let source = Mixage {
            demarrer: vide,
            arreter: vide,
            melanger: mixer,
            publier,
        };
        for n in [256, 480] {
            let mut bloc = vec![0.0; 2 * n];
            let marqueur = source.melanger(&mut (), &mut bloc);
            assert!(bloc.iter().all(|&x| x == 0.25));
            source.publier_phase_jouee(marqueur);
            assert_eq!(LU.load(Ordering::SeqCst), (1 << 60) | n as u64);
        }
    }
}
