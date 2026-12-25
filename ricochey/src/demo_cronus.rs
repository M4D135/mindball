//! Démo pilotée d'environ 90 secondes (`DemoCronus.hpp`), partagée Mac et
//! Windows : même simulation, même générateur Infini et même cloison.
//!
//! Preuve : `controles/comparer-fin-rico-demo90.sh`.
use crate::cloison;
use crate::nombres::borner;
use crate::simulation::Etat;
use crate::types::{Obstacle, Porte, Section, Theme, Trou};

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
    let mut s = Section {
        nom: "DERIVE / CLOISON ORBITALE".into(),
        longueur: SPAN_CLOISON,
        theme: Theme {
            teinte: 0.79,
            saturation: 0.68,
            valeur: 0.46,
            mur: "riveted_steel".into(),
            sol: "checker_grid".into(),
            lumiere: "normal".into(),
            atelier_musical: 3,
            baie_spatiale: true,
            ..Theme::default()
        },
        ..Section::default()
    };
    let entree = Porte {
        id: "dephaseur-entree".into(),
        z: 930.,
        epaisseur: 122.,
        couleur: "69d1ca".into(),
        trous: vec![Trou {
            forme: "round".into(),
            largeur: 602.,
            hauteur: 460.,
            ..Trou::default()
        }],
        ..Porte::default()
    };
    s.portes.push(entree);
    for i in 0..4 {
        s.obstacles.push(Obstacle {
            id: format!("demo-barrette-{i}").into(),
            genre: "block".into(),
            mode: "move_y".into(),
            forme: "box".into(),
            x: (if i % 2 != 0 { -1. } else { 1. }) * 288.,
            y: (if i < 2 { -1. } else { 1. }) * 127.,
            z: 1470. + 365. * i as f32,
            largeur: 146.,
            hauteur: 73.,
            profondeur: 130.,
            couleur: (if i % 2 != 0 { "56e5ff" } else { "b486ff" }).into(),
            amplitude: 48.,
            vitesse: 1.6,
            phase: 0.5 * i as f32,
            cassable: true,
            vies: 2,
            ..Obstacle::default()
        });
    }
    let sortie = Porte {
        id: "dephaseur-sortie".into(),
        z: cloison::Z,
        epaisseur: cloison::EPAISSEUR,
        couleur: "69d1ca".into(),
        trous: vec![Trou {
            forme: "rect".into(),
            largeur: cloison::LARGEUR,
            hauteur: cloison::HAUTEUR,
            ..Trou::default()
        }],
        ..Porte::default()
    };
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
        assert_eq!(
            (s.longueur, s.theme.baie_spatiale, s.theme.atelier_musical),
            (SPAN_CLOISON, true, 3)
        );
        assert_eq!(
            (s.portes.len(), s.obstacles.len(), s.bonus.len()),
            (2, 13, 2)
        );
        assert_eq!(cloison::dependance(&s, 0), 8);
        assert!(cloison::presente(&s));
    }
    #[test]
    fn constantes() {
        assert_eq!((GRAINE, PAS_TOTAL, SECONDES), (0x47731, 10_800, 90));
    }
}
