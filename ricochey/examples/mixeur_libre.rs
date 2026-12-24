//! Les trois fils du son en ordre libre, sans périphérique et sans rien jouer.
//!
//! Le jeu envoie ses ordres, le fil de synthèse fabrique, un fil de sortie
//! mélange sans attendre personne. Rien n'est comparé à l'original, dont
//! l'ordre entre les fils n'est pas reproductible : l'essai compte ce que le
//! fil de sortie réserve ou rend de mémoire, vérifie que le signal reste borné
//! et que tout s'arrête. `comparer-mixeur-c1.sh` prouve le reste, sous un
//! ordre imposé.
//!
//! `mixeur_libre [graine [secondes]]`
use ricochey::sequenceur::genre as signal;
use ricochey::son::{Son, Variante};
use ricochey::sortie::Source;
use ricochey::types::GenreBonus;
use std::sync::Arc;
use std::sync::atomic::Ordering::Relaxed;
use std::sync::atomic::{AtomicBool, AtomicU64};
use std::time::{Duration, Instant};

// Allocateur du système, qui note les appels faits par le fil de sortie.
mod comptable {
    use std::alloc::{GlobalAlloc, Layout, System};
    use std::cell::Cell;
    use std::sync::atomic::{AtomicUsize, Ordering::Relaxed};

    struct Comptable;
    thread_local! {
        pub static EN_MELANGE: Cell<bool> = const { Cell::new(false) };
    }
    pub static MOUVEMENTS: AtomicUsize = AtomicUsize::new(0);
    fn noter() {
        if EN_MELANGE.try_with(Cell::get).unwrap_or(false) {
            MOUVEMENTS.fetch_add(1, Relaxed);
        }
    }
    // SAFETY: tout est confié tel quel à l'allocateur du système.
    unsafe impl GlobalAlloc for Comptable {
        unsafe fn alloc(&self, forme: Layout) -> *mut u8 {
            noter();
            // SAFETY: mêmes garanties que celles reçues.
            unsafe { System.alloc(forme) }
        }
        unsafe fn dealloc(&self, bloc: *mut u8, forme: Layout) {
            noter();
            // SAFETY: mêmes garanties que celles reçues.
            unsafe { System.dealloc(bloc, forme) }
        }
    }
    #[global_allocator]
    static COMPTABLE: Comptable = Comptable;
}

fn main() {
    let mut args = std::env::args().skip(1);
    let mut graine: u64 = args
        .next()
        .map_or(20_261_224, |g| g.parse().expect("graine"));
    let secondes: u64 = args.next().map_or(6, |s| s.parse().expect("secondes"));
    // SplitMix64.
    let mut tirer = move |n: u64| {
        graine = graine.wrapping_add(0x9e37_79b9_7f4a_7c15);
        let mut z = graine;
        z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb);
        (z ^ (z >> 31)) % n
    };

    let (mut son, mut lecteur) = Son::hors_sortie();
    son.volumes(0.8, 0.8);
    son.demarrer(&mut lecteur);
    let mix = Arc::clone(son.mixeur());
    let fin = Arc::new(AtomicBool::new(false));
    let blocs = Arc::new(AtomicU64::new(0));
    let audibles = Arc::new(AtomicU64::new(0));
    let hors_bornes = Arc::new(AtomicU64::new(0));
    let sortie = {
        let (mix, fin) = (Arc::clone(&mix), Arc::clone(&fin));
        let (blocs, audibles) = (Arc::clone(&blocs), Arc::clone(&audibles));
        let hors_bornes = Arc::clone(&hors_bornes);
        std::thread::spawn(move || {
            // Tailles d'AudioQueue, de waveOut et quelques autres.
            let mut bloc = [0f32; 2048];
            let tailles = [960, 512, 2, 2048, 74, 800];
            let mut tour = 0usize;
            comptable::EN_MELANGE.set(true);
            while !fin.load(Relaxed) {
                let n = tailles[tour % tailles.len()];
                tour += 1;
                let marqueur = mix.melanger(&mut lecteur, &mut bloc[..n]);
                mix.publier_phase_jouee(marqueur);
                blocs.fetch_add(1, Relaxed);
                if bloc[..n].iter().any(|x| *x != 0.) {
                    audibles.fetch_add(1, Relaxed);
                }
                if !bloc[..n].iter().all(|x| x.abs() <= 1.) {
                    hors_bornes.fetch_add(1, Relaxed);
                }
                // Par moments plus lent que la synthèse, par moments plus vite.
                if tour % 4096 < 1024 {
                    std::thread::yield_now();
                }
            }
            comptable::EN_MELANGE.set(false);
            lecteur
        })
    };

    let debut = Instant::now();
    let mut ordres = 0u64;
    while debut.elapsed() < Duration::from_secs(secondes) {
        match tirer(40) {
            0..=11 => son.lancer(),
            12..=17 => son.interface(tirer(7) as u8),
            18 => son.interface(signal::FIN_DE_PARTIE),
            19 => son.volumes(0., 0.8),
            20 => son.volumes(0.8, 0.),
            21..=24 => son.volumes(0.8, 0.8),
            25 => son.infini(tirer(8) as i32 - 1),
            26 => son.voyage(tirer(2) == 0, 3, tirer(8) as i32, false, false, false, 0),
            27 => son.ambiance(tirer(2) == 0, false, 3, -1),
            28 => {
                let capsule = GenreBonus::TOUS[tirer(16) as usize].0;
                son.filtre_bonus(0.4, capsule, Variante::Ganja, tirer(5) == 0);
            }
            29 => {
                let _ = son.phase_musicale();
            }
            _ => {}
        }
        ordres += 1;
        // Des rafales, puis des pauses plus longues que l'attente du fil de
        // synthèse.
        match tirer(400) {
            0 => std::thread::sleep(Duration::from_millis(120)),
            1..=200 => std::thread::sleep(Duration::from_micros(300)),
            _ => {}
        }
    }
    // Comme les clients : la sortie s'arrête d'abord, le fil de synthèse
    // ensuite.
    fin.store(true, Relaxed);
    let mut lecteur = sortie.join().expect("fil de sortie");
    son.arreter();
    // Une reprise après l'arrêt reste possible.
    son.demarrer(&mut lecteur);
    son.arreter();

    let mouvements = comptable::MOUVEMENTS.load(Relaxed);
    let (blocs, audibles) = (blocs.load(Relaxed), audibles.load(Relaxed));
    let hors_bornes = hors_bornes.load(Relaxed);
    println!(
        "mixeur en ordre libre : {ordres} gestes du jeu, {blocs} blocs mélangés dont {audibles} \
         audibles, {hors_bornes} hors bornes, {mouvements} réservations ou libérations sur le fil \
         de sortie"
    );
    assert!(blocs > 1000 && audibles > 100, "la sortie n'a rien joué");
    assert_eq!(hors_bornes, 0, "signal hors de [-1, 1] ou non fini");
    assert_eq!(
        mouvements, 0,
        "le fil de sortie a réservé ou rendu de la mémoire"
    );
}
