//! Veines de cristal fractales (`PrismeFractal.hpp`).
use super::{Camera, FER, Pose, Pt, Sommet, pt, sommet};
use crate::nombres::{borner, max_std, sinus_cosinus};
use ferro_rendu::V4;
use std::f32::consts::PI;

pub const PROFONDEUR: u8 = 3;
/// Nombre de veines affichées au plus.
pub const LIMITE: i32 = 8;

fn axe(a: Pt) -> Pt {
    a * (1. / max_std(0.0001, a.norme()))
}
/// Reste du bon côté de la paroi.
fn enveloppe(a: Pt) -> Pt {
    Pt {
        x: borner(a.x, 0., 0.99),
        ..a
    }
}
fn triangle(m: &mut Vec<Sommet>, [a, b, c]: [Pt; 3], rang: f32) {
    let n = axe((b - a).croix(c - a));
    m.extend([a, b, c].map(|p| sommet(p, rang, n, 1.)));
}
fn arbre(m: &mut Vec<Sommet>, p: Pt, direction: Pt, rang: u8, echelle: f32) {
    let d = axe(direction);
    let a = axe(d.croix(pt(0., 0., 1.)));
    let b = axe(d.croix(a));
    const N: usize = 5;
    let (mut pied, mut anneau) = ([Pt::default(); N], [Pt::default(); N]);
    let milieu = p + d * (echelle * 0.59);
    let pointe = enveloppe(p + d * echelle);
    for i in 0..N {
        let (s, c) = sinus_cosinus(i as f32 * 2. * PI / N as f32);
        let r = a * c + b * s;
        pied[i] = enveloppe(p + r * (echelle * 0.17));
        anneau[i] = enveloppe(milieu + r * (echelle * 0.22));
    }
    let w = f32::from(rang);
    for i in 0..N {
        let j = (i + 1) % N;
        triangle(m, [pied[i], pied[j], anneau[j]], w);
        triangle(m, [pied[i], anneau[j], anneau[i]], w);
        triangle(m, [anneau[i], anneau[j], pointe], w);
    }
    if rang == PROFONDEUR {
        return;
    }
    // Trois directions qui restent dans la veine du parent.
    for k in [-1., 0., 1.] {
        let tige = k == 0.;
        let depart = enveloppe(p + d * (echelle * if tige { 0.79 } else { 0.52 }));
        let variation = if tige {
            b * 0.53
        } else {
            a * (0.69 * k) - b * 0.24
        };
        arbre(
            m,
            depart,
            d + variation,
            rang + 1,
            echelle * if tige { 0.48 } else { 0.54 },
        );
    }
}
pub fn maillage() -> Vec<Sommet> {
    let mut m = Vec::new();
    arbre(&mut m, Pt::default(), pt(0.80, -0.41, 0.34), 0, 0.75);
    m
}
/// Pose sur la paroi `cote` (±1) à la profondeur `z`, avec ses deux fondus.
pub fn montage(z: f32, cote: f32, hauteur: f32, vue: &Camera, dose: f32) -> Pose {
    let avant = z - vue.oeil.0[2];
    let entree = borner((avant - 300.) / 380., 0., 1.);
    let fin = 1. - borner((avant - 2700.) / 950., 0., 1.);
    let [x, y, ..] = vue.monde.0;
    Pose {
        centre: V4([cote * x, hauteur * y, z, FER]),
        taille: V4([0.205 * x, 0.80 * y, 355., 0.]),
        angles: V4([0., if cote > 0. { 180. } else { 0. }, 0., 0.]),
        teinte: V4([0.48, 1., 0.72, 0.91 * dose * entree * entree * fin * fin]),
        matiere: V4([cote, 0., 0., -32.]),
        ..Default::default()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn budget_et_fondu() {
        // Aucun sommet n'atteint la borne haute de l'enveloppe.
        assert!(maillage().iter().all(|s| s.p.0[0] < 0.9));
        // Quarante branches de quinze triangles.
        assert_eq!(maillage().len(), 40 * 15 * 3);
        assert!(maillage().len() / 3 * LIMITE as usize <= 4800);
        let vue = Camera {
            monde: V4([462., 260., 0., 0.]),
            ..Default::default()
        };
        assert_eq!(montage(1200., 1., 0.2, &vue, 0.).teinte.0[3], 0.);
        assert_eq!(montage(1200., 1., 0.2, &vue, 1.).teinte.0[3], 0.91);
    }
}
