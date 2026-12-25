//! Son de la démo de 90 secondes, côté Rust de `controles/demo90-son.cpp`.
//! Lancer `controles/comparer-fin-rico-demo90.sh`.
use ricochey::infini::Plateforme;
use ricochey::partie::Partie;
use ricochey::simulation::{Evenement, genre};
use ricochey::son::{Lecteur, Mixeur, Son};
use ricochey::sortie::Source;
use ricochey::types::V;
use std::fs::File;
use std::io::{BufWriter, Write};
use std::sync::Arc;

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
macro_rules! sortir {
    ($f:expr, $($x:expr),+ $(,)?) => {{
        $(
            Valeur::ecrire(&$x, $f).expect("écriture du flux");
        )+
    }};
}
fn empreinte(pcm: &[i16]) -> u32 {
    pcm.iter().fold(2_166_136_261, |h: u32, x| {
        (h ^ u32::from(*x as u16)).wrapping_mul(16_777_619)
    })
}
struct Banc {
    graine: u64,
    plateforme: Plateforme,
    sortie: BufWriter<File>,
    son: Son,
    mix: Arc<Mixeur>,
    lecteur: Lecteur,
    voix_vues: [bool; 13],
    mesures_vues: [bool; 3],
    tampon: Vec<f32>,
    marqueur: u64,
}
impl Banc {
    fn tirer(&mut self) -> u64 {
        self.graine = self.graine.wrapping_add(0x9e37_79b9_7f4a_7c15);
        let mut z = self.graine;
        z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb);
        z ^ (z >> 31)
    }
    fn reel(&mut self, a: f32, b: f32) -> f32 {
        a + (b - a) * ((self.tirer() >> 40) as f32 / 16777216.)
    }
    fn travailler(&mut self) {
        self.mix.retenir(false);
        self.mix.attendre_repos();
        self.mix.retenir(true);
    }
    fn releve(&mut self) {
        let Self {
            sortie,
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
            sortie,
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
            sortir!(sortie, t.is_some());
            if let Some(t) = t {
                if !*vue {
                    sortir!(
                        sortie,
                        t.pcm.len(),
                        t.canaux,
                        t.pas,
                        t.generation,
                        empreinte(t.pcm)
                    );
                }
                sortir!(sortie, t.position, t.retrait);
            }
            *vue = t.is_some();
        }
        for (t, vue) in s.mesures.iter().zip(mesures_vues) {
            sortir!(sortie, t.is_some());
            if let Some(t) = t {
                if !*vue {
                    sortir!(sortie, t.pcm.len(), empreinte(t.pcm));
                    for p in t.partitions {
                        sortir!(sortie, p.len(), empreinte(p));
                    }
                }
                sortir!(sortie, t.position);
            }
            *vue = t.is_some();
        }
        sortir!(
            sortie,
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
            sortir!(sortie, a);
        }
        sortir!(sortie, s.dub.0, s.dub.1, s.dub.2, s.couches_jouees);
        let ordres = mix.ordres();
        sortir!(sortie, ordres.len());
        for o in ordres {
            let e = o.espace;
            sortir!(
                sortie,
                o.effet,
                e.proche,
                e.lointain,
                e.humide,
                e.queue,
                o.son,
                o.signal,
                o.spatial,
                o.pan,
                o.vitesse,
                o.force,
                o.retrait,
                o.graine,
                o.generation
            );
        }
        sortir!(
            sortie,
            *j.surface,
            j.monde,
            j.longueur,
            j.tick,
            j.dernier_rebond,
            j.stage,
            j.vies,
            j.termine,
            j.boss,
            j.sas_voyage,
            j.reste_capsule
        );
        let ph = son.phase_musicale();
        sortir!(
            sortie, ph.temps, ph.mesure, ph.basses, ph.audible, ph.couches
        );
        if *plateforme == Plateforme::Mac {
            let m = son.mesures_voyage();
            sortir!(
                sortie,
                m.ponts,
                m.caps,
                m.accents,
                m.gestes,
                m.morceaux,
                son.impacts_directs(),
                son.passages_spatiaux(),
                mix.musique_prete(lecteur, 256),
                mix.voix_prete()
            );
            while let Some(t) = lecteur.lire_transition() {
                sortir!(
                    sortie,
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
                sortie,
                debut,
                fin,
                trames,
                demande,
                cible,
                son.pertes_transitions_voyage()
            );
        }
    }
    fn bloc(&mut self, n: i32) {
        self.travailler();
        self.releve();
        self.mix.publier_phase_jouee(self.marqueur);
        self.tampon.clear();
        self.tampon.resize(2 * n as usize, 7.);
        self.marqueur = self.mix.melanger(&mut self.lecteur, &mut self.tampon);
        for x in &self.tampon {
            sortir!(&mut self.sortie, *x);
        }
        sortir!(&mut self.sortie, self.marqueur);
        self.mix.retenir(true);
        self.releve();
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
}
fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() < 6 {
        eprintln!("usage: {} branche flux graine taille scenario", args[0]);
        std::process::exit(2);
    }
    let plateforme = match args[1].as_str() {
        "mac" => Plateforme::Mac,
        "win" => Plateforme::Windows,
        _ => {
            eprintln!("branche inconnue: {}", args[1]);
            std::process::exit(2);
        }
    };
    if args[5] != "son" {
        eprintln!("scénario inconnu: {}", args[5]);
        std::process::exit(2);
    }
    let sortie = File::create(&args[2]).expect("flux");
    let (son, lecteur) = Son::hors_sortie();
    let mix = Arc::clone(son.mixeur());
    let mut banc = Banc {
        graine: args[3].parse().expect("graine"),
        plateforme,
        sortie: BufWriter::new(sortie),
        son,
        mix,
        lecteur,
        voix_vues: [false; 13],
        mesures_vues: [false; 3],
        tampon: Vec::new(),
        marqueur: 0,
    };
    banc.allumer();
    let mut p = Partie::new(true, plateforme);
    sortir!(
        &mut banc.sortie,
        p.demarrer_presentation90(1, false),
        p.presentation90()
    );
    p.fenetre(1280., 720.);
    for t in 0..600 {
        let c = p.pilote_presentation90();
        p.pas(&c);
        if t % 100 == 99 {
            p.ajouter_evenement(Evenement {
                genre: genre::PASSAGE,
                ball: [banc.reel(-1., 1.).into(), banc.reel(-1., 1.).into()],
                depth: 0.,
                strength: 0.,
                combo: 5,
                aux: 0,
                clutch: false,
            });
        }
        let boost = c.turbo && p.boost() > 0.02;
        banc.son.pas(&p, boost, true);
        if t % 120 == 119 {
            banc.releve();
        }
    }
    banc.bloc(256);
    banc.bloc(256);
    banc.eteindre();
    banc.sortie.flush().expect("flux");
}
