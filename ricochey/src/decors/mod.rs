//! Maillages et décors calculés.
//!
//! Chaque maillage est une liste de triangles au format des deux moteurs. Les
//! canaux `w` portent la matière, la nervure ou l'abscisse lues par les
//! nuanceurs. L'ordre des triangles et celui des tirages font partie du
//! résultat. Preuve : `controles/comparer-maillages.sh`.
//!
//! Le sinus et le cosinus d'un même angle passent par
//! [`crate::nombres::sinus_cosinus`], comme dans le binaire d'origine.
use ferro_rendu::V4;
use std::ops::{Add, Mul, Sub};

pub mod arcade;
pub mod atelier;
pub mod baie_spatiale;
pub mod bonus;
pub mod cockpit;
pub mod galerie;
pub mod navette;
pub mod prisme;
pub mod relief;
pub mod relief_porte;
pub mod relief_solide;
pub mod serre;
pub mod transe;
pub mod vitrail;

pub use crate::paroi::Pose;

/// Client d'origine à reproduire, là où ses deux versions diffèrent.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Plateforme {
    Mac,
    Windows,
}

/// Sommet de 32 octets des tampons de maillage : position et normale.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Sommet {
    pub p: V4,
    pub n: V4,
}
const _: () = assert!(size_of::<Sommet>() == 32);

/// Caméra de la scène, telle que la lisent les nuanceurs (80 octets).
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Camera {
    pub projection: V4,
    pub monde: V4,
    pub ambiance: V4,
    pub neon: V4,
    pub oeil: V4,
}
const _: () = assert!(size_of::<Camera>() == 80);

/// Matière `scene::Fer`.
const FER: f32 = 8.;

/// Point ou vecteur des maillages.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Pt {
    pub x: f32,
    pub y: f32,
    pub z: f32,
}
pub(crate) const fn pt(x: f32, y: f32, z: f32) -> Pt {
    Pt { x, y, z }
}
impl Add for Pt {
    type Output = Self;
    fn add(self, b: Self) -> Self {
        pt(self.x + b.x, self.y + b.y, self.z + b.z)
    }
}
impl Sub for Pt {
    type Output = Self;
    fn sub(self, b: Self) -> Self {
        pt(self.x - b.x, self.y - b.y, self.z - b.z)
    }
}
impl Mul<f32> for Pt {
    type Output = Self;
    fn mul(self, k: f32) -> Self {
        pt(self.x * k, self.y * k, self.z * k)
    }
}
impl Pt {
    fn dot(self, b: Self) -> f32 {
        self.x * b.x + self.y * b.y + self.z * b.z
    }
    fn croix(self, b: Self) -> Self {
        pt(
            self.y * b.z - self.z * b.y,
            self.z * b.x - self.x * b.z,
            self.x * b.y - self.y * b.x,
        )
    }
    fn norme(self) -> f32 {
        self.dot(self).sqrt()
    }
}

fn sommet(p: Pt, a: f32, n: Pt, b: f32) -> Sommet {
    Sommet {
        p: V4([p.x, p.y, p.z, a]),
        n: V4([n.x, n.y, n.z, b]),
    }
}
/// Quadrilatère dont `a` et `d` sont opposés.
fn bande(m: &mut Vec<Sommet>, [a, b, c, d]: [Sommet; 4]) {
    m.extend([a, b, c, c, b, d]);
}
/// Pavé de centre `p` et de dimensions `t`, code de matière dans `p.w`.
fn boite(m: &mut Vec<Sommet>, p: Pt, t: Pt, code: f32) {
    let (a, b) = ([p.x, p.y, p.z], [t.x / 2., t.y / 2., t.z / 2.]);
    for axe in 0..3 {
        let (u, v) = ((axe + 1) % 3, (axe + 2) % 3);
        for signe in [-1., 1.] {
            let coin = |i: f32, j: f32| {
                let (mut q, mut n) = (a, [0.; 3]);
                q[axe] += signe * b[axe];
                q[u] += i * b[u];
                q[v] += j * b[v];
                n[axe] = signe;
                sommet(pt(q[0], q[1], q[2]), code, pt(n[0], n[1], n[2]), 0.)
            };
            bande(
                m,
                [
                    coin(-1., -signe),
                    coin(1., -signe),
                    coin(-1., signe),
                    coin(1., signe),
                ],
            );
        }
    }
}

/// Cube unité, commun aux deux clients (`cube` de `Mac.mm` et `Maillages.hpp`).
pub fn cube() -> Vec<Sommet> {
    let mut m = Vec::with_capacity(36);
    for axe in 0..3 {
        for s in [-1., 1.] {
            for i in [0, 1, 2, 0, 2, 3] {
                let (mut p, mut n) = ([0.; 4], [0.; 4]);
                p[axe] = 0.5 * s;
                n[axe] = s;
                p[(axe + 1) % 3] = if i == 1 || i == 2 { 0.5 } else { -0.5 };
                p[(axe + 2) % 3] = if i >= 2 { 0.5 } else { -0.5 };
                m.push(Sommet { p: V4(p), n: V4(n) });
            }
        }
    }
    m
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Triangles entiers, valeurs finies et normales unitaires.
    pub(super) fn sain(m: &[Sommet]) {
        assert!(!m.is_empty() && m.len().is_multiple_of(3));
        for s in m {
            assert!(s.p.0.iter().chain(&s.n.0).all(|x| x.is_finite()));
        }
    }
    #[test]
    fn cube_unite() {
        let m = cube();
        sain(&m);
        assert_eq!(m.len(), 36);
        assert!(m.iter().all(|s| s.p.0[..3].iter().all(|x| x.abs() == 0.5)));
    }
    #[test]
    fn tous_les_maillages_sont_sains() {
        for p in [Plateforme::Mac, Plateforme::Windows] {
            sain(&serre::maillage(p, false));
            sain(&serre::maillage(p, true));
            let (nt, nz) = relief::Reglage::de(p).grille;
            sain(&relief::maillage(nt, nz));
        }
        for forme in bonus::Silhouette::TOUTES {
            sain(&bonus::maillage(forme));
        }
        for famille in [
            vitrail::Famille::Oeil,
            vitrail::Famille::Pyramide,
            vitrail::Famille::Piliers,
            vitrail::Famille::Frequence,
        ] {
            sain(&vitrail::maillage(famille));
        }
        for m in [
            cockpit::maillage(),
            prisme::maillage(),
            transe::maillage(false),
            transe::maillage(true),
        ] {
            sain(&m);
        }
        for m in [
            galerie::meduse(),
            arcade::vitrine(),
            atelier::masselotte(false),
            atelier::bobine(false),
            atelier::bobine(true),
        ] {
            sain(&m);
        }
        navette::maillage().iter().for_each(|m| sain(m));
    }
}
