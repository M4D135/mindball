//! Côté Rust de `controles/comparer-mixeur-c1.sh` : les gestes de
//! `controles/mixeur-c1.cpp`, dans le même ordre, et le même flux.
//!
//! Le fil de synthèse ne travaille qu'aux instants choisis par le banc
//! (`travailler`), jamais pendant un appel du jeu ni pendant un mélange.
//!
//! Le banc compte aussi ce que le mélange réserve ou rend de mémoire tant que
//! le fil de synthèse tourne : la sortie ne doit faire ni l'un ni l'autre.
use ricochey::bruitages::{Ton, ton};
use ricochey::infini::Plateforme;
use ricochey::modes::Mode;
use ricochey::musique::{Grille, ricochey_subdivision};
use ricochey::partie::{ContactVisuel, GenreContact, Origine, Partie, repos};
use ricochey::reglages::Reglages;
use ricochey::reprise::Reprise;
use ricochey::sequenceur::genre as signal;
use ricochey::simulation::{Commandes, Evenement};
use ricochey::son::couches_voyage;
use ricochey::son::partitions::{
    Morceau, enveloppe, grain, intention_infini, masque_infini, synthese,
};
use ricochey::son::pulsation::Pulsation;
use ricochey::son::{Lecteur, Mixeur, PhaseMusicale, Son, Variante, passage_boss};
use ricochey::sortie::Source;
use ricochey::types::{GenreBonus, V};
use std::fs::File;
use std::io::{BufWriter, Write};
use std::sync::Arc;
use std::sync::atomic::Ordering::Relaxed;

// Allocateur du système, qui note les appels faits pendant un mélange.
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

trait Valeur {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()>;
}
macro_rules! valeurs {
    ($($t:ty),*) => {$(impl Valeur for $t {
        fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
            f.write_all(&self.to_le_bytes())
        }
    })*};
}
valeurs!(u8, i32, u32, i64, u64);
// Le signe et la charge d'un NaN calculé ne sont fixés ni par C++ ni par Rust :
// les deux côtés écrivent alors le même NaN. Rien d'autre n'est ramené.
macro_rules! reels {
    ($($t:ident),*) => {$(impl Valeur for $t {
        fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
            let bits = if self.is_nan() { $t::NAN.to_bits() } else { self.to_bits() };
            f.write_all(&bits.to_le_bytes())
        }
    })*};
}
reels!(f32, f64);
impl Valeur for bool {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        f.write_all(&[u8::from(*self)])
    }
}
impl Valeur for usize {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        (*self as i32).ecrire(f)
    }
}
impl Valeur for str {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        self.len().ecrire(f)?;
        f.write_all(self.as_bytes())
    }
}
impl Valeur for V {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        self.x.ecrire(f)?;
        self.y.ecrire(f)
    }
}

struct Flux {
    sortie: BufWriter<File>,
    taille: usize,
}
impl Write for Flux {
    fn write(&mut self, octets: &[u8]) -> std::io::Result<usize> {
        self.taille += octets.len();
        self.sortie.write_all(octets)?;
        Ok(octets.len())
    }
    fn flush(&mut self) -> std::io::Result<()> {
        self.sortie.flush()
    }
}
macro_rules! sortir {
    ($f:expr, $($x:expr),+ $(,)?) => {$(
        Valeur::ecrire(&$x, &mut $f).expect("écriture du flux");
    )+};
}

fn empreinte(pcm: &[i16]) -> u32 {
    pcm.iter().fold(2_166_136_261, |h: u32, x| {
        (h ^ u32::from(*x as u16)).wrapping_mul(16_777_619)
    })
}

struct Joueur {
    style: i32,
    cible: V,
    turbo: bool,
    avance: bool,
}
/// Ce que le client fait autour d'un pas : filtre, musique, sortie.
struct Regie {
    /// Rythme des blocs, voir `sortie`.
    cadence: i32,
    /// Le fil de synthèse travaille tous les `libre` pas.
    libre: i32,
    dette: i32,
    capsule: usize,
    dose: f32,
    ganja: bool,
    confort: bool,
    reactif: bool,
    avant: bool,
    soutien: bool,
    menus: bool,
    truque: bool,
}

const FENETRES: [(f64, f64); 8] = [
    (1280., 720.),
    (1100., 690.),
    (440., 680.),
    (800., 600.),
    (3000., 1000.),
    (720., 1280.),
    (1240., 800.),
    (1252., 800.),
];
const MATIERES: [&str; 8] = [
    "",
    "auto",
    "plein",
    "verre",
    "Led-Tiles",
    "inconnue",
    "chrome_panels",
    "OR",
];
const TONS: [Ton; 4] = [Ton::Fondamentale, Ton::Tierce, Ton::Quinte, Ton::Neuvieme];
const SERIES: [i32; 6] = [0, 1, 5, 10, -5, 7];
const DOSES: [f32; 9] = [0., 0., 0.12, 0.3, 0.45, 0.6, -0.2, 0.0001, 0.44];
const NIVEAUX: [f32; 6] = [1., 1., 0.7, 0.55, 0., 0.25];
const TAILLES: [i32; 9] = [0, 1, 37, 255, 1000, 400, 400, 480, 256];
const LIBERTES: [i32; 5] = [1, 1, 1, 3, 40];

struct Banc {
    graine: u64,
    plateforme: Plateforme,
    flux: Flux,
    son: Son,
    mix: Arc<Mixeur>,
    lecteur: Lecteur,
    voix_vues: [bool; 13],
    mesures_vues: [bool; 3],
    tampon: Vec<f32>,
    marqueur: u64,
    publier: bool,
    blocs: usize,
    trames: usize,
}

fn variante(ganja: bool) -> Variante {
    if ganja {
        Variante::Ganja
    } else {
        Variante::Classique
    }
}

impl Banc {
    // SplitMix64, identique dans le banc C++.
    fn tirer(&mut self) -> u64 {
        self.graine = self.graine.wrapping_add(0x9e37_79b9_7f4a_7c15);
        let mut z = self.graine;
        z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb);
        z ^ (z >> 31)
    }
    fn entier(&mut self, n: i32) -> i32 {
        (self.tirer() % n as u64) as i32
    }
    fn sur(&mut self, n: i32) -> bool {
        self.entier(n) == 0
    }
    fn reel(&mut self, a: f32, b: f32) -> f32 {
        a + (b - a) * ((self.tirer() >> 40) as f32 / 16777216.)
    }
    fn parmi<T: Copy>(&mut self, valeurs: &[T]) -> T {
        valeurs[self.entier(valeurs.len() as i32) as usize]
    }
    fn atelier(&self) -> bool {
        self.plateforme == Plateforme::Mac
    }
    fn partie(&self, ferro: bool) -> Partie {
        Partie::new(ferro, self.plateforme)
    }

    // --- Ordre imposé entre le jeu, la sortie et le fil de synthèse -------
    /// Le fil de synthèse finit tout son travail en attente, puis reste retenu.
    fn travailler(&mut self) {
        self.mix.retenir(false);
        self.mix.attendre_repos();
        self.mix.retenir(true);
    }

    // --- Relevé de l'état, après chaque geste du banc ----------------------
    fn releve(&mut self) {
        let Self {
            flux,
            son,
            mix,
            lecteur,
            voix_vues,
            mesures_vues,
            plateforme,
            ..
        } = self;
        let j = son.releve();
        sortir!(
            *flux,
            j.lecture,
            j.intensite,
            j.cap,
            j.gestes,
            j.elan,
            j.surcouche,
            j.phase_jouee,
            j.gain_effets,
            j.gain_musique,
            j.filtre,
            j.generation,
            j.couches_demandees
        );
        let s = lecteur.releve(mix);
        for (t, vue) in s.voix.iter().zip(voix_vues) {
            sortir!(*flux, t.is_some());
            if let Some(t) = t {
                if !*vue {
                    sortir!(
                        *flux,
                        t.pcm.len(),
                        t.canaux,
                        t.pas,
                        t.generation,
                        empreinte(t.pcm)
                    );
                }
                sortir!(*flux, t.position, t.retrait);
            }
            *vue = t.is_some();
        }
        for (t, vue) in s.mesures.iter().zip(mesures_vues) {
            sortir!(*flux, t.is_some());
            if let Some(t) = t {
                if !*vue {
                    sortir!(*flux, t.pcm.len(), empreinte(t.pcm));
                    for p in t.partitions {
                        sortir!(*flux, p.len(), empreinte(p));
                    }
                }
                sortir!(*flux, t.position);
            }
            *vue = t.is_some();
        }
        sortir!(
            *flux,
            s.passage,
            s.division,
            s.elan_lisse,
            s.niveau_fond,
            s.accent,
            s.retrait,
            s.plan.depart,
            s.plan.arrivee,
            s.plan.pont
        );
        for a in s.accord {
            sortir!(*flux, a);
        }
        sortir!(*flux, s.dub.0, s.dub.1, s.dub.2, s.couches_jouees);
        let ordres = mix.ordres();
        sortir!(*flux, ordres.len());
        for o in ordres {
            let e = o.espace;
            sortir!(*flux, o.effet, e.proche, e.lointain, e.humide, e.queue);
            sortir!(
                *flux,
                o.son,
                o.signal,
                o.force,
                o.retrait,
                o.graine,
                o.generation
            );
        }
        sortir!(
            *flux,
            *j.surface,
            j.monde,
            j.longueur,
            j.tick,
            j.dernier_rebond
        );
        sortir!(
            *flux,
            j.stage,
            j.vies,
            j.termine,
            j.boss,
            j.sas_voyage,
            j.reste_capsule
        );
        let ph = son.phase_musicale();
        sortir!(
            *flux, ph.temps, ph.mesure, ph.basses, ph.audible, ph.couches
        );
        if *plateforme == Plateforme::Mac {
            let m = son.mesures_voyage();
            sortir!(*flux, m.ponts, m.caps, m.accents, m.gestes, m.morceaux);
            sortir!(*flux, son.impacts_directs());
            sortir!(*flux, mix.musique_prete(lecteur, 256));
            sortir!(*flux, mix.musique_prete(lecteur, 90000), mix.voix_prete());
            while let Some(t) = lecteur.lire_transition() {
                sortir!(
                    *flux,
                    t.demande,
                    t.echantillon,
                    t.depart,
                    t.arrivee,
                    t.mesure,
                    t.index,
                    t.longueur
                );
            }
            let (debut, fin, trames, demande, cible) = lecteur.journal();
            sortir!(
                *flux,
                debut,
                fin,
                trames,
                demande,
                cible,
                son.pertes_transitions_voyage()
            );
        }
    }

    // --- Sortie hors périphérique ------------------------------------------
    /// Un bloc : la sortie publie le bloc précédent puis mélange. Sans
    /// `libre`, le fil de synthèse reste en retard sur la sortie.
    fn bloc_retenu(&mut self, n: i32, libre: bool) {
        if libre {
            self.travailler();
        }
        self.releve();
        if self.publier {
            self.mix.publier_phase_jouee(self.marqueur);
        }
        self.tampon.clear();
        self.tampon.resize(2 * n as usize, 7.);
        // Fil de synthèse arrêté, la sortie réelle est fermée : seul le banc
        // mélange encore, et il peut alors rendre les derniers sons.
        comptable::EN_MELANGE.set(self.mix.en_marche());
        self.marqueur = self.mix.melanger(&mut self.lecteur, &mut self.tampon);
        comptable::EN_MELANGE.set(false);
        for x in &self.tampon {
            sortir!(self.flux, *x);
        }
        sortir!(self.flux, self.marqueur);
        self.blocs += 1;
        self.trames += n as usize;
        self.mix.retenir(true);
        self.releve();
    }
    fn bloc(&mut self, n: i32) {
        self.bloc_retenu(n, true);
    }
    fn blocs_de(&mut self, n: i32, fois: i32) {
        for _ in 0..fois {
            self.bloc(n);
        }
    }
    /// Un bloc sans relevé : le journal n'est pas vidé entre les mélanges.
    fn bloc_sans_releve(&mut self, n: i32) {
        self.travailler();
        if self.publier {
            self.mix.publier_phase_jouee(self.marqueur);
        }
        self.tampon.clear();
        self.tampon.resize(2 * n as usize, 7.);
        comptable::EN_MELANGE.set(self.mix.en_marche());
        self.marqueur = self.mix.melanger(&mut self.lecteur, &mut self.tampon);
        comptable::EN_MELANGE.set(false);
        for x in &self.tampon {
            sortir!(self.flux, *x);
        }
        sortir!(self.flux, self.marqueur);
        self.blocs += 1;
        self.trames += n as usize;
        self.mix.retenir(true);
    }
    fn allumer(&mut self) {
        self.mix.retenir(false);
        self.son.demarrer(&mut self.lecteur);
        self.mix.attendre_repos();
        self.mix.retenir(true);
        self.releve();
    }
    fn eteindre(&mut self) {
        self.mix.retenir(false);
        self.mix.attendre_repos();
        self.son.arreter();
        self.releve();
    }
    fn regler(&mut self, effets: f32, musique: f32) {
        self.son.volumes(effets, musique);
        self.releve();
    }
    fn synthe(&mut self, effets: f32, musique: f32) {
        self.son.reglages(&Reglages {
            effets,
            musique,
            ..Reglages::default()
        });
    }
    fn filtre(&mut self, dose: f32, capsule: usize, ganja: bool, confort: bool) {
        let capsule = GenreBonus::TOUS[capsule].0;
        self.son
            .filtre_bonus(dose, capsule, variante(ganja), confort);
    }
    fn filtre_nul(&mut self) {
        self.son
            .filtre_bonus(0., GenreBonus::Brouillard, Variante::Classique, false);
    }
    fn jingle(&mut self) {
        let genre = self.entier(7) as u8;
        self.son.interface(genre);
    }
    fn passages(&mut self, p: &Partie, temps: &[f32]) {
        for t in temps {
            sortir!(self.flux, passage_boss(p.section(), p.monde(), *t));
        }
    }

    // --- Le jeu ------------------------------------------------------------
    fn fenetre(&mut self, p: &mut Partie) {
        let (largeur, hauteur) = self.parmi(&FENETRES);
        p.fenetre(largeur, hauteur);
    }
    fn plan(&mut self, k: f32) -> V {
        let x = self.reel(-k, k);
        V::new(x.into(), self.reel(-k, k).into())
    }
    fn commander(&mut self, p: &Partie, j: &mut Joueur) -> Commandes {
        let e = p.etat();
        match j.style {
            0 => Commandes {
                lancer: e.ball_stuck,
                ..p.pilote()
            },
            1 => {
                let mut c = p.pilote();
                c.lancer = e.ball_stuck && self.sur(30);
                if self.sur(50) {
                    j.cible = self.plan(0.5);
                    if self.sur(2) {
                        j.cible = V::NUL;
                    }
                }
                if self.sur(90) {
                    j.turbo = !j.turbo;
                }
                c.x += j.cible.x as f32;
                c.y += j.cible.y as f32;
                c.turbo = j.turbo;
                c.avance |= j.turbo;
                c
            }
            _ => {
                let absolue = j.style == 2;
                if self.sur(25) {
                    j.cible = self.plan(if absolue { 1.1 } else { 1. });
                }
                if self.sur(60) {
                    j.avance = !j.avance;
                }
                if self.sur(80) {
                    j.turbo = !j.turbo;
                }
                Commandes {
                    absolue,
                    x: j.cible.x as f32,
                    y: j.cible.y as f32,
                    avance: j.avance,
                    turbo: j.turbo,
                    lancer: self.sur(if absolue { 12 } else { 20 }),
                    ..repos()
                }
            }
        }
    }
    /// Événements et contacts que la simulation n'émet pas, ou trop rarement :
    /// qualité de prise sans drapeau, secteur inconnu, matières écrites à la
    /// main.
    fn truquer(&mut self, p: &mut Partie) {
        let n = self.entier(3);
        for _ in 0..n {
            let genre = self.entier(13) as u8;
            let x = self.reel(-1., 1.);
            let y = self.reel(-1., 1.);
            let combo = self.parmi(&SERIES);
            let aux = self.entier(4);
            p.ajouter_evenement(Evenement {
                genre,
                ball: [x.into(), y.into()],
                depth: 0.,
                strength: 0.,
                combo,
                aux,
                clutch: self.sur(4),
            });
        }
        if self.sur(2) {
            let genres = [
                GenreContact::Porte,
                GenreContact::Obstacle,
                GenreContact::Casse,
            ];
            let genre = self.parmi(&genres);
            let matiere = self.parmi(&MATIERES);
            let secteur = self.entier(60) - 5;
            let longueur = self.reel(100., 15000.);
            let ouverture = self.reel(-0.2, 1.2);
            p.ajouter_contact(ContactVisuel {
                genre,
                bille: V::NUL,
                profondeur: 0.,
                surface: 0.,
                origine: Origine {
                    matiere: matiere.into(),
                    secteur,
                    longueur,
                    ouverture,
                    electrique: self.sur(3),
                    indice: -1,
                },
            });
        }
    }
    fn sortie(&mut self, r: &mut Regie, t: i32) {
        let taille = match r.cadence {
            0 => return self.bloc(400),
            1 => 256,
            2 => 480,
            3 => {
                if t % 64 == 63 {
                    self.bloc(512);
                }
                return;
            }
            4 => {
                let n = self.parmi(&TAILLES);
                return self.bloc(n);
            }
            _ => return,
        };
        r.dette += 400;
        while r.dette >= taille {
            self.bloc(taille);
            r.dette -= taille;
        }
    }
    fn musique_jeu(&mut self, p: &Partie) {
        let e = p.etat();
        let en_vol = !p.perdu() && !p.victoire();
        let atelier = if en_vol {
            p.section().theme.atelier_musical
        } else {
            -1
        };
        if atelier >= 0 {
            self.son.infini(atelier);
        } else {
            self.son.voyage(
                p.arcade() && (en_vol || p.victoire()),
                p.cibles_arcade(),
                p.chapitre(e.stage),
                p.victoire(),
                p.boost() > 0.38,
                e.pierce_time > 0.,
                p.polarite(),
            );
        }
    }
    fn tour(&mut self, p: &mut Partie, j: &mut Joueur, r: &mut Regie, t: i32) {
        let c = self.commander(p, j);
        p.pas(&c);
        if r.truque && self.sur(40) {
            self.truquer(p);
        }
        let vies = p.etat().lives;
        let boost = c.turbo && p.boost() > 0.02;
        let cibles = if p.arcade() { p.cibles_arcade() } else { -1 };
        if r.avant {
            self.son.ambiance(true, boost, vies, cibles);
        }
        self.son.pas(p, boost, r.reactif);
        let fini = p.victoire() || p.perdu();
        if !r.avant {
            self.son.ambiance(!fini, boost, vies, cibles);
        }
        if self.sur(160) {
            r.capsule = self.entier(16) as usize;
            r.dose = self.parmi(&DOSES);
            r.ganja = self.sur(3);
            r.confort = self.sur(7);
        }
        self.filtre(
            if fini { 0. } else { r.dose },
            r.capsule,
            r.ganja,
            r.confort,
        );
        // Retour au menu, puis la partie reprend.
        if r.menus && self.sur(300) {
            self.son.voyage(false, 0, 0, false, false, false, 0);
        }
        self.musique_jeu(p);
        if r.menus && self.sur(400) {
            self.jingle();
        }
        if r.menus && self.sur(900) {
            let a = self.parmi(&NIVEAUX);
            let b = self.parmi(&NIVEAUX);
            self.son.volumes(a, b);
            if self.sur(2) {
                self.synthe(a, b);
            }
        }
        if t % r.libre == 0 {
            self.travailler();
        }
        self.releve();
        self.sortie(r, t);
    }
    fn jouer(&mut self, p: &mut Partie, r: &mut Regie, style: i32, n: i32) {
        let mut j = Joueur {
            style,
            cible: V::NUL,
            turbo: false,
            avance: true,
        };
        for t in 0..n {
            self.tour(p, &mut j, r, t);
            if r.soutien && p.etat().lives < 3 {
                p.etat_mut().lives = 5;
            }
            if self.sur(3000) {
                self.fenetre(p);
            }
            if p.perdu() || p.victoire() {
                // Le pas suivant d'une partie finie ne joue rien, puis la
                // reprise.
                self.tour(p, &mut j, r, t);
                if self.sur(2) {
                    self.son.lancer();
                }
                p.rejouer();
            }
        }
    }
    fn regie(&mut self, cadence: i32) -> Regie {
        let libre = self.parmi(&LIBERTES);
        let reactif = !self.sur(6);
        let avant = self.sur(2);
        let soutien = !self.sur(3);
        Regie {
            cadence,
            libre,
            dette: 0,
            capsule: 5,
            dose: 0.,
            ganja: false,
            confort: false,
            reactif,
            avant,
            soutien,
            menus: true,
            truque: self.sur(3),
        }
    }
    fn approcher_raccord(&mut self, p: &mut Partie, a: f32, b: f32) {
        let reste = f64::from(p.section().longueur) - f64::from(self.reel(a, b));
        p.etat_mut().travel = if 0. < reste { reste } else { 0. };
    }

    // --- Scénarios -----------------------------------------------------------
    /// Le mixeur sans partie : silence, voix, jingles, volumes, fond et arrêts.
    fn socle(&mut self, n: i32) {
        // Avant tout démarrage : rien n'est envoyé, le mélange reste possible.
        self.releve();
        self.son.lancer();
        self.son.interface(signal::CLIC);
        self.bloc(256);
        self.regler(1., 0.);
        self.allumer();
        self.bloc(256);
        self.son.lancer();
        self.blocs_de(400, 12);
        for k in 0..7 {
            self.son.interface(k);
            self.blocs_de(480, if k == 1 { 260 } else { 40 });
        }
        // Coupure des effets : la voix en cours est purgée.
        self.son.lancer();
        self.bloc(256);
        self.regler(0., 0.);
        self.bloc(256);
        self.regler(1., 0.);
        self.bloc(256);
        // Musique seule, puis les deux.
        self.regler(0., 1.);
        self.blocs_de(256, 400);
        self.regler(0.7, 0.55);
        for k in 0..20 * n {
            let arcade = if k % 5 == 0 { k % 9 - 1 } else { -1 };
            self.son.ambiance(k % 3 != 0, k % 2 != 0, k % 7, arcade);
            if self.sur(3) {
                self.son.lancer();
            }
            if self.sur(4) {
                self.jingle();
            }
            self.releve();
            let b = self.parmi(&TAILLES);
            let fois = 1 + self.entier(40);
            self.blocs_de(b, fois);
        }
        // Le synthé règle aussi le volume : les sons fabriqués ensuite le
        // reçoivent deux fois, les mesures déjà prêtes gardent l'ancien.
        for (effets, musique) in [(0.5, 0.5), (1.5, -0.5), (0., 0.), (0.3, 1.), (1., 1.)] {
            self.synthe(effets, musique);
            self.son.lancer();
            self.son.interface(signal::VALIDER);
            self.blocs_de(400, 250);
        }
        self.regler(0., 0.);
        self.blocs_de(256, 3);
        self.eteindre();
        // Après l'arrêt : ordres refusés, mélange possible, reprise propre.
        self.son.lancer();
        self.bloc(256);
        self.son.arreter();
        self.regler(1., 1.);
        self.allumer();
        self.son.demarrer(&mut self.lecteur);
        self.son.interface(signal::CLIC);
        self.blocs_de(512, 30);
        self.eteindre();
    }
    /// Tous les caps du Voyage et de l'Infini, leurs ponts et les trois
    /// partitions.
    fn caps(&mut self, n: i32) {
        self.regler(0.6, 1.);
        self.allumer();
        for k in 0..24 + 12 * n {
            let genre = if k < 23 { k % 3 } else { self.entier(3) };
            if genre == 0 {
                let atelier = if k < 23 {
                    k / 3 - 1
                } else {
                    self.entier(9) - 2
                };
                self.son.infini(atelier);
            } else {
                let cibles = self.entier(9) - 1;
                let etape = self.entier(8);
                let arrivee = self.sur(9);
                let inverse = self.sur(2);
                let actif = !self.sur(8);
                let boost = self.sur(2);
                let polarite = self.entier(3) - 1;
                self.son
                    .voyage(actif, cibles, etape, arrivee, boost, inverse, polarite);
            }
            let en_jeu = !self.sur(5);
            let boost = self.sur(2);
            let vies = self.entier(6);
            let arcade = if self.sur(2) { self.entier(8) } else { -1 };
            self.son.ambiance(en_jeu, boost, vies, arcade);
            self.releve();
            // Une mesure environ, en blocs inégaux.
            let mut reste = 70000 + self.entier(30000);
            while reste > 0 {
                let b = 1 + self.entier(4000);
                self.bloc(b);
                reste -= b;
            }
        }
        // La sortie rattrape la synthèse : la mesure suivante manque, puis
        // toutes.
        self.travailler();
        for _ in 0..9 {
            self.bloc_retenu(30000, false);
        }
        self.bloc(260000);
        self.blocs_de(400, 30);
        self.eteindre();
    }
    /// Les seize capsules, les deux variantes, le confort et les doses.
    fn filtres(&mut self, n: i32) {
        self.regler(0.7, 0.55);
        self.allumer();
        let doses = [-1., 0., 0.00001, 0.2, 0.45, 0.9, f32::NAN, f32::INFINITY];
        for capsule in 0..16 {
            for ganja in [false, true] {
                for confort in [false, true] {
                    for dose in doses {
                        self.filtre(dose, capsule, ganja, confort);
                        sortir!(self.flux, self.son.releve().filtre);
                    }
                }
            }
        }
        for k in 0..16 * (1 + n) {
            let capsule = if k < 32 { k % 16 } else { self.entier(16) };
            let ganja = k >= 16 && self.sur(2);
            let confort = k >= 32 && self.sur(5);
            let dose = if k < 16 { 0.4 } else { self.parmi(&DOSES) };
            self.filtre(dose, capsule as usize, ganja, confort);
            // Un cap sur deux tours : le filtre et le Dub portent aussi
            // l'accompagnement.
            self.son.infini(k % 8 - 1);
            if self.sur(2) {
                self.son.lancer();
            }
            if self.sur(3) {
                self.jingle();
            }
            self.releve();
            let fois = 60 + self.entier(60);
            self.blocs_de(400, fois);
            if self.sur(6) {
                self.filtre_nul();
                self.blocs_de(256, 8);
            }
        }
        // Musique coupée : le filtre reste pour les effets, puis plus rien.
        self.regler(0.7, 0.);
        self.filtre(0.4, 6, false, false);
        self.son.lancer();
        self.blocs_de(400, 40);
        self.regler(0., 0.);
        self.blocs_de(400, 8);
        self.eteindre();
    }
    fn campagne(&mut self, k: i32, cadence: i32, duree: i32) {
        let mut r = self.regie(cadence);
        let ferro = self.sur(2);
        let mut p = self.partie(ferro);
        self.fenetre(&mut p);
        let modes = [
            Mode::EPISODE_1,
            Mode::EPISODE_2,
            Mode::EPISODE_3,
            Mode::DEFI,
        ];
        let stage = match k {
            0 => 0,
            1 => 49,
            _ => self.entier(50),
        };
        let difficulte = self.entier(5) - 1;
        sortir!(
            self.flux,
            p.demarrer(modes[k as usize % 4], stage, difficulte)
        );
        self.son.lancer();
        let style = self.entier(4);
        self.jouer(&mut p, &mut r, style, duree);
    }
    fn arcade(&mut self, k: i32, cadence: i32, duree: i32) {
        let mut r = self.regie(cadence);
        let mut p = self.partie(true);
        self.fenetre(&mut p);
        sortir!(self.flux, p.demarrer_arcade());
        // Six cibles tombées : le sas s'ouvre, puis reste ouvert.
        let tombees = [6, 0, 5][k as usize % 3];
        for i in 0..tombees {
            p.casser(i, false);
            p.vider_vies(i);
        }
        if k % 3 == 1 {
            p.etat_mut().pierce_time = 60.;
        }
        if k % 3 != 0 {
            return self.jouer(&mut p, &mut r, k % 2, duree);
        }
        // Le sas ouvert, la démonstration prend la main puis la rend :
        // l'ouverture n'est pas rejouée.
        (r.soutien, r.reactif) = (true, true);
        self.jouer(&mut p, &mut r, k % 2, duree / 2);
        r.reactif = false;
        self.jouer(&mut p, &mut r, k % 2, 20);
        r.reactif = true;
        self.jouer(&mut p, &mut r, k % 2, duree / 2);
    }
    fn trajet_voyage(&mut self, k: i32, cadence: i32, duree: i32) {
        let mut r = self.regie(cadence);
        let ferro = self.sur(2);
        let mut p = self.partie(ferro);
        self.fenetre(&mut p);
        if k % 2 == 0 {
            sortir!(self.flux, p.demarrer_voyage(k / 2 % 7, k % 3 - 1));
        } else {
            let rep = Reprise {
                section: self.entier(160),
                polarite: self.entier(3) - 1,
                score: self.entier(100000),
                vies: 1 + self.entier(9),
                tick: self.entier(100000).into(),
                bouclier: self.sur(2),
                bareme: 1 + self.entier(2),
            };
            sortir!(self.flux, p.reprendre_voyage(&rep));
        }
        let style = self.entier(4);
        self.jouer(&mut p, &mut r, style, duree / 2);
        self.passages(&p, &[0., 2.5]);
        // Le raccord avec la section suivante.
        self.approcher_raccord(&mut p, 20., 900.);
        let style = i32::from(self.sur(3));
        self.jouer(&mut p, &mut r, style, duree / 2);
    }
    fn rencontre(&mut self, k: i32, cadence: i32, duree: i32) {
        let mut r = self.regie(cadence);
        let mut p = self.partie(true);
        self.fenetre(&mut p);
        // Une fois sur deux, entrer dans la rencontre par la section d'avant.
        let avant = k % 2 == 1;
        let mut rep = Reprise {
            section: 53 * (k % 3) + 52 - i32::from(avant),
            bareme: 2,
            ..Reprise::default()
        };
        // Moins de vies qu'à la partie d'avant : rien ne se fêle au premier
        // pas.
        if k % 3 == 2 {
            rep.vies = 2;
        }
        sortir!(self.flux, p.reprendre_voyage(&rep));
        if avant {
            self.jouer(&mut p, &mut r, 0, 200);
            self.approcher_raccord(&mut p, 20., 300.);
            self.jouer(&mut p, &mut r, 0, 400);
        }
        // Toutes les cibles sauf parfois une, pour voir le sas s'ouvrir.
        let garde = self.entier(6) as usize;
        for i in (0..p.section().obstacles.len()).filter(|i| *i != garde) {
            p.vider_vies(i);
            p.casser(i, false);
        }
        let style = i32::from(self.sur(2));
        self.jouer(&mut p, &mut r, style, duree / 2);
        self.passages(&p, &[0., 1.5, 7., 33.3, -2.]);
        // La sortie se rouvre en pleine rencontre : le duel n'est pas rejoué.
        if k % 4 < 2 {
            self.eteindre();
            self.allumer();
        }
        self.jouer(&mut p, &mut r, style, duree / 2);
    }
    fn sans_fin(&mut self, k: i32, cadence: i32, duree: i32) {
        let mut r = self.regie(cadence);
        let ferro = self.sur(2);
        let mut p = self.partie(ferro);
        self.fenetre(&mut p);
        let g = self.tirer();
        let difficulte = self.entier(4);
        let mut premiere = self.entier(200);
        sortir!(self.flux, p.demarrer_infini(g, premiere, difficulte));
        // Une fois sur deux, partir d'une Salle des relais (atelier 3).
        if k % 2 == 0 {
            while p.section().theme.atelier_musical != 3 && premiere < 4000 {
                premiere += 1;
                p.demarrer_infini(g, premiere, difficulte);
            }
        }
        sortir!(self.flux, premiere, p.section().theme.atelier_musical);
        p.croisiere_rapide(self.sur(2));
        if self.atelier() && k % 5 == 4 {
            self.son.transmission_relais(false);
        }
        // Une capsule dès le premier pas : la phrase des relais part sans
        // passage.
        if k % 4 == 0 {
            let c = p.pilote();
            p.pas(&c);
            p.ajouter_evenement(Evenement {
                genre: ricochey::simulation::genre::BONUS,
                ball: [0.; 2],
                depth: 0.,
                strength: 0.,
                combo: 0,
                aux: 0,
                clutch: false,
            });
            self.son.pas(&p, false, true);
            self.releve();
        }
        let style = self.entier(4);
        self.jouer(&mut p, &mut r, style, duree);
        if self.atelier() {
            self.son.transmission_relais(true);
        }
    }
    /// Les quatre couches, hors du mixeur : tous les masques, mesures et grilles.
    fn couches(&mut self, _n: i32) {
        const ACCORDS: [[f32; 4]; 3] = [
            [220., 261.63, 329.63, 246.94],
            [440., 523.25, 659.25, 493.88],
            [110., 164.81, 220., 329.63],
        ];
        for longueur in [16, 100, 49529, 82286, 1000] {
            for mesure in -2..4 {
                let accord = &ACCORDS[((mesure + 2) % 3) as usize];
                for q in 0..16 {
                    let index = (q as u64 * (longueur as u64 - 1) / 15) as i32;
                    let grille = ricochey_subdivision(index, longueur);
                    for masque in 0..16u32 {
                        let v =
                            couches_voyage::jouer(masque, mesure, index, longueur, grille, accord);
                        sortir!(self.flux, v.gauche, v.droite);
                    }
                }
            }
        }
        for g in [
            Grille {
                index: 0,
                local: 0,
                longueur: 100,
            },
            Grille {
                index: 1,
                local: 10,
                longueur: 100,
            },
            Grille {
                index: 15,
                local: 99,
                longueur: 100,
            },
            Grille {
                index: 8,
                local: 0,
                longueur: 100,
            },
            Grille {
                index: 7,
                local: 50,
                longueur: 100,
            },
        ] {
            for mesure in -1..3 {
                for masque in 0..16u32 {
                    let v =
                        couches_voyage::jouer(masque, mesure, g.index, g.longueur, g, &ACCORDS[0]);
                    sortir!(self.flux, v.gauche, v.droite);
                }
            }
        }
    }
    /// Pulsation sur des suites de phases, y compris hors du domaine du jeu.
    fn pulsation(&mut self, _n: i32) {
        let mut p = Pulsation::default();
        for basses in [0., 0.2, 0.5, 1., 2., -0.5, f32::NAN, f32::INFINITY] {
            for couches in [0, 1, 2, 3, 4, 8, 15, 16] {
                for dt in [
                    -0.1,
                    0.,
                    0.001,
                    0.016,
                    1. / 30.,
                    0.1,
                    1.,
                    f32::INFINITY,
                    -f32::INFINITY,
                    f32::NAN,
                ] {
                    for audible in [false, true] {
                        for actif in [false, true] {
                            let v = p.suivre(
                                &PhaseMusicale {
                                    temps: 0.,
                                    mesure: 0.,
                                    basses,
                                    audible,
                                    couches,
                                },
                                dt,
                                actif,
                            );
                            sortir!(self.flux, v[0], v[1], v[2], v[3]);
                        }
                    }
                }
            }
        }
        for k in 0..40 {
            let v = p.suivre(
                &PhaseMusicale {
                    temps: 0.,
                    mesure: 0.,
                    basses: 0.5 + k as f32 / 40.,
                    audible: true,
                    couches: 1 << (k % 4),
                },
                0.016,
                true,
            );
            sortir!(self.flux, v[0], v[1], v[2], v[3]);
        }
    }
    /// Demande des couches : un pas de voyage long, puis infini et voyage.
    fn demande(&mut self, n: i32) {
        self.regler(0.8, 0.6);
        self.allumer();
        for k in 0..2 + n {
            let ferro = self.sur(2);
            let mut p = self.partie(ferro);
            self.fenetre(&mut p);
            sortir!(self.flux, p.demarrer_voyage(k % 7, k % 3 - 1));
            let mut j = Joueur {
                style: self.entier(4),
                cible: V::NUL,
                turbo: false,
                avance: true,
            };
            let mut r = self.regie(k % 3);
            for t in 0..20 {
                self.tour(&mut p, &mut j, &mut r, t);
            }
            {
                let c = p.pilote();
                p.pas(&c);
                let boost = c.turbo && p.boost() > 0.02;
                self.son.pas(&p, boost, true);
            }
            self.releve();
            self.son.infini(2);
            self.releve();
            self.blocs_de(400, 4);
            self.son.voyage(false, 0, 0, false, false, false, 0);
            self.releve();
            self.blocs_de(400, 4);
            {
                let c = p.pilote();
                p.pas(&c);
                let boost = c.turbo && p.boost() > 0.02;
                self.son.pas(&p, boost, true);
            }
            self.releve();
            self.son.voyage(true, 1, 1, false, true, false, 0);
            self.releve();
            self.blocs_de(400, 4);
        }
        self.eteindre();
    }
    /// Journal plein : plus de 128 transitions sans relevé, pertes comptées.
    /// Un bloc de 12000 trames traverse toujours une croche.
    fn journal_plein(&mut self, _n: i32) {
        self.regler(0.8, 0.6);
        self.allumer();
        let ferro = self.sur(2);
        let mut p = self.partie(ferro);
        self.fenetre(&mut p);
        sortir!(self.flux, p.demarrer_voyage(0, 0));
        let mut j = Joueur {
            style: self.entier(4),
            cible: V::NUL,
            turbo: false,
            avance: true,
        };
        let mut r = self.regie(0);
        for t in 0..20 {
            self.tour(&mut p, &mut j, &mut r, t);
        }
        for _ in 0..90 {
            if p.perdu() || p.victoire() {
                p.rejouer();
            }
            {
                let c = p.pilote();
                p.pas(&c);
                let boost = c.turbo && p.boost() > 0.02;
                self.son.pas(&p, boost, true);
            }
            self.bloc_sans_releve(12000);
            self.son.infini(2);
            self.bloc_sans_releve(400);
        }
        self.releve();
        self.eteindre();
    }
    /// Un pas de voyage long, puis assez de blocs pour traverser une croche :
    /// les couches sont jouées à la fin, sans dépendre du tirage.
    fn segment_couches(&mut self, debut: i32) {
        let ferro = self.sur(2);
        let mut p = self.partie(ferro);
        self.fenetre(&mut p);
        sortir!(self.flux, p.demarrer_voyage(debut % 7, debut % 3 - 1));
        let mut j = Joueur {
            style: self.entier(4),
            cible: V::NUL,
            turbo: false,
            avance: true,
        };
        let mut r = self.regie(debut % 3);
        for t in 0..20 {
            self.tour(&mut p, &mut j, &mut r, t);
        }
        {
            let c = p.pilote();
            p.pas(&c);
            let boost = c.turbo && p.boost() > 0.02;
            self.son.pas(&p, boost, true);
        }
        self.releve();
        self.blocs_de(400, 60);
        self.releve();
    }
    /// Voyage long au mixeur : transitions à la croche, journal et blocs inégaux.
    /// Les segments forcés mettent le Dub et les couches ensemble, basculent
    /// le journal puis redémarrent sans condition : ni le tirage ni la phase
    /// de la mesure ne décident.
    fn transitions(&mut self, n: i32) {
        self.regler(0.8, 0.6);
        self.allumer();
        for k in 0..2 + n {
            self.trajet_voyage(k, k % 3, 400);
            self.arcade(k, k % 3, 400);
            self.rencontre(k, k % 3, 300);
            self.segment_couches(k);
            if self.atelier() {
                self.son.couches_voyage(false);
                self.blocs_de(400, 6);
                self.son.couches_voyage(true);
            }
            self.segment_couches(k + 1);
            self.son
                .filtre_bonus(0.45, GenreBonus::Ganja, Variante::Ganja, false);
            self.releve();
            self.blocs_de(400, 60);
            self.releve();
            self.eteindre();
            self.allumer();
            self.blocs_de(400, 4);
        }
        self.eteindre();
    }
    /// Des parties entières au rythme de la sortie : un pas, 400 trames.
    fn parties(&mut self, n: i32) {
        self.regler(0.7, 0.55);
        self.allumer();
        for k in 0..2 + n {
            let cadence = k % 3;
            self.campagne(k, cadence, 700);
            self.arcade(k, cadence, 900);
            self.trajet_voyage(k, cadence, 700);
            self.rencontre(k, cadence, 500);
            self.sans_fin(k, cadence, 700);
            if self.sur(3) {
                self.eteindre();
                self.allumer();
            }
        }
        self.eteindre();
    }
    /// Les mêmes parties bien plus vite que la sortie : voix saturées, file
    /// pleine, rejeux et défaites. Le relevé de la file et des voix fait la
    /// preuve.
    fn reactions(&mut self, n: i32) {
        self.regler(1., 0.5);
        self.allumer();
        for k in 0..4 + 4 * n {
            let cadence = [3, 5, 4, 3][k as usize % 4];
            self.campagne(k, cadence, 2500);
            self.arcade(k, cadence, 3000);
            self.trajet_voyage(k, cadence, 2400);
            self.rencontre(k, cadence, 1500);
            self.sans_fin(k, cadence, 2500);
            // Effets coupés puis rendus : rien n'est envoyé entre-temps.
            if k % 4 == 1 {
                self.regler(0., 0.5);
            }
            if k % 4 == 2 {
                self.regler(1., 0.5);
            }
        }
        self.eteindre();
        // Sortie fermée : le jeu continue, rien n'est envoyé.
        self.arcade(1, 5, 600);
        self.rencontre(2, 5, 300);
    }
    /// Les trois partitions et les tables de l'horloge, hors du mixeur.
    fn partitions(&mut self, n: i32) {
        for c in 0..32 {
            let m = Morceau::du_cap(c);
            let piste = m.piste().map_or(-1, |p| p as i32);
            sortir!(self.flux, m as i32, piste, m.bit());
        }
        for a in -3..9 {
            sortir!(self.flux, intention_infini(a));
        }
        sortir!(self.flux, masque_infini());
        for u in 0..4096u32 {
            let hasard = self.tirer() as u32;
            sortir!(
                self.flux,
                grain(u),
                grain(hasard),
                grain(0u32.wrapping_sub(u))
            );
        }
        for _ in 0..4096 {
            let x = self.reel(-0.2, 1.2);
            let relache = self.parmi(&[2.1, 2.5, 3.8, 4., 0., -1.]);
            sortir!(self.flux, enveloppe(x, relache));
        }
        let morceaux = [
            Morceau::Fond,
            Morceau::Bande,
            Morceau::Cathode,
            Morceau::Orbite,
        ];
        for tour in 0..n {
            for morceau in morceaux {
                for mesure in [0, 1, 2, 3, 7, -1, 1 << 20, -6] {
                    for duree in [16, 17, 100, 49529, 82286] {
                        let mut accord = [0.; 4];
                        for (a, degre) in accord.iter_mut().zip(TONS) {
                            *a = if tour == 0 {
                                ton(mesure, degre, 540.)
                            } else {
                                self.reel(40., 2000.)
                            };
                        }
                        let hz = self.parmi(&[48000, 44100, 1]);
                        for i in 0..duree {
                            let [g, d] = synthese(morceau, mesure, i, duree, hz, &accord);
                            sortir!(self.flux, g, d);
                        }
                    }
                }
            }
        }
        // Hors de la grille : silence.
        let accord = [220., 261.63, 329.63, 246.94];
        for morceau in morceaux {
            for duree in [0, 15, 16, -4, 1000] {
                for hz in [48000, 0, -1] {
                    for i in [-1, 0, 7, 15, 16, 999, 1000, 1005] {
                        let [g, d] = synthese(morceau, 3, i, duree, hz, &accord);
                        sortir!(self.flux, g, d);
                    }
                }
            }
        }
    }
    /// Hors du domaine du jeu : volumes et doses sans borne, marqueurs
    /// quelconques.
    fn limites(&mut self) {
        self.regler(1., 1.);
        self.allumer();
        self.blocs_de(400, 20);
        for m in [
            0,
            1 << 32,
            1 << 32 | 0x1234_5678,
            u64::MAX,
            0x80 << 40 | 1 << 32 | 0xffff,
            0xfe << 40,
        ] {
            self.mix.publier_phase_jouee(m);
            self.releve();
            self.regler(1., 0.);
            self.mix.publier_phase_jouee(m);
            self.releve();
            self.regler(1., 1.);
        }
        self.publier = false;
        self.blocs_de(400, 20);
        self.publier = true;
        for v in [-1., -0., 2., 0.5, f32::INFINITY, -f32::INFINITY] {
            self.regler(v, 0.5);
            self.son.lancer();
            self.blocs_de(256, 12);
            self.regler(0.5, v);
            self.blocs_de(256, 12);
        }
        self.regler(1., 1.);
        // Douze voix puis la défaite : seule la place réservée reste.
        for k in 0..30 {
            self.son.interface(4 + k % 3);
            if k % 4 == 0 {
                self.son.lancer();
            }
        }
        self.releve();
        self.travailler();
        self.releve();
        self.son.interface(signal::FIN_DE_PARTIE);
        self.son.interface(signal::MANCHE_FINIE);
        self.travailler();
        self.releve();
        self.blocs_de(480, 300);
        // Douze fins de manche à la fois : le limiteur travaille sur les deux
        // canaux.
        for _ in 0..12 {
            self.son.interface(signal::MANCHE_FINIE);
        }
        self.blocs_de(480, 120);
        // Volumes non finis, filtre au repos : le mirage laisse passer le sec.
        self.filtre_nul();
        self.blocs_de(400, 200);
        self.regler(f32::NAN, 0.5);
        self.son.lancer();
        self.blocs_de(400, 6);
        self.regler(0.5, f32::NAN);
        self.son.lancer();
        self.blocs_de(400, 6);
        self.regler(0.6, 0.6);
        self.blocs_de(400, 200);
        self.eteindre();
    }
    /// Ajouts de la relecture : un ordre périmé pris par le fil de synthèse,
    /// des jingles hors de l'énumération, des caps et des intensités sans
    /// borne, des volumes presque nuls, des blocs minuscules, une mesure par
    /// bloc, et des volumes non finis sous chaque filtre.
    fn bords(&mut self, n: i32) {
        self.regler(1., 1.);
        self.allumer();
        self.blocs_de(400, 10);
        // La purge passe quand le fil de synthèse a déjà pris l'ordre : la
        // génération change, la file n'est pas vidée.
        self.son.lancer();
        self.son.interface(signal::CLIC);
        self.releve();
        self.mix.perimer();
        self.son.lancer();
        self.releve();
        self.blocs_de(256, 20);
        for k in [7, 8, 100, 255] {
            self.son.interface(k);
            self.blocs_de(480, 30);
        }
        const EXTREMES: [i32; 16] = [
            i32::MIN,
            -2,
            -1,
            0,
            1,
            2,
            3,
            4,
            5,
            6,
            7,
            8,
            22,
            23,
            100,
            i32::MAX,
        ];
        for a in EXTREMES {
            self.son.infini(a);
            sortir!(self.flux, self.son.releve().cap);
            for b in EXTREMES {
                self.son.voyage(true, a, b, false, false, false, 0);
                sortir!(self.flux, self.son.releve().cap);
                self.son.voyage(true, a, b, false, true, true, b);
                sortir!(self.flux, self.son.releve().cap);
                self.son.voyage(true, b, a, true, false, false, a);
                sortir!(self.flux, self.son.releve().cap);
                self.son.voyage(false, a, b, true, true, true, a);
                sortir!(self.flux, self.son.releve().cap);
                self.son.ambiance(true, false, a, b);
                sortir!(self.flux, self.son.releve().intensite);
                self.son.ambiance(true, true, b, a);
                sortir!(self.flux, self.son.releve().intensite);
                self.son.ambiance(false, true, a, b);
                sortir!(self.flux, self.son.releve().intensite);
            }
        }
        // Volumes presque nuls : la musique est fabriquée, son gain s'annule
        // ou non au mélange.
        for v in [1e-45, 1e-30, 1e-9, 0.999_999_94] {
            self.regler(v, v);
            self.son.lancer();
            self.son.ambiance(true, false, 3, -1);
            self.son.infini(2);
            self.blocs_de(400, 30);
        }
        self.regler(0.8, 0.8);
        for _ in 0..2500 * n {
            if self.sur(200) {
                self.son.lancer();
            }
            if self.sur(300) {
                let a = self.entier(9) - 2;
                self.son.infini(a);
            }
            if self.sur(300) {
                let a = self.entier(4);
                let b = self.sur(2);
                self.son.ambiance(a != 0, b, a, -1);
            }
            let b = 1 + self.entier(96);
            self.bloc(b);
        }
        // Une mesure par bloc, puis la sortie en avance sur la synthèse.
        self.bloc(82286);
        self.bloc_retenu(1, false);
        self.bloc_retenu(82285, false);
        self.bloc_retenu(164_572, false);
        self.bloc(3);
        self.bloc(82287);
        // Volumes non finis sous chaque filtre : l'écho garde ses NaN 65 536
        // trames.
        for capsule in 0..16 {
            self.regler(0.8, 0.8);
            self.filtre(0.45, capsule, capsule % 2 != 0, false);
            self.son.lancer();
            self.blocs_de(400, 12);
            self.regler(f32::NAN, 0.8);
            self.son.lancer();
            self.blocs_de(400, 4);
            self.regler(0.8, 0.8);
            self.blocs_de(400, 12);
            // Toutes les mesures prêtes avant un volume de musique NaN, sans
            // quoi le fil de synthèse boucle sans jamais attendre.
            self.travailler();
            self.regler(0.8, f32::NAN);
            self.blocs_de(400, 4);
            self.regler(0.8, 0.8);
            self.blocs_de(400, 180);
        }
        self.filtre_nul();
        self.eteindre();
    }
}

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let [branche, flux, graine, taille, scenarios @ ..] = &args[..] else {
        panic!("usage : mixeur_c1 mac|win flux graine taille scénario…");
    };
    let origine = graine.parse().expect("graine");
    let k: i32 = taille.parse().expect("taille");
    assert!(ricochey::partie::essais::fixer_graines(
        0x0123_4567_89ab_cdef
    ));
    let sortie = File::create(flux).expect("ouverture du flux");
    let (son, lecteur) = Son::hors_sortie();
    let mut b = Banc {
        graine: origine,
        plateforme: match branche.as_str() {
            "mac" => Plateforme::Mac,
            "win" => Plateforme::Windows,
            _ => panic!("branche inconnue"),
        },
        flux: Flux {
            sortie: BufWriter::with_capacity(1 << 20, sortie),
            taille: 0,
        },
        mix: Arc::clone(son.mixeur()),
        son,
        lecteur,
        voix_vues: [false; 13],
        mesures_vues: [false; 3],
        tampon: Vec::new(),
        marqueur: 0,
        publier: true,
        blocs: 0,
        trames: 0,
    };
    for nom in scenarios {
        b.graine = origine;
        match nom.as_str() {
            "socle" => b.socle(k),
            "caps" => b.caps(k),
            "filtres" => b.filtres(k),
            "parties" => b.parties(k),
            "reactions" => b.reactions(k),
            "limites" => b.limites(),
            "partitions" => b.partitions(k),
            "bords" => b.bords(k),
            "couches" => b.couches(k),
            "pulsation" => b.pulsation(k),
            "transitions" => b.transitions(k),
            "demande" => b.demande(k),
            "journal_plein" => b.journal_plein(k),
            _ => panic!("scénario inconnu : {nom}"),
        }
    }
    b.flux.flush().expect("fin du flux");
    let mouvements = comptable::MOUVEMENTS.load(Relaxed);
    assert_eq!(mouvements, 0, "le mélange a réservé ou rendu de la mémoire");
    eprint!(
        "{} blocs, {} trames, {} octets",
        b.blocs, b.trames, b.flux.taille
    );
}
