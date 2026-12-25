//! Démo pilotée d'environ 90 secondes (`DemoCronus.hpp`), partagée Mac et
//! Windows : même simulation, même générateur Infini et même cloison.
//!
//! Preuve : `controles/comparer-fin-rico-demo90.sh`.
use crate::nombres::borner;
use crate::simulation::Etat;
use crate::types::{Obstacle, Porte, Section, Trou};
use crate::cloison;

pub const SECONDES: u32 = 90;
pub const PAS_TOTAL: i32 = SECONDES as i32 * 120;
pub const GRAINE: u64 = 0x47731;
pub const SPAN_CLOISON: f32 = 4350.;

/// Inverse de `Partie::souris` pour une prise en main sans saut de raquette.
pub fn curseur_depuis_raquette(paddle: [f64; 2], largeur: f64, hauteur: f64) -> (f64, f64) {
    let x = (borner(paddle[0], -1., 1.) * 0.5 + 0.5) * largeur;
    let y = (0.5 - borner(paddle[1], -1., 1.) * 0.5) * hauteur;
    (x, y)
}

/// Secteur de cloison destructible de la démo, sans toucher Voyage ni Infini.
pub fn secteur_cloison() -> Section {
    let mut s = Section::default();
    s.nom = "DERIVE / CLOISON ORBITALE".into();
    s.longueur = SPAN_CLOISON;
    let t = &mut s.theme;
    t.teinte = 0.79;
    t.saturation = 0.68;
    t.valeur = 0.46;
    t.mur = "riveted_steel".into();
    t.sol = "checker_grid".into();
    t.lumiere = "normal".into();
    t.atelier_musical = 3;
    t.baie_spatiale = true;
    let mut entree = Porte::default();
    entree.id = "dephaseur-entree".into();
    entree.z = 930.;
    entree.epaisseur = 122.;
    entree.couleur = "69d1ca".into();
    let mut trou = Trou::default();
    trou.forme = "round".into();
    trou.largeur = 602.;
    trou.hauteur = 460.;
    entree.trous.push(trou);
    s.portes.push(entree);
    for i in 0..4 {
        let mut barrette = Obstacle::default();
        barrette.id = format!("demo-barrette-{i}").into();
        barrette.genre = "block".into();
        barrette.mode = "move_y".into();
        barrette.forme = "box".into();
        barrette.x = (if i % 2 != 0 { -1. } else { 1. }) * 288.;
        barrette.y = (if i < 2 { -1. } else { 1. }) * 127.;
        barrette.z = 1470. + 365. * i as f32;
        barrette.largeur = 146.;
        barrette.hauteur = 73.;
        barrette.profondeur = 130.;
        barrette.couleur = (if i % 2 != 0 { "56e5ff" } else { "b486ff" }).into();
        barrette.amplitude = 48.;
        barrette.vitesse = 1.6;
        barrette.phase = 0.5 * i as f32;
        barrette.cassable = true;
        barrette.vies = 2;
        s.obstacles.push(barrette);
    }
    let mut sortie = Porte::default();
    sortie.id = "dephaseur-sortie".into();
    sortie.z = cloison::Z;
    sortie.epaisseur = cloison::EPAISSEUR;
    sortie.couleur = "69d1ca".into();
    let mut trou = Trou::default();
    trou.forme = "rect".into();
    trou.largeur = cloison::LARGEUR;
    trou.hauteur = cloison::HAUTEUR;
    sortie.trous.push(trou);
    s.portes.push(sortie);
    cloison::ajouter(&mut s);
    s
}

/// Instantané d'état, pour vérifier la continuité bit à bit à la prise en main.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Instantane {
    pub tick: i64,
    pub stage: i32,
    pub score: i32,
    pub vies: i32,
    pub travel: f64,
    pub speed: f32,
    pub stuck: bool,
    pub paddle: [f64; 2],
    pub ball: [f64; 2],
    pub ball_vel: [f64; 2],
    pub ball_depth: f64,
    pub ball_depth_vel: f64,
    pub extra_balls: i32,
}
impl Instantane {
    pub fn lire(e: &Etat) -> Self {
        Self {
            tick: e.tick,
            stage: e.stage,
            score: e.score,
            vies: e.lives,
            travel: e.travel,
            speed: e.speed,
            stuck: e.ball_stuck,
            paddle: e.paddle,
            ball: e.ball,
            ball_vel: e.ball_velocity,
            ball_depth: f64::from(e.ball_depth),
            ball_depth_vel: f64::from(e.ball_depth_velocity),
            extra_balls: e.extras.nombre,
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn curseur_inverse_de_la_souris() {
        assert_eq!(curseur_depuis_raquette([-1., 1.], 640., 480.), (0., 0.));
        assert_eq!(curseur_depuis_raquette([1., -1.], 640., 480.), (640., 480.));
        assert_eq!(curseur_depuis_raquette([2., -2.], 640., 480.), (640., 480.));
    }
    #[test]
    fn cloison_de_la_demo() {
        let s = secteur_cloison();
        assert_eq!((s.longueur, s.theme.baie_spatiale, s.theme.atelier_musical), (SPAN_CLOISON, true, 3));
        assert_eq!((s.portes.len(), s.obstacles.len(), s.bonus.len()), (2, 13, 2));
        assert_eq!(cloison::dependance(&s, 0), 8);
        assert!(cloison::presente(&s));
    }
    #[test]
    fn constantes() {
        assert_eq!((GRAINE, PAS_TOTAL, SECONDES), (0x47731, 10_800, 90));
    }
}
