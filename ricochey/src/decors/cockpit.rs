//! Ferrures du poste de pilotage (`CockpitMetal.hpp`).
use super::{Camera, Pose, Pt, Sommet, pt, sommet};
use crate::nombres::{borner, max_std, sinus_cosinus};
use ferro_rendu::V4;
use std::f32::consts::PI;

/// Matière lue par les nuanceurs.
pub const SURFACE: i32 = 15;

fn normaliser(p: Pt) -> Pt {
    let d = p.norme();
    if d > 0.0001 {
        pt(p.x / d, p.y / d, p.z / d)
    } else {
        pt(0., 0., -1.)
    }
}

/// Une des deux pièces. Les côtes sont des tangentes, multipliées par la
/// profondeur : le cadre garde la même marge aux deux formats d'écran.
struct Piece {
    m: Vec<Sommet>,
    sens: f32,
}
type Octogone = [Pt; 8];
impl Piece {
    fn point(&self, u: f32, v: f32, z: f32) -> Pt {
        pt(self.sens * u * z, v * z, z)
    }
    fn tri(&mut self, a: Pt, mut b: Pt, mut c: Pt, matiere: f32, rugosite: f32) {
        if self.sens < 0. {
            std::mem::swap(&mut b, &mut c);
        }
        let n = normaliser((b - a).croix(c - a));
        self.m
            .extend([a, b, c].map(|p| sommet(p, matiere, n, rugosite)));
    }
    fn quad(&mut self, [a, b, c, d]: [Pt; 4], matiere: f32, rugosite: f32) {
        self.tri(a, b, c, matiere, rugosite);
        self.tri(a, c, d, matiere, rugosite);
    }
    /// Profil chanfreiné, fuyant vers la charnière haute.
    fn forme(
        &self,
        [u0, u1]: [f32; 2],
        [v0, v1]: [f32; 2],
        biais: f32,
        coupe: f32,
        z: f32,
    ) -> Octogone {
        [
            (u0 + coupe, v0),
            (u1 - coupe, v0),
            (u1, v0 + coupe),
            (u1, v1 - coupe),
            (u1 - coupe, v1),
            (u0 + coupe, v1),
            (u0, v1 - coupe),
            (u0, v0 + coupe),
        ]
        .map(|(u, v)| self.point(u + biais * (v1 - v), v, z))
    }
    fn peau(&mut self, a: &Octogone, b: &Octogone, matiere: f32, rugosite: f32) {
        for i in 0..8 {
            let j = (i + 1) % 8;
            self.quad([a[i], b[i], b[j], a[j]], matiere, rugosite);
        }
    }
    fn opercule(&mut self, a: &Octogone, matiere: f32, rugosite: f32) {
        for i in 1..7 {
            self.tri(a[0], a[i + 1], a[i], matiere, rugosite);
        }
    }
    /// Vis encastrée : chanfrein, tête et fente.
    fn vis(&mut self, u: f32, v: f32, r: f32) {
        const N: u8 = 14;
        let matiere = if self.sens > 0. { 2. } else { 1. };
        for i in 0..N {
            let anneau = |i: u8, facteur: f32, z: f32| {
                let (s, c) = sinus_cosinus(2. * PI * f32::from(i) / f32::from(N));
                self.point(u + r * facteur * c, v + 1.4 * r * facteur * s, z)
            };
            let bords = [
                anneau(i, 1., 169.2),
                anneau(i, 0.79, 164.5),
                anneau(i + 1, 0.79, 164.5),
                anneau(i + 1, 1., 169.2),
            ];
            self.quad(bords, matiere, 0.32);
            self.tri(self.point(u, v, 164.5), bords[2], bords[1], matiere, 0.41);
        }
        let fente = [
            self.point(u - r * 0.54, v - r * 0.31, 164.30),
            self.point(u - r * 0.57, v - r * 0.12, 164.30),
            self.point(u + r * 0.50, v + r * 0.30, 164.30),
            self.point(u + r * 0.53, v + r * 0.11, 164.30),
        ];
        self.quad(fente, 3., 0.78);
    }
}

pub fn maillage() -> Vec<Sommet> {
    let mut m = Vec::with_capacity(1152);
    for sens in [-1., 1.] {
        let mut o = Piece { m, sens };
        let dos = o.forme([0.759, 1.067], [0.183, 0.851], 0.124, 0.033, 251.);
        let ceinture = o.forme([0.766, 1.064], [0.214, 0.837], 0.121, 0.029, 187.);
        let tranche = o.forme([0.781, 1.045], [0.237, 0.816], 0.121, 0.025, 180.);
        let insert = o.forme([0.793, 1.036], [0.254, 0.798], 0.121, 0.021, 179.);
        o.peau(&dos, &ceinture, 0., 0.53);
        o.peau(&ceinture, &tranche, 1., 0.29);
        o.peau(&tranche, &insert, 3., 0.75);
        o.opercule(&insert, 0., 0.42);
        // Pont étroit en aluminium clair, pris dans l'épaisseur.
        let appui = o.forme([0.804, 0.970], [0.335, 0.650], 0.079, 0.020, 175.);
        let face = o.forme([0.818, 0.956], [0.351, 0.635], 0.079, 0.015, 169.);
        o.peau(&appui, &face, 1., 0.36);
        o.opercule(&face, 1., 0.49);
        o.vis(0.858, 0.407, 0.0157);
        o.vis(0.841, 0.568, 0.0157);
        // Fentes de service.
        for i in 0..3u8 {
            let v = 0.478 + f32::from(i) * 0.0148;
            let fente = [
                (0.842, v),
                (0.917, v - 0.008),
                (0.917, v - 0.013),
                (0.842, v - 0.005),
            ];
            o.quad(fente.map(|(u, v)| o.point(u, v, 168.8)), 3., 0.77);
        }
        m = o.m;
    }
    m
}

/// Pose devant l'œil. Le déport de la caméra donne un léger parallaxe, nul en
/// Confort.
pub fn montage(vue: &Camera, confort: bool) -> Pose {
    let ([large, haut, focale, _], monde, oeil) = (vue.projection.0, vue.monde.0, vue.oeil.0);
    let aspect = large / max_std(1., haut);
    let y = monde[1] / max_std(1., focale);
    let x = y * aspect;
    let decalage = |oeil: f32, echelle: f32| {
        if confort {
            0.
        } else {
            borner(oeil * 0.032, -3.65 * echelle, 3.65 * echelle)
        }
    };
    let elargi = if aspect < 1. { 1.047 } else { 1. };
    Pose {
        centre: V4([
            oeil[0] - decalage(oeil[0], x),
            oeil[1] - decalage(oeil[1], y),
            oeil[2],
            SURFACE as f32,
        ]),
        taille: V4([x * elargi, y, 1., 0.]),
        teinte: V4([1.; 4]),
        ..Default::default()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn centre_en_confort() {
        let vue = Camera {
            projection: V4([1100., 690., 512., 0.]),
            monde: V4([420., 260., 0., 0.]),
            oeil: V4([255., -196., 12200., 0.]),
            ..Default::default()
        };
        assert_eq!(montage(&vue, true).centre, V4([255., -196., 12200., 15.]));
        assert_ne!(montage(&vue, false).centre.0[0], 255.);
        assert!(maillage().len() <= 1152);
    }
}
