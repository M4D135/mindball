//! Sortie audio waveOut.
//! Compilée aussi sur Mac, où le banc fournit un faux waveOut.
use crate::sortie::{FREQUENCE, Source, TAMPONS};
use std::{
    cell::UnsafeCell,
    ffi::c_void,
    ptr::{null, null_mut},
    sync::{
        Arc,
        atomic::{AtomicBool, Ordering::SeqCst},
    },
    thread::{Builder, JoinHandle},
};

pub const TRAMES: usize = 480;

type Poignee = *mut c_void;
type Pcm = [f32; TRAMES * 2];

/// WAVEFORMATEX, compacté à l'octet par mmeapi.h.
#[repr(C, packed)]
struct Format {
    codage: u16,
    canaux: u16,
    frequence: u32,
    octets_seconde: u32,
    octets_trame: u16,
    bits: u16,
    suite: u16,
}
/// WAVEHDR.
#[repr(C)]
struct Entete {
    donnees: *mut c_void,
    octets: u32,
    enregistres: u32,
    client: usize,
    drapeaux: u32,
    boucles: u32,
    suivant: *mut Entete,
    reserve: usize,
}
const _: () = assert!(size_of::<Format>() == 18);
#[cfg(target_pointer_width = "64")]
const _: () = assert!(size_of::<Entete>() == 48 && std::mem::offset_of!(Entete, drapeaux) == 24);

const TAILLE: u32 = size_of::<Entete>() as u32;
const FLOTTANT: u16 = 3;
const PERIPHERIQUE_CHOISI: u32 = u32::MAX;
const PAR_EVENEMENT: u32 = 0x5_0000;
const TERMINE: u32 = 1;

#[cfg_attr(windows, link(name = "winmm"))]
unsafe extern "system" {
    fn waveOutOpen(
        sortie: *mut Poignee,
        appareil: u32,
        format: *const Format,
        rappel: usize,
        client: usize,
        mode: u32,
    ) -> u32;
    fn waveOutPrepareHeader(sortie: Poignee, entete: *mut Entete, taille: u32) -> u32;
    fn waveOutUnprepareHeader(sortie: Poignee, entete: *mut Entete, taille: u32) -> u32;
    fn waveOutWrite(sortie: Poignee, entete: *mut Entete, taille: u32) -> u32;
    fn waveOutReset(sortie: Poignee) -> u32;
    fn waveOutClose(sortie: Poignee) -> u32;
}
#[cfg_attr(windows, link(name = "kernel32"))]
unsafe extern "system" {
    fn CreateEventW(securite: *const c_void, manuel: i32, leve: i32, nom: *const u16) -> Poignee;
    fn SetEvent(evenement: Poignee) -> i32;
    fn WaitForSingleObject(objet: Poignee, delai: u32) -> u32;
    fn CloseHandle(objet: Poignee) -> i32;
}

struct Contexte<S: Source> {
    source: Arc<S>,
    lecteur: UnsafeCell<S::Lecteur>,
    actif: AtomicBool,
    pcm: UnsafeCell<[Pcm; TAMPONS]>,
    entetes: UnsafeCell<[Entete; TAMPONS]>,
    marqueurs: UnsafeCell<[u64; TAMPONS]>,
}
// SAFETY: les cellules servent au fil du jeu avant le lancement du fil de
// sortie et après sa fin, au seul fil de sortie entre les deux.
unsafe impl<S: Source> Send for Contexte<S> {}
unsafe impl<S: Source> Sync for Contexte<S> {}

/// Poignées du système, employables depuis n'importe quel fil.
#[derive(Clone, Copy)]
struct Poignees {
    sortie: Poignee,
    reveil: Poignee,
}
// SAFETY: waveOut et les événements Win32 ne sont liés à aucun fil.
unsafe impl Send for Poignees {}

impl<S: Source> Contexte<S> {
    fn entete(&self, i: usize) -> *mut Entete {
        // SAFETY: adresse seule, sans référence : le système écrit ici.
        unsafe { &raw mut (*self.entetes.get())[i] }
    }

    fn pcm(&self, i: usize) -> *mut Pcm {
        // SAFETY: même raison.
        unsafe { &raw mut (*self.pcm.get())[i] }
    }

    /// # Safety
    /// Le tampon `i` est préparé et hors de la file. Un seul fil à la fois.
    unsafe fn remplir(&self, sortie: Poignee, i: usize) -> bool {
        // SAFETY: garanti par l'appelant.
        unsafe {
            let pcm = &mut *self.pcm(i);
            let phase = self.source.melanger(&mut *self.lecteur.get(), pcm);
            (*self.marqueurs.get())[i] = phase;
            waveOutWrite(sortie, self.entete(i), TAILLE) == 0
        }
    }

    /// Corps du fil de sortie. Les tampons finissent dans l'ordre de la file.
    fn alimenter(&self, p: Poignees) {
        let mut joue = 0;
        while self.actif.load(SeqCst) {
            // SAFETY: `fermer` attend la fin de ce fil avant de rendre les
            // poignées. Un tampon terminé nous appartient de nouveau.
            unsafe {
                WaitForSingleObject(p.reveil, 50);
                if !self.actif.load(SeqCst) {
                    break;
                }
                for _ in 0..TAMPONS {
                    let drapeaux = (&raw const (*self.entete(joue)).drapeaux).read_volatile();
                    if drapeaux & TERMINE == 0 {
                        break;
                    }
                    let marqueur = (*self.marqueurs.get())[joue];
                    self.source.publier_phase_jouee(marqueur);
                    if !self.remplir(p.sortie, joue) {
                        self.actif.store(false, SeqCst);
                        break;
                    }
                    joue = (joue + 1) % TAMPONS;
                }
            }
        }
    }
}

/// Une panne laisse la sortie fermée et le jeu utilisable.
pub struct Sortie<S: Source> {
    contexte: Arc<Contexte<S>>,
    poignees: Poignees,
    travail: Option<JoinHandle<()>>,
    prepares: usize,
}

impl<S: Source> Sortie<S> {
    pub fn nouvelle(source: Arc<S>, lecteur: S::Lecteur) -> Self {
        let contexte = Contexte {
            source,
            lecteur: UnsafeCell::new(lecteur),
            actif: AtomicBool::new(false),
            pcm: UnsafeCell::new([[0.; TRAMES * 2]; TAMPONS]),
            entetes: UnsafeCell::new([const { Entete::vide() }; TAMPONS]),
            marqueurs: UnsafeCell::default(),
        };
        Self {
            contexte: Arc::new(contexte),
            poignees: Poignees {
                sortie: null_mut(),
                reveil: null_mut(),
            },
            travail: None,
            prepares: 0,
        }
    }

    pub fn fermer(&mut self) {
        let Poignees { sortie, reveil } = self.poignees;
        let c = &self.contexte;
        c.actif.store(false, SeqCst);
        // SAFETY: poignées et en-têtes d'`ouvrir`, rendus une seule fois, le
        // fil de sortie étant terminé.
        unsafe {
            if !reveil.is_null() {
                SetEvent(reveil);
            }
            if let Some(travail) = self.travail.take() {
                let _ = travail.join();
            }
            if !sortie.is_null() {
                waveOutReset(sortie);
                for i in 0..self.prepares {
                    waveOutUnprepareHeader(sortie, c.entete(i), TAILLE);
                }
                waveOutClose(sortie);
                self.poignees.sortie = null_mut();
                c.source.arreter();
            }
            self.prepares = 0;
            if !reveil.is_null() {
                CloseHandle(reveil);
                self.poignees.reveil = null_mut();
            }
        }
    }

    pub fn ouvrir(&mut self) -> bool {
        if !self.poignees.sortie.is_null() {
            return true;
        }
        // SAFETY: événement anonyme, sans réarmement manuel.
        self.poignees.reveil = unsafe { CreateEventW(null(), 0, 0, null()) };
        if self.poignees.reveil.is_null() {
            return false;
        }
        let format = Format {
            codage: FLOTTANT,
            canaux: 2,
            frequence: FREQUENCE,
            octets_seconde: FREQUENCE * 8,
            octets_trame: 8,
            bits: 32,
            suite: 0,
        };
        // SAFETY: `format` et la poignée vivent pendant l'appel, l'événement
        // jusqu'après waveOutClose.
        let etat = unsafe {
            waveOutOpen(
                &mut self.poignees.sortie,
                PERIPHERIQUE_CHOISI,
                &format,
                self.poignees.reveil as usize,
                0,
                PAR_EVENEMENT,
            )
        };
        if etat != 0 {
            self.poignees.sortie = null_mut();
            self.fermer();
            return false;
        }
        // SAFETY: le fil de sortie n'existe pas encore.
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

    fn lancer(&mut self) -> bool {
        let p = self.poignees;
        for i in 0..TAMPONS {
            let c = &self.contexte;
            // SAFETY: le fil de sortie n'existe pas encore. En-têtes et PCM
            // gardent leur adresse tant que vit le contexte.
            unsafe {
                c.entete(i).write(Entete {
                    donnees: c.pcm(i).cast(),
                    octets: size_of::<Pcm>() as u32,
                    ..Entete::vide()
                });
                if waveOutPrepareHeader(p.sortie, c.entete(i), TAILLE) != 0 {
                    return false;
                }
                self.prepares += 1;
                if !c.remplir(p.sortie, i) {
                    return false;
                }
            }
        }
        self.contexte.actif.store(true, SeqCst);
        let c = Arc::clone(&self.contexte);
        // Sans fil disponible, l'original s'arrêtait net : ici, le jeu continue
        // sans son.
        self.travail = Builder::new().spawn(move || c.alimenter(p)).ok();
        self.travail.is_some()
    }
}

impl<S: Source> Drop for Sortie<S> {
    fn drop(&mut self) {
        if !self.poignees.sortie.is_null() {
            self.fermer();
        }
    }
}

impl Entete {
    const fn vide() -> Self {
        Self {
            donnees: null_mut(),
            octets: 0,
            enregistres: 0,
            client: 0,
            drapeaux: 0,
            boucles: 0,
            suivant: null_mut(),
            reserve: 0,
        }
    }
}

/// Faux waveOut : chaque tampon écrit est aussitôt joué.
#[cfg(all(test, not(windows)))]
mod essai {
    use super::*;
    use crate::sortie::essai::Carnet;
    use std::{
        sync::atomic::{AtomicU32, AtomicUsize},
        time::Duration,
    };

    static OUVERTURE: AtomicU32 = AtomicU32::new(0);
    static PREPARES: AtomicUsize = AtomicUsize::new(0);
    static OUVERTES: AtomicUsize = AtomicUsize::new(0);

    #[unsafe(no_mangle)]
    extern "system" fn waveOutOpen(
        sortie: *mut Poignee,
        _: u32,
        _: *const Format,
        _: usize,
        _: usize,
        _: u32,
    ) -> u32 {
        unsafe { *sortie = 8 as Poignee };
        let etat = OUVERTURE.load(SeqCst);
        if etat == 0 {
            OUVERTES.fetch_add(1, SeqCst);
        }
        etat
    }
    #[unsafe(no_mangle)]
    extern "system" fn waveOutPrepareHeader(_: Poignee, _: *mut Entete, _: u32) -> u32 {
        PREPARES.fetch_add(1, SeqCst);
        0
    }
    #[unsafe(no_mangle)]
    extern "system" fn waveOutUnprepareHeader(_: Poignee, _: *mut Entete, _: u32) -> u32 {
        PREPARES.fetch_sub(1, SeqCst);
        0
    }
    #[unsafe(no_mangle)]
    extern "system" fn waveOutWrite(_: Poignee, entete: *mut Entete, _: u32) -> u32 {
        unsafe { (&raw mut (*entete).drapeaux).write_volatile(TERMINE) };
        0
    }
    #[unsafe(no_mangle)]
    extern "system" fn waveOutReset(_: Poignee) -> u32 {
        0
    }
    #[unsafe(no_mangle)]
    extern "system" fn waveOutClose(_: Poignee) -> u32 {
        OUVERTES.fetch_sub(1, SeqCst);
        0
    }
    #[unsafe(no_mangle)]
    extern "system" fn CreateEventW(_: *const c_void, _: i32, _: i32, _: *const u16) -> Poignee {
        16 as Poignee
    }
    #[unsafe(no_mangle)]
    extern "system" fn SetEvent(_: Poignee) -> i32 {
        1
    }
    #[unsafe(no_mangle)]
    extern "system" fn WaitForSingleObject(_: Poignee, _: u32) -> u32 {
        std::thread::sleep(Duration::from_millis(1));
        0
    }
    #[unsafe(no_mangle)]
    extern "system" fn CloseHandle(_: Poignee) -> i32 {
        1
    }

    #[test]
    fn panne_puis_lecture() {
        let carnet = Arc::new(Carnet::default());
        let mut sortie = Sortie::nouvelle(Arc::clone(&carnet), 0);
        OUVERTURE.store(2, SeqCst);
        assert!(!sortie.ouvrir());
        assert_eq!(carnet.vider(), []);

        OUVERTURE.store(0, SeqCst);
        assert!(sortie.ouvrir() && sortie.ouvrir());
        while carnet.0.lock().unwrap().len() < 20 {
            std::thread::yield_now();
        }
        drop(sortie);
        let appels = carnet.vider();
        let bloc = ("mélanger", 960);
        assert_eq!(appels[..4], [("démarrer", 0), bloc, bloc, bloc]);
        // Les marqueurs reviennent dans l'ordre, un bloc remis pour un joué.
        for (i, paire) in appels[4..appels.len() - 1].chunks(2).enumerate() {
            assert_eq!(paire, [("publier", i as u64 + 1), bloc]);
        }
        assert_eq!(appels.last(), Some(&("arrêter", 0)));
        assert_eq!(PREPARES.load(SeqCst) + OUVERTES.load(SeqCst), 0);
    }
}
