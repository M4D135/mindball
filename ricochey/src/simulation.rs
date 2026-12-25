//! Partie RICOCHEY C1 à 120 Hz, traduite de FRicocheySimulation. Le module
//! enchaîne déplacement, horloge, service, balles, prises et bonus. L'ordre
//! des calculs et des événements fait partie du jeu : les reprises et les
//! empreintes en dépendent.
use crate::bonus::*;
use crate::impacts::*;
use crate::raquette::*;
use crate::{
    Ball, ricochey_cap, ricochey_launch, ricochey_step, ricochey_time, voyage::ricochey_virage,
};

pub const PAS: f64 = 1. / 120.;
const RAYON: f32 = 40.;
const DEMI_RAQUETTE: f32 = 105.;
const FOND: f32 = 3400.;
const JOURNAL: usize = 256;
type P = [f64; 2];

/// Balle du bonus Multi. Position et vitesse normalisées, profondeur
/// relative au joueur.
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq)]
pub struct Extra {
    pub p: P,
    pub v: P,
    pub z: f32,
    pub vz: f32,
    pub spin: P,
}
impl Extra {
    fn balle(self) -> Ball {
        Ball {
            x: self.p[0],
            y: self.p[1],
            vx: self.v[0],
            vy: self.v[1],
            sx: self.spin[0],
            sy: self.spin[1],
            depth: self.z,
            vz: self.vz,
        }
    }
}
impl From<Ball> for Extra {
    fn from(b: Ball) -> Self {
        Self {
            p: [b.x, b.y],
            v: [b.vx, b.vy],
            z: b.depth,
            vz: b.vz,
            spin: [b.sx, b.sy],
        }
    }
}

pub const EXTRAS: usize = 8;
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq)]
pub struct Extras {
    pub balles: [Extra; EXTRAS],
    pub nombre: i32,
}
impl Extras {
    pub fn actives(&self) -> &[Extra] {
        &self.balles[..self.nombre as usize]
    }
    pub fn ajouter(&mut self, b: Extra) {
        if let Some(place) = self.balles.get_mut(self.nombre as usize) {
            *place = b;
            self.nombre += 1;
        }
    }
    pub fn retirer(&mut self, i: usize) -> Extra {
        let b = self.balles[i];
        self.balles.copy_within(i + 1..self.nombre as usize, i);
        self.nombre -= 1;
        b
    }
    pub fn vider(&mut self) {
        self.nombre = 0;
    }
}

/// Même disposition mémoire que FRicocheySimulationState.
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Etat {
    pub tick: i64,
    pub travel: f64,
    pub speed: f32,
    pub stage_time: f32,
    pub paddle: P,
    pub ball: P,
    pub ball_velocity: P,
    pub ball_depth: f32,
    pub ball_depth_velocity: f32,
    pub score: i32,
    pub bounces: i32,
    pub stage: i32,
    pub lives: i32,
    pub combo: i32,
    pub random_state: u32,
    pub mode: u8,
    /// Cumul de la partie : grâce des deux premières sections.
    pub timeout_count: i32,
    pub combo_timer: f32,
    pub score_multiplier_time: f32,
    pub fog_time: f32,
    pub glue_arm_time: f32,
    pub pierce_time: f32,
    pub fast_time: f32,
    pub stuck_hold_time: f32,
    pub ball_stuck: bool,
    /// Position d'attente, pas une bille en vol.
    pub service_differe: bool,
    pub advance_was_held: bool,
    pub paddle_bonus_scale: f32,
    pub distance_score_carry: f32,
    pub shield: bool,
    pub ball_spin: P,
    pub smoothed_paddle_delta: P,
    pub volleys: i32,
    pub extras: Extras,
    pub twin_active: bool,
    pub twin_time: f32,
    pub twin_paddle: P,
}
impl Default for Etat {
    fn default() -> Self {
        Self {
            tick: 0,
            travel: 0.,
            speed: 0.,
            stage_time: 140.,
            paddle: [0.; 2],
            ball: [(-0.28f32).into(), 0.18f32.into()],
            ball_velocity: [0.48f32.into(), 0.36f32.into()],
            ball_depth: 0.,
            ball_depth_velocity: 1120.,
            score: 0,
            bounces: 0,
            stage: 0,
            lives: 5,
            combo: 0,
            random_state: 1,
            mode: 0,
            timeout_count: 0,
            combo_timer: 0.,
            score_multiplier_time: 0.,
            fog_time: 0.,
            glue_arm_time: 0.,
            pierce_time: 0.,
            fast_time: 0.,
            stuck_hold_time: 0.,
            ball_stuck: false,
            service_differe: false,
            advance_was_held: false,
            paddle_bonus_scale: 1.,
            distance_score_carry: 0.,
            shield: false,
            ball_spin: [0.; 2],
            smoothed_paddle_delta: [0.; 2],
            volleys: 0,
            extras: Extras::default(),
            twin_active: false,
            twin_time: 0.,
            twin_paddle: [0.; 2],
        }
    }
}
impl Etat {
    fn balle(&self) -> Extra {
        Extra {
            p: self.ball,
            v: self.ball_velocity,
            z: self.ball_depth,
            vz: self.ball_depth_velocity,
            spin: self.ball_spin,
        }
    }
    fn poser(&mut self, b: Extra) {
        self.ball = b.p;
        self.ball_velocity = b.v;
        self.ball_depth = b.z;
        self.ball_depth_velocity = b.vz;
        self.ball_spin = b.spin;
    }
    fn score(&self) -> Score {
        Score {
            points: self.score,
            combo: self.combo,
            duree: self.combo_timer,
            multiplicateur: self.score_multiplier_time,
            report: self.distance_score_carry,
        }
    }
    fn noter(&mut self, s: Score) {
        self.score = s.points;
        self.combo = s.combo;
        self.combo_timer = s.duree;
        self.score_multiplier_time = s.multiplicateur;
        self.distance_score_carry = s.report;
    }
    fn effets(&self) -> Effets {
        Effets {
            brouillard: self.fog_time,
            colle: self.glue_arm_time,
            perce: self.pierce_time,
            rapide: self.fast_time,
        }
    }
    fn regler(&mut self, e: Effets) {
        self.fog_time = e.brouillard;
        self.glue_arm_time = e.colle;
        self.pierce_time = e.perce;
        self.fast_time = e.rapide;
    }
}

/// Événements destinés au son, aux effets et au tableau. Ils n'entrent dans
/// aucune empreinte.
pub mod genre {
    pub const PAROI: u8 = 0;
    pub const FOND: u8 = 1;
    pub const PRISE: u8 = 2;
    pub const MANQUE: u8 = 3;
    pub const PORTE: u8 = 4;
    pub const PASSAGE: u8 = 5;
    pub const OBSTACLE: u8 = 6;
    pub const BUMPER: u8 = 7;
    pub const TEMPS: u8 = 8;
    pub const BONUS: u8 = 9;
    pub const BOUCLIER: u8 = 10;
    pub const VICTOIRE: u8 = 11;
}
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Evenement {
    pub genre: u8,
    pub ball: P,
    pub depth: f32,
    pub strength: f32,
    pub combo: i32,
    pub aux: i32,
    pub clutch: bool,
}

#[derive(Clone, Copy, Default)]
pub struct Commandes {
    pub x: f32,
    pub y: f32,
    pub absolue: bool,
    pub avance: bool,
    pub turbo: bool,
    /// Un appui court relance une balle collée sans faire avancer le joueur.
    pub lancer: bool,
    pub invincible: bool,
    /// Plafond du vaisseau dans la section, négatif s'il est absent.
    pub limite: f64,
}

/// Sondes du décor. L'état transmis est celui du moment de l'appel, avec le
/// tick et le trajet déjà avancés. Sans sonde, le passage est libre.
pub trait Sondes {
    fn raquette(&self, _: &Etat, _avant: P, _z0: f64, _point: P, _z1: f64) -> bool {
        true
    }
    fn sortie(&self, _: &Etat, _p: P, _z: f64) -> bool {
        true
    }
    fn service(&self, _: &Etat, _p: P, _z: f64) -> bool {
        true
    }
    fn collee(&self, _: &Etat, _avant: P, _z0: f64, _point: &mut P, _z1: f64) -> bool {
        true
    }
}
pub struct Libre;
impl Sondes for Libre {}

fn plan([x, y]: P) -> Plan {
    Plan { x, y }
}
fn axes(p: Plan) -> P {
    [p.x, p.y]
}
// FMath::Clamp : contrairement à f32::clamp, aucune vérification des bornes.
fn borner(x: f32, a: f32, b: f32) -> f32 {
    if x < a {
        a
    } else if x > b {
        b
    } else {
        x
    }
}

#[derive(Clone)]
pub struct Simulation {
    pub etat: Etat,
    pub evenements: Vec<Evenement>,
    /// Barème FERRO, sinon celui de la version de référence.
    pub ferro: bool,
    pub difficulte: i32,
    pub rapide: bool,
    /// Les bonus sont pris par la bille et non par la raquette.
    pub ramassage: bool,
    /// Abscisse de la courbe de Voyage, zéro pour un couloir droit.
    pub virage: f64,
    pub demi: Plan,
    bonus: Vec<Objet>,
    pris: Vec<bool>,
    aimants: Vec<Aimant>,
}
impl Default for Simulation {
    fn default() -> Self {
        Self::new()
    }
}

impl Simulation {
    pub fn new() -> Self {
        Self {
            etat: Etat::default(),
            evenements: Vec::new(),
            ferro: false,
            difficulte: 1,
            rapide: false,
            ramassage: false,
            virage: 0.,
            demi: Plan { x: 564., y: 260. },
            bonus: Vec::new(),
            pris: Vec::new(),
            aimants: Vec::new(),
        }
    }
    /// Mêmes règles avec l'état fourni, sans bonus, aimants ni journal.
    pub(crate) fn pour_lecture(&self, etat: Etat) -> Self {
        Self {
            etat,
            evenements: Vec::new(),
            bonus: Vec::new(),
            pris: Vec::new(),
            aimants: Vec::new(),
            ..*self
        }
    }

    pub fn reinitialiser(&mut self, graine: &[u8], mode: u8, ferro: bool) {
        self.ferro = ferro;
        self.evenements.clear();
        let hachage = graine
            .iter()
            .take_while(|&&c| c != 0)
            .fold(2_166_136_261u32, |h, &c| {
                (h ^ u32::from(c)).wrapping_mul(16_777_619)
            });
        self.etat = Etat {
            mode,
            random_state: hachage.max(1),
            ..Etat::default()
        };
        self.etat.ball = [0.35, 0.28].map(|k: f32| (self.tirage() * k).into());
        self.etat.ball_velocity = [(0.44, 0.18), (0.32, 0.16)]
            .map(|(a, k): (f32, f32)| (a + self.tirage().abs() * k).into());
    }

    fn tirage(&mut self) -> f32 {
        let s = &mut self.etat.random_state;
        *s = s.wrapping_add(0x6D2B_79F5);
        let mut v = *s;
        v = (v ^ (v >> 15)).wrapping_mul(v | 1);
        v ^= v.wrapping_add((v ^ (v >> 7)).wrapping_mul(v | 61));
        v ^= v >> 14;
        (v & 0x00ff_ffff) as f32 / 8_388_607.5 - 1.
    }

    fn emettre(&mut self, genre: u8, b: (P, f32), strength: f32, clutch: bool, aux: i32) {
        // Un rattrapage après un arrêt ne doit pas remplir le journal sans
        // limite si la présentation ne le lit plus.
        if self.evenements.len() < JOURNAL {
            self.evenements.push(Evenement {
                genre,
                ball: b.0,
                depth: b.1,
                strength,
                combo: self.etat.combo,
                aux,
                clutch,
            });
        }
    }
    fn signaler(&mut self, genre: u8, strength: f32) {
        self.emettre(
            genre,
            (self.etat.ball, self.etat.ball_depth),
            strength,
            false,
            0,
        );
    }

    pub fn plafond(&self, stage: i32) -> f32 {
        ricochey_cap(stage, self.difficulte)
    }
    pub fn lancement(&self, stage: i32) -> f32 {
        ricochey_launch(stage, self.difficulte)
    }
    /// Un rebond proche du joueur revient plus vite, dans la limite du plafond.
    pub fn retour(&self, vitesse: f32, centre: f64) -> f32 {
        ricochey_proximite(
            vitesse,
            self.plafond(self.etat.stage),
            centre - self.etat.travel,
        )
    }
    pub fn dimensions(&mut self, d: Plan) {
        let min = f64::from(RAYON + 1.);
        let axe = |v: f64| if min >= v { min } else { v };
        self.demi = Plan {
            x: axe(d.x),
            y: axe(d.y),
        };
    }
    pub fn demi_raquette(&self, d: Plan) -> f32 {
        ricochey_demi(
            d,
            DEMI_RAQUETTE,
            self.difficulte,
            self.etat.stage,
            self.etat.paddle_bonus_scale,
        )
    }
    fn demi_effective(&self) -> f32 {
        self.demi_raquette(self.demi)
    }
    fn terrain(&self) -> Terrain {
        Terrain {
            demi: self.demi,
            rayon: RAYON,
        }
    }
    fn balle_monde(&self, p: P) -> Plan {
        ricochey_balle_monde(self.terrain(), plan(p))
    }
    fn pad_monde(&self, p: P) -> Plan {
        ricochey_pad_monde(self.demi, plan(p), self.demi_effective())
    }
    fn couvre(&self, pad: Plan, balle: Plan) -> bool {
        ricochey_couvre(pad, balle, self.demi_effective() + RAYON)
    }

    fn position_service(&self) -> P {
        let pad = self.pad_monde(self.etat.paddle);
        axes(ricochey_service_position(self.terrain(), pad))
    }
    fn placer(&mut self, p: P, lancement: f32, libre: bool) {
        let b = ricochey_service(plan(p), self.etat.lives, lancement, libre);
        self.etat.poser(b.into());
    }
    fn servir(&mut self, sondes: &impl Sondes) {
        let point = self.position_service();
        let z = self.etat.travel + 1.;
        let e = &self.etat;
        if sondes.sortie(e, point, z)
            && sondes.service(e, point, z)
            && sondes.raquette(e, point, z, point, z)
        {
            self.etat.service_differe = false;
            self.placer(point, self.lancement(self.etat.stage), true);
        } else {
            self.etat.service_differe = true;
            self.placer(point, 0., false);
        }
    }

    fn perdre_vie(&mut self) {
        let r = ricochey_perte(self.etat.score(), self.etat.lives, self.etat.shield);
        self.etat.noter(r.score);
        self.etat.lives = r.vies;
        self.etat.shield = false;
        if r.sauve {
            self.signaler(genre::BOUCLIER, 0.8);
        }
    }

    pub fn charger(&mut self, bonus: &[Objet], aimants: &[Aimant]) {
        // La même liste revient après un recalage ou un redimensionnement :
        // les bonus déjà pris le restent, sinon une colle serait reprise en
        // boucle.
        let meme = self.bonus.len() == bonus.len() && self.pris.len() == bonus.len();
        self.bonus = bonus.to_vec();
        self.aimants = aimants.to_vec();
        if !meme {
            self.oublier_prises();
        }
    }
    fn oublier_prises(&mut self) {
        self.pris.clear();
        self.pris.resize(self.bonus.len(), false);
    }
    pub fn devoiler(&mut self, i: i32) {
        if let Some(o) = usize::try_from(i).ok().and_then(|i| self.bonus.get_mut(i)) {
            o.masque = false;
        }
    }
    pub fn est_pris(&self, i: i32) -> bool {
        usize::try_from(i).is_ok_and(|i| self.pris.get(i) == Some(&true))
    }

    /// Prise par la raquette avec un index négatif, sinon par la bille.
    pub fn ramasser(&mut self, index: i32) {
        if self.bonus.is_empty() {
            return;
        }
        let raquette = self.pad_monde(self.etat.paddle);
        let demi = self.demi_effective();
        let (trajet, differe) = (self.etat.travel, self.etat.service_differe);
        for i in 0..self.bonus.len() {
            let o = self.bonus[i];
            let contact = Contact {
                raquette,
                trajet,
                demi,
                index,
                par_bille: self.ramassage,
                differe,
            };
            if !ricochey_prise(contact, i as i32, o, self.pris[i]) {
                continue;
            }
            self.pris[i] = true;
            // Le choix d'une réalité retire l'autre capsule du même plan.
            for (pris, &autre) in self.pris.iter_mut().zip(&self.bonus) {
                *pris |= ricochey_paire(o, autre);
            }
            self.appliquer(o.genre);
        }
    }
    fn appliquer(&mut self, genre_bonus: u8) {
        let plafond = self.plafond(self.etat.stage);
        let s = &mut self.etat;
        let v = ricochey_bonus(
            Bonus {
                vitesse: plan(s.ball_velocity),
                jumelle: plan(s.twin_paddle),
                score: s.score(),
                effets: s.effets(),
                vies: s.lives,
                largeur: s.paddle_bonus_scale,
                vz: s.ball_depth_velocity,
                duree: s.twin_time,
                bouclier: s.shield,
                double: s.twin_active,
                multiple: false,
            },
            genre_bonus,
            self.ferro,
            s.ball_stuck,
            plafond,
            plan(s.paddle),
        );
        s.noter(v.score);
        s.regler(v.effets);
        s.lives = v.vies;
        s.paddle_bonus_scale = v.largeur;
        s.ball_velocity = axes(v.vitesse);
        s.ball_depth_velocity = v.vz;
        s.twin_active = v.double;
        s.twin_time = v.duree;
        s.twin_paddle = axes(v.jumelle);
        s.shield = v.bouclier;
        if v.multiple {
            let m = ricochey_multi(
                self.terrain(),
                self.etat.balle().balle(),
                self.etat.extras.nombre,
                self.lancement(self.etat.stage),
                plafond,
            );
            for b in &m.balles[..m.nombre as usize] {
                self.etat.extras.ajouter((*b).into());
            }
        }
        let b = (self.etat.ball, self.etat.ball_depth);
        self.emettre(genre::BONUS, b, 0.7, false, genre_bonus.into());
    }

    fn attirer(&mut self, dt: f32) {
        let terrain = self.terrain();
        let e = &mut self.etat;
        let depart = Attraction {
            vitesse: plan(e.ball_velocity),
            touche: false,
        };
        let z = e.travel + f64::from(e.ball_depth);
        let a = self.aimants.iter().fold(depart, |a, &m| {
            ricochey_aimant(a, terrain, plan(e.ball), z, m, dt)
        });
        e.ball_velocity = axes(ricochey_attraction(a));
    }

    /// La jumelle suit la balle la plus proche du plan de la raquette.
    fn suivre(&mut self, dt: f32) {
        let e = &self.etat;
        if !e.twin_active {
            return;
        }
        let rien = Cible {
            p: Plan::default(),
            profondeur: 0.,
            trouvee: false,
        };
        let principale = ricochey_cible(rien, plan(e.ball), e.ball_depth, e.ball_stuck);
        let cible = e
            .extras
            .actives()
            .iter()
            .fold(principale, |c, b| ricochey_cible(c, plan(b.p), b.z, false));
        let j = ricochey_jumelle(
            Jumelle {
                p: plan(e.twin_paddle),
                duree: e.twin_time,
                active: e.twin_active,
            },
            cible,
            self.terrain(),
            self.demi_effective(),
            dt,
        );
        self.etat.twin_time = j.duree;
        self.etat.twin_active = j.active;
        self.etat.twin_paddle = axes(j.p);
    }

    /// Vol commun à la balle principale et aux extras.
    fn voler(&mut self, b: Extra, dt: f32) -> Extra {
        let entree = b.balle();
        // Profondeur portée par le choc mural : celle d'avant le pas dans un
        // couloir droit, celle du nouveau repère dans la courbe.
        let (sortie, mask, z) = if self.virage > 0. {
            let r = f64::from(RAYON);
            let e = &self.etat;
            let s = e.travel - f64::from(e.speed) * PAS + f64::from(b.z) - self.virage;
            let (w, h) = (self.demi.x - r, self.demi.y - r);
            let mut r = ricochey_virage(entree, s, w, h, PAS, self.virage, e.travel);
            let z = r.ball.depth;
            if z >= FOND {
                r.ball.depth = FOND;
                r.ball.vz = -r.ball.vz.abs();
                r.mask |= 4;
            }
            (r.ball, r.mask, z)
        } else {
            let r = ricochey_step(entree, self.etat.speed, self.demi.x, self.demi.y, dt);
            (r.ball, r.mask, b.z)
        };
        let b = Extra::from(sortie);
        let murs = i32::from(mask & 3);
        if murs != 0 {
            self.etat.bounces += 1;
            let force = borner(0.30 + self.etat.speed / 2800., 0.30, 0.85);
            self.emettre(genre::PAROI, (b.p, z), force, false, murs);
        }
        if mask & 4 != 0 {
            self.etat.bounces += 1;
            self.emettre(genre::FOND, (b.p, b.z), 0.55, false, 0);
        }
        b
    }
    /// Renvoi simple de la jumelle et des extras, sans effet ni combo.
    fn renvoyer(&mut self, b: Extra, pad: Plan) -> Extra {
        let stage = self.etat.stage;
        let r = ricochey_renvoi(
            self.terrain(),
            b.balle(),
            pad,
            self.lancement(stage),
            self.plafond(stage),
        );
        let r = Extra { p: b.p, ..r.into() };
        self.emettre(genre::PRISE, (r.p, r.z), 0.45, false, 0);
        r
    }
    fn avancer_extras(&mut self, dt: f32, sondes: &impl Sondes, trajet: f64) {
        if self.etat.extras.nombre == 0 {
            return;
        }
        let pad = self.pad_monde(self.etat.paddle);
        let jumelle = self.pad_monde(self.etat.twin_paddle);
        let mut i = 0;
        while i < self.etat.extras.nombre as usize {
            let avant = self.etat.extras.balles[i];
            let mut b = self.voler(avant, dt);
            self.etat.extras.balles[i] = b;
            if b.z <= 0. {
                let monde = self.balle_monde(b.p);
                let e = &self.etat;
                let z0 = trajet + f64::from(avant.z);
                let permis = sondes.raquette(e, avant.p, z0, b.p, e.travel + 1.);
                if permis && self.couvre(pad, monde) {
                    b = self.renvoyer(b, pad);
                } else if permis && self.etat.twin_active && self.couvre(jumelle, monde) {
                    b = self.renvoyer(b, jumelle);
                } else {
                    // Une extra manquée disparaît sans coûter de vie.
                    self.etat.extras.retirer(i);
                    continue;
                }
                self.etat.extras.balles[i] = b;
            }
            i += 1;
        }
    }

    /// Un pas à 120 Hz.
    pub fn pas(&mut self, c: Commandes, sondes: &impl Sondes) {
        self.etat.tick += 1;
        let dt = PAS as f32;
        let trajet = self.etat.travel;
        let avant = self.etat.ball;
        let z0 = trajet + f64::from(self.etat.ball_depth);
        self.deplacer(c);
        let e = &mut self.etat;
        let score = ricochey_distance(e.score(), self.ferro, e.travel - trajet, dt);
        e.noter(score);
        self.decompter(c, sondes, dt);

        // La jumelle vit aussi pendant que la principale est collée.
        self.suivre(dt);

        if self.etat.service_differe {
            self.servir(sondes);
            self.etat.advance_was_held = c.avance;
            // Seule la principale attend : extras et horloge continuent.
            self.avancer_extras(dt, sondes, trajet);
            self.ramasser(-1);
            return;
        }
        if self.etat.ball_stuck {
            self.tenir(c, sondes, dt, (avant, z0));
            self.etat.advance_was_held = c.avance;
            self.avancer_extras(dt, sondes, trajet);
            self.ramasser(-1);
            return;
        }
        self.etat.advance_was_held = c.avance;
        // Les aimants n'agissent que sur la balle principale.
        self.attirer(dt);
        let b = self.voler(self.etat.balle(), dt);
        self.etat.poser(b);
        let manquee = self.etat.ball_depth <= 0. && !self.recevoir(sondes, (avant, z0));

        self.avancer_extras(dt, sondes, trajet);
        if manquee {
            if self.etat.extras.nombre > 0 {
                // Une extra encore en vol devient la principale : ni vie
                // perdue ni combo rompu.
                let promue = self.etat.extras.retirer(0);
                self.etat.poser(promue);
            } else {
                if c.invincible {
                    self.etat.combo = 0;
                    self.etat.combo_timer = 0.;
                } else {
                    self.perdre_vie();
                }
                self.servir(sondes);
                self.signaler(genre::MANQUE, 1.);
            }
        }
        self.ramasser(-1);

        if self.etat.tick % 600 == 0 {
            let k = f64::from(0.035f32);
            let variation = [self.tirage(), self.tirage()].map(|v| f64::from(v) * k);
            // Dans la courbe, le tirage cadence toujours la campagne mais ne
            // change pas le cap de la bille.
            if self.virage > 0. {
                return;
            }
            for ((v, d), max) in self
                .etat
                .ball_velocity
                .iter_mut()
                .zip(variation)
                .zip([0.72f32, 0.62])
            {
                let max = f64::from(max);
                *v = (*v + d).clamp(-max, max);
            }
        }
    }
    fn deplacer(&mut self, c: Commandes) {
        let e = &mut self.etat;
        let m = ricochey_deplacement(
            Mouvement {
                pad: plan(e.paddle),
                delta: plan(e.smoothed_paddle_delta),
                distance: e.travel,
                vitesse: e.speed,
            },
            Entree {
                limite: c.limite,
                x: c.x,
                y: c.y,
                difficulte: self.difficulte,
                absolue: c.absolue,
                avance: c.avance,
                turbo: c.turbo,
                rapide: self.rapide,
            },
            e.ball_depth,
            e.ball_depth_velocity,
            PAS,
        );
        e.paddle = axes(m.pad);
        e.smoothed_paddle_delta = axes(m.delta);
        e.speed = m.vitesse;
        e.travel = m.distance;
    }
    fn decompter(&mut self, c: Commandes, sondes: &impl Sondes, dt: f32) {
        let e = &mut self.etat;
        let h = ricochey_horloge(
            Horloge {
                effets: e.effets(),
                temps: e.stage_time,
                depassements: e.timeout_count,
                expire: false,
                perte: false,
            },
            e.stage,
            self.difficulte,
            c.invincible,
            dt,
        );
        e.regler(h.effets);
        e.stage_time = h.temps;
        e.timeout_count = h.depassements;
        if h.expire {
            self.signaler(genre::TEMPS, 1.);
        }
        if h.perte {
            self.perdre_vie();
            self.etat.ball_stuck = false;
            self.etat.stuck_hold_time = 0.;
            self.servir(sondes);
        }
    }
    /// Balle collée : la raquette bouge, mais ne lui fait pas traverser une
    /// paroi. Le trajet est vérifié avant de publier la position.
    fn tenir(&mut self, c: Commandes, sondes: &impl Sondes, dt: f32, (avant, z0): (P, f64)) {
        let mut voulue = self.position_service();
        let z1 = self.etat.travel + 1.;
        let libre = sondes.collee(&self.etat, avant, z0, &mut voulue, z1);
        // La sonde a déjà ramené la position voulue à un point tenu quand
        // elle refuse : la publier telle quelle.
        self.placer(voulue, 0., false);
        let m = ricochey_maintien(
            self.etat.stuck_hold_time,
            dt,
            c.lancer,
            c.avance,
            self.etat.advance_was_held,
        );
        self.etat.stuck_hold_time = m.duree;
        if m.relance && libre && sondes.raquette(&self.etat, avant, z0, self.etat.ball, z1) {
            self.etat.ball_stuck = false;
            self.etat.stuck_hold_time = 0.;
            self.placer(self.etat.ball, self.lancement(self.etat.stage), true);
            self.signaler(genre::PRISE, 0.55);
        }
    }
    /// Arrivée de la principale au plan de la raquette. Faux si elle est
    /// manquée : la perte attend le pas des extras.
    fn recevoir(&mut self, sondes: &impl Sondes, (avant, z0): (P, f64)) -> bool {
        let e = &self.etat;
        let z1 = e.travel + 1.;
        if !(sondes.sortie(e, e.ball, z1) && sondes.raquette(e, avant, z0, e.ball, z1)) {
            return false;
        }
        let pad = self.pad_monde(e.paddle);
        let balle = self.balle_monde(e.ball);
        if self.couvre(pad, balle) {
            if e.glue_arm_time > 0. {
                // Au dernier pas de retour, le bord peut empiéter sur une
                // caisse : vérifier aussi l'appui précédent. Sans point sûr,
                // garder la colle armée et faire le renvoi ordinaire.
                let mut cible = self.etat.ball;
                let mut prise = true;
                if !sondes.collee(&self.etat, avant, z0, &mut cible, z1) {
                    let mut appui = cible;
                    prise = sondes.collee(&self.etat, avant, z0, &mut appui, z1)
                        && self.couvre(pad, self.balle_monde(appui));
                    if prise {
                        self.etat.ball = appui;
                    }
                }
                if prise {
                    // La colle remplace le renvoi : ni volée ni combo.
                    self.etat.glue_arm_time = 0.;
                    self.etat.ball_stuck = true;
                    self.etat.stuck_hold_time = 0.;
                    self.placer(self.etat.ball, 0., false);
                    let b = (self.etat.ball, self.etat.ball_depth);
                    self.emettre(genre::PRISE, b, 0.62, true, 0);
                } else {
                    self.frapper(pad, balle);
                }
            } else {
                self.frapper(pad, balle);
            }
            return true;
        }
        let jumelle = self.pad_monde(e.twin_paddle);
        if e.twin_active && self.couvre(jumelle, balle) {
            // La jumelle ne consomme pas la colle armée.
            let b = self.renvoyer(self.etat.balle(), jumelle);
            self.etat.poser(b);
            return true;
        }
        false
    }
    fn frapper(&mut self, pad: Plan, balle: Plan) {
        let e = &self.etat;
        let r = ricochey_frappe(
            self.terrain(),
            Frappe {
                decalage: Plan {
                    x: balle.x - pad.x,
                    y: balle.y - pad.y,
                },
                delta: plan(e.smoothed_paddle_delta),
                score: e.score(),
                vollees: e.volleys,
                rebonds: e.bounces,
                demi: self.demi_effective(),
                vz: e.ball_depth_velocity,
                service: self.lancement(e.stage),
                plafond: self.plafond(e.stage),
                ferro: self.ferro,
            },
        );
        let e = &mut self.etat;
        e.ball_depth = 1.;
        e.ball_depth_velocity = r.vz;
        e.ball_velocity = axes(r.vitesse);
        e.ball_spin = axes(r.rotation);
        e.volleys = r.vollee;
        e.bounces = r.rebonds;
        e.noter(r.score);
        let b = (e.ball, e.ball_depth);
        self.emettre(genre::PRISE, b, r.intensite, r.qualite == 2, r.qualite);
    }

    /// Remise en place d'une section. Le journal est conservé, car le
    /// dernier franchissement n'a pas encore été présenté.
    pub fn section(&mut self, stage: i32, garder: bool) {
        let stage = stage.max(0);
        let facteur = match self.difficulte {
            0 => 1.18,
            2 => 0.88,
            _ => 1.,
        };
        let ball = [0.22, 0.18].map(|k: f32| f64::from(self.tirage() * k));
        let lancement = self.lancement(stage);
        let ancien = self.etat;
        let neuf = Etat::default();
        // Une partie neuve oublie aussi les bonus et la grâce du temps.
        let base = if garder { ancien } else { neuf };
        self.etat = Etat {
            tick: ancien.tick,
            mode: ancien.mode,
            random_state: ancien.random_state,
            bounces: ancien.bounces,
            advance_was_held: ancien.advance_was_held,
            stage,
            stage_time: ricochey_time(stage) * facteur,
            travel: 0.,
            speed: 0.,
            paddle: [0.; 2],
            ball,
            ball_velocity: neuf.ball_velocity,
            ball_depth: 0.,
            ball_depth_velocity: lancement,
            ball_spin: [0.; 2],
            smoothed_paddle_delta: [0.; 2],
            combo: 0,
            combo_timer: 0.,
            ball_stuck: false,
            service_differe: false,
            stuck_hold_time: 0.,
            extras: Extras::default(),
            ..base
        };
        self.oublier_prises();
    }

    /// Aux deux plans de jonction, les axes monde sont parallèles. Les
    /// vitesses stockées sont normalisées différemment en vol droit et
    /// dans la section courbe : conserver les cm/s à la conversion.
    pub fn raccorder_vitesse_virage(&mut self, entrer: bool) {
        let droit = f64::from(0.52f32 + self.etat.speed * 0.00022f32);
        let courbe = crate::voyage::LATERAL;
        let facteur = if entrer {
            droit / courbe
        } else {
            courbe / droit
        };
        self.etat.ball_velocity[0] *= facteur;
        self.etat.ball_velocity[1] *= facteur;
        for b in &mut self.etat.extras.balles[..self.etat.extras.nombre as usize] {
            b.v[0] *= facteur;
            b.v[1] *= facteur;
        }
    }

    /// Passage en vol. Balles, raquette, élan et combo traversent la
    /// frontière, seul le décor change.
    pub fn suivante(&mut self, stage: i32, avance: f64) {
        let avant = self.etat;
        let suite = ricochey_passage(self.ferro, avant.stage_time, avant.stage, avant.lives);
        self.section(stage, true);
        let plafond = self.plafond(self.etat.stage);
        let e = &mut self.etat;
        e.travel = avance;
        e.score = avant.score + suite.bonus;
        e.stage_time += suite.report;
        e.poser(avant.balle());
        e.ball_depth_velocity = borner(e.ball_depth_velocity, -plafond, plafond);
        e.paddle = avant.paddle;
        e.smoothed_paddle_delta = avant.smoothed_paddle_delta;
        e.speed = avant.speed;
        e.volleys = avant.volleys;
        e.combo = avant.combo;
        e.combo_timer = avant.combo_timer;
        e.ball_stuck = avant.ball_stuck;
        e.service_differe = avant.service_differe;
        e.stuck_hold_time = avant.stuck_hold_time;
        e.extras = avant.extras;
        for b in &mut e.extras.balles[..avant.extras.nombre as usize] {
            b.vz = borner(b.vz, -plafond, plafond);
        }
        // Les vies regagnées en fin de chapitre suivent la section quittée.
        e.lives = suite.vies;
    }
    pub fn victoire(&mut self) {
        let e = &self.etat;
        self.etat.score += ricochey_passage(self.ferro, e.stage_time, e.stage, e.lives).bonus;
        self.signaler(genre::VICTOIRE, 1.);
    }

    fn points(&mut self, action: u8) {
        let s = ricochey_points(self.etat.score(), self.ferro, action);
        self.etat.noter(s);
    }
    pub fn brique(&mut self, cassee: bool) {
        self.points(if cassee { 2 } else { 1 });
    }
    /// Toucher un mur ne coûte ni vie, ni élan, ni combo.
    pub fn porte_touchee(&mut self) {
        self.signaler(genre::PORTE, 1.);
    }
    pub fn porte_passee(&mut self) {
        self.points(0);
        self.signaler(genre::PASSAGE, 0.40);
    }

    fn impact(&self, centre: f64, vitesse: f32, vers_fond: bool, bumper: bool) -> Impact {
        Impact {
            centre,
            distance: self.etat.travel,
            vitesse,
            plafond: self.plafond(self.etat.stage),
            vers_fond,
            bumper,
            ferro: self.ferro,
        }
    }
    pub fn rebond_porte(&mut self, centre: f64, fond: bool) {
        let e = &self.etat;
        let r = ricochey_impact_porte(
            self.impact(centre, e.ball_depth_velocity, fond, false),
            Porte {
                vx: e.ball_velocity[0],
                vy: e.ball_velocity[1],
                demi_x: self.demi.x,
                demi_y: self.demi.y,
                rebonds: e.bounces,
                renvois: e.volleys,
            },
        );
        self.etat.ball_velocity = [r.vx, r.vy];
        self.etat.ball_depth = r.profondeur;
        self.etat.ball_depth_velocity = r.vitesse;
    }
    pub fn rebond_extra(&mut self, i: i32, centre: f64, fond: bool, bumper: bool) {
        if !(0..self.etat.extras.nombre).contains(&i) {
            return;
        }
        let i = i as usize;
        let vz = self.etat.extras.balles[i].vz;
        let r = ricochey_obstacle(self.impact(centre, vz, fond, bumper), true);
        let b = &mut self.etat.extras.balles[i];
        b.z = r.profondeur;
        b.vz = r.vitesse;
        self.etat.score += r.points;
    }
    pub fn rebond_obstacle(&mut self, centre: f64, fond: bool, bumper: bool) {
        let vz = self.etat.ball_depth_velocity;
        let r = ricochey_obstacle(self.impact(centre, vz, fond, bumper), false);
        self.etat.ball_depth = r.profondeur;
        self.etat.ball_depth_velocity = r.vitesse;
        self.etat.score += r.points;
        self.etat.bounces += 1;
        if bumper {
            self.signaler(genre::BUMPER, 0.92);
        } else {
            self.signaler(genre::OBSTACLE, 0.80);
        }
    }

    /// Placement des bancs d'essai.
    pub fn essai(&mut self, travel: f64, depth: f32, score: i32, temps: f32) {
        let e = &mut self.etat;
        e.travel = travel.max(0.);
        e.speed = 0.;
        e.ball_depth = borner(depth, 0., FOND);
        e.ball_depth_velocity = 1120.;
        e.service_differe = false;
        e.ball = [0.02f32.into(), (-0.015f32).into()];
        e.paddle = [0.03f32.into(), 0.26f32.into()];
        e.score = score.max(0);
        e.stage_time = temps.max(0.);
    }
    pub fn essai_raquette(&mut self, ball: P, paddle: P, depth: f32, vz: f32) {
        let e = &mut self.etat;
        e.speed = 0.;
        e.ball = ball;
        e.paddle = paddle;
        e.ball_velocity = [0.; 2];
        e.ball_depth = depth;
        e.ball_depth_velocity = vz;
        e.service_differe = false;
        e.combo = 0;
    }

    /// Empreinte de tout l'état de jeu.
    pub fn empreinte(&self) -> u64 {
        let e = &self.etat;
        let mut m = Melange(0xcbf2_9ce4_8422_2325);
        m.entier(e.tick);
        m.distance(e.travel);
        m.reel(e.speed, 1e5);
        m.reel(e.stage_time, 1e3);
        m.point(e.paddle);
        m.point(e.ball);
        m.reel(e.ball_depth, 1e3);
        m.reel(e.ball_depth_velocity, 1e3);
        for v in [e.score, e.bounces, e.stage, e.lives, e.combo] {
            m.entier(v);
        }
        m.entier(e.random_state);
        m.entier(self.difficulte);
        m.entier(e.timeout_count);
        m.reel(e.combo_timer, 1e3);
        m.reel(e.score_multiplier_time, 1e3);
        m.reel(e.fog_time, 1e3);
        m.reel(e.paddle_bonus_scale, 1e5);
        m.reel(e.distance_score_carry, 1e5);
        m.entier(e.shield);
        m.point(e.ball_spin);
        m.point(e.smoothed_paddle_delta);
        m.entier(e.volleys);
        for t in [
            e.glue_arm_time,
            e.pierce_time,
            e.fast_time,
            e.stuck_hold_time,
        ] {
            m.reel(t, 1e3);
        }
        m.entier(e.ball_stuck);
        for (i, &pris) in self.pris.iter().enumerate() {
            m.meler(if pris { i as u64 * 2 + 3 } else { 1 });
        }
        m.renforts(e);
        m.0
    }
    /// Empreinte de la seule trajectoire, indépendante du barème.
    pub fn empreinte_trajet(&self) -> u64 {
        let e = &self.etat;
        let mut m = Melange(0x9e37_79b9_7f4a_7c15);
        m.entier(e.tick);
        m.distance(e.travel);
        m.reel(e.speed, 1e5);
        m.point(e.paddle);
        m.point(e.ball);
        m.point(e.ball_velocity);
        m.reel(e.ball_depth, 1e3);
        m.reel(e.ball_depth_velocity, 1e3);
        m.entier(e.stage);
        m.entier(e.random_state);
        m.entier(self.difficulte);
        m.point(e.ball_spin);
        m.point(e.smoothed_paddle_delta);
        m.entier(e.volleys);
        m.renforts(e);
        m.0
    }
}

struct Melange(u64);
impl Melange {
    fn meler(&mut self, v: u64) {
        let h = self.0;
        self.0 = h ^ v
            .wrapping_add(0x9e37_79b9_7f4a_7c15)
            .wrapping_add(h << 6)
            .wrapping_add(h >> 2);
    }
    /// Les entiers négatifs gardent l'extension de signe du C++.
    fn entier(&mut self, v: impl Into<i64>) {
        self.meler(v.into() as u64);
    }
    // Produit en simple précision, demi ajouté en double.
    fn reel(&mut self, v: f32, echelle: f32) {
        self.entier((f64::from(v * echelle) + 0.5).floor() as i32);
    }
    fn point(&mut self, p: P) {
        for v in p {
            self.entier((v * 1e5 + 0.5).floor() as i32);
        }
    }
    fn distance(&mut self, v: f64) {
        self.entier((v * 1e6 + 0.5).floor() as i64);
    }
    /// Jumelle et extras ne comptent que lorsqu'ils sont actifs. Les
    /// empreintes historiques à une balle restent ainsi valables.
    fn renforts(&mut self, e: &Etat) {
        if !e.twin_active && e.extras.nombre == 0 {
            return;
        }
        self.entier(e.twin_active);
        self.reel(e.twin_time, 1e3);
        self.point(e.twin_paddle);
        self.entier(e.extras.nombre);
        for b in e.extras.actives() {
            self.point(b.p);
            self.point(b.v);
            self.reel(b.z, 1e3);
            self.reel(b.vz, 1e3);
            self.point(b.spin);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn partie() -> Simulation {
        let mut s = Simulation::new();
        s.reinitialiser(b"RICOCHEY-RUN", 0, true);
        s.section(0, false);
        s
    }
    fn commandes() -> Commandes {
        Commandes {
            limite: -1.,
            ..Default::default()
        }
    }
    #[test]
    fn reprise_identique() {
        let jouer = || {
            let mut s = partie();
            for i in 0..4000 {
                let c = Commandes {
                    x: s.etat.ball[0] as f32,
                    y: s.etat.ball[1] as f32,
                    absolue: true,
                    avance: i % 400 < 300,
                    ..commandes()
                };
                s.pas(c, &Libre);
            }
            s
        };
        let (a, b) = (jouer(), jouer());
        assert_eq!(a.etat, b.etat);
        assert_eq!(a.empreinte(), b.empreinte());
        assert!(a.etat.volleys > 3 && a.evenements.len() <= JOURNAL);
    }
    #[test]
    fn extra_promue_avant_perte() {
        let mut s = partie();
        let vies = s.etat.lives;
        s.essai_raquette([0.9, 0.7], [-1., -1.], 0.1, -1200.);
        let extra = Extra {
            z: 900.,
            vz: 1200.,
            ..Default::default()
        };
        s.etat.extras.ajouter(extra);
        s.pas(commandes(), &Libre);
        assert_eq!((s.etat.lives, s.etat.extras.nombre), (vies, 0));
        assert!(s.etat.ball_depth > 900.);
        s.essai_raquette([0.9, 0.7], [-1., -1.], 0.1, -1200.);
        s.pas(commandes(), &Libre);
        assert_eq!(s.etat.lives, vies - 1);
    }
    #[test]
    fn service_attend_un_volume_libre() {
        struct Ferme;
        impl Sondes for Ferme {
            fn sortie(&self, e: &Etat, _: P, _: f64) -> bool {
                e.tick > 3
            }
        }
        let mut s = partie();
        s.essai_raquette([0.9, 0.7], [-1., -1.], 0.1, -1200.);
        for tick in 1..=4 {
            s.pas(commandes(), &Ferme);
            assert_eq!(s.etat.service_differe, tick < 4);
        }
    }
    #[test]
    fn meme_liste_garde_les_prises() {
        let vie = Objet {
            x: 0.,
            y: 0.,
            z: 0.,
            genre: 0,
            masque: false,
        };
        let mut s = partie();
        s.charger(&[vie], &[]);
        s.pas(commandes(), &Libre);
        assert!(s.est_pris(0) && s.etat.lives == 6);
        s.charger(&[vie], &[]);
        assert!(s.est_pris(0));
        s.charger(&[vie, vie], &[]);
        assert!(!s.est_pris(0) && !s.est_pris(-1) && !s.est_pris(2));
    }
}
