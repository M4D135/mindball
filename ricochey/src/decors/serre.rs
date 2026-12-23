//! Serre hydroponique (`Serre.hpp`) : végétaux triangulés et cellule de décor.
//! L'arbre diffère entre les deux clients, le reste est commun.
use super::{Plateforme, Pt, Sommet, pt, sommet};
use crate::nombres::{borner, hypot3, max_std, sinus_cosinus};
use std::f32::consts::PI;

/// Angle d'or, tel qu'écrit dans l'original.
const OR: f32 = 2.399_963_2;
/// Recul des murs quand la serre est affichée.
pub const RETRAIT: f32 = 248.;

fn unitaire(a: Pt) -> Pt {
    a * (1. / max_std(0.000001, hypot3(a.x, a.y, a.z)))
}
/// Direction horizontale d'angle `a`.
fn cap(a: f32) -> Pt {
    let (s, c) = sinus_cosinus(a);
    pt(c, 0., s)
}
struct Alea(u32);
impl Alea {
    fn tirer(&mut self, a: f32, b: f32) -> f32 {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 17;
        self.0 ^= self.0 << 5;
        a + (b - a) * (self.0 & 65535) as f32 / 65535.
    }
}

/// `p.w` vaut 0 pour le bois et 1 pour les feuilles ; `n.w` porte la teinte
/// et la nervure.
struct Plante {
    m: Vec<Sommet>,
    r: Alea,
}
impl Plante {
    fn triangle(&mut self, points: [Pt; 3], sorte: f32, teinte: f32, nervures: [f32; 3]) {
        let [a, b, c] = points;
        let n = unitaire((b - a).croix(c - a));
        for (p, nervure) in points.into_iter().zip(nervures) {
            self.m.push(sommet(p, sorte, n, teinte + nervure));
        }
    }
    fn branche(&mut self, a: Pt, b: Pt, gros: f32, fin: f32) {
        const FACES: u8 = 5;
        let axe = unitaire(b - a);
        let appui = if axe.y.abs() > 0.82 {
            pt(1., 0., 0.)
        } else {
            pt(0., 1., 0.)
        };
        let u = unitaire(axe.croix(appui));
        let v = axe.croix(u);
        let tourner = |j: u8| {
            let (s, c) = sinus_cosinus(2. * PI * f32::from(j) / f32::from(FACES));
            u * c + v * s
        };
        for i in 0..FACES {
            let (s, t) = (tourner(i), tourner(i + 1));
            self.triangle([a + s * gros, b + s * fin, a + t * gros], 0., 0.32, [0.; 3]);
            self.triangle([a + t * gros, b + s * fin, b + t * fin], 0., 0.32, [0.; 3]);
        }
    }
    fn feuille(&mut self, a: Pt, axe: Pt, [l, w]: [f32; 2], roulis: f32, vert: f32) {
        let axe = unitaire(axe);
        let appui = if axe.y.abs() > 0.88 {
            pt(1., 0., 0.)
        } else {
            pt(0., 1., 0.)
        };
        let u = unitaire(axe.croix(appui));
        let v = axe.croix(u);
        let (s, c) = sinus_cosinus(roulis);
        let cote = u * c + v * s;
        let normale = cote.croix(axe);
        let bout = a + axe * l + normale * (l * 0.11);
        let milieu = a + axe * (l * 0.53) + normale * (w * 0.36);
        let gauche = a + axe * (l * 0.39) - cote * (w * 0.50);
        let droite = a + axe * (l * 0.39) + cote * (w * 0.50);
        self.triangle([a, gauche, milieu], 1., vert, [0.13, 0., 0.26]);
        self.triangle([a, milieu, droite], 1., vert, [0.13, 0.26, 0.]);
        self.triangle([milieu, gauche, bout], 1., vert, [0.26, 0., 0.11]);
        self.triangle([milieu, bout, droite], 1., vert, [0.26, 0.11, 0.]);
    }
    fn fougere(&mut self) {
        let pied = pt(0., 0.50, 0.);
        for i in 0..9u8 {
            let horizon = cap(2. * PI * (f32::from(i) + 0.33) / 9.);
            let mut avant = pied;
            for j in 1..=6u8 {
                let t = f32::from(j) / 6.;
                let p = pied + horizon * (0.36 * t) + pt(0., -0.55 * t + 0.20 * t * t, 0.);
                self.branche(avant, p, 0.014 * (1. - t * 0.78), 0.0042);
                let cote = pt(-horizon.z, 0., horizon.x);
                for s in [-1., 1.] {
                    let axe = horizon * 0.48 + cote * (0.79 * s) + pt(0., 0.22, 0.);
                    let (roulis, vert) = (self.r.tirer(-0.8, 0.8), self.r.tirer(0.45, 0.73));
                    self.feuille(p, axe, [0.149 - 0.095 * t, 0.066 - 0.031 * t], roulis, vert);
                }
                avant = p;
            }
        }
    }

    fn arbre_windows(&mut self) {
        let (pied, moyen, cime) = (
            pt(0., 0.50, 0.),
            pt(-0.04, 0.16, 0.028),
            pt(0.06, -0.21, -0.025),
        );
        self.branche(pied, moyen, 0.076, 0.046);
        self.branche(moyen, cime, 0.046, 0.024);
        for i in 0..11u8 {
            let x = f32::from(i);
            let a = x * OR + self.r.tirer(-0.22, 0.22);
            let h = 0.24 - x * 0.050;
            let b = pt(self.r.tirer(-0.04, 0.06), h, self.r.tirer(-0.031, 0.033));
            let rayon = cap(a);
            let portee = if i > 7 { 0.225 } else { 0.33 } * self.r.tirer(0.83, 1.10);
            let noeud = b + rayon * portee + pt(0., -self.r.tirer(0.080, 0.14), 0.);
            let coude = b + (noeud - b) * 0.54 + pt(0., 0.027, 0.);
            self.branche(b, coude, 0.027 - x * 0.0017, 0.016 - x * 0.0009);
            self.branche(coude, noeud, 0.016 - x * 0.0009, 0.006);
            for j in 0..10u8 {
                let d = cap(a + f32::from(j) * OR + self.r.tirer(-0.46, 0.46));
                let axe = pt(d.x, self.r.tirer(-0.75, 0.45), d.z);
                let ecart = pt(
                    self.r.tirer(-0.065, 0.065),
                    self.r.tirer(-0.088, 0.061),
                    self.r.tirer(-0.065, 0.065),
                );
                let attache = noeud + ecart - rayon * self.r.tirer(0., 0.098);
                let taille = [self.r.tirer(0.16, 0.24), self.r.tirer(0.084, 0.144)];
                let (roulis, vert) = (self.r.tirer(-1.3, 1.2), self.r.tirer(0.33, 0.78));
                self.feuille(attache, axe, taille, roulis, vert);
            }
        }
    }

    /// Fût ou rameau au contour irrégulier, le long de `points`.
    fn tube<const N: usize>(&mut self, points: [Pt; N], rayons: [f32; N], faces: u8, ton: f32) {
        let monter = |i: usize, j: u8| {
            let t = unitaire(points[(i + 1).min(N - 1)] - points[i.saturating_sub(1)]);
            let u = unitaire(t.croix(pt(0., 0., 1.)));
            let v = t.croix(u);
            let a = 2. * PI * f32::from(j) / f32::from(faces);
            let (s, c) = sinus_cosinus(a);
            let n = u * c + v * s;
            let forme =
                1. + 0.11 * (3. * a + 0.40 * ton).sin() + 0.08 * (a + 0.49 * i as f32).cos();
            sommet(
                points[i] + n * (rayons[i] * forme),
                0.,
                n,
                0.22 + 0.11 * ton + 0.12 * forme,
            )
        };
        for k in 1..N {
            for j in 0..faces {
                let (a, b) = (monter(k - 1, j), monter(k, j));
                let (c, d) = (monter(k, j + 1), monter(k - 1, j + 1));
                self.m.extend([a, d, b, d, c, b]);
            }
        }
    }
    fn limbe(&mut self, p: Pt, dir: Pt, [longueur, largeur]: [f32; 2], ton: f32) {
        let u = unitaire(dir.croix(pt(0., 1., 0.)));
        let n = unitaire(dir.croix(u));
        let v = unitaire(n + u * self.r.tirer(-0.8, 0.8));
        let u = unitaire(v.croix(dir));
        let contour = [
            p,
            p + dir * (longueur * 0.33) + u * (largeur * 0.46),
            p + dir * (longueur * 0.67) + u * (largeur * 0.36),
            p + dir * longueur + v * (longueur * 0.05),
            p + dir * (longueur * 0.67) - u * (largeur * 0.36),
            p + dir * (longueur * 0.33) - u * (largeur * 0.46),
        ];
        let coeur = p + dir * (longueur * 0.47) + v * (largeur * 0.22);
        for j in 0..contour.len() {
            let suivant = contour[(j + 1) % contour.len()];
            self.triangle([coeur, contour[j], suivant], 1., ton, [0.19, 0.025, 0.025]);
        }
    }
    fn arbre_mac(&mut self) {
        // Charpente courbe et bouquets disjoints.
        let axe = [
            pt(0., 0.50, 0.),
            pt(-0.048, 0.39, 0.007),
            pt(-0.070, 0.19, 0.032),
            pt(-0.041, -0.027, 0.011),
            pt(0.013, -0.24, -0.033),
            pt(0.070, -0.426, -0.042),
        ];
        self.tube(axe, [0.084, 0.063, 0.052, 0.041, 0.029, 0.007], 9, 0.44);
        // Contreforts qui raccordent le fût au terreau.
        for i in 0..4u8 {
            let dir = cap(f32::from(i * 2) * PI / 4. + 0.37);
            let racine = [
                axe[1] + pt(0., 0.033, 0.),
                dir * 0.083 + pt(0., 0.456, 0.),
                dir * 0.142 + pt(0., 0.50, 0.),
            ];
            self.tube(racine, [0.025, 0.033, 0.006], 5, 0.32);
        }
        for j in 0..9u8 {
            let x = f32::from(j);
            let a = x * OR + self.r.tirer(-0.25, 0.25);
            let radial = cap(a);
            let lateral = pt(-radial.z, 0., radial.x);
            let origine = axe[1 + usize::from(j / 2)] + pt(0., 0.046 * f32::from(j % 2) - 0.08, 0.);
            let longueur = (0.39 - 0.028 * x) * self.r.tirer(0.74, 1.10);
            let coude = origine + radial * (longueur * 0.58) + pt(0., -0.076, 0.) + lateral * 0.029;
            let bout = origine + radial * longueur + pt(0., -self.r.tirer(0.115, 0.174), 0.);
            let ton = self.r.tirer(0.25, 0.65);
            self.tube(
                [origine, coude, bout],
                [0.033 - 0.0026 * x, 0.017 - 0.001 * x, 0.0038],
                6,
                ton,
            );
            for i in 0..3u8 {
                let signe = if i == 1 { -1. } else { 1. };
                let base = if i == 2 {
                    bout
                } else {
                    coude + (bout - coude) * (0.13 + 0.34 * f32::from(i))
                };
                let fourche = base
                    + radial * self.r.tirer(0.027, 0.059)
                    + lateral * (signe * self.r.tirer(0.055, 0.135))
                    + pt(0., -self.r.tirer(0.065, 0.132), 0.);
                self.tube([base, fourche], [0.0095, 0.002], 4, 0.24);
                let pigment = self.r.tirer(0.25, 0.62) + 0.016 * x;
                for _ in 0..if i == 2 { 12 } else { 8 } {
                    let d = cap(self.r.tirer(-2.87, 2.87) + a);
                    let direction = unitaire(pt(d.x, self.r.tirer(-0.59, 0.27), d.z));
                    let attache = base
                        + (fourche - base) * self.r.tirer(0.29, 1.12)
                        + lateral * self.r.tirer(-0.047, 0.045)
                        + pt(0., self.r.tirer(-0.035, 0.045), 0.);
                    let taille = [self.r.tirer(0.096, 0.165), self.r.tirer(0.048, 0.094)];
                    let ton = pigment + self.r.tirer(-0.11, 0.12);
                    self.limbe(attache, direction, taille, ton);
                }
            }
        }
        // Couronne haute : trois petits bouquets décalés.
        for i in 0..3u8 {
            let x = f32::from(i);
            let a = f32::from(i * 2) * PI / 3. + 0.26;
            let (s, c) = sinus_cosinus(a);
            let base = axe[4] + pt(0., -0.045, 0.004);
            let bout = axe[5] + pt(0.129 * c, 0.007 * x, 0.12 * s);
            self.tube([base, bout], [0.009, 0.0018], 4, 0.4);
            for j in 0..12u8 {
                let d = cap(a + f32::from(j) * OR);
                let p = base
                    + (bout - base) * self.r.tirer(0.32, 1.04)
                    + pt(
                        self.r.tirer(-0.032, 0.032),
                        self.r.tirer(-0.051, 0.029),
                        self.r.tirer(-0.031, 0.031),
                    );
                let direction = unitaire(pt(d.x, self.r.tirer(-0.52, 0.35), d.z));
                let taille = [self.r.tirer(0.094, 0.147), self.r.tirer(0.048, 0.084)];
                let ton = 0.31 + 0.10 * x + self.r.tirer(-0.11, 0.13);
                self.limbe(p, direction, taille, ton);
            }
        }
    }
}

/// Fougère ou arbre, dans le cube unité avec une marge sur les côtés.
pub fn maillage(plateforme: Plateforme, fougere: bool) -> Vec<Sommet> {
    let graine = if fougere { 0xe1b6_8479 } else { 0x91a6_3573 };
    let mut p = Plante {
        m: Vec::with_capacity(8192),
        r: Alea(graine),
    };
    match plateforme {
        _ if fougere => p.fougere(),
        Plateforme::Mac => p.arbre_mac(),
        Plateforme::Windows => p.arbre_windows(),
    }
    for v in &mut p.m {
        let [x, y, z, _] = &mut v.p.0;
        *x = borner(*x * 0.86, -0.50, 0.50);
        *y = borner(*y, -0.50, 0.50);
        *z = borner(*z * 0.86, -0.50, 0.50);
    }
    p.m
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Element {
    Tole,
    Sol,
    Verre,
    Fibre,
    Arbre,
    Fougere,
}
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Decoration {
    pub element: Element,
    pub centre: Pt,
    pub taille: Pt,
    pub teinte: f32,
}
/// Décor des deux côtés d'une section, hors du couloir `w` × `h`. Appelle
/// `ajouter` pour chaque élément entre `visible` et `loin`.
pub fn galerie(
    [w, h]: [f32; 2],
    base: f32,
    span: f32,
    visible: f32,
    loin: f32,
    mut ajouter: impl FnMut(Decoration),
) {
    use Element::*;
    let mut place = |element, centre: Pt, taille: Pt, teinte| {
        if centre.z + taille.z * 0.5 < visible || centre.z - taille.z * 0.5 > loin {
            return;
        }
        ajouter(Decoration {
            element,
            centre,
            taille,
            teinte,
        });
    };
    let n = borner((span / 380.) as i32, 5, 27);
    let module = span / n as f32;
    let milieu = base + span * 0.5;
    for cote in [-1., 1.] {
        let mut r = Alea(if cote < 0. { 0xc0ad_3367 } else { 0x8bcf_c463 });
        let x = |d: f32| cote * (w + d);
        place(Verre, pt(x(1.7), 0., milieu), pt(2.5, h * 1.94, span), 0.);
        place(Sol, pt(x(124.), h - 15., milieu), pt(243., 19., span), 0.);
        // Caissons d'irrigation en bas, éclairage en haut.
        place(Tole, pt(x(16.), h - 19., milieu), pt(28., 39., span), 0.30);
        place(Fibre, pt(x(17.), h - 40., milieu), pt(3., 2.7, span), 0.04);
        place(
            Tole,
            pt(x(121.), -h + 18., milieu),
            pt(234., 29., span),
            0.18,
        );
        place(Fibre, pt(x(98.), -h + 34., milieu), pt(8., 3.8, span), 0.76);
        for i in 0..n {
            let z = base + (i as f32 + r.tirer(0.43, 0.57)) * module;
            let taille = r.tirer(0.78, 1.14);
            let ton = r.tirer(0.02, 0.95);
            let vertical = h * r.tirer(1.09, 1.42) * taille;
            if z + module < visible || z - module > loin {
                continue;
            }
            place(
                Tole,
                pt(x(131.), h - 36., z),
                pt(166., 40., module * 0.71),
                0.12,
            );
            place(
                Sol,
                pt(x(131.), h - 56., z),
                pt(156., 8., module * 0.65),
                ton,
            );
            if z < visible + 5700. {
                let centre = pt(x(142.), h - 59. - vertical * 0.5, z);
                place(Arbre, centre, pt(204., vertical, module * 0.87), ton);
            }
            if z < visible + 2650. {
                let centre = pt(x(64.), h - 35. - 102. * taille * 0.5, z - module * 0.26);
                place(Fougere, centre, pt(113., 102. * taille, module * 0.39), ton);
            }
            if i % 3 == 0 {
                let montant = base + i as f32 * module + 4.;
                place(Tole, pt(x(9.), 0., montant), pt(15., 2. * h, 9.), 0.35);
                place(
                    Fibre,
                    pt(x(10.), -h * 0.21, montant),
                    pt(2., 41., 11.),
                    0.58,
                );
            }
        }
    }
}

/// Fenêtre des captures de contrôle de la serre (`PoseSerre.hpp`, Windows).
pub const FENETRE_POSE: [u32; 2] = [1100, 690];
/// Ligne écrite par ces contrôles : section, distance, œil, nombre d'objets,
/// d'arbres et de fougères.
pub fn rapport(
    section: i32,
    distance: f64,
    oeil: [f32; 3],
    objets: usize,
    arbres: u32,
    fougeres: u32,
) -> String {
    let ([l, h], [x, y, z]) = (FENETRE_POSE, oeil);
    format!(
        "POSE SERRE : {l} x {h} ; section {section} ; distance {distance:.3} ; oeil {x:.3} {y:.3} {z:.3} ; \
         objets {objets} ; arbres {arbres} ; fougeres {fougeres}\n"
    )
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn vegetaux_dans_le_cube() {
        for p in [Plateforme::Mac, Plateforme::Windows] {
            for fougere in [false, true] {
                let m = maillage(p, fougere);
                assert!(m.iter().all(|s| s.p.0[..3].iter().all(|x| x.abs() <= 0.5)));
                assert!(m.iter().any(|s| s.p.0[3] == 0.) && m.iter().any(|s| s.p.0[3] == 1.));
            }
        }
        assert_eq!(
            maillage(Plateforme::Mac, true),
            maillage(Plateforme::Windows, true)
        );
    }
    #[test]
    fn rien_dans_le_couloir() {
        let mut n = 0;
        galerie([462., 260.], 0., 22800., 0., 11998., |d| {
            n += 1;
            assert!(d.centre.x.abs() - d.taille.x * 0.5 >= 462.);
        });
        assert!(n > 40 && n < 150);
    }
}
