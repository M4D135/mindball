//! Côté Rust de `controles/demo90-c1.cpp` : démo de 90 secondes, même tirage,
//! mêmes appels et même flux binaire. Lancer
//! `controles/comparer-fin-rico-demo90.sh`.
use ferro_rendu::V4;
use ricochey::attract::Cycle;
use ricochey::decors::baie_spatiale::{self, Objet as ObjetBaie};
use ricochey::demo_cronus::{self, Instantane};
use ricochey::effets::Effets;
use ricochey::infini::Plateforme;
use ricochey::partie::{Partie, VueSasMobile};
use ricochey::realisation::{Plan, Realisateur};
use ricochey::scene::{Options, Pose, Scene};
use ricochey::simulation::Commandes;
use ricochey::types::*;
use std::fs::File;
use std::io::{BufWriter, Write};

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
impl Valeur for (f64, f64) {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        self.0.ecrire(f)?;
        self.1.ecrire(f)
    }
}
impl Valeur for str {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        self.len().ecrire(f)?;
        f.write_all(self.as_bytes())
    }
}
macro_rules! composes {
    ($($t:ty: |$v:ident| [$($x:expr),+]),+ $(,)?) => {$(impl Valeur for $t {
        fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
            let $v = self;
            $($x.ecrire(f)?;)+
            Ok(())
        }
    })+};
}
composes! {
    [f64; 2]: |p| [p[0], p[1]],
    V: |p| [p.x, p.y],
    V4: |v| [v.0[0], v.0[1], v.0[2], v.0[3]],
    ricochey::decors::Pt: |p| [p.x, p.y, p.z],
    Plan: |q| [q.genre as i32, q.oeil.x, q.oeil.y, q.oeil.z, q.lacet, q.tangage, q.focale, q.exterieur()],
    Pose: |p| [p.centre, p.taille, p.angles, p.teinte, p.matiere, p.ouvertures[0][0], p.ouvertures[0][1],
        p.ouvertures[1][0], p.ouvertures[1][1]],
    Commandes: |c| [c.x, c.y, c.absolue, c.avance, c.turbo, c.lancer, c.invincible, c.limite],
    Instantane: |x| [x.tick, x.stage, x.score, x.vies, x.travel, x.speed, x.stuck, x.paddle, x.ball,
        x.ball_vel, x.ball_depth, x.ball_depth_vel, x.extra_balls],
}

struct Banc {
    graine: u64,
    plateforme: Plateforme,
    sortie: BufWriter<File>,
}
macro_rules! sortir {
    ($b:expr, $($x:expr),+ $(,)?) => {{
        $(
            Valeur::ecrire(&$x, &mut $b.sortie).expect("écriture du flux");
        )+
    }};
}
const FENETRES: [(f64, f64); 16] = [
    (1280., 720.),
    (1100., 690.),
    (440., 680.),
    (800., 600.),
    (3000., 1000.),
    (720., 1280.),
    (1240., 800.),
    (1252., 800.),
    (1000., 1000.),
    (0., 0.),
    (-4., 5.),
    (1265., 808.),
    (1273.846, 800.),
    (1298.4616, 800.),
    (1313.846, 800.),
    (1243.077, 800.),
];

impl Banc {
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
    fn mac(&self) -> bool {
        self.plateforme == Plateforme::Mac
    }
    fn fenetre(&mut self, p: &mut Partie) {
        let f = self.parmi(&FENETRES);
        p.fenetre(f.0, f.1);
    }
    fn trou(&mut self, h: &Trou) {
        sortir!(
            self,
            *h.forme,
            *h.mode,
            *h.axe,
            h.rotation,
            h.x,
            h.y,
            h.largeur,
            h.hauteur,
            h.periode,
            h.amplitude,
            h.phase,
            h.ouverture,
            h.fermeture,
            h.transition,
            h.contour
        );
    }
    fn section(&mut self, n: &Section) {
        let t = &n.theme;
        sortir!(
            self,
            *n.nom,
            *n.statut,
            *n.orientation,
            *n.conseil,
            n.temps_auteur,
            n.longueur
        );
        sortir!(
            self,
            t.teinte,
            t.saturation,
            t.valeur,
            t.arc_en_ciel,
            *t.sol,
            *t.lumiere,
            *t.mur,
            t.atelier_musical
        );
        if self.mac() {
            sortir!(
                self,
                t.galerie_abyssale,
                t.atelier_magnetique,
                t.arcade_fantome,
                t.baie_spatiale
            );
        } else {
            sortir!(self, false, false, false, t.baie_spatiale);
        }
        sortir!(
            self,
            n.portes.len(),
            n.obstacles.len(),
            n.bonus.len(),
            n.aimants.len(),
            n.arrivees.len()
        );
        for g in &n.portes {
            sortir!(
                self,
                *g.id,
                *g.habillage,
                *g.couleur,
                g.z,
                g.x,
                g.y,
                g.largeur,
                g.hauteur,
                g.epaisseur,
                g.vies,
                g.opaque,
                g.cassable,
                g.trous.len()
            );
            for h in &g.trous {
                self.trou(h);
            }
        }
        for o in &n.obstacles {
            sortir!(
                self,
                *o.id,
                *o.genre,
                *o.mode,
                *o.forme,
                *o.butin,
                *o.couleur,
                o.z,
                o.x,
                o.y,
                o.x2,
                o.y2,
                o.largeur,
                o.hauteur,
                o.profondeur,
                o.amplitude,
                o.vitesse,
                o.phase,
                o.angle,
                o.rotation_x,
                o.rotation_y,
                o.trajet,
                o.pause,
                o.vies,
                o.cube,
                o.verrouille,
                o.cassable
            );
        }
        for b in &n.bonus {
            sortir!(self, *b.id, *b.genre, b.z, b.x, b.y);
        }
        for a in &n.aimants {
            sortir!(
                self,
                *a.id,
                a.z,
                a.cote,
                a.x,
                a.y,
                a.rotation_x,
                a.rotation_y,
                a.rotation_z,
                a.taille,
                a.epaisseur,
                a.portee,
                a.force,
                a.verrouille
            );
        }
        for f in &n.arrivees {
            sortir!(self, *f.id, f.z, f.verrouillee);
        }
    }
    fn etat(&mut self, e: &ricochey::simulation::Etat) {
        sortir!(
            self,
            e.tick,
            e.travel,
            e.speed,
            e.stage_time,
            e.paddle,
            e.ball,
            e.ball_velocity,
            e.ball_depth,
            e.ball_depth_velocity,
            e.score,
            e.bounces,
            e.stage,
            e.lives,
            e.combo,
            e.ball_stuck,
            e.service_differe,
            e.advance_was_held,
            e.extras.nombre
        );
    }
    fn scene(&mut self, c: &Scene) {
        let (v, r, sol) = (&c.vue, &c.reflet, &c.contacts_sol);
        sortir!(
            self,
            v.projection,
            v.monde,
            v.ambiance,
            v.neon,
            v.oeil,
            c.vue_axiale
        );
        sortir!(
            self,
            r.tint[0],
            r.tint[1],
            r.mat[0],
            r.mat[1],
            r.neon[0],
            r.neon[1],
            r.sections,
            r.raquette,
            r.glow,
            r.atmosphere,
            r.arcade,
            r.chroma,
            r.optique,
            r.onde,
            r.onde_bis,
            r.rythme,
            r.pulsation
        );
        for v in sol.empreintes.iter().chain(&sol.parametres) {
            sortir!(self, *v);
        }
        sortir!(self, sol.compteur, sol.appuis, sol.poids_appuis);
        sortir!(self, *c.textures[0], *c.textures[1], c.objets.len());
        for o in &c.objets {
            sortir!(
                self,
                o.pose,
                o.forme.rang(self.plateforme),
                o.secteur,
                o.porte
            );
        }
        sortir!(self, c.portes.len());
        for g in &c.portes {
            sortir!(
                self,
                g.cle,
                g.largeur,
                g.hauteur,
                g.epaisseur,
                g.trous.len()
            );
            for h in &g.trous {
                self.trou(h);
            }
        }
    }
    fn resume(&mut self, f: &Effets) {
        sortir!(
            self,
            f.age_impact,
            f.danger,
            f.passage,
            f.victoire,
            f.prise,
            f.force,
            f.qualite,
            f.ancien,
            f.span_ancien,
            f.curseur,
            f.generation,
            f.arcade,
            f.quantite_radio,
            f.duree_vision,
            f.vision_ramassee,
            f.capsule_son as u8,
            f.motif as i32,
            f.bonus_visuels,
            f.vies,
            f.nombre(),
            f.fissures.len(),
            f.derniere_perte
        );
        for e in &f.elements {
            sortir!(self, e.p, e.v, e.c, e.reste, e.duree, e.taille);
        }
    }
    fn realisateur(&mut self, d: &Realisateur) {
        sortir!(
            self,
            d.plan,
            d.plan_precedent,
            d.fondu,
            d.debut,
            d.prochain,
            d.jusque,
            d.section,
            d.index,
            d.cote,
            d.borne_fixe
        );
    }
    fn parcours(&mut self) {
        let mut p = Partie::new(true, self.plateforme);
        let difficulte = 1 + self.entier(2);
        let rapide = self.sur(2);
        sortir!(
            self,
            p.demarrer_presentation90(difficulte, rapide),
            p.presentation90()
        );
        self.fenetre(&mut p);
        sortir!(self, p.monde());
        self.section(p.section());
        sortir!(self, p.suivante().is_some());
        if let Some(s) = p.suivante() {
            self.section(s);
        }
        sortir!(
            self,
            demo_cronus::SECONDES,
            demo_cronus::PAS_TOTAL,
            demo_cronus::GRAINE,
            demo_cronus::SPAN_CLOISON
        );
        sortir!(
            self,
            Partie::curseur_depuis_raquette([-1., 1.], 640., 480.),
            Partie::curseur_depuis_raquette([0.5, -0.25], 1280., 720.)
        );
        let mut precedent = -2;
        for i in 0..demo_cronus::PAS_TOTAL {
            let c = p.pilote_presentation90();
            sortir!(self, c);
            p.pas(&c);
            self.etat(p.etat());
            sortir!(self, p.presentation90(), p.boost(), p.etat().tick);
            sortir!(self, Instantane::lire(p.etat()));
            if i % 120 == 0 || p.etat().stage != precedent {
                precedent = p.etat().stage;
                self.section(p.section());
                sortir!(self, p.suivante().is_some());
                if let Some(s) = p.suivante() {
                    self.section(s);
                }
            }
        }
        self.etat(p.etat());
        self.section(p.section());
    }
    fn prise(&mut self) {
        for sous in 0..2 {
            let mut p = Partie::new(true, self.plateforme);
            sortir!(
                self,
                p.demarrer_presentation90(1 + self.entier(2), self.sur(2)),
                p.presentation90()
            );
            self.fenetre(&mut p);
            if sous == 0 {
                sortir!(self, Instantane::lire(p.etat()));
                p.prendre_en_main_presentation();
                sortir!(self, p.presentation90());
                for _ in 0..300 {
                    let c = p.pilote_presentation();
                    sortir!(self, c);
                    p.pas(&c);
                    self.etat(p.etat());
                }
            } else {
                let mut i = 0;
                while i < 2000 && p.etat().ball_stuck {
                    let c = p.pilote_presentation90();
                    sortir!(self, c);
                    p.pas(&c);
                    i += 1;
                }
                sortir!(self, i);
                sortir!(self, Instantane::lire(p.etat()));
                p.prendre_en_main_presentation();
                sortir!(self, p.presentation90());
                for _ in 0..300 {
                    let c = p.pilote_presentation();
                    sortir!(self, c);
                    p.pas(&c);
                    self.etat(p.etat());
                }
            }
            self.section(p.section());
        }
    }
    fn scene_demo(&mut self) {
        let mut p = Partie::new(true, self.plateforme);
        sortir!(
            self,
            p.demarrer_presentation90(1 + self.entier(2), self.sur(2))
        );
        p.fenetre(1280., 720.);
        let mut effets = Effets::default();
        let mut realisateur = Realisateur::default();
        let mut image = Scene::default();
        for _ in 0..180 {
            let palette = self.sur(4);
            let confort = self.sur(4);
            let qualite_basse = self.sur(2);
            let fondu = !self.sur(5);
            let profondeur = !self.sur(5);
            let repere = !self.sur(5);
            let spectacle = !self.sur(5);
            let condensation = !self.sur(4);
            let galeries = self.sur(3);
            let lod = !self.sur(4);
            let portrait = self.sur(2);
            let activer_baie = self.sur(3);
            for _ in 0..60 {
                let c = p.pilote_presentation90();
                p.pas(&c);
                let neon = ricochey::scene::palette_neon(&p.section().theme, palette);
                effets.pas(&p, neon, confort, qualite_basse);
                let vision = effets.dose_capsule(confort) > 0.001;
                realisateur.pas(&p, true, confort, 1280., 720., vision);
            }
            self.resume(&effets);
            self.realisateur(&realisateur);
            let o = Options {
                palette,
                confort,
                fondu,
                profondeur,
                repere,
                spectacle,
                ajuster_portrait: portrait,
                condensation,
                galeries,
                lod_atelier: lod,
                qualite_basse,
                activer_baie,
                temoin_loot: false,
                loot_v43: false,
            };
            image.construire(&p, 1280., 720., &o, Some(&effets), None);
            self.scene(&image);
            let _ = VueSasMobile::default();
        }
    }
    fn baie(&mut self) {
        for w in [462f32, 360.] {
            for h in [260f32, 480.] {
                for base in [0f32, 14400.] {
                    for span in [4350f32, 9000.] {
                        for oeil in [-100f32, 1000., 5000.] {
                            for q in 0..2 {
                                let qualite_basse = q == 1;
                                let graine = self.tirer() as u32;
                                let proche = (oeil + 2.).max(base - 800.);
                                let loin = oeil + 11998.;
                                sortir!(
                                    self,
                                    w,
                                    h,
                                    base,
                                    span,
                                    oeil,
                                    proche,
                                    loin,
                                    graine,
                                    qualite_basse
                                );
                                baie_spatiale::construire(
                                    w,
                                    h,
                                    base,
                                    span,
                                    oeil,
                                    proche,
                                    loin,
                                    graine,
                                    qualite_basse,
                                    self.plateforme,
                                    |d: ObjetBaie| {
                                        sortir!(
                                            self,
                                            d.type_ as i32,
                                            d.p,
                                            d.t,
                                            d.angles,
                                            d.nuance,
                                            d.alpha
                                        );
                                    },
                                );
                            }
                        }
                    }
                }
            }
        }
        for q in 0..2 {
            let mut lod = baie_spatiale::EtatLod::default();
            for d in [
                0f32, 2000., 3200., 2800., 2700., 5100., 4600., 4500., 100., 6000.,
            ] {
                sortir!(self, lod.evaluer(d, q == 1), d);
            }
        }
        for d in [-1f32, 0., 100., 5000., 7600., 9000.] {
            sortir!(
                self,
                baie_spatiale::fondu_distance(d, 5400., 7600.),
                baie_spatiale::fondu_distance(d, 0., 0.),
                baie_spatiale::hachage((d * 3. + 7.) as u32)
            );
        }
        sortir!(
            self,
            baie_spatiale::RETRAIT_CIEL,
            baie_spatiale::RETRAIT_VITRE
        );
    }
    fn attract(&mut self, n: i32) {
        for _ in 0..n {
            let mut c = Cycle::default();
            let mut t: f64 = if self.sur(3) {
                -2.
            } else {
                self.reel(0., 10.).into()
            };
            for _ in 0..60 {
                t += f64::from(if self.sur(8) {
                    -self.reel(0., 3.)
                } else if self.sur(3) {
                    self.reel(0., 60.)
                } else {
                    self.reel(0., 2.)
                });
                match self.entier(7) {
                    0..=2 => sortir!(
                        self,
                        c.prochain(t, !self.sur(5), !self.sur(5)).unwrap_or(-1)
                    ),
                    3 => sortir!(self, c.geste(t)),
                    4 => sortir!(self, c.a_rendre(t, self.sur(6))),
                    5 => sortir!(self, c.lancer_presentation(t), c.presentation()),
                    _ => sortir!(self, c.prendre_en_main(t)),
                }
                sortir!(
                    self,
                    c.actif(),
                    c.a_rendre(t, false),
                    c.a_rendre(t + 50., false),
                    c.presentation()
                );
            }
        }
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
    let sortie = File::create(&args[2]).expect("flux");
    let mut banc = Banc {
        graine: args[3].parse().expect("graine"),
        plateforme,
        sortie: BufWriter::new(sortie),
    };
    match args[5].as_str() {
        "parcours" => banc.parcours(),
        "prise" => banc.prise(),
        "scene" => banc.scene_demo(),
        "baie" => banc.baie(),
        "attract" => banc.attract(20),
        _ => {
            eprintln!("scénario inconnu: {}", args[5]);
            std::process::exit(2);
        }
    }
    banc.sortie.flush().expect("flux");
    eprintln!("valeurs écrites");
}
