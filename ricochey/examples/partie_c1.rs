//! Règles de partie de C1, côté Rust de `controles/partie-c1.cpp` : même
//! tirage, mêmes appels et même flux binaire. Lancer
//! `controles/comparer-partie.sh`.
use ricochey::bille_tenue;
use ricochey::boss;
use ricochey::infini::Plateforme;
use ricochey::modes::Mode;
use ricochey::partie::essais::{self, Masques, Passage};
use ricochey::partie::pilote_voyage::PiloteVoyage;
use ricochey::partie::trajet::{Curseur, Refus, Repere, Sens, Trajet};
use ricochey::partie::{ContactVisuel, Obstruction, Partie, PointVue, VueSasMobile, repos};
use ricochey::partie::{reprise_ui, souris};
use ricochey::reprise::{Point, Reprise};
use ricochey::simulation::{Commandes, Etat, Extra, Extras};
use ricochey::types::*;
use ricochey::volumes::P;
use ricochey::voyage as virage;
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
    [f64; 2]: |p| [p[0], p[1]],
    V: |p| [p.x, p.y],
    P: |p| [p.x, p.y, p.z],
    virage::V: |p| [p.0, p.1, p.2],
    PointVue: |p| [p.x, p.y, p.z],
    VueSasMobile: |v| [v.pose, v.tick, v.section, v.face, v.confort],
    Repere: |r| [r.centre, r.droite, r.haut, r.avant, r.monde(3., -7.)],
    Reprise: |r| [r.section, r.polarite, r.score, r.vies, r.tick, r.bouclier, r.bareme],
    Option<Obstruction>: |o| [o.map_or(0, |o| o as i32)],
    Commandes: |c| [c.x, c.y, c.absolue, c.avance, c.turbo, c.lancer, c.invincible, c.limite],
}
impl<T: Valeur> Valeur for [T] {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        self.len().ecrire(f)?;
        self.iter().try_for_each(|x| x.ecrire(f))
    }
}
impl Valeur for Option<&Point> {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        self.is_some().ecrire(f)?;
        self.map_or(Ok(()), |p| {
            p.reprise.ecrire(f)?;
            p.graine.ecrire(f)?;
            p.plan.ecrire(f)
        })
    }
}

struct Banc {
    graine: u64,
    plateforme: Plateforme,
    #[cfg_attr(not(target_os = "macos"), expect(dead_code))]
    dossier: String,
    sortie: BufWriter<File>,
}
macro_rules! sortir {
    ($b:expr, $($x:expr),+ $(,)?) => {$(
        Valeur::ecrire(&$x, &mut $b.sortie).expect("écriture du flux");
    )+};
}

struct Joueur {
    style: usize,
    cible: V,
    turbo: bool,
    avance: bool,
    stage: i32,
    indice: i32,
    suivis: [VueSasMobile; 2],
}
impl Joueur {
    fn new(style: usize) -> Self {
        Self {
            style,
            cible: V::NUL,
            turbo: false,
            avance: true,
            stage: -2,
            indice: -2,
            suivis: Default::default(),
        }
    }
}

#[rustfmt::skip]
const FENETRES: [(f64, f64); 16] = [
    (1280., 720.), (1100., 690.), (440., 680.), (800., 600.), (3000., 1000.), (720., 1280.), (1240., 800.),
    (1252., 800.), (1000., 1000.), (0., 0.), (-4., 5.), (1265., 808.), (1273.846, 800.), (1298.4616, 800.),
    (1313.846, 800.), (1243.077, 800.),
];
#[rustfmt::skip]
const FORMES: [&str; 15] = [
    "rect", "rect", "rectangle", "", "Rect", "round", "ROUND", "circle", "ellipse", "triangle", "Triangle",
    "losange", "diamond", "Diamond", "hexagone",
];
#[rustfmt::skip]
const MODES_TROU: [&str; 13] = [
    "fixed", "fixed", "fixed", "elevator", "elevator", "iris", "slider", "slide", "double_guillotine", "grow",
    "porte", "door", "SLIDER",
];
const AXES: [&str; 5] = ["x", "y", "X", "Y", "z"];
#[rustfmt::skip]
const GENRES: [&str; 11] = [
    "block", "block", "block", "boss", "BOSS", "bumper", "Bumper", "electric", "Electric", "brique-prisme",
    "drone",
];
#[rustfmt::skip]
const SOLIDES: [&str; 9] = [
    "box", "box", "pyramid", "cone", "cylinder", "sphere", "sphere", "Sphere", "plank",
];
#[rustfmt::skip]
const MODES_OBSTACLE: [&str; 11] = [
    "fixed", "fixed", "fixed", "move_x", "move_x", "move_y", "move_y", "move_ab", "move_ab", "Move_X", "spin",
];
#[rustfmt::skip]
const OBJETS: [&str; 18] = [
    "life", "bigger", "smaller", "x2", "shield", "fog", "glue", "realite-rouge", "realite-bleue", "ganja", "slow",
    "fast", "pierce", "multi", "multi", "twin", "GLUE", "autre",
];
const EPAISSEURS: [f32; 8] = [10., 40., 100., 220., 220., 500., 700., 900.];
const ANGLES: [f32; 10] = [0., 0., 0., 0.005, 0.01, 0.0100001, 30., -45., 90., 170.];
#[rustfmt::skip]
const LIMITES: [f64; 9] = [0., -1., f64::NAN, f64::INFINITY, 1e-300, 1e300, 45., 90., 90.5];

#[rustfmt::skip]
const BORNES: [i32; 13] = [
    i32::MIN, -1, 0, 1, 3, 4, 5, 6, 49, 50, 999_999_999, 1_000_000_000, i32::MAX,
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
    fn reel64(&mut self, a: f32, b: f32) -> f64 {
        self.reel(a, b).into()
    }
    fn parmi<T: Copy>(&mut self, valeurs: &[T]) -> T {
        valeurs[self.entier(valeurs.len() as i32) as usize]
    }
    fn plan(&mut self, k: f32) -> V {
        let x = self.reel64(-k, k);
        V::new(x, self.reel64(-k, k))
    }
    fn atelier(&self) -> bool {
        self.plateforme == Plateforme::Mac
    }
    fn partie(&self, ferro: bool) -> Partie {
        Partie::new(ferro, self.plateforme)
    }

    #[rustfmt::skip]
    fn trou(&mut self, h: &Trou) {
        sortir!(self, *h.forme, *h.mode, *h.axe, h.rotation, h.x, h.y, h.largeur, h.hauteur, h.periode,
            h.amplitude, h.phase, h.ouverture, h.fermeture, h.transition, h.contour);
    }
    #[rustfmt::skip]
    fn section(&mut self, n: &Section) {
        let t = &n.theme;
        sortir!(self, *n.nom, *n.statut, *n.orientation, *n.conseil, n.temps_auteur, n.longueur);
        sortir!(self, t.teinte, t.saturation, t.valeur, t.arc_en_ciel, *t.sol, *t.lumiere, *t.mur, t.atelier_musical);
        sortir!(self, t.galerie_abyssale, t.atelier_magnetique, t.arcade_fantome);
        sortir!(self, n.portes.len(), n.obstacles.len(), n.bonus.len(), n.aimants.len(), n.arrivees.len());
        for g in &n.portes {
            sortir!(self, *g.id, *g.habillage, *g.couleur, g.z, g.x, g.y, g.largeur, g.hauteur, g.epaisseur, g.vies,
                g.opaque, g.cassable, g.trous.len());
            for h in &g.trous {
                self.trou(h);
            }
        }
        for o in &n.obstacles {
            sortir!(self, *o.id, *o.genre, *o.mode, *o.forme, *o.butin, *o.couleur, o.z, o.x, o.y, o.x2, o.y2,
                o.largeur, o.hauteur, o.profondeur, o.amplitude, o.vitesse, o.phase, o.angle, o.rotation_x,
                o.rotation_y, o.trajet, o.pause, o.vies, o.cube, o.verrouille, o.cassable);
        }
        for b in &n.bonus {
            sortir!(self, *b.id, *b.genre, b.z, b.x, b.y);
        }
        for a in &n.aimants {
            sortir!(self, *a.id, a.z, a.cote, a.x, a.y, a.rotation_x, a.rotation_y, a.rotation_z, a.taille,
                a.epaisseur, a.portee, a.force, a.verrouille);
        }
        for f in &n.arrivees {
            sortir!(self, *f.id, f.z, f.verrouillee);
        }
    }
    #[rustfmt::skip]
    fn etat(&mut self, e: &Etat) {
        sortir!(self, e.tick, e.travel, e.speed, e.stage_time, e.paddle, e.ball, e.ball_velocity, e.ball_depth,
            e.ball_depth_velocity, e.score, e.bounces, e.stage, e.lives, e.combo, e.random_state, e.mode,
            e.timeout_count, e.combo_timer, e.score_multiplier_time, e.fog_time, e.glue_arm_time, e.pierce_time,
            e.fast_time, e.stuck_hold_time, e.ball_stuck, e.service_differe, e.advance_was_held);
        sortir!(self, e.paddle_bonus_scale, e.distance_score_carry, e.shield, e.ball_spin, e.smoothed_paddle_delta,
            e.volleys, e.extras.nombre);
        for b in e.extras.actives() {
            sortir!(self, b.p, b.v, b.z, b.vz, b.spin);
        }
        sortir!(self, e.twin_active, e.twin_time, e.twin_paddle);
    }
    fn contact(&mut self, c: &ContactVisuel) {
        let o = &c.origine;
        sortir!(self, c.genre as u8, c.bille, c.profondeur, c.surface);
        sortir!(self, *o.matiere, o.secteur, o.longueur, o.ouverture);
        sortir!(self, o.electrique, o.indice);
    }
    fn masques(&mut self, m: &Masques) {
        sortir!(self, *m.portes, *m.obstacles, *m.vies, *m.casses);
    }
    fn vues(&mut self, p: &Partie, j: &mut Joueur) {
        for (confort, suivi) in [false, true].into_iter().zip(&mut j.suivis) {
            sortir!(self, p.focale(confort), p.vue_securisee(confort));
            sortir!(self, p.vue_jeu_securisee(suivi, confort), *suivi);
        }
        sortir!(self, p.obstruction_demo(), p.pilote_presentation());
    }

    fn releve(&mut self, p: &Partie, j: &mut Joueur, complet: bool) {
        self.etat(p.etat());
        sortir!(self, p.evenements().len());
        for e in p.evenements() {
            sortir!(
                self, e.genre, e.ball, e.depth, e.strength, e.combo, e.aux, e.clutch
            );
        }
        sortir!(self, p.contacts().len());
        for c in p.contacts() {
            self.contact(c);
        }
        let r = p.releve();
        sortir!(self, p.impact_porte(), p.impact_obstacle(), p.boost());
        sortir!(
            self,
            p.choc_coque(),
            r.choc_coque_tick,
            r.ouverture_boss_tick
        );
        sortir!(self, r.indice, p.victoire(), p.arcade(), r.sortie_arcade);
        sortir!(self, r.charge_expiree, r.ouverture_arcade, p.polarite());
        sortir!(
            self,
            r.charge_prise_archive,
            r.balises_rangees,
            r.pose_forcee
        );
        sortir!(self, r.voyage_long, if p.ferro() { 2 } else { 1 });
        self.masques(&r.ici);
        sortir!(self, r.indice_apercu);
        self.masques(&r.apercu);
        let s = r.simulation;
        sortir!(self, s.virage, s.ramassage, s.rapide, s.difficulte);
        sortir!(
            self,
            V::from(s.demi),
            p.monde(),
            p.demi_raquette(),
            p.temps()
        );
        for i in -1..=p.section().bonus.len() as i32 {
            sortir!(self, p.pris(i));
        }
        for i in 0..p.section().obstacles.len() + 2 {
            let i = i.wrapping_sub(1);
            sortir!(self, p.casse(i), p.casse_apercu(i));
        }
        for n in [Some(p.section()), p.suivante()].into_iter().flatten() {
            for g in &n.portes {
                sortir!(self, g.trous.len());
                for h in &g.trous {
                    sortir!(self, h.x, h.largeur, h.hauteur);
                }
            }
        }
        let (stage, indice) = (p.etat().stage, r.indice as i32);
        if (j.stage, j.indice) != (stage, indice) {
            (j.stage, j.indice) = (stage, indice);
            self.changement(p, indice);
        }
        if complet {
            sortir!(self, p.cibles_arcade(), p.noyaux_detruits());
            sortir!(self, p.loot_en_vol(), p.collecte_raquette());
            sortir!(self, p.charge_prise(), p.charge_expiree());
            sortir!(self, p.perdu(), p.victoire(), p.sauvegarde_voyage());
            sortir!(self, p.point_voyage_loot(), s.empreinte_trajet());
            sortir!(self, p.pilote());
            self.vues(p, j);
        }
    }
    fn changement(&mut self, p: &Partie, indice: i32) {
        let r = p.releve();
        self.section(p.section());
        sortir!(self, p.suivante().is_some());
        if let Some(n) = p.suivante() {
            self.section(n);
        }
        sortir!(self, p.indice_suivant(), p.nombre_sections(), p.arcade());
        sortir!(self, p.voyage_long(), p.longueur_voyage(), p.debut_virage());
        sortir!(
            self,
            p.sortie_arcade(),
            p.charge_expiree(),
            p.charge_prise()
        );
        sortir!(self, p.polarite(), p.cibles_arcade(), p.noyaux_detruits());
        sortir!(self, *p.titre());
        for a in r.ancres {
            sortir!(self, a);
        }
        for i in -1..8 {
            sortir!(self, p.ancre_ici(i), p.ancre(i, indice + 1));
        }
        for i in [-3, indice, indice + 1, 400] {
            sortir!(self, p.chapitre(i));
        }
        sortir!(
            self,
            r.graine_infini,
            r.position_infini,
            r.difficulte_infini
        );
        sortir!(self, r.loot_en_vol, r.vitrine_demo, r.largeur_vitrine);
    }

    fn fenetre(&mut self, p: &mut Partie) {
        let (largeur, hauteur) = self.parmi(&FENETRES);
        p.fenetre(largeur, hauteur);
    }

    fn commander(&mut self, p: &Partie, j: &mut Joueur) -> Commandes {
        let e = p.etat();
        match j.style {
            0 => Commandes {
                lancer: e.ball_stuck,
                ..p.pilote()
            },
            1 | 5 => {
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
                if j.style == 5 {
                    c.invincible = true;
                    if self.sur(4) {
                        c.limite = e.travel + self.reel64(0., 30.);
                    }
                }
                c
            }
            2 | 3 => {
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
            _ => p.pilote_presentation(),
        }
    }
    /// Un trajet joué. `soutien` rend des vies pour voir la suite du parcours.
    fn jouer(&mut self, p: &mut Partie, style: i32, n: i32, soutien: bool, cadence: i32) {
        let mut j = Joueur::new(style as usize);
        self.releve(p, &mut j, true);
        for t in 0..n {
            let c = self.commander(p, &mut j);
            p.pas(&c);
            self.releve(p, &mut j, t % cadence == 0);
            if soutien && p.etat().lives < 3 {
                p.etat_mut().lives = 5;
            }
            if self.sur(3000) {
                self.fenetre(p);
            }
            if p.perdu() || p.victoire() {
                p.pas(&c);
                self.releve(p, &mut j, true);
                p.rejouer();
                self.releve(p, &mut j, true);
            }
        }
    }
    fn trajet(&mut self, p: &mut Partie, style: i32, n: i32) {
        self.jouer(p, style, n, true, 7);
    }

    // --- Départs et parcours réels ---------------------------------------
    fn campagnes(&mut self, n: i32) {
        for k in 0..n {
            for mode in [
                Mode::EPISODE_1,
                Mode::EPISODE_2,
                Mode::EPISODE_3,
                Mode::DEFI,
            ] {
                let ferro = self.sur(2);
                let mut p = self.partie(ferro);
                self.fenetre(&mut p);
                let stage = match k {
                    0 => -3,
                    1 => 49,
                    _ => self.entier(52),
                };
                let difficulte = self.entier(5) - 1;
                sortir!(self, p.demarrer(mode, stage, difficulte));
                // L'appel C++ évalue ses arguments de gauche à droite.
                let style = self.entier(6);
                let soutien = !self.sur(4);
                self.jouer(&mut p, style, if k == 1 { 9000 } else { 3000 }, soutien, 7);
                p.rejouer();
                self.trajet(&mut p, 0, 600);
            }
        }
    }
    fn arcades(&mut self, n: i32) {
        for k in 0..n {
            let mut p = self.partie(true);
            self.fenetre(&mut p);
            sortir!(self, p.demarrer_arcade());
            if k % 3 == 1 {
                p.etat_mut().pierce_time = 60.;
            }
            if k % 3 == 2 {
                for i in 0..5 {
                    p.casser(i, false);
                    p.vider_vies(i);
                }
            }
            self.trajet(&mut p, i32::from(k % 2 != 0), 7000);
            p.rejouer();
            let style = self.entier(6);
            self.trajet(&mut p, style, 500);
        }
    }
    fn voyages(&mut self, n: i32) {
        for k in 0..n {
            let debut = if k < 7 { k } else { self.entier(9) - 1 };
            let polarite = if k < 7 { k % 3 - 1 } else { self.entier(5) - 2 };
            let ferro = self.sur(2);
            let mut p = self.partie(ferro);
            self.fenetre(&mut p);
            sortir!(self, p.demarrer_voyage(debut, polarite));
            if k == 0 {
                for s in p.releve().sections {
                    self.section(s);
                }
            }
            let style = if k % 5 == 4 { 1 } else { self.entier(6) };
            self.trajet(&mut p, style, 2500);
            if self.sur(3) {
                p.rejouer();
                self.trajet(&mut p, 0, 200);
            }
        }
        // Chaque section du Voyage, puis son raccord avec la suivante.
        for i in 0..160 {
            let mut p = self.partie(false);
            self.fenetre(&mut p);
            let r = Reprise {
                section: i,
                polarite: self.entier(3) - 1,
                score: self.entier(1000000),
                vies: 1 + self.entier(9),
                tick: self.entier(1000000).into(),
                bouclier: self.sur(2),
                bareme: 1 + self.entier(2),
            };
            sortir!(self, p.reprendre_voyage(&r));
            let style = if i % 4 == 3 { self.entier(6) } else { 0 };
            self.trajet(&mut p, style, 500);
            self.approcher_raccord(&mut p);
            if self.sur(2) {
                p.resituer_bille();
            }
            let style = i32::from(self.sur(3));
            self.trajet(&mut p, style, 500);
        }
        for _ in 0..40 {
            let mut p = self.partie(false);
            let r = Reprise {
                section: self.entier(164) - 1,
                polarite: self.entier(4) - 1,
                score: if self.entier(3) != 0 {
                    self.entier(1000)
                } else {
                    -1
                },
                vies: self.entier(12),
                tick: if self.sur(5) {
                    -1
                } else {
                    self.entier(9999).into()
                },
                bareme: self.entier(4),
                ..Reprise::default()
            };
            sortir!(self, p.reprendre_voyage(&r));
            self.releve(&p, &mut Joueur::new(0), true);
            sortir!(self, p.sauvegarde_voyage());
        }
    }
    fn approcher_raccord(&mut self, p: &mut Partie) {
        let reste = f64::from(p.section().longueur) - self.reel64(20., 900.);
        p.etat_mut().travel = if 0. < reste { reste } else { 0. };
    }
    fn capsules(&mut self, n: i32) {
        for k in 0..n {
            let mut p = self.partie(false);
            self.fenetre(&mut p);
            if k < 4 {
                let graine = self.tirer();
                sortir!(self, p.demarrer_voyage_loot(k & 1 != 0, k & 2 != 0, graine));
                sortir!(self, p.point_voyage_loot());
                if k != 1 {
                    continue;
                }
            } else {
                let graine = self.tirer();
                let plan = if k % 9 == 8 {
                    self.entier(4)
                } else {
                    1 + self.entier(2)
                };
                let mut r = Reprise {
                    bareme: if k % 11 == 10 { 1 } else { 2 },
                    ..Reprise::default()
                };
                if !self.sur(6) {
                    r.section = self.entier(if k % 7 != 0 { 160 } else { 162 });
                    r.polarite = self.entier(3) - 1;
                    r.score = self.entier(100000);
                    r.vies = 1 + self.entier(9);
                    r.tick = self.entier(100000).into();
                    r.bouclier = self.sur(2);
                }
                let point = Point {
                    reprise: r,
                    graine,
                    plan: plan as u32,
                };
                sortir!(self, p.reprendre_voyage_loot(&point));
                for i in 0..p.nombre_sections() {
                    sortir!(self, p.capsules_en_vol(i));
                }
            }
            let style = if k % 3 != 0 { 1 } else { self.entier(6) };
            self.trajet(&mut p, style, 1800);
            self.approcher_raccord(&mut p);
            self.trajet(&mut p, 0, 900);
        }
    }
    fn boss(&mut self, n: i32) {
        const FRACTIONS: [f32; 10] = [
            0.,
            -1.,
            0.001,
            0.3,
            0.5,
            1.,
            1.5,
            f32::INFINITY,
            f32::NAN,
            0.7,
        ];
        const MONDES: [V; 4] = [
            V::new(360., 480.),
            V::new(624., 260.),
            V::new(1., 1.),
            V::new(f64::NAN, f64::INFINITY),
        ];
        for v in -1..=3 {
            let mut b = boss::section(v);
            self.section(&b);
            sortir!(self, boss::est_boss(&b), boss::requis(&b));
            for f in FRACTIONS {
                for m in MONDES {
                    for d in 2..6 {
                        sortir!(self, boss::progresser(&mut b, d, f, m));
                        sortir!(self, b.portes[0].trous.len());
                        if let Some(h) = b.portes[0].trous.first() {
                            self.trou(h);
                        }
                    }
                }
            }
            b.portes[0].id = "Verrou-boss-voyage".into();
            sortir!(self, boss::est_boss(&b), boss::requis(&b));
            sortir!(self, boss::progresser(&mut b, 9, 1., V::new(624., 480.)));
        }
        for _ in 0..n {
            for c in 0..3 {
                let mut p = self.partie(true);
                self.fenetre(&mut p);
                let r = Reprise {
                    section: 53 * c + 52,
                    bareme: 2,
                    ..Reprise::default()
                };
                sortir!(self, p.reprendre_voyage(&r));
                // Toutes les cibles sauf parfois une, pour voir le sas s'ouvrir.
                let garde = self.entier(6) as usize;
                for i in (0..p.section().obstacles.len()).filter(|i| *i != garde) {
                    p.vider_vies(i);
                    p.casser(i, false);
                }
                let style = i32::from(self.sur(2));
                self.trajet(&mut p, style, 1600);
            }
        }
    }
    fn infinis(&mut self, n: i32) {
        for k in 0..n {
            let ferro = self.sur(2);
            let mut p = self.partie(ferro);
            self.fenetre(&mut p);
            let premiere = match k {
                0 => -7,
                1 => 1000000000,
                2 => 999999999,
                _ if self.sur(2) => self.entier(200),
                _ => self.entier(1000000000),
            };
            if k % 8 == 7 {
                let difficulte = self.entier(3);
                sortir!(self, p.demarrer(Mode::INFINI, premiere, difficulte));
            } else {
                let graine = self.tirer();
                let difficulte = self.entier(4);
                sortir!(self, p.demarrer_infini(graine, premiere, difficulte));
            }
            p.croisiere_rapide(self.sur(2));
            let style = self.entier(6);
            let soutien = !self.sur(4);
            self.jouer(&mut p, style, 4000, soutien, 7);
            p.rejouer();
            let style = self.entier(2);
            self.trajet(&mut p, style, 800);
        }
    }
    fn presentations(&mut self, n: i32) {
        for k in 0..n {
            let mut p = self.partie(false);
            self.fenetre(&mut p);
            let genre = self.entier(3);
            let difficulte = self.entier(3);
            let rapide = self.sur(2);
            let prete = match genre {
                1 if self.atelier() => p.demarrer_presentation_temoin(),
                2 if self.atelier() => p.demarrer_presentation_mise_en_scene(),
                _ => p.demarrer_presentation(difficulte, rapide),
            };
            sortir!(self, prete);
            self.jouer(&mut p, 4, if k == 0 { 21600 } else { 9000 }, true, 3);
        }
    }

    // --- Sections de synthèse --------------------------------------------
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
        if self.sur(20) {
            o.profondeur = 800.;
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
    fn synthese(&mut self) -> Section {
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
        n.theme.mur = self
            .parmi(&["auto", "brushed_steel", "obsidian_mirror"])
            .into();
        let fin = n.longueur + 300.;
        for _ in 0..self.entier(5) {
            let mut g = Porte {
                id: "porte-synthese".into(),
                z: self.reel(-100., fin),
                epaisseur: self.parmi(&EPAISSEURS),
                cassable: self.sur(4),
                ..Porte::default()
            };
            for _ in 0..self.entier(4) {
                g.trous.push(self.trou_au_hasard());
            }
            n.portes.push(g);
        }
        for _ in 0..self.entier(6) {
            let z = self.reel(-100., fin);
            n.obstacles.push(self.obstacle_au_hasard(z));
        }
        for _ in 0..self.entier(6) {
            n.bonus.push(Bonus {
                id: "objet".into(),
                genre: self.parmi(&OBJETS).into(),
                z: self.reel(0., fin),
                x: self.reel(-250., 250.),
                y: self.reel(-200., 200.),
            });
        }
        if self.sur(4) {
            n.aimants.push(Aimant {
                z: self.reel(0., fin),
                x: self.reel(-300., 300.),
                y: self.reel(-200., 200.),
                portee: self.reel(0., 900.),
                force: self.reel(-900., 900.),
                cote: self.entier(3) - 1,
                ..Aimant::default()
            });
        }
        n
    }
    fn vitesse(&mut self) -> f32 {
        let sens = if self.sur(2) { 1. } else { -1. };
        sens * self.reel(200., 3200.)
    }
    fn placer(&mut self, p: &mut Partie) {
        let longueur = p.section().longueur;
        let e = p.etat_mut();
        e.travel = self.reel64(0., longueur + 20.);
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
        let fond = if self.sur(3) { 60. } else { 900. };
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
        e.pierce_time = if self.sur(5) { self.reel(0., 2.) } else { 0. };
        e.glue_arm_time = if self.sur(6) { 4. } else { 0. };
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
                let mut b = Extra {
                    p: self.plan(1.).into(),
                    v: self.plan(1.5).into(),
                    z: self.reel(0., 900.),
                    vz: self.vitesse(),
                    ..Extra::default()
                };
                if self.sur(8) {
                    b.vz = 0.;
                }
                e.extras.ajouter(b);
            }
        }
        e.twin_active = self.sur(9);
        e.twin_time = if e.twin_active { 5. } else { 0. };
    }
    fn essais(&mut self, p: &Partie) {
        let base = p.etat().travel;
        for _ in 0..4 {
            let de = base + self.reel64(-700., 900.);
            let a = if self.sur(4) {
                de
            } else {
                de + self.reel64(-400., 400.)
            };
            let marge = if self.sur(3) { self.reel(0., 60.) } else { 18. };
            let q = self.plan(500.);
            let axe = if self.sur(2) { V::NUL } else { q };
            let t = self.reel(0., 20.);
            let detour = !self.sur(3);
            let (libre, axe, solide) = p.naviguer((de, a), marge, axe, t, detour);
            sortir!(self, libre, axe, solide);
        }
        for _ in 0..10 {
            let a = self.plan(1.);
            let mut b = self.plan(1.);
            if self.sur(4) {
                b = a;
            }
            let z0 = base + self.reel64(-300., 1200.);
            let z1 = if self.sur(4) {
                z0
            } else {
                z0 + self.reel64(-300., 300.)
            };
            let passage = Passage {
                collee: self.sur(2),
                stricte: self.sur(2),
                debut: if self.sur(2) { 0. } else { self.reel64(0., 1.) },
                fin: if self.sur(2) { 1. } else { self.reel64(0., 1.) },
            };
            sortir!(self, p.champ_libre((a, z0), (b, z1), passage));
        }
    }
    fn syntheses(&mut self, n: i32) {
        // Une partie de chaque sorte, dont les sections sont remplacées.
        let mut modeles = [(); 5].map(|()| {
            let ferro = self.sur(2);
            self.partie(ferro)
        });
        modeles[0].demarrer(Mode::EPISODE_1, 7, 1);
        modeles[1].demarrer_infini(77, 3, 2);
        modeles[2].reprendre_voyage_loot(&Point {
            reprise: Reprise {
                section: 12,
                bareme: 2,
                ..Reprise::default()
            },
            graine: 5,
            plan: 2,
        });
        modeles[3].demarrer_presentation(1, false);
        modeles[4].demarrer(Mode::EPISODE_2, 49, 0);
        for _ in 0..n {
            let mut p = modeles[self.entier(5) as usize].clone();
            if self.sur(3) {
                self.fenetre(&mut p);
            }
            if self.sur(40) {
                let x = self.reel64(20., 90.);
                p.dimensions(V::new(x, self.reel64(30., 3000.)));
            }
            p.poser_section(self.synthese());
            sortir!(self, p.poser_suivante(self.synthese()));
            p.etat_mut().tick = self.entier(100000).into();
            self.placer(&mut p);
            if !self.sur(3) {
                p.resituer_bille();
            }
            for apercu in [false, true] {
                let r = p.releve();
                let masques = if apercu { r.apercu } else { r.ici };
                for i in 0..masques.casses.len() {
                    if self.sur(6) {
                        p.casser(i, apercu);
                    }
                }
            }
            if self.sur(12) {
                p.remplacer_section(self.synthese()); // masques d'une autre section
            }
            if self.atelier() {
                self.outils(&mut p);
            }
            self.essais(&p);
            let style = self.entier(6);
            let pas = 20 + self.entier(60);
            let soutien = self.sur(2);
            self.jouer(&mut p, style, pas, soutien, 11);
        }
    }
    fn outils(&mut self, p: &mut Partie) {
        if self.sur(12) {
            let (b, q) = (self.plan(1.), self.plan(1.));
            let (z, v) = (self.reel(0., 500.), self.reel(-2000., 2000.));
            p.approche_raquette(b, q, z, v);
        }
        if self.sur(20) {
            p.coller_bille();
        }
        if self.sur(12) {
            let d = self.reel64(-50., p.section().longueur);
            let (z, t) = (self.reel(-50., 4000.), self.reel(-1., 99.));
            let points = self.entier(99) - 9;
            p.poser(d, z, points, t, self.sur(2));
        }
        for i in -1..6 {
            sortir!(self, p.validation_sas(i, false), p.validation_sas(i, true));
        }
        if self.sur(9) {
            p.boost_visuel(self.reel(-0.5, 1.5));
        }
    }
    /// Vaisseau et bille collés à une ouverture : le pas est alors essayé
    /// d'avance.
    fn portants(&mut self, n: i32) {
        let mut base = self.partie(false);
        base.demarrer_infini(77, 3, 2);
        for _ in 0..n {
            let mut p = base.clone();
            let mut ici = Section {
                longueur: 3000.,
                ..Section::default()
            };
            let mut suite = ici.clone();
            let t = self.reel(10., 2900.);
            let raccord = self.sur(3);
            if raccord {
                ici.longueur = t + self.reel(0., 30.);
            }
            let m = p.monde();
            let q = self.plan(1.);
            let (x, y) = ((q.x * (m.x - 40.)) as f32, (-q.y * (m.y - 40.)) as f32);
            for _ in 0..1 + self.entier(3) {
                let mut g = Porte {
                    id: "porte-proche".into(),
                    z: t + self.reel(39.5, 51.5),
                    epaisseur: self.parmi(&EPAISSEURS),
                    ..Porte::default()
                };
                for _ in 0..1 + self.entier(2) {
                    let mut h = self.trou_au_hasard();
                    h.forme = "rect".into();
                    h.rotation = 0.;
                    h.largeur = self.reel(60., 400.);
                    h.hauteur = self.reel(60., 400.);
                    if self.sur(2) {
                        h.mode = "fixed".into();
                    }
                    let cote = if self.sur(2) { 1. } else { -1. };
                    h.x = x + cote * (h.largeur * 0.5 - self.reel(-10., 60.));
                    h.y = y + self.reel(-0.4, 0.4) * h.hauteur;
                    g.trous.push(h);
                }
                if raccord && !self.sur(3) {
                    g.z -= ici.longueur;
                    suite.portes.push(g);
                } else {
                    ici.portes.push(g);
                }
            }
            for _ in 0..self.entier(3) {
                let z = t + self.reel(-300., 60.);
                ici.obstacles.push(self.obstacle_au_hasard(z));
            }
            let premiere = ici.portes.first().map(|g| (g.z, g.epaisseur));
            p.poser_section(ici);
            sortir!(self, p.poser_suivante(suite));
            let e = p.etat_mut();
            e.tick = self.entier(100000).into();
            e.travel = t.into();
            e.speed = self.reel(700., 1400.);
            e.stage_time = if self.sur(3) { 0.004 } else { 60. };
            e.ball = q.into();
            e.paddle = q.into();
            if self.sur(4) {
                e.paddle = self.plan(1.).into();
            }
            e.ball_velocity = self.plan(1.5).into();
            e.ball_depth = self.reel(0., 14.);
            let rapide = if self.sur(2) { 400. } else { 3000. };
            e.ball_depth_velocity = self.reel(10., rapide);
            e.glue_arm_time = if self.sur(4) { 4. } else { 0. };
            e.ball_stuck = false;
            e.service_differe = false;
            if self.sur(2) {
                for _ in 0..1 + self.entier(3) {
                    e.extras.ajouter(Extra {
                        p: self.plan(1.).into(),
                        z: self.reel(0., 250.),
                        vz: self.vitesse(),
                        ..Extra::default()
                    });
                }
            }
            // Bille posée à un arrondi près sur le plan de contact d'une porte.
            if self.sur(4)
                && let Some((face, epaisseur)) = premiere
            {
                let plan = if self.sur(2) {
                    face - 40.
                } else {
                    face + epaisseur.clamp(40., 700.) + 40.
                };
                e.travel = f64::from(plan) - f64::from(e.ball_depth) + self.reel64(-4e-4, 4e-4);
            }
            p.resituer_bille();
            let r = p.releve();
            sortir!(
                self,
                *r.ici.portes,
                *r.ici.obstacles,
                *r.apercu.portes,
                *r.apercu.obstacles
            );
            let c = Commandes {
                avance: true,
                turbo: !self.sur(3),
                ..repos()
            };
            for _ in 0..2 {
                p.pas(&c);
                self.etat(p.etat());
                sortir!(self, p.contacts().len());
                for c in p.contacts() {
                    self.contact(c);
                }
                sortir!(self, p.impact_porte(), p.impact_obstacle(), p.choc_coque());
            }
        }
    }
    /// Un ascenseur isolé, suivi par la caméra à des cadences variées.
    fn ascenseurs(&mut self, n: i32) {
        let mut base = self.partie(false);
        base.demarrer_infini(77, 3, 2);
        for _ in 0..n {
            let mut p = base.clone();
            let mut g = Porte {
                id: "ascenseur".into(),
                z: self.reel(700., 1500.),
                epaisseur: self.parmi(&EPAISSEURS),
                ..Porte::default()
            };
            g.trous.push(Trou {
                forme: "rect".into(),
                mode: "elevator".into(),
                axe: if self.sur(2) { "y" } else { "x" }.into(),
                x: self.reel(-60., 60.),
                y: self.reel(-60., 60.),
                largeur: self.reel(150., 500.),
                hauteur: self.reel(150., 400.),
                amplitude: self.reel(30., 200.),
                periode: self.reel(1., 5.),
                phase: self.reel(0., 6.),
                ..Trou::default()
            });
            p.poser_section(Section {
                longueur: 5000.,
                portes: vec![g],
                ..Section::default()
            });
            p.etat_mut().tick = self.entier(100000).into();
            p.etat_mut().travel = self.reel64(0., 900.);
            p.resituer_bille();
            let style = if self.sur(3) { 3 } else { 0 };
            let cadence = self.parmi(&[1, 7, 24, 25]);
            self.jouer(&mut p, style, 300, true, cadence);
        }
    }
    /// Capsules au bord d'une paroi, d'une cloison ou de la raquette.
    fn prises(&mut self, n: i32) {
        let mut base = self.partie(false);
        base.demarrer_infini(77, 3, 2);
        for _ in 0..n {
            let mut p = base.clone();
            let mut ici = Section {
                longueur: 3000.,
                ..Section::default()
            };
            let t = self.reel(10., 2000.);
            let m = p.monde();
            let mut q = self.plan(1.);
            if self.sur(2) {
                q.x = if self.sur(2) { 0.915 } else { -0.915 };
            }
            let (x, y) = ((q.x * (m.x - 40.)) as f32, (-q.y * (m.y - 40.)) as f32);
            let profondeur = if self.sur(2) {
                self.reel(0., 20.)
            } else {
                self.reel(0., 400.)
            };
            for _ in 0..1 + self.entier(4) {
                ici.bonus.push(Bonus {
                    id: "objet".into(),
                    genre: self.parmi(&OBJETS).into(),
                    z: t + if self.sur(2) { profondeur } else { 0. } + self.reel(-20., 90.),
                    x: x + self.reel(-120., 120.),
                    y: y + self.reel(-120., 120.),
                });
            }
            if self.sur(2) {
                let mut g = Porte {
                    id: "porte-proche".into(),
                    z: t + self.reel(0., 120.),
                    epaisseur: self.parmi(&EPAISSEURS),
                    ..Porte::default()
                };
                let mut h = self.trou_au_hasard();
                h.x = x + self.reel(-90., 90.);
                h.y = y + self.reel(-90., 90.);
                g.trous.push(h);
                ici.portes.push(g);
            }
            for _ in 0..self.entier(3) {
                let z = t + self.reel(-20., 120.);
                let mut o = self.obstacle_au_hasard(z);
                o.x = x + self.reel(-150., 150.);
                o.y = y + self.reel(-150., 150.);
                o.largeur = self.reel(10., 120.);
                o.hauteur = self.reel(10., 120.);
                o.profondeur = self.reel(5., 60.);
                ici.obstacles.push(o);
            }
            p.poser_section(ici);
            let e = p.etat_mut();
            e.tick = self.entier(100000).into();
            e.travel = t.into();
            e.speed = self.reel(0., 1400.);
            e.stage_time = 60.;
            e.ball = q.into();
            e.paddle = q.into();
            e.ball_velocity = self.plan(3.).into();
            e.ball_depth = profondeur;
            e.ball_depth_velocity = self.vitesse();
            e.ball_stuck = self.sur(6);
            e.service_differe = false;
            if e.ball_stuck {
                e.ball_depth = 1.;
                e.ball_depth_velocity = 0.;
            }
            p.resituer_bille();
            let mut c = Commandes {
                absolue: true,
                avance: !self.sur(4),
                turbo: self.sur(3),
                ..repos()
            };
            for _ in 0..3 {
                let but = self.plan(0.5);
                c.x = (q.x + but.x) as f32;
                c.y = (q.y + but.y) as f32;
                p.pas(&c);
                self.etat(p.etat());
                for j in 0..p.section().bonus.len() {
                    sortir!(self, p.pris(j as i32));
                }
            }
        }
    }
    /// Cloison de briques du Voyage, dont chaque brique cache une capsule.
    fn prismes(&mut self, n: i32) {
        for _ in 0..n {
            let mut p = self.partie(false);
            let r = Reprise {
                section: 138,
                bareme: 2,
                vies: 9,
                ..Reprise::default()
            };
            sortir!(self, p.reprendre_voyage(&r));
            p.etat_mut().travel = self.reel64(2400., 3100.);
            if self.sur(2) {
                p.etat_mut().pierce_time = 3.;
            }
            p.resituer_bille();
            let style = self.entier(2);
            self.jouer(&mut p, style, 700, true, 7);
        }
    }
    fn vides(&mut self) {
        let mut p = self.partie(false);
        let mut j = Joueur::new(0);
        self.releve(&p, &mut j, true);
        p.pas(&repos());
        p.rejouer();
        self.releve(&p, &mut j, true);
        p.resituer_bille();
        sortir!(self, p.prochaine_section());
        sortir!(self, p.demarrer(Mode::EPISODE_1, 3, 1));
        p.oublier_sections();
        p.pas(&repos());
        p.rejouer();
        p.resituer_bille();
        self.releve(&p, &mut j, true);
        let mut q = self.partie(true);
        const N: f64 = f64::NAN;
        const I: f64 = f64::INFINITY;
        for (x, y) in [
            (N, 300.),
            (300., I),
            (40., 300.),
            (300., 40.),
            (41.5, 40.5),
            (5000., 41.),
        ] {
            q.dimensions(V::new(x, y));
            sortir!(self, q.monde(), V::from(q.releve().simulation.demi));
            sortir!(self, q.focale(false), q.focale(true));
        }
        for (l, h) in FENETRES {
            q.fenetre(l, h);
            sortir!(self, q.monde(), q.focale(false));
        }
        for x in [N, -1., 0., 0.3, 540., 1e300, I] {
            for y in [N, -90., 3., 720., -I] {
                for (l, h) in FENETRES {
                    let mut c = repos();
                    c.x = 0.25;
                    souris(&mut c, x, y, l, h);
                    sortir!(self, c);
                }
            }
        }
    }

    // --- Trajets de couloir ----------------------------------------------
    fn tenter<T>(&mut self, r: Result<T, Refus>) -> Option<T> {
        if let Err(refus) = &r {
            sortir!(self, if *refus == Refus::Valeur { -1 } else { -2 });
        }
        r.ok()
    }
    fn cote(&mut self) -> f64 {
        if self.sur(12) {
            self.parmi(&LIMITES)
        } else {
            self.reel64(40., 700.)
        }
    }
    fn trajets(&mut self, n: i32) {
        const SENS: [Sens; 5] = [
            Sens::Droit,
            Sens::Gauche,
            Sens::Droite,
            Sens::Haut,
            Sens::Bas,
        ];
        for _ in 0..n {
            let (x, y) = (self.cote(), self.cote());
            let trajet = Trajet::new(x, y);
            let Some(mut p) = self.tenter(trajet) else {
                continue;
            };
            sortir!(self, 0);
            for _ in 0..self.entier(7) {
                let sens = SENS[self.entier(5) as usize];
                let l = if self.sur(9) {
                    self.parmi(&LIMITES)
                } else {
                    self.reel64(200., 9000.)
                };
                let a = if self.sur(9) {
                    self.parmi(&LIMITES)
                } else if sens == Sens::Droit && !self.sur(6) {
                    0.
                } else {
                    self.reel64(1., 90.)
                };
                if self.tenter(p.ajouter(l, sens, a)).is_some() {
                    sortir!(self, 1);
                }
            }
            sortir!(self, p.nombre(), p.longueur(), p.courbure_max());
            for _ in 0..12 {
                self.sonder(&p);
            }
        }
    }
    fn sonder(&mut self, p: &Trajet) {
        let section = self.entier(p.nombre() as i32 + 1) as usize;
        if let Some(l) = self.tenter(p.longueur_section(section)) {
            sortir!(self, l);
        }
        let l = p.longueur_section(section).unwrap_or(1000.);
        let u = if self.sur(9) {
            self.parmi(&LIMITES)
        } else if self.sur(5) {
            l
        } else {
            l * self.reel64(0., 1.)
        };
        let c = Curseur { section, s: u };
        if let Some(a) = self.tenter(p.abscisse(c)) {
            sortir!(self, a);
        }
        if let Some(r) = self.tenter(p.repere(c)) {
            sortir!(self, r);
            let (x, y) = (self.reel64(-300., 300.), self.reel64(-300., 300.));
            let dz = if self.sur(4) {
                self.reel64(-20., 20.)
            } else {
                0.
            };
            let bas = if self.sur(3) {
                0.
            } else {
                u - self.reel64(-5., 300.)
            };
            let haut = if self.sur(3) {
                l
            } else {
                u + self.reel64(-5., 300.)
            };
            let (m, a) = (r.monde(x, y), r.avant);
            let m = P {
                x: m.x + a.x * dz,
                y: m.y + a.y * dz,
                z: m.z + a.z * dz,
            };
            if let Some(v) = self.tenter(p.local(m, section, bas, haut)) {
                sortir!(self, v.is_some());
                if let Some(v) = v {
                    sortir!(self, v.x, v.y, v.s);
                }
            }
        }
        let t = if self.sur(9) {
            self.parmi(&LIMITES)
        } else if self.sur(9) {
            p.longueur()
        } else {
            p.longueur() * self.reel64(-0.05, 1.05)
        };
        if let Some(c) = self.tenter(p.situer(t)) {
            sortir!(self, c.section, c.s);
        }
        let delta = if self.sur(9) {
            self.parmi(&LIMITES)
        } else {
            self.reel64(-9000., 9000.)
        };
        if let Some(m) = self.tenter(p.avancer(c, delta)) {
            sortir!(self, m.arrivee.section, m.arrivee.s, m.reste);
        }
    }

    // --- Virage du Voyage ------------------------------------------------
    fn vitesse_virage(&mut self) -> f64 {
        if self.sur(5) {
            0.
        } else {
            self.reel64(-3000., 3000.)
        }
    }
    fn virages(&mut self, n: i32) {
        for _ in 0..n {
            let abscisse = self.reel64(-900., 2500.);
            let r = virage::pose(abscisse);
            sortir!(self, r.centre, r.droite, r.avant);
            let (w, h) = (self.reel64(200., 700.), self.reel64(200., 500.));
            let x = if self.sur(3) {
                w * 0.999
            } else {
                self.reel64(-900., 900.)
            };
            let y = self.reel64(-600., 600.);
            let p = r.centre + r.droite * x + virage::V(0., 1., 0.) * y;
            sortir!(self, virage::abscisse(p));
            let v = [(); 3].map(|()| self.vitesse_virage());
            let dt = if self.sur(2) {
                1. / 120.
            } else {
                self.reel64(0., 0.6)
            };
            let (p, v, axes) = virage::avancer(p, virage::V(v[0], v[1], v[2]), dt, w, h);
            sortir!(self, p, v, axes);
        }
    }

    // --- Reprise du Voyage avec capsules ---------------------------------
    fn reprises(&mut self) {
        for i in 0..16 {
            let [a, b, c, d] = [1, 2, 4, 8].map(|bit| i & bit != 0);
            sortir!(self, reprise_ui::pilotage_auto(a, b, c, d));
        }
        #[cfg(target_os = "macos")]
        if self.atelier() {
            self.depots();
        }
    }
    #[cfg(target_os = "macos")]
    fn montrer(&mut self, f: &ricochey::depot_mac::Profil) {
        let l = f.lire_v3();
        sortir!(self, l.etat as i32, l.section(), l.choix());
        let invalide = l.etat == ricochey::route_voyage::EtatV3::Invalide;
        sortir!(self, l.point.as_ref(), invalide);
    }
    #[cfg(target_os = "macos")]
    fn depots(&mut self) {
        use reprise_ui::{lancer, recommencer};
        use ricochey::depot_mac::Profil;
        let mut numero = 0;
        for k in 0..24 {
            let chemin = if k == 5 {
                String::new()
            } else {
                numero += 1;
                format!("{}/p{}/Profil.plist", self.dossier, numero - 1)
            };
            let f = Profil::new(chemin);
            self.montrer(&f);
            let mut p = self.partie(false);
            p.demarrer(Mode::EPISODE_1, k, 1);
            // Le sas annoncé doit être celui du disque.
            for annonce in [0, -2, -1] {
                sortir!(self, lancer(&f, &mut p, annonce, 1000 + k as u64));
                self.montrer(&f);
            }
            self.releve(&p, &mut Joueur::new(0), true);
            if k % 3 == 0 {
                p.fenetre(440., 680.);
            }
            let q = Point {
                reprise: Reprise {
                    bareme: 2,
                    section: if k % 4 == 0 {
                        160
                    } else {
                        1 + self.entier(159)
                    },
                    tick: (10 + k).into(),
                    score: 5,
                    ..Reprise::default()
                },
                graine: 1000 + k as u64,
                plan: 2,
            };
            sortir!(self, f.sauver_v3(&q));
            self.montrer(&f);
            for annonce in [-1, q.reprise.section] {
                sortir!(self, lancer(&f, &mut p, annonce, 7));
                self.montrer(&f);
            }
            self.releve(&p, &mut Joueur::new(0), true);
            for confirme in [false, true] {
                let mut attendu = q;
                if k % 8 == 4 {
                    attendu.graine ^= 1;
                }
                let graine = 2000 + k as u64;
                sortir!(self, recommencer(&f, &mut p, &attendu, confirme, graine));
                self.montrer(&f);
            }
            self.releve(&p, &mut Joueur::new(0), true);
            if k % 6 == 5
                && let Some((dossier, _)) = f.destination().rsplit_once('/')
            {
                // Sans dossier, l'écriture échoue des deux côtés.
                let _ = std::fs::write(format!("{dossier}/Voyage-Prisme-Loot3.sauve"), "illisible");
                self.montrer(&f);
                sortir!(self, lancer(&f, &mut p, -1, 7));
            }
        }
    }
    // --- Départs enchaînés ------------------------------------------------
    // La même partie change de mode sans être recréée : ce que l'original
    // oublie de remettre à zéro doit rester en place des deux côtés.
    fn reprise_au_hasard(&mut self) -> Reprise {
        Reprise {
            section: if self.sur(4) {
                self.parmi(&BORNES)
            } else {
                self.entier(160)
            },
            polarite: if self.sur(6) {
                self.parmi(&BORNES)
            } else {
                self.entier(3) - 1
            },
            score: if self.sur(6) {
                self.parmi(&BORNES)
            } else {
                self.entier(1000000)
            },
            vies: if self.sur(8) {
                self.parmi(&BORNES)
            } else {
                1 + self.entier(9)
            },
            tick: if self.sur(6) {
                self.parmi(&BORNES).into()
            } else {
                self.entier(1000000).into()
            },
            bouclier: self.sur(2),
            bareme: if self.sur(9) {
                self.parmi(&BORNES)
            } else {
                1 + self.entier(2)
            },
        }
    }
    /// Un départ parmi treize, ou rien de plus que `rejouer`.
    fn depart(&mut self, p: &mut Partie) {
        const MODES: [Mode; 5] = [
            Mode::EPISODE_1,
            Mode::EPISODE_2,
            Mode::EPISODE_3,
            Mode::DEFI,
            Mode::INFINI,
        ];
        let pret = match self.entier(13) {
            0 | 1 => {
                let mode = self.parmi(&MODES);
                let (a, b) = (self.parmi(&BORNES), self.parmi(&BORNES));
                p.demarrer(mode, a, b)
            }
            2 => {
                let graine = self.tirer();
                let (a, b) = (self.parmi(&BORNES), self.parmi(&BORNES));
                p.demarrer_infini(graine, a, b)
            }
            3 => p.demarrer_arcade(),
            4 => {
                let (a, b) = (self.parmi(&BORNES), self.parmi(&BORNES));
                p.demarrer_voyage(a, b)
            }
            5 => {
                let r = self.reprise_au_hasard();
                p.reprendre_voyage(&r)
            }
            6 => {
                let r = self.reprise_au_hasard();
                let mut q = Point {
                    graine: self.tirer(),
                    plan: 1 + self.entier(2) as u32,
                    reprise: Reprise::default(),
                };
                if !self.sur(4) {
                    q.reprise = r;
                }
                if !self.sur(4) {
                    q.reprise.bareme = 2;
                }
                p.reprendre_voyage_loot(&q)
            }
            7 => {
                let (choisie, occupe) = (!self.sur(5), self.sur(5));
                p.demarrer_voyage_loot(choisie, occupe, self.tirer())
            }
            8 => {
                let difficulte = self.parmi(&BORNES);
                p.demarrer_presentation(difficulte, self.sur(2))
            }
            9 if self.atelier() => {
                if self.sur(2) {
                    p.demarrer_presentation_temoin()
                } else {
                    p.demarrer_presentation_mise_en_scene()
                }
            }
            _ => {
                p.rejouer();
                return;
            }
        };
        sortir!(self, pret);
    }
    fn enchainements(&mut self, n: i32) {
        for _ in 0..n {
            let ferro = self.sur(2);
            let mut p = self.partie(ferro);
            for _ in 0..12 {
                self.depart(&mut p);
                sortir!(self, p.sauvegarde_voyage());
                if self.sur(4) {
                    self.fenetre(&mut p);
                }
                if self.sur(4) {
                    p.croisiere_rapide(self.sur(2));
                }
                if self.atelier() {
                    if self.sur(8) {
                        p.coller_bille();
                    }
                    if self.sur(8) {
                        let (d, z) = (self.reel64(-50., 3000.), self.reel(-50., 900.));
                        let (points, t) = (self.entier(99), self.reel(-1., 99.));
                        p.poser(d, z, points, t, self.sur(2));
                    }
                    if self.sur(8) {
                        p.boost_visuel(self.reel(0., 1.));
                    }
                }
                // Un choc de coque et une fin de section, que la suite hérite.
                if self.sur(3) {
                    self.approcher_raccord(&mut p);
                }
                if self.sur(3) {
                    p.etat_mut().speed = self.reel(300., 1400.);
                }
                if self.sur(6) {
                    p.etat_mut().lives = 1;
                }
                let (style, pas) = (self.entier(6), 20 + self.entier(260));
                let soutien = !self.sur(3);
                self.jouer(&mut p, style, pas, soutien, 13);
                if self.sur(3) {
                    p.dater_choc(p.etat().tick - i64::from(self.entier(99)));
                }
            }
        }
    }
    /// Deux ascenseurs proches, ou un obstacle devant : la caméra rend alors la
    /// main au planificateur. Le même suivi sert aussi deux fois par tick, à
    /// des cadences libres et avec l'horloge d'une autre partie.
    fn voisinages(&mut self, n: i32) {
        let mut base = self.partie(false);
        base.demarrer_infini(77, 3, 2);
        for _ in 0..n {
            let mut p = base.clone();
            let mut ici = Section {
                longueur: 6000.,
                ..Section::default()
            };
            let z = self.reel(900., 2500.);
            ici.portes.push(self.ascenseur(z));
            if self.sur(2) {
                let z = z + self.reel(-900., 1500.);
                ici.portes.push(self.ascenseur(z));
            }
            if self.sur(3) {
                let z = z + self.reel(-800., 1200.);
                let mut o = self.obstacle_au_hasard(z);
                o.largeur = self.reel(20., 90.);
                o.hauteur = o.largeur;
                ici.obstacles.push(o);
            }
            p.poser_section(ici);
            let e = p.etat_mut();
            e.tick = self.entier(100000).into();
            let travel = f64::from(z) + self.reel64(-600., 900.);
            e.travel = if 0. < travel { travel } else { 0. };
            p.resituer_bille();
            let mut v = VueSasMobile::default();
            let cadence = 1 + self.entier(4);
            for _ in 0..60 {
                let mut c = p.pilote();
                c.turbo = self.sur(3);
                p.pas(&c);
                if !self.sur(cadence) {
                    continue;
                }
                if self.sur(25) {
                    v.tick += i64::from(self.entier(60) - 30);
                }
                if self.sur(25) {
                    v.pose.x += self.reel64(-90., 90.);
                }
                if self.sur(25) {
                    v.pose.z += self.reel64(-90., 90.);
                }
                let confort = self.sur(12);
                for i in 0..1 + self.entier(2) {
                    if i > 0 && self.sur(2) {
                        v.pose.x += self.reel64(-300., 300.);
                    }
                    sortir!(self, p.vue_jeu_securisee(&mut v, confort), v);
                }
            }
            self.etat(p.etat());
        }
    }
    fn ascenseur(&mut self, z: f32) -> Porte {
        let mut g = Porte {
            id: "ascenseur".into(),
            z,
            epaisseur: self.parmi(&EPAISSEURS),
            ..Porte::default()
        };
        let h = Trou {
            forme: "rect".into(),
            mode: if self.sur(5) { "slider" } else { "elevator" }.into(),
            axe: if self.sur(2) { "y" } else { "x" }.into(),
            x: self.reel(-60., 60.),
            y: self.reel(-60., 60.),
            largeur: self.reel(150., 500.),
            hauteur: self.reel(150., 400.),
            amplitude: self.reel(30., 200.),
            periode: self.reel(1., 5.),
            phase: self.reel(0., 6.),
            ..Trou::default()
        };
        if self.sur(9) {
            g.trous.push(h.clone());
        }
        g.trous.push(h);
        g
    }
    /// Billes qui frôlent le bord d'un obstacle, ici ou dans la section
    /// suivante : le plan où il est jugé décide alors du choc.
    fn raccords(&mut self, n: i32) {
        let mut base = self.partie(false);
        base.demarrer_infini(77, 3, 2);
        for _ in 0..n {
            let mut p = base.clone();
            let (mut ici, mut suite) = (Section::default(), Section::default());
            suite.longueur = 3000.;
            let (t, z) = (self.reel(300., 2900.), self.reel(60., 300.));
            ici.longueur = t + self.reel(0., z);
            let avance = self.sur(2);
            let m = p.monde();
            let q = self.plan(0.8);
            let (x, y) = ((q.x * (m.x - 40.)) as f32, (-q.y * (m.y - 40.)) as f32);
            for _ in 0..1 + self.entier(2) {
                let mut o = self.obstacle_au_hasard(0.);
                o.forme = "box".into();
                (o.rotation_x, o.rotation_y, o.angle) = (0., 0., 0.);
                if !self.sur(3) {
                    o.mode = "fixed".into();
                }
                o.largeur = self.reel(60., 300.);
                o.hauteur = self.reel(60., 300.);
                o.profondeur = self.reel(20., 300.);
                let cote = if self.sur(2) { 1. } else { -1. };
                o.x = x + cote * (o.largeur * 0.5 + 40. + self.reel(-8., 8.));
                o.y = y + self.reel(-20., 20.);
                let jeu = 40. + self.reel(0., 26.);
                o.z = if avance {
                    t + z + jeu
                } else {
                    t + z - jeu - o.profondeur
                };
                if self.sur(3) {
                    ici.obstacles.push(o);
                } else {
                    o.z -= ici.longueur;
                    suite.obstacles.push(o);
                }
            }
            p.poser_section(ici);
            sortir!(self, p.poser_suivante(suite));
            let e = p.etat_mut();
            e.tick = self.entier(100000).into();
            e.travel = t.into();
            e.speed = self.reel(0., 900.);
            e.stage_time = 60.;
            e.ball = q.into();
            e.paddle = q.into();
            e.ball_velocity = self.plan(1.5).into();
            e.ball_depth = z;
            e.ball_depth_velocity = if avance { 1. } else { -1. } * self.reel(1400., 3200.);
            e.pierce_time = if self.sur(6) { 1. } else { 0. };
            e.ball_stuck = false;
            e.service_differe = false;
            if self.sur(2) {
                e.extras.ajouter(Extra {
                    p: q.into(),
                    v: self.plan(1.5).into(),
                    z,
                    vz: e.ball_depth_velocity,
                    ..Extra::default()
                });
            }
            p.resituer_bille();
            let c = Commandes {
                avance: true,
                ..repos()
            };
            for _ in 0..3 {
                p.pas(&c);
                self.etat(p.etat());
                sortir!(self, p.contacts().len());
                for c in p.contacts() {
                    self.contact(c);
                }
                let r = p.releve();
                sortir!(self, p.impact_obstacle(), *r.ici.obstacles);
                sortir!(self, *r.apercu.obstacles, *r.apercu.vies);
            }
        }
    }
    /// Commandes qu'aucun hôte sain n'envoie, pour les bornes et les NaN.
    fn commandes(&mut self, n: i32) {
        const AXES_X: [f32; 13] = [
            0.,
            -0.,
            1.,
            -1.,
            2.,
            -2.,
            0.5,
            1e30,
            -1e30,
            1e-40,
            f32::INFINITY,
            f32::NEG_INFINITY,
            f32::NAN,
        ];
        const PLAFONDS: [f64; 9] = [
            -1.,
            0.,
            -0.,
            1e-300,
            -1e-300,
            1e300,
            f64::INFINITY,
            f64::NEG_INFINITY,
            f64::NAN,
        ];
        let mut modeles = [(); 4].map(|()| self.partie(false));
        modeles[0].demarrer_infini(77, 3, 2);
        modeles[1].demarrer_voyage(1, 0);
        modeles[2].reprendre_voyage(&Reprise {
            section: 52,
            bareme: 2,
            ..Reprise::default()
        });
        modeles[3].demarrer_presentation(1, false);
        for _ in 0..n {
            let mut p = modeles[self.entier(4) as usize].clone();
            let mut j = Joueur::new(0);
            p.etat_mut().travel = self.reel64(0., p.section().longueur);
            p.resituer_bille();
            // Des valeurs infinies ou NaN une fois sur deux seulement.
            let admis = if self.sur(2) { 13 } else { 10 };
            let plafond = if self.sur(2) { 9 } else { 6 };
            for t in 0..60 {
                let mut c = Commandes {
                    x: self.parmi(&AXES_X[..admis]),
                    y: self.parmi(&AXES_X[..admis]),
                    absolue: self.sur(2),
                    avance: !self.sur(3),
                    turbo: self.sur(3),
                    lancer: self.sur(3),
                    invincible: self.sur(3),
                    ..repos()
                };
                if self.sur(3) {
                    c.limite = self.parmi(&PLAFONDS[..plafond]);
                } else if self.sur(3) {
                    c.limite = p.etat().travel + if self.sur(2) { 1e-9 } else { -1e-9 };
                }
                p.pas(&c);
                self.releve(&p, &mut j, t % 5 == 0);
                if p.perdu() {
                    p.rejouer();
                }
            }
        }
    }

    // --- Relecture : valeurs limites et branches rares --------------------
    /// Le virage du Voyage refusé pour chacune de ses raisons, puis joué.
    fn virages_refuses(&mut self) {
        for depart in 0..2 {
            for v in 0..9 {
                let mut p = self.partie(true);
                let r = Reprise {
                    section: depart,
                    bareme: 2,
                    vies: 9,
                    ..Reprise::default()
                };
                sortir!(self, p.reprendre_voyage(&r));
                let mut n = p.releve().sections[1].clone();
                let dos = n.portes[1].z + n.portes[1].epaisseur.clamp(40., 700.);
                let face = n.portes[2].z;
                let gene = |z: f32| Obstacle {
                    id: "gene".into(),
                    z,
                    x: 300.,
                    y: 150.,
                    largeur: 30.,
                    hauteur: 30.,
                    profondeur: 50.,
                    ..Obstacle::default()
                };
                match v {
                    1 => drop(n.portes.pop()),
                    2 => n.portes[1].id = "l01_g0x".into(),
                    3 => n.portes[2].id = "L01_G02".into(),
                    4 => n.aimants.push(Aimant {
                        z: 100.,
                        portee: 10.,
                        force: 1.,
                        ..Aimant::default()
                    }),
                    5 => n.portes[2].z = dos + 400.,
                    6 => n.obstacles.push(gene(dos + 10.)),
                    7 => n.obstacles.push(gene(dos - 50.)),
                    8 => n.obstacles.push(gene(face)),
                    _ => {}
                }
                if depart == 0 {
                    sortir!(self, p.poser_suivante(n));
                    p.etat_mut().travel = f64::from(p.section().longueur) - 200.;
                    p.resituer_bille();
                    // Les six panneaux tombés, le sas s'ouvre et laisse passer.
                    for i in 0..6 {
                        p.casser(i, false);
                        p.vider_vies(i);
                    }
                    sortir!(self, p.debut_virage());
                    self.jouer(&mut p, 0, 300, true, 5);
                } else {
                    p.poser_section(n);
                }
                sortir!(self, p.debut_virage(), p.releve().simulation.virage);
                sortir!(self, p.releve().indice);
                p.etat_mut().travel = f64::from(dos) - 200.;
                p.resituer_bille();
                self.jouer(&mut p, v % 2, 500, true, 5);
            }
        }
    }
    /// Trajets d'une bille posés exactement sur les plans d'un volume.
    fn plans_exacts(&mut self, n: i32) {
        const ECARTS: [f64; 7] = [0., 0., 1e-9, -1e-9, 40., -40., 300.];
        let mut base = self.partie(false);
        base.demarrer_infini(77, 3, 2);
        for _ in 0..n {
            let mut p = base.clone();
            let mut ici = self.synthese();
            for o in &mut ici.obstacles {
                if self.sur(9) {
                    o.hauteur = 0.;
                }
                if self.sur(9) {
                    o.hauteur = -3.;
                }
            }
            p.poser_section(ici);
            sortir!(self, p.poser_suivante(self.synthese()));
            p.etat_mut().tick = self.entier(100000).into();
            let a = self.plan(1.);
            let mut b = self.plan(1.);
            if self.sur(3) {
                b = a;
            }
            let mut origine = 0.;
            for niveau in [Some(p.section()), p.suivante()] {
                let mut plans = Vec::new();
                if let Some(niveau) = niveau {
                    for g in &niveau.portes {
                        let z = origine + f64::from(g.z);
                        plans.push((z, z + f64::from(g.epaisseur.clamp(40., 700.))));
                    }
                    for o in &niveau.obstacles {
                        let z = origine + f64::from(o.z);
                        plans.push((z, z + f64::from(o.profondeur)));
                    }
                }
                for (front, fond) in plans {
                    for _ in 0..4 {
                        let (d0, d1) = (self.sur(2), self.sur(2));
                        let (e0, e1) = (self.parmi(&ECARTS), self.parmi(&ECARTS));
                        let passage = Passage {
                            collee: self.sur(2),
                            stricte: self.sur(2),
                            debut: 0.,
                            fin: 1.,
                        };
                        let z0 = if d0 { front } else { fond } + e0;
                        let z1 = if d1 { front } else { fond } + e1;
                        sortir!(self, p.champ_libre((a, z0), (b, z1), passage));
                    }
                }
                origine = p.section().longueur.into();
            }
        }
    }
    /// Fin du Voyage avec capsules, et reprises déjà terminées.
    fn fins_de_voyage(&mut self) {
        for k in 0..3 {
            let mut p = self.partie(false);
            let graine = self.tirer();
            let (score, tick) = (self.entier(1000), self.entier(1000));
            let point = Point {
                reprise: Reprise {
                    bareme: 2,
                    section: 159,
                    vies: 5,
                    score,
                    tick: tick.into(),
                    ..Reprise::default()
                },
                graine,
                plan: 1 + k % 2,
            };
            sortir!(self, p.reprendre_voyage_loot(&point));
            let reste = f64::from(p.section().longueur) - self.reel64(20., 400.);
            p.etat_mut().travel = if 0. < reste { reste } else { 0. };
            p.resituer_bille();
            self.jouer(&mut p, 0, 400, true, 5);
            sortir!(self, p.point_voyage_loot());
        }
        for section in [159, 160, 161] {
            let mut p = self.partie(false);
            let r = Reprise {
                section,
                bareme: 2,
                vies: 3,
                ..Reprise::default()
            };
            sortir!(self, p.reprendre_voyage(&r), p.sauvegarde_voyage());
            let q = Point {
                reprise: r,
                graine: 7,
                plan: 2,
            };
            sortir!(self, p.reprendre_voyage_loot(&q), p.point_voyage_loot());
            sortir!(self, p.nombre_sections());
        }
    }
    /// Poussée de la Démo dans un couloir dégagé : seules ses bornes décident.
    /// Une porte lointaine donne au pilote une raison d'avancer.
    fn poussees(&mut self) {
        let mut p = self.partie(false);
        sortir!(self, p.demarrer_presentation(1, false));
        let ouverture = Trou {
            forme: "rect".into(),
            largeur: 600.,
            hauteur: 400.,
            ..Trou::default()
        };
        let vide = Section {
            longueur: 9000.,
            portes: vec![Porte {
                id: "loin".into(),
                z: 3000.,
                epaisseur: 100.,
                trous: vec![ouverture],
                ..Porte::default()
            }],
            ..Section::default()
        };
        p.poser_section(vide.clone());
        sortir!(self, p.poser_suivante(vide));
        let e = p.etat_mut();
        e.ball_stuck = false;
        e.service_differe = false;
        e.ball_depth = 300.;
        e.ball_depth_velocity = 900.;
        for t in [
            0., 71.9, 72., 300., 460., 460.1, 500., 2079.9, 2080., 2080.1, 8079.9, 8080., 8080.1,
        ] {
            p.etat_mut().travel = t;
            p.resituer_bille();
            sortir!(self, p.pilote(), p.pilote_presentation());
            sortir!(self, p.obstruction_demo());
        }
    }
    /// Couloirs dont les dimensions ne sont pas des float exacts, états que le
    /// jeu n'atteint pas, et sondes aux arguments infinis ou NaN.
    fn impossibles(&mut self, n: i32) {
        const DIMS: [(f64, f64); 6] = [
            (462., 260.),
            (300.1, 200.3),
            (462.0000001, 260.0000001),
            (1e6, 41.),
            (40.0000001, 40.0000001),
            (624.5, 479.9),
        ];
        // Tout reste fini. Avec un NaN (axe, marge ou heure d'une sonde, trajet
        // infini devant un plafond), portes.rs et simulation.rs, où f32::max
        // et f32::min l'écartent, ne suivent plus FMath::Max et FMath::Min.
        const HORS: [f64; 5] = [-1., -0., 1e300, 1e-300, -1e300];
        const LOIN: [f64; 5] = [-1., -0., 1e-300, 5000., -1e6];
        const LOIN_F: [f32; 6] = [-1., -0., 1e-40, 60., 700., 1e6];
        let mut modeles = [(); 4].map(|()| self.partie(false));
        modeles[0].demarrer_infini(77, 3, 2);
        let mut r = Reprise {
            bareme: 2,
            vies: 9,
            ..Reprise::default()
        };
        let mut q = self.partie(false);
        q.demarrer_voyage(0, 0);
        r.section = q.releve().ancres[3];
        modeles[1].reprendre_voyage(&r);
        r.section = 52;
        modeles[2].reprendre_voyage(&r);
        modeles[3].demarrer(Mode::EPISODE_1, 7, 1);
        for _ in 0..n {
            let mut p = modeles[self.entier(4) as usize].clone();
            let mut j = Joueur::new(self.entier(4) as usize);
            let (x, y) = self.parmi(&DIMS);
            p.dimensions(V::new(x, y));
            p.etat_mut().travel = self.reel64(0., p.section().longueur);
            p.resituer_bille();
            let champ = self.entier(6);
            if champ == 0 {
                p.etat_mut().travel = self.parmi(&HORS);
            }
            if champ == 1 {
                p.etat_mut().tick = if self.sur(2) {
                    1_000_000_000
                } else {
                    (1 << 40) + i64::from(self.entier(1000))
                };
            }
            if champ == 2 {
                let ecart = if self.sur(2) { 0. } else { -1e-9 };
                p.etat_mut().travel = f64::from(p.section().longueur) + ecart;
            }
            if self.sur(2) {
                p.resituer_bille();
            }
            for t in 0..12 {
                let c = self.commander(&p, &mut j);
                p.pas(&c);
                self.releve(&p, &mut j, t % 4 == 0);
                if p.perdu() {
                    p.rejouer();
                }
            }
            for _ in 0..6 {
                let de = p.etat().travel + self.reel64(-200., 400.);
                let a = de + self.reel64(-50., 50.);
                let mut axe = self.plan(300.);
                let (mut marge, mut t) = (18., self.reel(0., 20.));
                match self.entier(6) {
                    0 => axe.x = self.parmi(&LOIN),
                    1 => axe.y = self.parmi(&LOIN),
                    2 => marge = self.parmi(&LOIN_F),
                    3 => t = self.parmi(&LOIN_F),
                    _ => {}
                }
                let detour = !self.sur(3);
                let (libre, axe, solide) = p.naviguer((de, a), marge, axe, t, detour);
                sortir!(self, libre, axe, solide);
            }
        }
    }
    fn situer(&mut self, p: &Trajet, m: P, section: usize, bas: f64, haut: f64) {
        if let Some(v) = self.tenter(p.local(m, section, bas, haut)) {
            sortir!(self, v.is_some());
            if let Some(v) = v {
                sortir!(self, v.x, v.y, v.s);
            }
        }
    }
    fn trajets_limites(&mut self) {
        const HORS: [f64; 3] = [f64::NAN, f64::INFINITY, f64::NEG_INFINITY];
        if let Some(mut p) = self.tenter(Trajet::new(100., 100.)) {
            for l in [1.7e308, 1.7e308, 1e308, 5e-324] {
                if self.tenter(p.ajouter(l, Sens::Droit, 0.)).is_some() {
                    sortir!(self, 1);
                }
            }
            sortir!(self, p.nombre(), p.longueur(), p.courbure_max());
        }
        let mut p = Trajet::new(462., 260.).expect("couloir");
        p.ajouter(1000., Sens::Droit, 0.).expect("section droite");
        p.ajouter(4000., Sens::Gauche, 45.).expect("virage");
        for x in HORS {
            for champ in 0..5 {
                let mut v = [10., 20., 500., 0., 1000.];
                v[champ] = x;
                let m = P {
                    x: v[0],
                    y: v[1],
                    z: v[2],
                };
                self.situer(&p, m, 0, v[3], v[4]);
            }
        }
        let m = P {
            x: 10.,
            y: 20.,
            z: 500.,
        };
        for (bas, haut) in [
            (-1e-9, 1000.),
            (0., 1000.0000001),
            (600., 400.),
            (500., 500.),
            (0., 1000.),
            (-0., 500.),
        ] {
            for section in 0..3 {
                self.situer(&p, m, section, bas, haut);
            }
        }
    }
    fn pilote(&mut self) {
        for infini in 0..2 {
            for axe in 0..2 {
                for forme in 0..2 {
                    for borne_x in 0..3 {
                        for borne_y in 0..3 {
                            for vitesse in 0..2 {
                                let mut p = self.partie(false);
                                p.demarrer_infini(77, 3, 2);
                                let mut g = Porte {
                                    z: 1200.,
                                    ..Porte::default()
                                };
                                let h = Trou {
                                    forme: if forme == 1 { "triangle" } else { "rect" }.into(),
                                    mode: "slider".into(),
                                    axe: if axe == 1 { "y" } else { "x" }.into(),
                                    largeur: 400.,
                                    hauteur: 400.,
                                    periode: if axe == 1 { 0. } else { 3.4 },
                                    amplitude: 100.,
                                    phase: if axe == 1 { -1. } else { 2. },
                                    ..Trou::default()
                                };
                                g.trous = vec![h];
                                let mut ici = Section {
                                    longueur: 14400.,
                                    ..Section::default()
                                };
                                ici.portes = vec![g];
                                p.poser_section(ici);
                                let e = p.etat_mut();
                                e.mode = if infini == 1 { 3 } else { 0 };
                                e.stage = 7;
                                e.tick = 1000;
                                e.volleys = 3;
                                e.ball = [
                                    match borne_x {
                                        0 => 0.,
                                        1 => 0.92,
                                        _ => -0.92,
                                    },
                                    match borne_y {
                                        0 => 0.,
                                        1 => 0.78,
                                        _ => -0.78,
                                    },
                                ];
                                e.ball_velocity = [0., 0.];
                                e.travel = 1000.;
                                e.ball_depth = 100.;
                                e.ball_depth_velocity = -1200.;
                                e.speed = if vitesse == 1 { 100. } else { 0. };
                                e.stage_time = 60.;
                                e.paddle_bonus_scale = 1.;
                                sortir!(self, p.pilote());
                            }
                        }
                    }
                }
            }
        }
        for axe in 0..2 {
            for infini in 0..2 {
                let mut p = self.partie(false);
                p.demarrer_infini(77, 3, 2);
                let mut g = Porte {
                    z: 5000.,
                    ..Porte::default()
                };
                g.trous = vec![Trou {
                    forme: "rect".into(),
                    mode: "slider".into(),
                    axe: if axe == 1 { "y" } else { "x" }.into(),
                    largeur: 400.,
                    hauteur: 400.,
                    periode: 3.4,
                    amplitude: 100.,
                    phase: 2.,
                    ..Trou::default()
                }];
                let mut ici = Section {
                    longueur: 14400.,
                    ..Section::default()
                };
                ici.portes = vec![g];
                p.poser_section(ici);
                let e = p.etat_mut();
                e.mode = if infini == 1 { 3 } else { 0 };
                e.stage = 7;
                e.tick = 1000;
                e.volleys = 3;
                e.ball = [0., 0.];
                e.paddle = [0.09f32.into(), 0.09f32.into()];
                e.ball_velocity = [0., 0.];
                e.travel = 1000.;
                e.ball_depth = 100.;
                e.ball_depth_velocity = -1200.;
                e.speed = 0.;
                e.stage_time = 60.;
                e.paddle_bonus_scale = 1.;
                sortir!(self, p.pilote());
            }
        }
    }
    fn retours(&mut self) {
        let section_gate = |z: f32, ep: f32| {
            let mut g = Porte {
                id: "sas".into(),
                z,
                epaisseur: ep,
                ..Porte::default()
            };
            g.trous = vec![Trou {
                forme: "rect".into(),
                mode: "fixed".into(),
                x: 400.,
                largeur: 100.,
                hauteur: 100.,
                ..Trou::default()
            }];
            let mut g2 = Porte {
                id: "devant".into(),
                z: 1300.,
                epaisseur: 100.,
                ..Porte::default()
            };
            g2.trous = vec![Trou {
                forme: "rect".into(),
                mode: "fixed".into(),
                largeur: 400.,
                hauteur: 400.,
                ..Trou::default()
            }];
            Section {
                longueur: 3000.,
                portes: vec![g, g2],
                ..Section::default()
            }
        };
        {
            let mut p = self.partie(false);
            p.demarrer_infini(77, 3, 2);
            p.poser_section(section_gate(1000., 100.));
            let e = p.etat_mut();
            e.travel = 1100.;
            e.speed = 1400.;
            p.boost_visuel(1.);
            sortir!(self, p.obstruction_demo());
        }
        {
            let mut p = self.partie(false);
            p.demarrer_infini(77, 3, 2);
            p.poser_section(section_gate(1000., 100.));
            for tour in 0..2 {
                let e = p.etat_mut();
                e.travel = 1100.;
                e.speed = 0.;
                e.ball = [0., 0.];
                e.paddle = [0., 0.];
                e.ball_velocity = [0., 0.];
                e.ball_depth = 50.;
                e.ball_depth_velocity = -3000.;
                e.stage_time = 60.;
                if tour == 0 {
                    p.resituer_bille();
                }
                let c = Commandes {
                    absolue: true,
                    ..repos()
                };
                p.pas(&c);
                self.etat(p.etat());
                sortir!(self, p.pilote());
            }
        }
    }
    fn bille_tenue(&mut self, n: i32) {
        for _ in 0..n {
            let mut o = Obstacle {
                largeur: self.reel(40., 400.),
                hauteur: self.reel(40., 400.),
                profondeur: self.reel(20., 500.),
                ..Obstacle::default()
            };
            if self.sur(20) {
                o.largeur = 0.;
            }
            if self.sur(20) {
                o.profondeur = -5.;
            }
            if self.sur(20) {
                o.profondeur = 800.;
            }
            o.mode = self.parmi(&MODES_OBSTACLE).into();
            let a = P {
                x: self.reel64(-1.5, 1.5),
                y: self.reel64(-1.5, 1.5),
                z: self.reel64(-2., 2.),
            };
            let b = P {
                x: self.reel64(-1.5, 1.5),
                y: self.reel64(-1.5, 1.5),
                z: self.reel64(-2., 2.),
            };
            let rayon = self.parmi(&[0., 40., 10., 100.]);
            sortir!(self, bille_tenue::longe(&o, a, b, rayon));
        }
        let tailles = [
            [100., 100., 100.],
            [200., 80., 120.],
            [78., 100., 72.],
            [40., 40., 20.],
        ];
        let departs = [
            P {
                x: 0.,
                y: 0.,
                z: -1.,
            },
            P {
                x: 0.49,
                y: 0.,
                z: -1.,
            },
            P {
                x: 0.5,
                y: 0.,
                z: -1.,
            },
            P {
                x: 0.51,
                y: 0.,
                z: -1.,
            },
            P {
                x: 0.,
                y: 0.,
                z: 0.,
            },
            P {
                x: 0.,
                y: 0.49,
                z: 0.,
            },
            P {
                x: 0.,
                y: 0.5,
                z: 0.,
            },
            P {
                x: -1.,
                y: -1.,
                z: -1.,
            },
        ];
        let arrives = [
            P {
                x: 0.,
                y: 0.,
                z: 1.,
            },
            P {
                x: 0.49,
                y: 0.,
                z: 1.,
            },
            P {
                x: 0.5,
                y: 0.,
                z: 1.,
            },
            P {
                x: 0.51,
                y: 0.,
                z: 1.,
            },
            P {
                x: 0.,
                y: 0.,
                z: 0.,
            },
            P {
                x: 0.,
                y: 0.49,
                z: 0.,
            },
            P {
                x: 0.,
                y: 0.5,
                z: 0.,
            },
            P {
                x: 1.,
                y: 1.,
                z: 1.,
            },
        ];
        for taille in tailles {
            let o = Obstacle {
                largeur: taille[0],
                hauteur: taille[1],
                profondeur: taille[2],
                ..Obstacle::default()
            };
            for rayon in [0., 39.9999, 40., 40.0001, 80.] {
                for a in departs {
                    for b in arrives {
                        sortir!(self, bille_tenue::longe(&o, a, b, rayon));
                    }
                }
            }
        }
    }
    fn pilote_voyage(&mut self, n: i32) {
        for k in 0..n {
            let mut p = self.partie(false);
            self.fenetre(&mut p);
            let debut = if k < 7 { k } else { self.entier(9) - 1 };
            let polarite = if k < 7 { k % 3 - 1 } else { self.entier(5) - 2 };
            sortir!(self, p.demarrer_voyage(debut, polarite));
            let mut pilote = PiloteVoyage::default();
            for _ in 0..12 {
                sortir!(self, PiloteVoyage::mobile(&p), pilote.prevoir(&p));
                let c = pilote.pas(&p, 1280, 720);
                sortir!(self, c);
                p.pas(&c);
                self.etat(p.etat());
            }
        }
        for i in 0..160 {
            let mut p = self.partie(false);
            let r = Reprise {
                section: i,
                polarite: i % 3 - 1,
                score: i * 1000,
                vies: 5,
                tick: i64::from(i) * 120,
                bouclier: self.sur(2),
                bareme: 2,
            };
            sortir!(self, p.reprendre_voyage(&r));
            if !boss::est_boss(p.section()) && !PiloteVoyage::mobile(&p) {
                continue;
            }
            let mut pilote = PiloteVoyage::default();
            for _ in 0..3 {
                sortir!(self, PiloteVoyage::mobile(&p), pilote.prevoir(&p));
                let c = pilote.pas(&p, 1100, 690);
                sortir!(self, c);
                p.pas(&c);
                self.etat(p.etat());
            }
        }
    }
    fn raccords_virage(&mut self, n: i32) {
        for _ in 0..n {
            let mut p = self.partie(false);
            self.fenetre(&mut p);
            sortir!(self, p.demarrer_voyage(0, 0));
            for section in [0, 1, 2] {
                let r = Reprise {
                    section,
                    polarite: 0,
                    score: 0,
                    vies: 5,
                    tick: 0,
                    bouclier: false,
                    bareme: 2,
                };
                sortir!(self, p.reprendre_voyage(&r));
                let longueur = p.section().longueur;
                let e = p.etat_mut();
                e.travel = f64::from(longueur) + self.parmi(&[-20., -5., 0., 10.]);
                e.speed = 800.;
                e.ball_velocity = [0.3f32.into(), (-0.2f32).into()];
                e.ball_depth = 10.;
                e.ball_depth_velocity = 1200.;
                e.paddle = [0., 0.];
                e.ball = [0., 0.];
                for _ in 0..6 {
                    let c = p.pilote();
                    sortir!(self, c);
                    p.pas(&c);
                    self.etat(p.etat());
                    let r = p.releve();
                    sortir!(
                        self,
                        r.simulation.virage,
                        p.debut_virage(),
                        p.etat().travel,
                        p.etat().ball_velocity
                    );
                }
            }
        }
    }
    fn limites(&mut self, n: i32) {
        self.virages_refuses();
        self.plans_exacts(1500 * n);
        self.fins_de_voyage();
        self.poussees();
        self.impossibles(300 * n);
        self.trajets_limites();
    }
}

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let [branche, flux, dossier, graine, taille, scenarios @ ..] = &args[..] else {
        panic!("usage : partie_c1 mac|win flux dossier graine taille scénario…");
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
        dossier: dossier.clone(),
        sortie: BufWriter::with_capacity(1 << 20, sortie),
    };
    for nom in scenarios {
        b.graine = origine;
        match nom.as_str() {
            "campagnes" => b.campagnes(2 + k / 2),
            "arcades" => b.arcades(3 + k),
            "voyages" => b.voyages(7 + k),
            "capsules" => b.capsules(12 + 10 * k),
            "boss" => b.boss(2 + k),
            "infinis" => b.infinis(4 + 4 * k),
            "presentations" => b.presentations(3 + k),
            "syntheses" => b.syntheses(1500 * k),
            "portants" => {
                b.portants(40000 * k);
                b.ascenseurs(30 * k);
                b.prises(30000 * k);
                b.prismes(6 * k);
            }
            "trajets" => {
                b.trajets(2000 * k);
                b.virages(20000 * k);
            }
            "enchainements" => b.enchainements(25 * k),
            "voisinages" => b.voisinages(1500 * k),
            "raccords" => b.raccords(20000 * k),
            "commandes" => b.commandes(400 * k),
            "limites" => b.limites(k),
            "pilote" => b.pilote(),
            "retours" => b.retours(),
            "bille_tenue" => b.bille_tenue(2000 * k),
            "pilote_voyage" => b.pilote_voyage(2 + k),
            "raccords_virage" => b.raccords_virage(2 + k),
            "reprises" => {
                b.vides();
                b.reprises();
            }
            _ => panic!("scénario inconnu : {nom}"),
        }
    }
    b.sortie.flush().expect("fin du flux");
}
