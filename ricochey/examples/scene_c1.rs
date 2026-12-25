//! Fabrication de la scène de C1, côté Rust de `controles/scene-c1.cpp` : même
//! tirage, mêmes appels et même flux binaire. Lancer
//! `controles/comparer-scene.sh`.
use ferro_rendu::V4;
use ricochey::attract::Cycle;
use ricochey::decors::vitrail::{Collecte, Instant};
use ricochey::effets::{self, Effets, Fissure};
use ricochey::infini::Plateforme;
use ricochey::modes::Mode;
use ricochey::partie::essais;
use ricochey::partie::{Partie, VueSasMobile, repos};
use ricochey::realisation::{self, Genre, Plan, Realisateur};
use ricochey::reprise::{Point, Reprise};
use ricochey::scene::format::{self, Origine, Taille};
use ricochey::scene::{self, Dessin, Forme, Options, PorteActive, Pose, Scene, Surface, sas};
use ricochey::simulation::{Commandes, Evenement, Extra, Extras, PAS, genre};
use ricochey::types::*;
use ricochey::{cloison, portes};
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
    V: |p| [p.x, p.y],
    V4: |v| [v.0[0], v.0[1], v.0[2], v.0[3]],
    Taille: |t| [t.largeur, t.hauteur],
    Plan: |q| [q.genre as i32, q.oeil.x, q.oeil.y, q.oeil.z, q.lacet, q.tangage, q.focale, q.exterieur()],
    Realisateur: |d| [d.plan, d.debut, d.prochain, d.jusque, d.section, d.index, d.cote, d.borne_fixe],
    Pose: |p| [p.centre, p.taille, p.angles, p.teinte, p.matiere, p.ouvertures[0][0], p.ouvertures[0][1],
        p.ouvertures[1][0], p.ouvertures[1][1]],
    VueSasMobile: |v| [v.pose.x, v.pose.y, v.pose.z, v.tick, v.section, v.face, v.confort],
}

struct Banc {
    graine: u64,
    plateforme: Plateforme,
    sortie: BufWriter<File>,
}
macro_rules! sortir {
    ($b:expr, $($x:expr),+ $(,)?) => {$(
        Valeur::ecrire(&$x, &mut $b.sortie).expect("écriture du flux");
    )+};
}

/// Ce que l'hôte garde d'une image à l'autre.
struct Regard {
    effets: Effets,
    realisateur: Realisateur,
    collecte: Collecte,
    suivi: VueSasMobile,
    image: Scene,
    palette: bool,
    confort: bool,
    demo: bool,
    temoin: bool,
    v43: bool,
    largeur: f64,
    hauteur: f64,
}
struct Joueur {
    style: i32,
    cible: V,
    turbo: bool,
    avance: bool,
}

#[rustfmt::skip]
const BORDS: [f32; 19] = [
    0., -0., 1., -1., 0.5, 2., 4., 3.9, 40., 320., 440., 720., 1280., 1e-30, 1e30, -1e30, f32::INFINITY,
    f32::NEG_INFINITY, f32::NAN,
];
#[rustfmt::skip]
const FENETRES: [(f64, f64); 18] = [
    (1280., 720.), (1100., 690.), (440., 680.), (800., 600.), (3000., 1000.), (720., 1280.), (1240., 800.),
    (1252., 800.), (1000., 1000.), (0., 0.), (-4., 5.), (1265., 808.), (1273.846, 800.), (1298.4616, 800.),
    (1313.846, 800.), (1243.077, 800.), (1600., 900.), (640., 414.),
];
#[rustfmt::skip]
const FORMES: [&str; 16] = [
    "rect", "rect", "rectangle", "", "Rect", "round", "round", "ROUND", "circle", "ellipse", "triangle", "Triangle",
    "losange", "diamond", "Diamond", "hexagone",
];
#[rustfmt::skip]
const MODES_TROU: [&str; 16] = [
    "fixed", "fixed", "fixed", "", "Fixed", "hole", "HOLE", "elevator", "iris", "slider", "slide",
    "double_guillotine", "grow", "porte", "door", "SLIDER",
];
const AXES: [&str; 5] = ["x", "y", "X", "Y", "z"];
#[rustfmt::skip]
const GENRES: [&str; 10] = [
    "block", "block", "block", "boss", "bumper", "Bumper", "electric", "brique-prisme", "drone", "drone",
];
#[rustfmt::skip]
const SOLIDES: [&str; 8] = ["box", "box", "pyramid", "cone", "cylinder", "sphere", "Sphere", "plank"];
#[rustfmt::skip]
const MODES_OBSTACLE: [&str; 11] = [
    "fixed", "fixed", "fixed", "move_x", "move_y", "move_ab", "Move_X", "spin", "orbit", "move_z", "MOVE_Z",
];
#[rustfmt::skip]
const OBJETS: [&str; 18] = [
    "life", "bigger", "smaller", "x2", "shield", "fog", "glue", "realite-rouge", "realite-bleue", "ganja", "slow",
    "fast", "pierce", "pierce", "multi", "twin", "GLUE", "autre",
];
#[rustfmt::skip]
const HABILLAGES: [&str; 7] = [
    "plein", "plein", "amiga-dalle", "amiga-volets", "amiga-pilier", "Amiga-Dalle", "autre",
];
#[rustfmt::skip]
const COULEURS: [&str; 8] = ["", "", "#ff8800", "00ffcc", "#12", "zzzzzz", " #FFffFF\n", "##12345"];
#[rustfmt::skip]
const LUMIERES: [&str; 8] = ["normal", "normal", "bright", "dark", "pulse", "disco", "strobe", "Bright"];
const SOLS: [&str; 6] = [
    "grid",
    "checker",
    "disco_floor",
    "plain",
    "Checker",
    "my_grid_2",
];
#[rustfmt::skip]
const MURS: [&str; 10] = [
    "auto", "auto", "brushed_steel", "obsidian_mirror", "plein", "", "led_tiles", "molten_gold", "inconnu",
    " Led-Tiles\n",
];
#[rustfmt::skip]
const STATUTS: [&str; 7] = [
    "brouillon", "brouillon", "infini", "infini", "serre-voyage", "cloison-briques", "prisme-briques",
];
const EPAISSEURS: [f32; 9] = [10., 40., 100., 220., 220., 400., 500., 700., 900.];
const ANGLES: [f32; 9] = [0., 0., 0., 0.01, 30., -45., 90., 170., -200.];

const fn v4(x: f32, y: f32, z: f32, w: f32) -> V4 {
    V4([x, y, z, w])
}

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
    fn plan(&mut self, k: f32) -> V {
        let x = self.reel(-k, k).into();
        V::new(x, self.reel(-k, k).into())
    }
    /// Valeurs ordinaires, bords et valeurs impossibles.
    fn nombre(&mut self, a: f32, b: f32) -> f32 {
        let bord = self.sur(5);
        let x = self.reel(a, b);
        let y = self.parmi(&BORDS);
        if bord { y } else { x }
    }
    fn nombre64(&mut self, a: f32, b: f32) -> f64 {
        self.nombre(a, b).into()
    }
    fn genre(&mut self) -> GenreBonus {
        GenreBonus::du_rang(self.entier(16))
    }
    fn mac(&self) -> bool {
        self.plateforme == Plateforme::Mac
    }
    fn partie(&self, ferro: bool) -> Partie {
        Partie::new(ferro, self.plateforme)
    }

    // --- Relevés ----------------------------------------------------------
    #[rustfmt::skip]
    fn trou(&mut self, h: &Trou) {
        sortir!(self, *h.forme, *h.mode, *h.axe, h.rotation, h.x, h.y, h.largeur, h.hauteur, h.periode,
            h.amplitude, h.phase, h.ouverture, h.fermeture, h.transition, h.contour);
    }
    fn scene(&mut self, c: &Scene) {
        let (v, r, sol) = (&c.vue, &c.reflet, &c.contacts_sol);
        sortir!(self, v.projection, v.monde, v.ambiance, v.neon, v.oeil);
        sortir!(self, c.vue_axiale);
        sortir!(self, r.tint[0], r.tint[1], r.mat[0], r.mat[1], r.neon[0]);
        sortir!(
            self,
            r.neon[1],
            r.sections,
            r.raquette,
            r.glow,
            r.atmosphere
        );
        sortir!(
            self,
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
    fn lumieres(&mut self, f: &Effets, boost: f32) {
        for confort in [false, true] {
            let l = f.lumiere(confort);
            sortir!(self, l.position, l.teinte, f.onde(confort, 0));
            sortir!(self, f.onde(confort, 1), f.onde(confort, 7));
            sortir!(self, f.intensite_arcade(boost, confort));
            sortir!(self, f.dose_capsule(confort), f.deformation_son(confort));
        }
        sortir!(self, f.capsule_active(), f.dose_vision(), f.nombre());
        sortir!(self, f.teinte_palette(v4(0.14, 0.57, 0.72, 1.)));
        sortir!(self, f.teinte_palette(v4(0.81, 0.46, 0.19, 0.5)));
    }
    fn effets(&mut self, f: &Effets, monde: V, boost: f32) {
        for e in &f.elements {
            sortir!(self, e.p, e.v, e.c, e.reste, e.duree, e.taille);
        }
        sortir!(self, f.impact.position, f.impact.teinte);
        for o in &f.fronts {
            sortir!(self, o.origine, o.age);
        }
        sortir!(self, f.fissures.len());
        for (i, x) in f.fissures.iter().enumerate() {
            sortir!(self, x.bille, x.graine, x.flash);
            self.fentes(x, i as i32, monde);
        }
        sortir!(self, f.couleur_arcade, f.signature_vision);
        self.lumieres(f, boost);
    }
    fn fentes(&mut self, x: &Fissure, indice: i32, monde: V) {
        let fentes = effets::segments(x, indice, monde);
        sortir!(self, fentes.len());
        for t in fentes {
            sortir!(self, t.a, t.b, t.largeur, t.relief);
        }
    }
    #[rustfmt::skip]
    fn resume(&mut self, f: &Effets) {
        sortir!(self, f.age_impact, f.danger, f.passage, f.victoire, f.prise, f.force, f.qualite, f.ancien,
            f.span_ancien, f.curseur, f.generation, f.arcade, f.quantite_radio, f.duree_vision, f.vision_ramassee,
            f.capsule_son as u8, f.motif as i32, f.bonus_visuels, f.vies, f.nombre(), f.fissures.len(),
            f.derniere_perte);
    }

    // --- Ce que l'hôte fait à chaque pas et à chaque image -----------------
    fn fenetre(&mut self, p: &mut Partie, r: &mut Regard) {
        (r.largeur, r.hauteur) = self.parmi(&FENETRES);
        p.fenetre(r.largeur, r.hauteur);
    }
    fn regard(&mut self, p: &mut Partie) -> Regard {
        let mut r = Regard {
            effets: Effets::default(),
            realisateur: Realisateur::default(),
            collecte: Collecte::default(),
            suivi: VueSasMobile::default(),
            image: Scene::default(),
            palette: false,
            confort: false,
            demo: true,
            temoin: false,
            v43: false,
            largeur: 1280.,
            hauteur: 720.,
        };
        self.fenetre(p, &mut r);
        r.demo = !self.sur(5);
        r.palette = self.sur(5);
        let (temoin, v43) = (self.sur(12), self.sur(12));
        if self.mac() {
            (r.temoin, r.v43) = (temoin, v43);
        }
        r
    }
    /// Un pas du jeu, dans l'ordre de Mac.mm et de Fenetre.cpp.
    fn tour(&mut self, p: &mut Partie, r: &mut Regard, c: &Commandes) {
        let (cibles, salle) = (p.cibles_arcade(), p.etat().stage);
        p.pas(c);
        if p.arcade() {
            if p.cibles_arcade() != cibles {
                r.effets.accent_arcade(GenreBonus::Double);
            } else if p.chapitre(p.etat().stage) != p.chapitre(salle) {
                r.effets.accent_arcade(GenreBonus::Bouclier);
            }
        }
        let n = scene::palette_neon(&p.section().theme, r.palette);
        let e = p.etat();
        if self.mac() {
            let instant = Instant {
                tick: e.tick,
                section: e.stage,
                trajet: e.travel,
                span: p.section().longueur,
            };
            let bonus = p.evenements().iter().filter(|q| q.genre == genre::BONUS);
            r.collecte
                .avancer(instant, bonus.map(|q| GenreBonus::du_rang(q.aux)));
        }
        r.effets.pas(p, n, r.confort, false);
        let vision = r.effets.dose_capsule(r.confort) > 0.001;
        r.realisateur
            .pas(p, r.demo, r.confort, r.largeur, r.hauteur, vision);
        self.resume(&r.effets);
        sortir!(self, r.realisateur, realisation::position_navette(p));
        sortir!(self, realisation::rebond_porteur(p));
        sortir!(self, realisation::action_visible(p));
        sortir!(self, realisation::action_bientot(p, 0.76));
        let libre = realisation::volume_libre(p.section(), e.travel - 200., e.travel + 300.);
        sortir!(self, libre);
    }
    /// Une image : la scène, puis ce que les hôtes en tirent.
    fn image(&mut self, p: &mut Partie, r: &mut Regard) {
        let (sans_effets, sans_suivi) = (self.sur(6), self.sur(3));
        let fondu = !self.sur(5);
        let profondeur = !self.sur(5);
        let repere = !self.sur(5);
        let spectacle = !self.sur(5);
        let condensation = !self.sur(4);
        let galeries = self.sur(2);
        let lod_atelier = !self.sur(4);
        let ajuster_portrait = self.sur(2);
        let palette = if self.sur(8) { !r.palette } else { r.palette };
        let confort = if self.sur(8) { !r.confort } else { r.confort };
        if self.sur(40) {
            r.suivi = VueSasMobile::default();
        }
        let o = Options {
            palette,
            confort,
            fondu,
            profondeur,
            repere,
            spectacle,
            ajuster_portrait,
            condensation,
            galeries,
            lod_atelier,
            qualite_basse: false,
            activer_baie: true,
            temoin_loot: r.temoin,
            loot_v43: r.v43,
        };
        let effets = (!sans_effets).then_some(&r.effets);
        let suivi = if sans_suivi { None } else { Some(&mut r.suivi) };
        let (largeur, hauteur) = (r.largeur as f32, r.hauteur as f32);
        r.image.construire(p, largeur, hauteur, &o, effets, suivi);
        self.scene(&r.image);
        sortir!(self, r.suivi);
        self.effets(&r.effets, p.monde(), p.boost());
        let (travel, longueur) = (p.etat().travel as f32, p.section().longueur);
        sortir!(self, r.image.opacite_sortie(1000., 1400., 4000.));
        sortir!(
            self,
            r.image.opacite_sortie(travel - 90., travel - 30., longueur)
        );
        sortir!(self, sas::oeil_actif(&r.effets, confort));
        let oeil = sas::oeil(&r.image, &r.effets, confort, self.plateforme);
        sortir!(self, oeil.len());
        for q in oeil {
            sortir!(self, q);
        }
        if !self.mac() {
            return;
        }
        let ramure = sas::ramure(&r.image, &r.effets, confort);
        sortir!(self, ramure.len());
        for q in ramure {
            sortir!(self, q);
        }
        let (c, tick) = (&r.collecte, p.etat().tick as u64);
        let age = if tick < c.tick_collecte {
            0.
        } else {
            ((tick - c.tick_collecte) as f64 * PAS) as f32
        };
        sortir!(self, c.active, c.tick_collecte, c.base, c.genre as u8, age);
        sortir!(
            self,
            sas::illusion_sol(c, &r.effets, &r.image.vue, confort, age)
        );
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
            2 => {
                if self.sur(25) {
                    j.cible = self.plan(1.1);
                }
                if self.sur(60) {
                    j.avance = !j.avance;
                }
                if self.sur(80) {
                    j.turbo = !j.turbo;
                }
                Commandes {
                    absolue: true,
                    x: j.cible.x as f32,
                    y: j.cible.y as f32,
                    avance: j.avance,
                    turbo: j.turbo,
                    lancer: self.sur(12),
                    ..repos()
                }
            }
            3 => Commandes {
                avance: true,
                ..repos()
            },
            // Vol lent, tenu autour de cette vitesse.
            5 => Commandes {
                avance: e.speed < 180.,
                ..repos()
            },
            _ => p.pilote_presentation(),
        }
    }
    /// Un trajet joué et regardé. Les vies rendues laissent des fissures.
    fn jouer(&mut self, p: &mut Partie, r: &mut Regard, style: i32, n: i32, cadence: i32) {
        let mut j = Joueur {
            style,
            cible: V::NUL,
            turbo: false,
            avance: true,
        };
        for t in 0..n {
            let c = self.commander(p, &mut j);
            self.tour(p, r, &c);
            if p.etat().lives < 2 {
                p.etat_mut().lives = 3;
            }
            if self.sur(700) {
                self.fenetre(p, r);
            }
            if self.sur(if r.confort { 60 } else { 400 }) {
                r.confort = !r.confort;
            }
            if self.sur(900) {
                r.palette = !r.palette;
            }
            if t % cadence == 0 {
                self.image(p, r);
            }
            if p.perdu() || p.victoire() {
                self.tour(p, r, &c);
                self.image(p, r);
                p.rejouer();
                r.realisateur.nouveau();
                if self.sur(2) {
                    r.effets = Effets::default();
                }
                self.image(p, r);
            }
        }
    }

    // --- Parties réelles ----------------------------------------------------
    fn parties(&mut self, n: i32) {
        for k in 0..n {
            let ferro = self.sur(2);
            let mut p = self.partie(ferro);
            let mut r = self.regard(&mut p);
            let sorte = k % 8;
            let mut style = self.entier(3);
            match sorte {
                0..4 => {
                    let mode = [
                        Mode::EPISODE_1,
                        Mode::EPISODE_2,
                        Mode::EPISODE_3,
                        Mode::DEFI,
                    ];
                    let (section, difficulte) = (self.entier(52) - 1, self.entier(5) - 1);
                    sortir!(self, p.demarrer(mode[sorte as usize], section, difficulte));
                }
                4 => {
                    sortir!(self, p.demarrer_arcade());
                    // Une fois sur deux, les six cibles tombent d'emblée.
                    if k / 8 % 2 == 0 {
                        for i in 0..6 {
                            p.casser(i, false);
                            p.vider_vies(i);
                        }
                    }
                }
                5 => {
                    let (debut, polarite) = (self.entier(9) - 1, self.entier(5) - 2);
                    sortir!(self, p.demarrer_voyage(debut, polarite));
                }
                6 => {
                    let g = self.tirer();
                    let premiere = if self.sur(2) {
                        self.entier(200)
                    } else {
                        self.entier(1000000000)
                    };
                    let difficulte = self.entier(4);
                    sortir!(self, p.demarrer_infini(g, premiere, difficulte));
                    p.croisiere_rapide(self.sur(2));
                }
                _ => {
                    let (d, rapide) = (self.entier(3), self.sur(2));
                    sortir!(self, p.demarrer_presentation(d, rapide));
                    r.demo = true;
                    style = 4;
                }
            }
            let pas = if sorte == 7 { 2400 } else { 900 };
            self.jouer(&mut p, &mut r, style, pas, 12);
        }
    }
    /// La Démo, assez longue pour que le réalisateur tourne ses trois plans.
    fn demos(&mut self, n: i32) {
        for k in 0..n {
            let mut p = self.partie(false);
            let mut r = self.regard(&mut p);
            r.demo = true;
            if !self.sur(4) {
                (r.largeur, r.hauteur) = (1280., 720.);
                p.fenetre(1280., 720.);
            }
            let sorte = self.entier(3);
            let (d, rapide) = (self.entier(3), self.sur(2));
            let lancee = match sorte {
                1 if self.mac() => p.demarrer_presentation_temoin(),
                2 if self.mac() => p.demarrer_presentation_mise_en_scene(),
                _ => p.demarrer_presentation(d, rapide),
            };
            sortir!(self, lancee);
            // Un couloir étroit ou bas rapproche la caméra.
            if self.sur(4) {
                let x = self.reel(150., 420.);
                let y = if self.sur(3) {
                    self.reel(41., 120.)
                } else {
                    260.
                };
                p.dimensions(V::new(x.into(), y.into()));
            }
            self.jouer(&mut p, &mut r, 4, if k == 0 { 14400 } else { 9000 }, 60);
        }
        // Vol sans rebond ni obstacle : un plan dure alors jusqu'à son terme.
        for k in 0..4 * n {
            let mut p = self.partie(false);
            let mut r = self.regard(&mut p);
            (r.demo, r.confort) = (true, false);
            (r.largeur, r.hauteur) = (1280., 720.);
            p.fenetre(1280., 720.);
            sortir!(self, p.demarrer_infini(77, 3, 2));
            // Tour à tour : couloir ordinaire, trop bas pour cadrer la
            // navette, trop étroit pour la caméra de côté, puis vol assez
            // lent pour qu'un plan de passage aille à son terme.
            let sorte = k % 4;
            if sorte == 1 {
                let x = self.reel(300., 460.).into();
                p.dimensions(V::new(x, self.reel(41., 90.).into()));
            }
            if sorte == 2 {
                p.dimensions(V::new(self.reel(190., 286.).into(), 260.));
            }
            p.poser_section(Section {
                longueur: 60000.,
                ..Section::default()
            });
            let e = p.etat_mut();
            e.tick = self.entier(1000).into();
            e.travel = self.reel(300., 900.).into();
            e.speed = if sorte == 3 {
                180.
            } else {
                self.reel(300., 900.)
            };
            (e.paddle, e.ball, e.ball_velocity, e.ball_spin) = Default::default();
            e.ball_depth = self.reel(800., 2400.);
            e.ball_depth_velocity = e.speed;
            (e.ball_stuck, e.service_differe, e.stage_time) = (false, false, 130.);
            p.resituer_bille();
            self.jouer(&mut p, &mut r, if sorte == 3 { 5 } else { 3 }, 3000, 120);
        }
    }
    /// Briques déjà cassées : leurs capsules se montrent. Devant une cloison,
    /// tous les obstacles de la section sont cassés : les capsules de la
    /// suivante restent pourtant cachées.
    fn briser(&mut self, p: &mut Partie) {
        let ici = cloison::presente(p.section());
        let apres = p.suivante().is_some_and(cloison::presente);
        if !ici && !apres {
            return;
        }
        let tout = apres && !ici;
        if !tout && self.sur(3) {
            return;
        }
        for j in 0..p.releve().ici.casses.len() {
            if tout || self.sur(2) {
                p.casser(j, false);
            }
        }
    }
    /// Chaque section du Voyage, puis son raccord avec la suivante.
    fn voyages(&mut self, n: i32) {
        for _ in 0..n {
            for i in 0..160 {
                let mut p = self.partie(false);
                let mut r = self.regard(&mut p);
                let v = Reprise {
                    section: i,
                    polarite: self.entier(3) - 1,
                    score: self.entier(1000000),
                    vies: 1 + self.entier(9),
                    tick: self.entier(1000000).into(),
                    bouclier: self.sur(2),
                    bareme: 1 + self.entier(2),
                };
                sortir!(self, p.reprendre_voyage(&v));
                // Suivi laissé par une partie précédente : la vue axiale
                // l'efface.
                if self.sur(3) {
                    r.suivi.tick = self.entier(100000).into();
                    r.suivi.section = self.entier(160);
                    r.suivi.face = self.reel(0., 3000.).into();
                    r.suivi.confort = self.sur(2);
                }
                if self.sur(4) {
                    p.etat_mut().pierce_time = self.reel(0., 6.);
                }
                self.briser(&mut p);
                let style = i32::from(self.sur(4));
                self.jouer(&mut p, &mut r, style, 36, 9);
                let reste = f64::from(p.section().longueur) - f64::from(self.reel(20., 2600.));
                p.etat_mut().travel = if 0. < reste { reste } else { 0. };
                p.resituer_bille();
                self.briser(&mut p);
                self.jouer(&mut p, &mut r, 0, 36, 9);
            }
        }
        // La courbe du deuxième secteur, quand sa section finit avant elle.
        for _ in 0..20 * n {
            let mut p = self.partie(false);
            let mut r = self.regard(&mut p);
            sortir!(self, p.demarrer_voyage(0, 0));
            let debut = p.debut_virage() as f32 - p.section().longueur;
            sortir!(self, debut);
            if let Some(mut apres) = p.suivante().cloned() {
                apres.longueur = debut + self.reel(-300., 1900.);
                sortir!(self, p.poser_suivante(apres));
            }
            let reste = f64::from(p.section().longueur) - f64::from(self.reel(100., 2500.));
            p.etat_mut().travel = if 0. < reste { reste } else { 0. };
            p.resituer_bille();
            self.jouer(&mut p, &mut r, 0, 12, 3);
        }
        // Capsules en vol : le plan choisit qui les ramasse.
        for _ in 0..12 * n {
            let mut p = self.partie(false);
            let mut r = self.regard(&mut p);
            let graine = self.tirer();
            let plan = 1 + self.entier(2);
            let v = Point {
                graine,
                plan: plan as u32,
                reprise: Reprise {
                    bareme: 2,
                    section: self.entier(160),
                    polarite: self.entier(3) - 1,
                    vies: 1 + self.entier(9),
                    ..Reprise::default()
                },
            };
            sortir!(self, p.reprendre_voyage_loot(&v));
            let style = self.entier(3);
            self.jouer(&mut p, &mut r, style, 150, 15);
        }
    }

    // --- Sections de synthèse -----------------------------------------------
    fn trou_au_hasard(&mut self) -> Trou {
        let mut h = Trou {
            forme: self.parmi(&FORMES).into(),
            mode: self.parmi(&MODES_TROU).into(),
            axe: self.parmi(&AXES).into(),
            x: self.reel(-250., 250.),
            y: self.reel(-200., 200.),
            largeur: self.reel(60., 700.),
            hauteur: self.reel(60., 600.),
            ..Trou::default()
        };
        if self.sur(3) {
            (h.x, h.y) = (0., 0.);
        }
        if self.sur(4) {
            h.rotation = self.parmi(&ANGLES);
        }
        h.amplitude = self.reel(0., 150.);
        h.periode = if self.sur(9) { 0. } else { self.reel(0.6, 5.) };
        h.phase = self.reel(0., 6.);
        h.contour = self.sur(6);
        h
    }
    fn obstacle_au_hasard(&mut self, z: f32) -> Obstacle {
        let mut o = Obstacle {
            id: "synthese".into(),
            genre: self.parmi(&GENRES).into(),
            forme: self.parmi(&SOLIDES).into(),
            mode: self.parmi(&MODES_OBSTACLE).into(),
            couleur: self.parmi(&COULEURS).into(),
            z,
            x: self.reel(-300., 300.),
            y: self.reel(-250., 250.),
            x2: self.reel(-300., 300.),
            y2: self.reel(-250., 250.),
            ..Obstacle::default()
        };
        if self.sur(3) {
            (o.x, o.y) = (0., 0.);
        }
        o.largeur = self.reel(40., 400.);
        o.hauteur = self.reel(40., 400.);
        o.profondeur = self.reel(20., 500.);
        if self.sur(20) {
            o.largeur = 0.;
        }
        if self.sur(20) {
            o.profondeur = -5.;
        }
        o.amplitude = self.reel(0., 200.);
        o.vitesse = self.reel(-3., 3.);
        o.phase = self.reel(0., 6.);
        o.angle = self.parmi(&ANGLES);
        o.rotation_x = self.parmi(&ANGLES);
        o.rotation_y = self.parmi(&ANGLES);
        o.trajet = self.reel(0., 2.);
        o.pause = self.reel(-0.2, 1.);
        o.vies = self.entier(4);
        o.cassable = !self.sur(3);
        o
    }
    /// `devant` : là où des portes et des objets doivent se voir de près.
    fn synthese(&mut self, devant: f32) -> Section {
        let mut n = Section {
            longueur: if self.sur(8) {
                self.reel(30., 400.)
            } else {
                self.reel(900., 5000.)
            },
            ..Section::default()
        };
        if self.sur(60) {
            n.longueur = 0.;
        }
        let t = &mut n.theme;
        // Une teinte négative rend indéfinie la graine des décors d'Infini.
        t.teinte = if self.sur(4) {
            self.reel(0., 3.)
        } else {
            self.reel(0., 1.)
        };
        t.saturation = self.reel(0., 1.);
        t.lumiere = self.parmi(&LUMIERES).into();
        t.sol = self.parmi(&SOLS).into();
        t.mur = self.parmi(&MURS).into();
        n.statut = self.parmi(&STATUTS).into();
        let (bassin, atelier, fantome) = (self.sur(9), self.sur(9), self.sur(9));
        if self.mac() {
            t.galerie_abyssale = bassin;
            t.atelier_magnetique = atelier;
            t.arcade_fantome = fantome;
        }
        let fin = n.longueur + 300.;
        for _ in 0..self.entier(5) {
            let id = if self.sur(5) {
                "dephaseur-sortie"
            } else if self.sur(5) {
                "alternateur"
            } else {
                "porte-synthese"
            };
            let mut g = Porte {
                id: id.into(),
                habillage: self.parmi(&HABILLAGES).into(),
                z: self.ou(fin, devant),
                epaisseur: self.parmi(&EPAISSEURS),
                cassable: self.sur(4),
                ..Porte::default()
            };
            for _ in 0..self.entier(4) {
                g.trous.push(self.trou_au_hasard());
            }
            n.portes.push(g);
        }
        for _ in 0..self.entier(7) {
            let z = self.ou(fin, devant);
            n.obstacles.push(self.obstacle_au_hasard(z));
        }
        for _ in 0..self.entier(6) {
            n.bonus.push(Bonus {
                id: "objet".into(),
                genre: self.parmi(&OBJETS).into(),
                z: self.ou(fin, devant),
                x: self.reel(-250., 250.),
                y: self.reel(-200., 200.),
            });
        }
        let aimants = if self.sur(3) { 1 + self.entier(2) } else { 0 };
        for _ in 0..aimants {
            n.aimants.push(Aimant {
                z: self.ou(fin, devant),
                x: self.reel(-300., 300.),
                y: self.reel(-200., 200.),
                portee: self.reel(0., 900.),
                force: self.reel(-900., 900.),
                cote: self.entier(3) - 1,
                taille: self.reel(0., 2.),
                epaisseur: self.reel(0., 90.),
                rotation_x: self.parmi(&ANGLES),
                rotation_y: self.parmi(&ANGLES),
                rotation_z: self.parmi(&ANGLES),
                ..Aimant::default()
            });
        }
        n
    }
    fn ou(&mut self, fin: f32, devant: f32) -> f32 {
        let pres = self.sur(2);
        let a = self.reel(-100., fin);
        let b = devant + self.reel(-200., 2600.);
        if pres { b } else { a }
    }
    fn vitesse(&mut self) -> f32 {
        let signe = if self.sur(2) { 1. } else { -1. };
        signe * self.reel(200., 3200.)
    }
    fn placer(&mut self, p: &mut Partie, travel: f32) {
        let e = p.etat_mut();
        e.travel = travel.into();
        e.speed = if self.sur(3) {
            0.
        } else {
            self.reel(0., 1400.)
        };
        e.paddle = self.plan(1.).into();
        e.ball = self.plan(1.).into();
        if self.sur(2) {
            e.ball = e.paddle;
        }
        e.ball_velocity = self.plan(1.5).into();
        let fond = if self.sur(3) { 60. } else { 3300. };
        e.ball_depth = self.reel(0., fond);
        e.ball_depth_velocity = self.vitesse();
        e.stage_time = if self.sur(12) {
            self.reel(0., 0.3)
        } else {
            self.reel(3., 130.)
        };
        e.lives = 1 + self.entier(5);
        e.paddle_bonus_scale = if self.sur(4) {
            1.3
        } else if self.sur(4) {
            0.75
        } else {
            1.
        };
        e.pierce_time = if self.sur(4) { self.reel(0., 2.) } else { 0. };
        e.fog_time = if self.sur(4) { self.reel(0., 5.) } else { 0. };
        e.shield = self.sur(5);
        e.ball_stuck = self.sur(6);
        e.stuck_hold_time = 0.;
        e.service_differe = !e.ball_stuck && self.sur(8);
        if e.ball_stuck || e.service_differe {
            e.ball_depth = 1.;
            e.ball_depth_velocity = 0.;
        }
        e.extras = Extras::default();
        if self.sur(3) {
            for _ in 0..1 + self.entier(5) {
                e.extras.ajouter(Extra {
                    p: self.plan(1.).into(),
                    v: self.plan(1.5).into(),
                    z: self.reel(0., 3300.),
                    vz: self.vitesse(),
                    ..Extra::default()
                });
            }
        }
        e.twin_active = self.sur(5);
        e.twin_time = if e.twin_active { 5. } else { 0. };
        e.twin_paddle = self.plan(1.).into();
    }
    /// Effets déjà en cours quand l'image est prise.
    fn animer(&mut self, p: &mut Partie, r: &mut Regard) {
        let (tick, travel) = (p.etat().tick, p.etat().travel as f32);
        let f = &mut r.effets;
        if self.sur(2) {
            let genre = self.genre();
            if !self.sur(4) {
                f.bonus(genre);
            } else {
                f.accent_arcade(genre);
            }
            let (active, meme) = (!self.sur(5), !self.sur(6));
            let autre = self.genre();
            let retard = i64::from(self.entier(500));
            let base = travel + self.reel(-900., 1500.);
            if self.mac() {
                r.collecte = Collecte {
                    active,
                    genre: if meme { genre } else { autre },
                    index: p.etat().stage,
                    span: p.section().longueur,
                    tick: tick as u64,
                    tick_collecte: (tick - retard).max(0) as u64,
                    base,
                };
            }
            let dt = if self.sur(3) {
                self.reel(0., 14.)
            } else {
                self.reel(0., 1.)
            };
            f.avancer(dt, false);
        }
        if self.sur(2) {
            f.vies = p.etat().lives + self.entier(3);
            f.derniere_perte = self.plan(1.2);
        }
        if self.sur(3) {
            let (compte, force) = (self.entier(40), self.reel(-0.2, 1.4));
            let (g, confort) = (self.tirer() as u32, self.sur(9));
            let q = self.plan(400.);
            let z = travel
                + if self.sur(8) {
                    self.reel(8000., 12000.)
                } else {
                    self.reel(-200., 3000.)
                };
            let ton = [self.reel(0., 1.), self.reel(0., 1.), self.reel(0., 1.)];
            let (ou, ton) = (
                v4(q.x as f32, q.y as f32, z, 0.),
                v4(ton[0], ton[1], ton[2], 1.),
            );
            f.contact(ou, ton, compte, force, g, confort);
        }
        if self.sur(3) {
            p.dater_choc((tick - i64::from(self.entier(120))).max(0));
        }
        if self.sur(3) {
            p.boost_visuel(self.reel(-0.5, 1.5));
        }
    }
    fn modeles(&mut self) -> Vec<Partie> {
        let mut m: Vec<_> = (0..17)
            .map(|_| {
                let ferro = self.sur(2);
                self.partie(ferro)
            })
            .collect();
        m[0].demarrer(Mode::EPISODE_1, 7, 1);
        m[1].demarrer_infini(77, 3, 2);
        m[2].reprendre_voyage_loot(&Point {
            reprise: Reprise {
                section: 12,
                bareme: 2,
                ..Reprise::default()
            },
            graine: 5,
            plan: 2,
        });
        m[3].demarrer_presentation(1, false);
        m[4].demarrer_arcade();
        for c in 0..7 {
            m[5 + c as usize].demarrer_voyage(c, c % 3 - 1);
        }
        m[12].demarrer(Mode::EPISODE_2, 49, 0);
        m[13].demarrer(Mode::EPISODE_1, 0, 1);
        // Juste avant les trois derniers chapitres.
        let ancres = m[5].releve().ancres;
        for c in 4..7 {
            m[10 + c].reprendre_voyage(&Reprise {
                section: ancres[c] - 1,
                bareme: 2,
                ..Reprise::default()
            });
        }
        m
    }
    fn syntheses(&mut self, n: i32) {
        let base = self.modeles();
        for _ in 0..n {
            let modele = self.entier(17) as usize;
            let mut p = base[modele].clone();
            let mut r = self.regard(&mut p);
            if self.sur(40) {
                let x = self.reel(20., 90.).into();
                p.dimensions(V::new(x, self.reel(30., 3000.).into()));
            }
            let travel = if self.sur(5) {
                self.reel(0., 200.)
            } else {
                self.reel(0., 4000.)
            };
            let mut ici = self.synthese(travel);
            // Une section assez longue pour que la suivante commence au bout
            // de la vue.
            if modele >= 14 && self.sur(2) {
                ici.longueur = self.reel(8000., 12500.);
            }
            // L'original suppose une première porte à la salle d'arcade et à
            // l'observatoire, ouverte pour celui-ci, et un bonus à l'essaim.
            let entree = p.releve().indice == 0;
            if p.arcade() && (entree || p.ancre_ici(3)) && ici.portes.is_empty() {
                ici.portes.push(Porte {
                    id: "porte-synthese".into(),
                    ..Porte::default()
                });
            }
            if p.ancre_ici(3) && ici.portes[0].trous.is_empty() {
                ici.portes[0].trous.push(Trou::default());
            }
            if p.ancre_ici(2) && ici.bonus.is_empty() {
                ici.bonus.push(Bonus {
                    id: "objet".into(),
                    genre: "pierce".into(),
                    ..Bonus::default()
                });
            }
            let suite = travel - ici.longueur;
            p.poser_section(ici);
            let suivante = self.synthese(suite);
            sortir!(self, p.poser_suivante(suivante));
            p.etat_mut().tick = self.entier(100000).into();
            self.placer(&mut p, travel);
            if !self.sur(3) {
                p.resituer_bille();
            }
            for i in 0..p.releve().ici.casses.len() {
                if self.sur(6) {
                    p.casser(i, false);
                }
            }
            for i in 0..p.releve().apercu.casses.len() {
                if self.sur(6) {
                    p.casser(i, true);
                }
            }
            self.animer(&mut p, &mut r);
            self.image(&mut p, &mut r);
            let (style, pas) = (self.entier(3), 4 + self.entier(12));
            self.jouer(&mut p, &mut r, style, pas, 4);
        }
    }
    /// Un sas isolé devant l'œil, pendant une vision.
    fn sas(&mut self, n: i32) {
        use GenreBonus::*;
        let mut base = [self.partie(false), self.partie(false)];
        base[0].demarrer_infini(77, 3, 2);
        base[1].demarrer_voyage(5, 0);
        for _ in 0..n {
            let mut p = base[self.entier(2) as usize].clone();
            let mut r = self.regard(&mut p);
            if self.sur(3) {
                (r.largeur, r.hauteur) = (1100., 690.);
                p.fenetre(1100., 690.);
            }
            if self.sur(10) {
                let x = self.reel(60., 300.).into();
                p.dimensions(V::new(x, self.reel(60., 300.).into()));
            }
            let travel = self.reel(100., 2500.);
            let mut ici = Section {
                longueur: if self.sur(5) {
                    travel + self.reel(200., 1500.)
                } else {
                    6000.
                },
                ..Section::default()
            };
            let longueur = ici.longueur;
            let mut z = travel + self.reel(-600., 700.);
            for _ in 0..1 + self.entier(3) {
                let mut g = Porte {
                    id: "sas".into(),
                    z,
                    epaisseur: self.parmi(&EPAISSEURS),
                    ..Porte::default()
                };
                let mut h = self.trou_au_hasard();
                if !self.sur(4) {
                    h.largeur = self.reel(200., 700.);
                    h.hauteur = self.reel(180., 600.);
                    h.x = self.reel(-80., 80.);
                    h.y = self.reel(-60., 60.);
                    if !self.sur(4) {
                        h.mode = "fixed".into();
                    }
                }
                // Ouverture tournée, contre une paroi.
                if self.sur(6) {
                    h.x = self.reel(-400., 400.);
                    h.rotation = self.parmi(&ANGLES);
                }
                g.trous.push(h);
                if self.sur(12) {
                    g.trous.push(self.trou_au_hasard());
                }
                if self.sur(30) {
                    g.trous.clear();
                }
                z += g.epaisseur
                    + if self.sur(4) {
                        self.reel(0., 80.)
                    } else {
                        self.reel(50., 1500.)
                    };
                ici.portes.push(g);
            }
            // Portes rangées à rebours : la plus proche n'est plus la première.
            if self.sur(4) {
                ici.portes.reverse();
            }
            p.poser_section(ici);
            if longueur < 6000. {
                // La section suivante a aussi ses sas, à portée de vue.
                let mut apres = Section {
                    longueur: 6000.,
                    ..Section::default()
                };
                let mut za = self.reel(0., 300.);
                for _ in 0..2 {
                    let mut g = Porte {
                        id: "sas".into(),
                        z: za,
                        epaisseur: self.parmi(&EPAISSEURS),
                        ..Porte::default()
                    };
                    let mut h = self.trou_au_hasard();
                    h.largeur = self.reel(260., 700.);
                    h.hauteur = self.reel(240., 600.);
                    h.x = self.reel(-60., 60.);
                    h.y = self.reel(-40., 40.);
                    h.mode = "fixed".into();
                    g.trous.push(h);
                    za += g.epaisseur + self.reel(100., 700.);
                    apres.portes.push(g);
                }
                sortir!(self, p.poser_suivante(apres));
            }
            let e = p.etat_mut();
            e.tick = self.entier(100000).into();
            e.travel = travel.into();
            e.speed = self.reel(0., 900.);
            p.resituer_bille();
            const VISIONS: [GenreBonus; 7] = [
                RealiteBleue,
                RealiteBleue,
                RealiteRouge,
                RealiteRouge,
                Lent,
                Perce,
                Brouillard,
            ];
            let genre = self.parmi(&VISIONS);
            r.effets.bonus(genre);
            let dt = if self.sur(4) {
                self.reel(0., 14.)
            } else {
                self.reel(0.3, 6.)
            };
            r.effets.avancer(dt, false);
            r.confort = self.sur(15);
            let (active, meme) = (!self.sur(8), !self.sur(8));
            let retard = i64::from(self.entier(420));
            let base = travel + self.reel(-900., 1400.);
            if self.mac() {
                let tick = p.etat().tick;
                r.collecte = Collecte {
                    active,
                    genre: if meme { genre } else { Rapide },
                    index: p.etat().stage,
                    span: longueur,
                    tick: tick as u64,
                    tick_collecte: (tick - retard).max(0) as u64,
                    base,
                };
            }
            self.image(&mut p, &mut r);
            self.jouer(&mut p, &mut r, 0, 3, 1);
        }
    }

    // --- Limites : ce que les autres scénarios n'atteignent pas -------------
    /// Figures du sas dans des scènes posées à la main : porte plus mince que
    /// 40, second sas plus proche que le premier, sas à zéro ou deux
    /// ouvertures, sas au seuil exact de distance.
    fn figures(&mut self, n: i32) {
        use GenreBonus::*;
        const MINCES: [f32; 6] = [10., 39.5, 40., 100., 220., 700.];
        const VISIONS: [GenreBonus; 5] =
            [RealiteBleue, RealiteBleue, RealiteRouge, RealiteRouge, Lent];
        for _ in 0..n {
            let mut image = Scene::default();
            let oeil = self.reel(-500., 3000.);
            image.vue.oeil.0[2] = oeil;
            let portes = 1 + self.entier(4);
            for _ in 0..portes {
                let secteur = i32::from(self.sur(3));
                let rang = self.entier(3);
                let large = !self.sur(6);
                let w = if large { 462. } else { self.reel(60., 300.) };
                let h = if large { 260. } else { self.reel(60., 300.) };
                let epaisseur = self.parmi(&MINCES);
                let mut g = PorteActive {
                    cle: secteur * 1000 + rang,
                    largeur: w,
                    hauteur: h,
                    epaisseur,
                    trous: Vec::new(),
                };
                let trous = if self.sur(8) { self.entier(3) } else { 1 };
                for _ in 0..trous {
                    let mut t = self.trou_au_hasard();
                    if !self.sur(4) {
                        t.largeur = self.reel(200., 700.);
                        t.hauteur = self.reel(180., 600.);
                        t.x = self.reel(-80., 80.);
                        t.y = self.reel(-60., 60.);
                    }
                    g.trous.push(t);
                }
                let decor = self.sur(4);
                let bord = self.entier(18);
                let loin = self.reel(300., 2400.);
                let d = match bord {
                    0 => 450.,
                    1 => 2100.,
                    2 => 2200.,
                    _ => loin,
                };
                let opacite = if self.sur(4) { self.reel(0., 1.) } else { 1. };
                let dessin = |pose: Pose, porte: i32| Dessin {
                    pose,
                    forme: Forme::Bloc,
                    secteur,
                    porte,
                };
                if decor {
                    image.objets.push(dessin(Pose::default(), -1));
                }
                let pose = Pose {
                    centre: v4(0., 0., oeil + d, Surface::Porte as i32 as f32),
                    teinte: v4(1., 1., 1., opacite),
                    ..Pose::default()
                };
                image.objets.push(dessin(pose, image.portes.len() as i32));
                image.portes.push(g);
            }
            let mut f = Effets::default();
            let genre = self.parmi(&VISIONS);
            f.bonus(genre);
            let dt = if self.sur(4) {
                self.reel(0., 14.)
            } else {
                self.reel(0.3, 6.)
            };
            f.avancer(dt, false);
            let confort = self.sur(12);
            sortir!(self, sas::oeil_actif(&f, confort));
            let motif = sas::oeil(&image, &f, confort, self.plateforme);
            sortir!(self, motif.len());
            for q in motif {
                sortir!(self, q);
            }
            if self.mac() {
                let ramure = sas::ramure(&image, &f, confort);
                sortir!(self, ramure.len());
                for q in ramure {
                    sortir!(self, q);
                }
            }
        }
    }
    /// Événements que la simulation n'émet jamais ainsi : prise de bord sans
    /// le drapeau, choc de porte, d'obstacle ou de bumper sans contact visuel.
    /// Les bonus restent de rang 0 à 15.
    fn evenements(&mut self, n: i32) {
        let mut base = self.partie(false);
        base.demarrer_infini(77, 3, 2);
        for _ in 0..n {
            let mut p = base.clone();
            let mut r = self.regard(&mut p);
            r.demo = true;
            if !self.sur(4) {
                p.fenetre(1280., 720.);
                (r.largeur, r.hauteur) = (1280., 720.);
            }
            let tick = self.entier(100000);
            let travel = self.reel(300., 3000.);
            let speed = self.reel(0., 900.);
            let ball = self.plan(1.);
            let velocity = self.plan(1.5);
            let depth = self.reel(0., 3300.);
            let vz = self.reel(-3200., 3200.);
            let stuck = self.sur(8);
            let lives = 1 + self.entier(5);
            let e = p.etat_mut();
            e.tick = tick.into();
            e.travel = travel.into();
            e.speed = speed;
            e.ball = ball.into();
            e.ball_velocity = velocity.into();
            e.ball_depth = depth;
            e.ball_depth_velocity = vz;
            e.ball_stuck = stuck;
            e.service_differe = false;
            e.lives = lives;
            let pas = 1 + self.entier(4);
            for _ in 0..pas {
                p.etat_mut().tick += 1;
                p.evenements_mut().clear();
                for _ in 0..self.entier(4) {
                    let sorte = self.entier(12) as u8;
                    let ball = self.plan(1.1);
                    let depth = self.reel(0., 3400.);
                    let (rang, axes) = (self.entier(16), self.entier(5) - 1);
                    let clutch = self.sur(4);
                    p.evenements_mut().push(Evenement {
                        genre: sorte,
                        ball: ball.into(),
                        depth,
                        strength: 0.,
                        combo: 0,
                        aux: if sorte == genre::BONUS { rang } else { axes },
                        clutch,
                    });
                }
                if self.sur(6) {
                    let e = p.etat_mut();
                    e.lives = (e.lives - 1).max(0);
                }
                let neon = scene::palette_neon(&p.section().theme, r.palette);
                r.effets.pas(&p, neon, r.confort, false);
                let vision = r.effets.dose_capsule(r.confort) > 0.001;
                r.realisateur
                    .pas(&p, r.demo, r.confort, r.largeur, r.hauteur, vision);
                self.resume(&r.effets);
                sortir!(self, r.realisateur);
                sortir!(self, realisation::rebond_porteur(&p));
                sortir!(self, realisation::action_visible(&p));
                sortir!(self, realisation::action_bientot(&p, 0.76));
                self.effets(&r.effets, p.monde(), p.boost());
                if self.sur(5) {
                    r.confort = !r.confort;
                }
            }
        }
    }
    /// Objets au bout de la vue, section suivante qui commence là où la vue
    /// s'arrête, et billes posées sur le raccord, à un cran près.
    fn lointains(&mut self, n: i32) {
        let mut base = [self.partie(false), self.partie(false)];
        base[0].demarrer_infini(77, 3, 2);
        base[1].demarrer_voyage(5, 0);
        for _ in 0..n {
            let mut p = base[self.entier(2) as usize].clone();
            let mut r = self.regard(&mut p);
            let travel = self.reel(0., 4000.);
            let mut ici = self.synthese(travel);
            let sorte = self.entier(3);
            let longue = self.reel(12500., 30000.);
            let juste = travel + self.reel(11200., 12000.);
            let courte = travel + self.reel(100., 3000.);
            ici.longueur = match sorte {
                0 => longue,
                1 => juste,
                _ => courte,
            };
            // La vue s'arrête à 11 998 de l'œil, lui-même en retrait de la
            // raquette.
            if sorte < 2 {
                for g in &mut ici.portes {
                    if self.sur(2) {
                        g.z = travel + self.reel(11000., 12600.);
                    }
                }
                for o in &mut ici.obstacles {
                    if self.sur(2) {
                        o.z = travel + self.reel(11000., 12600.);
                    }
                }
                for b in &mut ici.bonus {
                    if self.sur(2) {
                        b.z = travel + self.reel(11000., 12600.);
                    }
                }
                for a in &mut ici.aimants {
                    if self.sur(2) {
                        a.z = travel + self.reel(11000., 12600.);
                    }
                }
            }
            // Mêmes garanties que les sections de synthèse.
            let entree = p.releve().indice == 0;
            if p.arcade() && (entree || p.ancre_ici(3)) && ici.portes.is_empty() {
                ici.portes.push(Porte {
                    id: "porte-synthese".into(),
                    ..Porte::default()
                });
            }
            if p.ancre_ici(3) && ici.portes[0].trous.is_empty() {
                ici.portes[0].trous.push(Trou::default());
            }
            if p.ancre_ici(2) && ici.bonus.is_empty() {
                ici.bonus.push(Bonus {
                    id: "objet".into(),
                    genre: "pierce".into(),
                    ..Bonus::default()
                });
            }
            let suite = travel - ici.longueur;
            p.poser_section(ici);
            let suivante = self.synthese(suite);
            sortir!(self, p.poser_suivante(suivante));
            p.etat_mut().tick = self.entier(100000).into();
            self.placer(&mut p, travel);
            if sorte == 2 {
                let raccord = p.section().longueur - p.etat().travel as f32;
                let crans = [raccord, raccord.next_down(), raccord.next_up()];
                let depth = self.parmi(&crans);
                let billes = crans.map(|cran| (self.plan(1.), cran));
                let e = p.etat_mut();
                e.ball_stuck = false;
                e.service_differe = false;
                e.ball_depth = depth;
                e.extras = Extras::default();
                for (q, cran) in billes {
                    e.extras.ajouter(Extra {
                        p: q.into(),
                        z: cran,
                        ..Extra::default()
                    });
                }
            }
            p.resituer_bille();
            self.animer(&mut p, &mut r);
            self.image(&mut p, &mut r);
            self.image(&mut p, &mut r);
        }
    }

    // --- Fonctions seules ---------------------------------------------------
    fn taille(&mut self, borne: f32) -> Taille {
        let largeur = self.nombre64(0., borne);
        Taille {
            largeur,
            hauteur: self.nombre64(0., borne),
        }
    }
    fn formats(&mut self, n: i32) {
        for _ in 0..n {
            let (a, b) = (self.taille(2000.), self.taille(3000.));
            let x = self.nombre64(-500., 500.);
            let o = Origine {
                x,
                y: self.nombre64(-500., 500.),
            };
            let c = format::centrer(o, a, b);
            let (vol, aide) = (self.sur(2), self.sur(2));
            sortir!(self, c.x, c.y, format::portrait(a));
            sortir!(self, format::fige_monde(vol, aide), format::ajuster(a, b));
            for vertical in [false, true] {
                let f = format::proposer(a, b, vertical);
                sortir!(self, f.contenu, f.minimum);
            }
            let base = self.nombre(100., 900.);
            let aspect = if self.sur(3) {
                self.nombre64(0., 3.)
            } else {
                self.reel(0.3, 1.1).into()
            };
            let demi = [self.nombre64(100., 700.), self.nombre64(100., 700.)];
            let oeil = [self.nombre64(-300., 300.), self.nombre64(-300., 300.)];
            let profondeur = if self.sur(3) {
                self.nombre64(0., 900.)
            } else {
                self.reel(100., 900.).into()
            };
            sortir!(
                self,
                format::focale_affichee(base, aspect, demi, oeil, profondeur)
            );
        }
    }
    fn cycles(&mut self, n: i32) {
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
                let geste = self.entier(7);
                let (a, b) = (!self.sur(5), !self.sur(5));
                match geste {
                    0..=2 => {
                        sortir!(self, c.prochain(t, a, b).unwrap_or(-1));
                    }
                    3 => {
                        sortir!(self, c.geste(t));
                    }
                    4 => {
                        let fin = self.sur(6);
                        sortir!(self, c.a_rendre(t, fin));
                    }
                    5 if self.mac() => {
                        sortir!(self, c.lancer_presentation(t), c.presentation());
                    }
                    _ => {}
                }
                sortir!(self, c.actif(), c.a_rendre(t, false));
                sortir!(self, c.a_rendre(t + 50., false));
                if self.mac() {
                    sortir!(self, c.presentation());
                }
            }
        }
    }
    fn plans(&mut self, n: i32) {
        use realisation::{Point, navette_cadree, regarder};
        const GENRES: [Genre; 4] = [
            Genre::Cockpit,
            Genre::Poursuite,
            Genre::Laterale,
            Genre::Passage,
        ];
        const HAUTS: [f32; 5] = [260., 260., 480., 45., 300.];
        let point = |x, y, z| Point { x, y, z };
        for _ in 0..n {
            let (l, h) = (self.nombre64(0., 3000.), self.nombre64(0., 1500.));
            sortir!(self, realisation::format(l, h));
            let oeil = point(
                self.nombre(-400., 400.),
                self.nombre(-200., 200.),
                self.nombre(0., 5000.),
            );
            let x = if self.sur(6) {
                oeil.x
            } else {
                self.reel(-100., 100.)
            };
            let y = if self.sur(6) {
                oeil.y
            } else {
                self.reel(-100., 100.)
            };
            let z = if self.sur(6) {
                oeil.z
            } else {
                oeil.z + self.reel(-100., 600.)
            };
            let focale = self.nombre(100., 600.);
            let genre = self.parmi(&GENRES);
            let q = regarder(genre, oeil, point(x, y, z), focale);
            sortir!(self, q);
            let z = if self.sur(3) {
                f64::from(oeil.z) + f64::from(self.reel(-200., 700.))
            } else {
                self.nombre64(0., 5000.)
            };
            let aspect = if self.sur(4) {
                self.nombre(0., 3.)
            } else {
                self.reel(1.3, 2.4)
            };
            let demi = if self.sur(4) {
                self.nombre(0., 500.)
            } else {
                self.reel(40., 500.)
            };
            sortir!(self, navette_cadree(&q, z, aspect, demi));
            // Les plans du réalisateur, autour d'une navette placée.
            let zn = self.reel(200., 4000.);
            let cote = if self.sur(2) { 1f32 } else { -1. };
            let limite = self.reel(200., 600.);
            let a = regarder(
                Genre::Poursuite,
                point(cote * 145., -92., zn - 345.),
                point(0., -10., zn + 24.),
                377.,
            );
            let u = self.reel(0., 1.);
            let large = |borne: f32| if limite < borne { limite } else { borne };
            let b = regarder(
                Genre::Laterale,
                point(cote * large(300.), -65., zn - 105. - 65. * u),
                point(0., -12., zn + 18.),
                355.,
            );
            let fixe = zn + self.reel(-200., 400.);
            let c = regarder(
                Genre::Passage,
                point(cote * large(280.), -75., fixe),
                point(0., -12., zn + 13.),
                352.,
            );
            let usuel = self.sur(3);
            let (rapport, commun, autre) = (
                self.reel(1.4, 2.5),
                self.parmi(&HAUTS),
                self.reel(50., 500.),
            );
            let haut = if usuel { commun } else { autre };
            sortir!(self, a, b, c);
            for q in [a, b, c] {
                sortir!(self, navette_cadree(&q, zn.into(), rapport, haut));
            }
            let devant = self.reel(0., 3000.);
            let section = self.synthese(devant);
            let mini = self.nombre64(0., 5000.);
            let maxi = if self.sur(3) {
                self.nombre64(0., 5000.)
            } else {
                mini + f64::from(self.reel(0., 900.))
            };
            sortir!(self, realisation::volume_libre(&section, mini, maxi));
        }
    }
    fn monde(&mut self, large: f32, haut: f32) -> V {
        let x = if self.sur(4) {
            self.nombre(0., 800.)
        } else {
            self.reel(200., large)
        };
        let y = if self.sur(4) {
            self.nombre(0., 800.)
        } else {
            self.reel(200., haut)
        };
        V::new(x.into(), y.into())
    }
    fn visions(&mut self, n: i32) {
        #[rustfmt::skip]
        const NOMS: [&str; 22] = [
            "life", "LIFE", "bigger", "smaller", "x2", "X2", "shield", "fog", "glue", "Glue", "slow", "fast",
            "pierce", "multi", "twin", "ganja", "realite-rouge", "realite-bleue", "Realite-Bleue", "", "autre", "vie",
        ];
        for nom in NOMS {
            sortir!(self, effets::type_capsule(nom) as u8);
        }
        for (genre, _) in GenreBonus::TOUS {
            let q = effets::profil_capsule(genre);
            sortir!(
                self,
                q.couleur,
                q.vision,
                q.radio,
                q.motif as i32,
                q.capsule
            );
            sortir!(self, effets::relief_capsule(genre, true) as i32);
            sortir!(self, effets::relief_capsule(genre, false) as i32);
            sortir!(
                self,
                effets::vision_sculptee(genre),
                effets::variante_optique(genre),
                effets::duree_audio(genre),
                effets::duree_capsule(genre)
            );
            if self.mac() {
                sortir!(self, sas::illusion(genre) as i32);
            }
        }
        for _ in 0..n {
            sortir!(self, effets::lisse(self.nombre(-1., 2.)));
            let monde = self.monde(700., 500.);
            let bille = self.plan(1.3);
            let profondeur = self.nombre64(-100., 9000.);
            sortir!(self, effets::position(bille, profondeur, monde));
            let mut e = Evenement {
                genre: genre::PAROI,
                ball: self.plan(1.1).into(),
                depth: self.reel(0., 3400.),
                strength: 0.,
                combo: 0,
                aux: self.entier(5) - 1,
                clutch: false,
            };
            if self.sur(6) {
                e.ball[0] = if self.sur(2) { 0. } else { -0. };
            }
            if self.sur(6) {
                e.ball[1] = if self.sur(2) { 0. } else { -0. };
            }
            let trajet = self.reel(0., 9000.).into();
            sortir!(self, effets::impact_paroi(&e, trajet, monde));
            let x = Fissure {
                bille: self.plan(1.4),
                graine: self.tirer() as u32 & 0x7fff_ffff,
                flash: self.reel(0., 1.),
            };
            let indice = self.entier(7);
            self.fentes(&x, indice, monde);
        }
        // Une suite d'appels, comme en font les hôtes et leurs contrôles.
        for _ in 0..n / 4 {
            let mut f = Effets::default();
            let mut confort = false;
            let monde = V::new(462., 260.);
            for i in 0..40 {
                let geste = self.entier(9);
                let genre = self.genre();
                let dt = if self.sur(4) {
                    self.reel(0., 12.)
                } else {
                    self.reel(0., 0.4)
                };
                let q = self.plan(500.);
                let ou = v4(q.x as f32, q.y as f32, self.reel(0., 9000.), 0.);
                let ton = V4([(); 4].map(|()| self.reel(0., 1.)));
                let (compte, force) = (self.entier(120), self.reel(-0.5, 1.5));
                let g = self.tirer() as u32;
                let vies = self.entier(7) - 1;
                match geste {
                    0 => f.bonus(genre),
                    1 => f.accent_arcade(genre),
                    2 => f.avancer(dt, confort),
                    3 => f.contact(ou, ton, compte, force, g, confort),
                    4 => {
                        let graine = if self.sur(5) { 0 } else { g };
                        f.lancer(ou, ton, compte, force, graine, confort);
                    }
                    5 => {
                        sortir!(self, f.amorcer_onde(ou));
                    }
                    6 => {
                        f.derniere_perte = self.plan(1.);
                        f.pertes(vies, g);
                    }
                    7 => confort = !confort,
                    _ => {
                        f.prise = self.reel(-0.2, 1.);
                        f.qualite = self.entier(3);
                    }
                }
                self.resume(&f);
                if i % 8 == 7 {
                    let boost = self.reel(-0.5, 1.5);
                    self.effets(&f, monde, boost);
                }
            }
        }
    }
    fn teintes(&mut self, n: i32) {
        for _ in 0..n {
            let t = Theme {
                teinte: if self.sur(3) {
                    self.reel(-3., 4.)
                } else {
                    self.reel(0., 1.)
                },
                saturation: self.reel(0., 1.),
                ..Theme::default()
            };
            let (valeur, saturation) = (self.reel(0., 1.), self.reel(0., 1.));
            let decalage = if self.sur(2) { 0. } else { self.reel(-1., 1.) };
            sortir!(self, scene::teinte(&t, valeur, saturation, decalage));
            sortir!(self, scene::palette_neon(&t, false));
            sortir!(self, scene::palette_neon(&t, true));
            let raquette = self.reel(0., 4000.);
            let oeil = raquette - self.reel(100., 600.);
            let entree = raquette + self.reel(-900., 900.);
            let sortie = entree + self.reel(0., 700.);
            sortir!(
                self,
                scene::opacite_obstacle(raquette, oeil, entree, sortie)
            );
            let h = self.trou_au_hasard();
            let monde = if self.sur(2) {
                V::new(462., 260.)
            } else {
                V::new(360., 480.)
            };
            let temps = self.reel(0., 300.);
            let actuel = h.avec(portes::ouvrir((&h).into(), temps, monde));
            let [cadre, rotation] = scene::passage(&actuel);
            sortir!(
                self,
                scene::tempo(&h, &actuel, temps, monde),
                cadre,
                rotation
            );
            let mut image = Scene::default();
            image.vue.monde.0[2] = raquette;
            image.vue.oeil.0[2] = oeil;
            let face = raquette + self.reel(-700., 300.);
            let dos = face + self.reel(40., 700.);
            let fin = dos + self.reel(-100., 3000.);
            sortir!(self, image.opacite_sortie(face, dos, fin));
        }
    }
}

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let [branche, flux, graine, taille, scenarios @ ..] = &args[..] else {
        panic!("usage : scene_c1 mac|win flux graine taille scénario…");
    };
    let origine = graine.parse().expect("graine");
    let k: i32 = taille.parse().expect("taille");
    assert!(essais::fixer_graines(0x0123_4567_89ab_cdef));
    let sortie = File::create(flux).expect("ouverture du flux");
    let mut b = Banc {
        graine: origine,
        plateforme: match branche.as_str() {
            "mac" => Plateforme::Mac,
            "win" => Plateforme::Windows,
            _ => panic!("branche inconnue"),
        },
        sortie: BufWriter::with_capacity(1 << 20, sortie),
    };
    for nom in scenarios {
        b.graine = origine;
        match nom.as_str() {
            "parties" => b.parties(8 * k),
            "demos" => b.demos(2 + k),
            "voyages" => b.voyages(k),
            "syntheses" => b.syntheses(700 * k),
            "sas" => b.sas(1200 * k),
            "limites" => {
                b.figures(3000 * k);
                b.evenements(600 * k);
                b.lointains(500 * k);
            }
            "unites" => {
                b.formats(4000 * k);
                b.cycles(300 * k);
                b.plans(4000 * k);
                b.visions(4000 * k);
                b.teintes(6000 * k);
            }
            _ => panic!("scénario inconnu : {nom}"),
        }
    }
    b.sortie.flush().expect("fin du flux");
}
