//! Galeries vitrées, bassin, atelier et arcade (`GalerieVitree.hpp`), client
//! Mac seulement. Le décor n'est pas montré en jeu dans C1, seuls les thèmes
//! sont posés.
use super::{Pt, Sommet, bande, pt, sommet};
use crate::nombres::{borner, sinus_cosinus};
use std::f32::consts::TAU;

/// Quelles sections d'Infini portent quel thème.
pub const fn est_bassin(index: u64, graine: u64) -> bool {
    index >= 8 && index % 11 == 8 + graine % 3
}
pub const fn est_atelier(index: u64, graine: u64) -> bool {
    index >= 13 && index % 11 == 2 + (graine / 3) % 2
}
pub const fn est_fantome(index: u64, graine: u64) -> bool {
    index >= 16 && index % 11 == 5 + (graine / 6) % 2
}

/// Profondeur de la niche derrière la vitre.
pub const RETRAIT: f32 = 465.;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Element {
    Vitres,
    Fond,
    Traverse,
    Lisere,
    Meduse,
    Bobine,
    Masselotte,
    BorneFantome,
}
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Objet {
    pub element: Element,
    pub centre: Pt,
    pub taille: Pt,
    pub nuance: f32,
}
pub const fn hachage(mut x: u32) -> u32 {
    x ^= x >> 16;
    x = x.wrapping_mul(0x7feb_352d);
    x ^= x >> 15;
    x = x.wrapping_mul(0x846c_a68b);
    x ^ (x >> 16)
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Theme {
    Bassin,
    Atelier,
    Arcade,
}
/// Section à garnir : demi-dimensions du couloir, début, longueur, et les
/// deux bornes de ce qui se voit.
#[derive(Clone, Copy, Debug)]
pub struct Cellule {
    pub theme: Theme,
    pub w: f32,
    pub h: f32,
    pub base: f32,
    pub span: f32,
    pub proche: f32,
    pub loin: f32,
    pub graine: u32,
}
impl Cellule {
    /// Appelle `ajouter` pour chaque élément visible, du mur gauche au droit.
    pub fn garnir(&self, mut ajouter: impl FnMut(Objet)) {
        use Element::*;
        let &Self {
            theme,
            w,
            h,
            base,
            span,
            proche,
            loin,
            graine,
        } = self;
        let mut place = |element, centre: Pt, taille: Pt, nuance| {
            if centre.z + taille.z * 0.5 >= proche && centre.z - taille.z * 0.5 <= loin {
                ajouter(Objet {
                    element,
                    centre,
                    taille,
                    nuance,
                });
            }
        };
        for s in [-1., 1.] {
            let x = |d: f32| s * (w + d);
            let milieu = base + span * 0.5;
            place(
                Vitres,
                pt(x(3.), 0., milieu),
                pt(2., 2. * h - 12., span),
                0.,
            );
            place(
                Fond,
                pt(x(RETRAIT + 1.), 0., milieu),
                pt(5., 2. * h, span),
                0.,
            );
            place(
                Fond,
                pt(x(RETRAIT * 0.5), h + 1., milieu),
                pt(RETRAIT, 4., span),
                0.6,
            );
            place(
                Fond,
                pt(x(RETRAIT * 0.5), -h - 1., milieu),
                pt(RETRAIT, 4., span),
                1.,
            );
            for bout in [base + 4., base + span - 4.] {
                place(
                    Traverse,
                    pt(x(RETRAIT * 0.5), 0., bout),
                    pt(RETRAIT, 2. * h, 8.),
                    0.,
                );
            }
            for dessus in [-1., 1.] {
                place(
                    Traverse,
                    pt(x(14.), dessus * (h - 5.), milieu),
                    pt(22., 11., span),
                    0.,
                );
                let bas = if dessus == 1. { 1. } else { 0. };
                place(
                    Lisere,
                    pt(x(27.), dessus * (h - 11.), milieu),
                    pt(2.5, 3.8, span),
                    bas,
                );
            }
            let tirage = |i: i32| {
                let cote = if s < 0. { 1721 } else { 9919 };
                hachage(
                    graine
                        .wrapping_add((i as u32).wrapping_mul(1597))
                        .wrapping_add(cote),
                )
            };
            let nombre = |pas: f32, min, max| borner((span / pas) as i32, min, max);
            match theme {
                Theme::Arcade => {
                    let n = nombre(1760., 3, 6);
                    for i in 0..n {
                        let f = (tirage(i) & 255) as f32 / 255.;
                        let z = base + (i as f32 + 0.39 + 0.205 * f) * (span / n as f32);
                        if z - 240. > proche + 4470. {
                            continue;
                        }
                        let k = 0.87 + 0.18 * f;
                        let hauteur = h * 1.52 * k;
                        let centre = pt(x(194. + 55. * f), h - hauteur * 0.485 - 2., z);
                        place(BorneFantome, centre, pt(279. * k, hauteur, 361. * k), f);
                    }
                }
                Theme::Atelier => {
                    let n = nombre(1600., 3, 8);
                    for i in 0..n {
                        let f = (tirage(i) & 255) as f32 / 255.;
                        let z = base + (i as f32 + 0.39 + 0.18 * f) * (span / n as f32);
                        if z - 240. > proche + 4700. {
                            continue;
                        }
                        let k = 0.84 + 0.22 * f;
                        let centre = pt(x(171. + 73. * f), h * 0.025, z);
                        for element in [Bobine, Masselotte] {
                            place(element, centre, pt(293. * k, 400. * k, 464. * k), f);
                        }
                    }
                }
                Theme::Bassin => {
                    let n = nombre(1050., 4, 12);
                    let intervalle = span / n as f32;
                    for i in 0..n {
                        let v = tirage(i);
                        let p = ((v >> 8) & 255) as f32 / 255.;
                        let z = base + (i as f32 + 0.36 + 0.27 * p) * intervalle;
                        if z - 240. > proche + 5850. {
                            continue;
                        }
                        let taille = 0.75 + (v & 31) as f32 / 70.;
                        let y = (((v >> 20) & 255) as f32 / 255. - 0.5) * h * 0.88;
                        let t = pt(139. * taille, 202. * taille, 139. * taille);
                        place(Meduse, pt(x(108. + 248. * p), y, z), t, p);
                        if i % 3 == 1 && z - 240. < proche + 3600. {
                            let centre = pt(x(231. + 142. * (1. - p)), y + h * 0.16, z + 244.);
                            let t = pt(76. * taille, 108. * taille, 76. * taille);
                            place(Meduse, centre, t, 1. - p);
                        }
                    }
                }
            }
        }
    }
}

/// Méduse : une cloche de cinq anneaux et huit filaments à trois pans.
pub fn meduse() -> Vec<Sommet> {
    const N: u8 = 20;
    const R: [f32; 5] = [0.035, 0.25, 0.40, 0.48, 0.456];
    const Y: [f32; 5] = [-0.43, -0.41, -0.32, -0.15, -0.077];
    let mut m = Vec::new();
    let cloche = |i: usize, j: u8| {
        let a = TAU * f32::from(j) / f32::from(N);
        let rang = i as f32;
        let lobe = 1. + 0.038 * (a * 8.).cos() * rang * 0.25;
        let (v, u) = sinus_cosinus(a);
        let f = rang * 0.25;
        sommet(
            pt(u * R[i] * lobe, Y[i], v * R[i] * lobe),
            0.,
            pt(u * f, -1. + 0.88 * f, v * f),
            f32::from(j) / f32::from(N),
        )
    };
    for j in 0..N {
        for i in 0..4 {
            bande(
                &mut m,
                [
                    cloche(i, j),
                    cloche(i + 1, j),
                    cloche(i, j + 1),
                    cloche(i + 1, j + 1),
                ],
            );
        }
    }
    for j in 0..N {
        let pole = sommet(pt(0., -0.431, 0.), 0., pt(0., -1., 0.), 0.);
        m.extend([pole, cloche(0, j), cloche(0, j + 1)]);
    }
    for k in 0..8u8 {
        let k = f32::from(k);
        let (v, u) = sinus_cosinus(TAU * (k + 0.28) / 8.);
        let point = |i: u8, j: u8| {
            let t = f32::from(i) / 7.;
            let (sin, cos) = sinus_cosinus(TAU * f32::from(j) / 3.);
            let off = 0.023 * (1. - t * 0.84);
            let r = 0.275 + 0.067 * (t * 5. + k).sin();
            let p = pt(
                u * r + cos * off,
                -0.11 + t * (0.49 + 0.09 * k.sin()),
                v * r + (t * 6. + k).sin() * 0.052 + sin * off,
            );
            sommet(p, 1., pt(cos, 0.05, sin), t)
        };
        for i in 0..7 {
            for j in 0..3 {
                bande(
                    &mut m,
                    [
                        point(i, j),
                        point(i + 1, j),
                        point(i, j + 1),
                        point(i + 1, j + 1),
                    ],
                );
            }
        }
    }
    m
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn themes_exclusifs() {
        for index in 0..2000 {
            for graine in 0..18 {
                let n = [est_bassin, est_atelier, est_fantome]
                    .iter()
                    .filter(|f| f(index, graine))
                    .count();
                assert!(n <= 1);
            }
        }
    }
    #[test]
    fn rien_dans_le_couloir() {
        for theme in [Theme::Bassin, Theme::Atelier, Theme::Arcade] {
            let c = Cellule {
                theme,
                w: 462.,
                h: 260.,
                base: 0.,
                span: 14400.,
                proche: 0.,
                loin: 11998.,
                graine: 54,
            };
            let mut n = 0;
            c.garnir(|o| {
                n += 1;
                assert!(o.centre.x.abs() - o.taille.x * 0.5 >= 462.);
            });
            assert!(n > 20);
        }
    }
}
