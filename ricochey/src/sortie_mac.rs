//! Sortie audio AudioQueue.
//! AudioQueue convertit si nécessaire vers la fréquence du périphérique de
//! sortie par défaut.
use crate::sortie::{FREQUENCE, Source, TAMPONS};
use std::{
    cell::UnsafeCell,
    ffi::c_void,
    ptr::{null, null_mut},
    sync::{
        Arc,
        atomic::{AtomicBool, AtomicU64, Ordering::Relaxed, Ordering::SeqCst},
    },
};

pub const TRAMES: usize = 256;
const OCTETS: u32 = (TRAMES * 2 * size_of::<f32>()) as u32;

type File = *mut c_void;
type Rappel = extern "C" fn(*mut c_void, File, *mut Tampon);

/// AudioStreamBasicDescription.
#[repr(C)]
struct Format {
    frequence: f64,
    codage: u32,
    drapeaux: u32,
    octets_paquet: u32,
    trames_paquet: u32,
    octets_trame: u32,
    canaux: u32,
    bits: u32,
    reserve: u32,
}
/// AudioQueueBuffer.
#[repr(C)]
struct Tampon {
    capacite: u32,
    donnees: *mut c_void,
    octets: u32,
    client: *mut c_void,
    capacite_paquets: u32,
    paquets: *mut c_void,
    nombre_paquets: u32,
}
const _: () = assert!(size_of::<Format>() == 40 && size_of::<Tampon>() == 56);

const PCM_LINEAIRE: u32 = u32::from_be_bytes(*b"lpcm");
/// Flottants compacts dans l'ordre d'octets du Mac.
const FLOTTANT_COMPACT: u32 = 1 | 8;

#[link(name = "AudioToolbox", kind = "framework")]
unsafe extern "C" {
    fn AudioQueueNewOutput(
        format: *const Format,
        rappel: Rappel,
        client: *mut c_void,
        boucle: *mut c_void,
        mode: *const c_void,
        drapeaux: u32,
        file: *mut File,
    ) -> i32;
    fn AudioQueueAllocateBuffer(file: File, octets: u32, tampon: *mut *mut Tampon) -> i32;
    fn AudioQueueEnqueueBuffer(
        file: File,
        tampon: *mut Tampon,
        paquets: u32,
        descriptions: *const c_void,
    ) -> i32;
    fn AudioQueueStart(file: File, date: *const c_void) -> i32;
    fn AudioQueueStop(file: File, immediat: u8) -> i32;
    fn AudioQueueDispose(file: File, immediat: u8) -> i32;
}

struct Contexte<S: Source> {
    source: Arc<S>,
    lecteur: UnsafeCell<S::Lecteur>,
    actif: AtomicBool,
    marqueurs: [AtomicU64; TAMPONS],
}
// SAFETY: `lecteur` sert au fil du jeu avant AudioQueueStart, puis au seul fil
// de rappel jusqu'à la fin d'AudioQueueStop et AudioQueueDispose synchrones.
unsafe impl<S: Source> Sync for Contexte<S> {}

impl<S: Source> Contexte<S> {
    /// # Safety
    /// `tampon` appartient à l'application, contient `TRAMES` trames, et son
    /// pointeur client désigne un des `marqueurs`. Un seul appel à la fois.
    unsafe fn remplir(&self, tampon: *mut Tampon) {
        // SAFETY: garanti par l'appelant.
        unsafe {
            let pcm = std::slice::from_raw_parts_mut((*tampon).donnees.cast(), TRAMES * 2);
            let phase = self.source.melanger(&mut *self.lecteur.get(), pcm);
            (*(*tampon).client.cast::<AtomicU64>()).store(phase, Relaxed);
            (*tampon).octets = OCTETS;
        }
    }
}

extern "C" fn rappel<S: Source>(contexte: *mut c_void, file: File, tampon: *mut Tampon) {
    // SAFETY: AudioQueue rend le contexte et un tampon donnés par `ouvrir`.
    // `Sortie` garde le contexte en vie jusqu'à la destruction de la file.
    unsafe {
        let c = &*contexte.cast::<Contexte<S>>();
        if !c.actif.load(SeqCst) {
            return;
        }
        // Le tampon rendu vient d'être joué : publier son dernier échantillon,
        // jamais celui que l'on s'apprête à remettre en file.
        let joue = (*(*tampon).client.cast::<AtomicU64>()).load(Relaxed);
        c.source.publier_phase_jouee(joue);
        c.remplir(tampon);
        if c.actif.load(SeqCst) {
            AudioQueueEnqueueBuffer(file, tampon, 0, null());
        }
    }
}

/// Une panne laisse la sortie fermée et le jeu utilisable.
pub struct Sortie<S: Source> {
    contexte: Arc<Contexte<S>>,
    file: File,
}
// SAFETY: une file AudioQueue s'emploie depuis n'importe quel fil.
unsafe impl<S: Source> Send for Sortie<S> {}

impl<S: Source> Sortie<S> {
    pub fn nouvelle(source: Arc<S>, lecteur: S::Lecteur) -> Self {
        let contexte = Contexte {
            source,
            lecteur: UnsafeCell::new(lecteur),
            actif: AtomicBool::new(false),
            marqueurs: Default::default(),
        };
        Self {
            contexte: Arc::new(contexte),
            file: null_mut(),
        }
    }

    pub fn fermer(&mut self) {
        let c = &self.contexte;
        c.actif.store(false, SeqCst);
        if !self.file.is_null() {
            // SAFETY: file ouverte par `ouvrir`, détruite une seule fois.
            unsafe {
                AudioQueueStop(self.file, 1);
                AudioQueueDispose(self.file, 1);
            }
            self.file = null_mut();
        }
        c.source.publier_phase_jouee(0);
        c.source.arreter();
    }

    pub fn ouvrir(&mut self) -> bool {
        if !self.file.is_null() {
            return true;
        }
        let trame = 2 * size_of::<f32>() as u32;
        let format = Format {
            frequence: f64::from(FREQUENCE),
            codage: PCM_LINEAIRE,
            drapeaux: FLOTTANT_COMPACT,
            octets_paquet: trame,
            trames_paquet: 1,
            octets_trame: trame,
            canaux: 2,
            bits: 32,
            reserve: 0,
        };
        let client = Arc::as_ptr(&self.contexte).cast_mut().cast();
        // SAFETY: `format` et `file` vivent pendant l'appel, `client` jusqu'à
        // la destruction de la file.
        let etat = unsafe {
            let file = &mut self.file;
            AudioQueueNewOutput(&format, rappel::<S>, client, null_mut(), null(), 0, file)
        };
        if etat != 0 {
            self.file = null_mut();
            return false;
        }
        // SAFETY: la file n'est pas lancée, aucun rappel ne lit `lecteur`.
        unsafe {
            let c = &self.contexte;
            c.source.demarrer(&mut *c.lecteur.get());
        }
        if !self.lancer() {
            self.fermer();
            return false;
        }
        true
    }

    fn lancer(&self) -> bool {
        let c = &self.contexte;
        for marqueur in &c.marqueurs {
            let mut tampon = null_mut();
            // SAFETY: un tampon alloué sans erreur est valide et nous appartient
            // jusqu'à sa mise en file.
            unsafe {
                if AudioQueueAllocateBuffer(self.file, OCTETS, &mut tampon) != 0 {
                    return false;
                }
                (*tampon).client = std::ptr::from_ref(marqueur).cast_mut().cast();
                c.remplir(tampon);
                if AudioQueueEnqueueBuffer(self.file, tampon, 0, null()) != 0 {
                    return false;
                }
            }
        }
        c.actif.store(true, SeqCst);
        // SAFETY: file ouverte.
        unsafe { AudioQueueStart(self.file, null()) == 0 }
    }
}

impl<S: Source> Drop for Sortie<S> {
    fn drop(&mut self) {
        if !self.file.is_null() {
            self.fermer();
        }
    }
}

/// Faux AudioQueue : ces définitions remplacent celles d'Apple dans les tests.
#[cfg(test)]
mod essai {
    use super::*;
    use crate::sortie::essai::Carnet;
    use std::sync::Mutex;

    #[derive(Default)]
    struct Faux {
        client: usize,
        tampons: Vec<usize>,
        depart: i32,
        detruites: u32,
    }
    static FAUX: Mutex<Option<Faux>> = Mutex::new(None);
    fn faux<R>(f: impl FnOnce(&mut Faux) -> R) -> R {
        f(FAUX.lock().unwrap().get_or_insert_default())
    }

    #[unsafe(no_mangle)]
    extern "C" fn AudioQueueNewOutput(
        _: *const Format,
        _: Rappel,
        client: *mut c_void,
        _: *mut c_void,
        _: *const c_void,
        _: u32,
        file: *mut File,
    ) -> i32 {
        faux(|f| f.client = client as usize);
        unsafe { *file = 8 as File };
        0
    }
    #[unsafe(no_mangle)]
    extern "C" fn AudioQueueAllocateBuffer(_: File, octets: u32, t: *mut *mut Tampon) -> i32 {
        let pcm = vec![0f32; octets as usize / 4].leak();
        let tampon = Box::leak(Box::new(Tampon {
            capacite: octets,
            donnees: pcm.as_mut_ptr().cast(),
            octets: 0,
            client: null_mut(),
            capacite_paquets: 0,
            paquets: null_mut(),
            nombre_paquets: 0,
        }));
        unsafe { *t = tampon };
        0
    }
    #[unsafe(no_mangle)]
    extern "C" fn AudioQueueEnqueueBuffer(
        _: File,
        t: *mut Tampon,
        _: u32,
        _: *const c_void,
    ) -> i32 {
        faux(|f| f.tampons.push(t as usize));
        0
    }
    #[unsafe(no_mangle)]
    extern "C" fn AudioQueueStart(_: File, _: *const c_void) -> i32 {
        faux(|f| f.depart)
    }
    #[unsafe(no_mangle)]
    extern "C" fn AudioQueueStop(_: File, _: u8) -> i32 {
        0
    }
    #[unsafe(no_mangle)]
    extern "C" fn AudioQueueDispose(_: File, _: u8) -> i32 {
        faux(|f| f.detruites += 1);
        0
    }

    #[test]
    fn panne_puis_lecture() {
        let carnet = Arc::new(Carnet::default());
        let mut sortie = Sortie::nouvelle(Arc::clone(&carnet), 0);
        let bloc = ("mélanger", 512);
        faux(|f| f.depart = -1);
        assert!(!sortie.ouvrir());
        let fin = [("publier", 0), ("arrêter", 0)];
        let debut = [("démarrer", 0), bloc, bloc, bloc];
        assert_eq!(carnet.vider(), [&debut[..], &fin].concat());

        faux(|f| (f.depart, f.tampons) = (0, vec![]));
        assert!(sortie.ouvrir() && sortie.ouvrir());
        // Le lecteur a survécu à la panne : premier bloc de cette ouverture, 4.
        let (client, tampon) = faux(|f| (f.client, f.tampons[0]));
        rappel::<Carnet>(client as *mut c_void, 8 as File, tampon as *mut Tampon);
        let lecture = [("démarrer", 3), bloc, bloc, bloc, ("publier", 4), bloc];
        assert_eq!(carnet.vider(), lecture);
        drop(sortie);
        assert_eq!(carnet.vider(), fin);
        assert_eq!(faux(|f| (f.tampons.len(), f.detruites)), (4, 2));
    }
}
