//! Navette R-01, maillage décoratif (`NavetteR01.hpp`). X à droite, Y vers le
//! bas, Z vers l'avant, en centimètres.
use super::{Pt, Sommet, pt, sommet};
use crate::nombres::{max_std, sinus_cosinus};
use std::f32::consts::PI;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Matiere {
    Email,
    Metal,
    Sombre,
    Ambre,
    Pilote,
    Visiere,
    /// Vitrage, dessiné en dernier.
    Verriere,
}
use Matiere::*;
pub const NOMBRE: usize = 7;
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Nuancier {
    pub couleur: [f32; 4],
    pub rugosite: f32,
    pub metal: f32,
    pub emission: f32,
}
const fn nuance(couleur: [f32; 4], rugosite: f32, metal: f32, emission: f32) -> Nuancier {
    Nuancier {
        couleur,
        rugosite,
        metal,
        emission,
    }
}
/// Dans l'ordre de [`Matiere`].
pub const MATERIAUX: [Nuancier; NOMBRE] = [
    nuance([0.67, 0.72, 0.73, 1.], 0.35, 0.48, 0.),
    nuance([0.21, 0.31, 0.37, 1.], 0.29, 0.83, 0.),
    nuance([0.026, 0.042, 0.057, 1.], 0.56, 0.40, 0.),
    nuance([1., 0.37, 0.066, 1.], 0.39, 0.35, 0.08),
    nuance([0.13, 0.209, 0.244, 1.], 0.70, 0.06, 0.),
    nuance([0.31, 0.085, 0.039, 1.], 0.13, 0.66, 0.),
    nuance([0.32, 0.71, 0.81, 0.23], 0.10, 0.12, 0.),
];
pub const LARGEUR: f32 = 139.;
pub const HAUTEUR: f32 = 77.;
pub const LONGUEUR: f32 = 232.;
/// Au-delà, le client Windows refuse le maillage.
pub const BUDGET_TRIANGLES: usize = 4550;

/// Un maillage par matière.
pub type Groupes = [Vec<Sommet>; NOMBRE];

const HAUT: Pt = pt(0., -1., 0.);
const ARRIERE: Pt = pt(0., 0., -1.);

fn unitaire(a: Pt) -> Pt {
    a * (1. / max_std(a.dot(a), 1e-12).sqrt())
}

/// Coupe transversale : profondeur, demi-largeur, haut et bas.
#[derive(Clone, Copy)]
struct Station {
    z: f32,
    x: f32,
    haut: f32,
    bas: f32,
}
const fn station(z: f32, x: f32, haut: f32, bas: f32) -> Station {
    Station { z, x, haut, bas }
}
const COQUE: [Station; 8] = [
    station(-109., 24., -10., 11.),
    station(-85., 43., -17., 16.),
    station(-45., 49., -18., 19.),
    station(0., 43., -15., 17.),
    station(35., 38., -13., 15.),
    station(72., 29., -10., 10.),
    station(103., 17., -6., 5.),
    station(118., 8., -2., 3.),
];
const CANOPEE: [Station; 6] = [
    station(-51., 11., -23., -17.),
    station(-34., 20., -42., -16.),
    station(-13., 23., -54., -16.),
    station(5., 20., -52., -15.),
    station(23., 14., -38., -14.),
    station(42., 9., -21., -13.),
];
impl Station {
    fn contour(self) -> [Pt; 14] {
        let Self { z, x, haut, bas } = self;
        [
            (-x * 0.69, haut),
            (x * 0.69, haut),
            (x * 0.86, haut * 0.88),
            (x * 0.965, haut * 0.69),
            (x, haut * 0.40),
            (x * 0.91, bas * 0.48),
            (x * 0.73, bas * 0.81),
            (x * 0.53, bas),
            (-x * 0.53, bas),
            (-x * 0.73, bas * 0.81),
            (-x * 0.91, bas * 0.48),
            (-x, haut * 0.40),
            (-x * 0.965, haut * 0.69),
            (-x * 0.86, haut * 0.88),
        ]
        .map(|(x, y)| pt(x, y, z))
    }
    /// Point de l'arceau de la canopée, de 0 à 12.
    fn arceau(self, i: u8) -> Pt {
        let (s, c) = sinus_cosinus(PI * f32::from(i) / 12.);
        pt(self.x * c, self.bas + (self.haut - self.bas) * s, self.z)
    }
}

#[derive(Default)]
struct Chantier(Groupes);
impl Chantier {
    fn pousser(&mut self, m: Matiere, s: Sommet) {
        self.0[m as usize].push(s);
    }
    /// Triangle tourné vers `dehors` ; les dégénérés disparaissent.
    fn tri(&mut self, m: Matiere, a: Pt, mut b: Pt, mut c: Pt, dehors: Pt) {
        let mut n = (b - a).croix(c - a);
        if n.dot(n) < 1e-7 {
            return;
        }
        if n.dot(dehors) < 0. {
            std::mem::swap(&mut b, &mut c);
            n = n * -1.;
        }
        n = unitaire(n);
        for p in [a, b, c] {
            self.pousser(m, sommet(p, 0., n, 0.));
        }
    }
    fn quad(&mut self, m: Matiere, [a, b, c, d]: [Pt; 4], dehors: Pt) {
        self.tri(m, a, b, c, dehors);
        self.tri(m, a, c, d, dehors);
    }
    /// Pavé de centre `c` et de demi-dimensions `d`.
    fn boite(&mut self, m: Matiere, c: Pt, d: Pt) {
        let p: [Pt; 8] = std::array::from_fn(|i| {
            let cote = |bit: usize, d: f32| if i & bit != 0 { d } else { -d };
            c + pt(cote(1, d.x), cote(2, d.y), cote(4, d.z))
        });
        for (coins, dehors) in [
            ([0, 2, 6, 4], pt(-1., 0., 0.)),
            ([1, 3, 7, 5], pt(1., 0., 0.)),
            ([0, 1, 5, 4], pt(0., -1., 0.)),
            ([2, 3, 7, 6], pt(0., 1., 0.)),
            ([0, 1, 3, 2], pt(0., 0., -1.)),
            ([4, 5, 7, 6], pt(0., 0., 1.)),
        ] {
            self.quad(m, coins.map(|i: usize| p[i]), dehors);
        }
    }
    /// Ellipsoïde lisse de centre `c` et de demi-axes `d`.
    fn ovale(&mut self, m: Matiere, faces: u8, rangs: u8, c: Pt, d: Pt) {
        let q = |i: u8, j: u8| {
            let (sa, ca) = sinus_cosinus(2. * PI * f32::from(i) / f32::from(faces));
            let (sb, cb) = sinus_cosinus(PI * f32::from(j) / f32::from(rangs));
            c + pt(d.x * ca * sb, -d.y * cb, d.z * sa * sb)
        };
        let mut lisse = |a: Pt, mut b: Pt, mut v: Pt| {
            let brut = (b - a).croix(v - a);
            if brut.dot(brut) < 1e-7 {
                return;
            }
            if brut.dot((a + b + v) * (1. / 3.) - c) < 0. {
                std::mem::swap(&mut b, &mut v);
            }
            for p in [a, b, v] {
                let e = p - c;
                let n = unitaire(pt(e.x / (d.x * d.x), e.y / (d.y * d.y), e.z / (d.z * d.z)));
                self.pousser(m, sommet(p, 0., n, 0.));
            }
        };
        for j in 0..rangs {
            for i in 0..faces {
                let (a, b, g, f) = (q(i, j), q(i + 1, j), q(i + 1, j + 1), q(i, j + 1));
                lisse(a, b, g);
                lisse(a, g, f);
            }
        }
    }

    fn coque(&mut self) {
        for j in COQUE.windows(2) {
            let (a, b) = (j[0].contour(), j[1].contour());
            for i in 0..a.len() {
                let k = (i + 1) % a.len();
                let m = match i {
                    5..=8 => Sombre,
                    4 | 9 => Metal,
                    _ => Email,
                };
                self.quad(
                    m,
                    [a[i], a[k], b[k], b[i]],
                    pt(a[i].x + a[k].x, a[i].y + a[k].y, 0.),
                );
            }
        }
        for (s, m, z) in [(COQUE[0], Sombre, -1.), (COQUE[7], Metal, 1.)] {
            let s = s.contour();
            for i in 1..s.len() - 1 {
                self.tri(m, s[0], s[i], s[i + 1], pt(0., 0., z));
            }
        }
    }

    /// Aile, panneaux, échangeur, prise d'air et tuyère d'un côté.
    fn flanc(&mut self, s: f32) {
        let p = |x: f32, y: f32, z: f32| pt(s * x, y, z);
        let bas = pt(0., 6., 0.);
        let aile = [
            p(35., -7., 48.),
            p(48., -6., 24.),
            p(67., -2., -24.),
            p(66., -2., -57.),
            p(47., -7., -83.),
            p(37., -9., -78.),
        ];
        for i in 1..aile.len() - 1 {
            self.tri(Email, aile[0], aile[i], aile[i + 1], HAUT);
            self.tri(
                Metal,
                aile[0] + bas,
                aile[i] + bas,
                aile[i + 1] + bas,
                pt(0., 1., 0.),
            );
        }
        for i in 0..aile.len() {
            let (a, b) = (aile[i], aile[(i + 1) % aile.len()]);
            self.quad(Metal, [a, b, b + bas, a + bas], pt(s, 0.2, 0.));
        }
        // Panneaux du dessus, posés sur les stations de la coque.
        for j in 1..7 {
            let (a, b) = (COQUE[j], COQUE[j + 1]);
            let panneau = |t: f32, u: f32, levee: f32| {
                let x = a.x + (b.x - a.x) * t;
                p(
                    x * u,
                    a.haut + (b.haut - a.haut) * t - levee,
                    a.z + (b.z - a.z) * t,
                )
            };
            let division = if s > 0. { 0.543 } else { 0.598 };
            let bande = [
                panneau(0.003, division, 0.20),
                panneau(0.003, division + 0.095, 0.20),
                panneau(0.997, division + 0.095, 0.20),
                panneau(0.997, division, 0.20),
            ];
            self.quad(Metal, bande, HAUT);
            if matches!(j, 1 | 4 | 5) {
                let fin = if j == 5 { 0.64 } else { 0.81 };
                let marque = [
                    panneau(0.21, division + 0.014, 0.42),
                    panneau(0.29, division + 0.078, 0.42),
                    panneau(fin, division + 0.078, 0.42),
                    panneau(fin - 0.08, division + 0.014, 0.42),
                ];
                self.quad(if s > 0. { Ambre } else { Email }, marque, HAUT);
            }
            if matches!(j, 2 | 4) {
                let joint = [
                    panneau(0.062, 0.43, 0.16),
                    panneau(0.062, 0.74, 0.16),
                    panneau(0.09, 0.74, 0.16),
                    panneau(0.09, 0.43, 0.16),
                ];
                self.quad(Sombre, joint, HAUT);
                for u in [0.47, 0.69] {
                    self.boite(Metal, panneau(0.156, u, 0.11), pt(1.14, 0.38, 1.14));
                }
            }
        }
        self.echangeur(s);
        let feu = [
            p(60., -3.3, -20.),
            p(64., -3.1, -34.),
            p(64., -3.1, -49.),
            p(60., -3.3, -42.),
        ];
        self.quad(Ambre, feu, HAUT);
        // Prise d'air latérale et ses trois raidisseurs.
        let cote = pt(s, -0.5, 0.);
        let prise = [
            p(44., -10., 22.),
            p(55., -7., -12.),
            p(51., 1., -41.),
            p(42., 1., -13.),
        ];
        self.quad(Sombre, prise, cote);
        for i in 0..3u8 {
            let i = f32::from(i);
            let (z, x, y) = (-25. + i * 10., 47. + i * 1.7, -4. - i * 0.72);
            let lame = [
                p(x - 4., y, z + 1.),
                p(x + 3., y, z - 4.),
                p(x + 3., y, z - 6.),
                p(x - 4., y, z - 1.),
            ];
            self.quad(Metal, lame, cote);
        }
        self.tuyere(s);
        // Dérive, puis rainure claire du nez.
        self.tri(
            Metal,
            p(36., -13., -50.),
            p(40., -29., -89.),
            p(44., -11., -99.),
            pt(s, 0., 0.),
        );
        self.tri(
            Email,
            p(36., -13., -50.),
            p(38., -26., -89.),
            p(39., -11., -99.),
            pt(-s, 0., 0.),
        );
        let rainure = [
            p(19., -8., 75.),
            p(23., -8., 75.),
            p(14., -5., 98.),
            p(10., -5., 98.),
        ];
        self.quad(Metal, rainure, HAUT);
    }
    /// Échangeur du pont arrière : cadre et trois ailettes en relief.
    fn echangeur(&mut self, s: f32) {
        let grille = |x: f32, z: f32, relief: f32| pt(s * x, -17. - 0.025 * (z + 85.) - relief, z);
        let cadre = |x: f32, x2: f32, z: f32, z2: f32, h: f32| {
            [
                grille(x, z, h),
                grille(x2, z + 1.4, h),
                grille(x2 - 0.9, z2, h),
                grille(x + 0.3, z2 - 1.6, h),
            ]
        };
        let socle = cadre(11.9, 26.8, -81.4, -54.1, 0.30);
        let nez = cadre(13.0, 26.0, -80.0, -55.4, 2.38);
        let levre = cadre(14.5, 24.5, -78.3, -57.1, 2.1);
        self.quad(Sombre, socle, HAUT);
        for i in 0..4 {
            let j = (i + 1) % 4;
            self.quad(Metal, [socle[i], socle[j], nez[j], nez[i]], HAUT);
            self.quad(Email, [nez[i], nez[j], levre[j], levre[i]], HAUT);
        }
        for z in [-75.7, -69.7, -63.7] {
            let (a, b) = (grille(14.3, z, 0.47), grille(24.6, z + 1., 0.47));
            let (c, d) = (grille(14.3, z + 1.1, 1.98), grille(24.6, z + 2.1, 1.98));
            let (e, f) = (grille(14.3, z + 2.6, 1.96), grille(24.6, z + 3.6, 1.96));
            let (g, h) = (grille(14.3, z + 4.2, 0.47), grille(24.6, z + 5.2, 0.47));
            self.quad(Metal, [a, b, d, c], pt(0., -1., -0.8));
            self.quad(Email, [c, d, f, e], HAUT);
            self.quad(Sombre, [e, f, h, g], pt(0., -1., 0.7));
        }
    }
    fn tuyere(&mut self, s: f32) {
        let p = |x: f32, y: f32, z: f32| pt(s * x, y, z);
        let anneau = |k: u8, z: f32, r: f32| {
            let (sin, cos) = sinus_cosinus(2. * PI * f32::from(k) / 16.);
            p(30. + r * cos, 2. + r * 0.91 * sin, z)
        };
        for i in 0..16u8 {
            let paroi = |z0: f32, r0: f32, z1: f32, r1: f32| {
                [
                    anneau(i, z0, r0),
                    anneau(i + 1, z0, r0),
                    anneau(i + 1, z1, r1),
                    anneau(i, z1, r1),
                ]
            };
            self.quad(
                Metal,
                paroi(-78., 9., -103., 15.),
                anneau(i, -99., 15.) - p(30., 2., -99.),
            );
            self.quad(
                Email,
                paroi(-103., 15., -113., 12.),
                anneau(i, -110., 15.) - p(30., 2., -110.),
            );
            self.quad(Sombre, paroi(-113., 12., -102., 8.), ARRIERE);
            self.quad(Ambre, paroi(-102., 7., -102., 5.9), ARRIERE);
            self.tri(
                Sombre,
                p(30., 2., -101.),
                anneau(i, -101., 6.),
                anneau(i + 1, -101., 6.),
                ARRIERE,
            );
        }
    }

    /// Siège, buste, casque, bras et gants.
    fn pilote(&mut self) {
        self.ovale(Sombre, 14, 9, pt(0., -16., -36.), pt(15., 18., 14.));
        self.ovale(Pilote, 16, 10, pt(0., -18., -15.), pt(14., 14., 18.));
        self.ovale(Email, 24, 16, pt(0., -33., -9.), pt(9.5, 10.5, 11.8));
        self.ovale(Sombre, 20, 10, pt(0., -32., -0.55), pt(8.9, 5.6, 4.52));
        self.ovale(Visiere, 20, 12, pt(0., -32., 0.48), pt(8.55, 4.62, 4.22));
        for s in [-1., 1.] {
            self.ovale(Metal, 12, 7, pt(s * 9.15, -32.3, -8.7), pt(1.31, 3.55, 4.1));
            self.ovale(
                Ambre,
                9,
                5,
                pt(s * 10.15, -32.25, -8.6),
                pt(0.48, 1.35, 1.5),
            );
        }
        for s in [-1., 1.] {
            self.ovale(Pilote, 12, 8, pt(s * 14., -18., -8.), pt(5., 6.6, 10.5));
            self.ovale(Pilote, 12, 8, pt(s * 16., -16., 3.), pt(4., 4.4, 11.1));
            self.ovale(Sombre, 12, 7, pt(s * 15., -14., 12.), pt(4.1, 3.8, 5.));
            self.boite(Metal, pt(s * 15., -13., 15.), pt(3.5, 3.5, 2.4));
            self.boite(Ambre, pt(s * 12., -18., -11.), pt(1., 2.3, 5.));
        }
    }

    /// Verrière en goutte, ses montants et le joint de sa base ouverte.
    fn canopee(&mut self) {
        for (j, paire) in CANOPEE.windows(2).enumerate() {
            let (a, b) = (paire[0], paire[1]);
            for i in 0..12 {
                let (q, r, u, v) = (a.arceau(i), a.arceau(i + 1), b.arceau(i + 1), b.arceau(i));
                let dehors = pt(q.x + r.x, q.y + r.y + 32., 0.);
                self.quad(Verriere, [q, r, u, v], dehors);
                if j == 0 || j == 4 {
                    let f = if j == 0 { 0.14 } else { 0.83 };
                    let (e, g) = (q + (v - q) * f, r + (u - r) * f);
                    let (pose, large) = (pt(0., -0.55, 0.), pt(0., -0.55, 2.1));
                    self.quad(Metal, [e + pose, g + pose, g + large, e + large], dehors);
                }
            }
            for (k, s) in [(0, 1.), (12, -1.)] {
                let (q, v) = (a.arceau(k), b.arceau(k));
                let (haut, rebord, assise) = (
                    pt(0., -1.05, 0.),
                    pt(2.70 * s, 0.38, 0.),
                    pt(3.05 * s, 2.1, 0.),
                );
                self.quad(Sombre, [q + haut, v + haut, v + rebord, q + rebord], HAUT);
                self.quad(
                    Metal,
                    [q + rebord, v + rebord, v + assise, q + assise],
                    pt(s, -0.26, 0.),
                );
                if j == 1 || j == 3 {
                    let c = (q + v) * 0.5 + pt(3.1 * s, 0.95, 0.);
                    self.boite(Metal, c, pt(0.83, 0.55, 1.1));
                }
            }
        }
        for (a, z) in [(CANOPEE[0], -1.), (CANOPEE[5], 1.)] {
            let milieu = pt(0., a.bas, a.z);
            for i in 0..12 {
                self.tri(
                    Verriere,
                    milieu,
                    a.arceau(i),
                    a.arceau(i + 1),
                    pt(0., 0., z),
                );
            }
        }
    }
}

pub fn maillage() -> Groupes {
    let mut c = Chantier::default();
    c.coque();
    c.flanc(-1.);
    c.flanc(1.);
    c.pilote();
    c.canopee();
    c.0
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn enveloppe_et_orientation() {
        let lots = maillage();
        let triangles = lots.iter().map(Vec::len).sum::<usize>() / 3;
        assert!((1550..=BUDGET_TRIANGLES).contains(&triangles));
        for (axe, borne) in [LARGEUR, HAUTEUR, LONGUEUR].into_iter().enumerate() {
            let valeurs = || lots.iter().flatten().map(|s| s.p.0[axe]);
            assert!(
                valeurs().fold(f32::MIN, f32::max) - valeurs().fold(f32::MAX, f32::min) <= borne
            );
        }
        for t in lots.iter().flat_map(|l| l.chunks_exact(3)) {
            let [a, b, c] = [0, 1, 2].map(|i| pt(t[i].p.0[0], t[i].p.0[1], t[i].p.0[2]));
            let n = pt(t[0].n.0[0], t[0].n.0[1], t[0].n.0[2]);
            assert!(n.dot((b - a).croix(c - a)) > 0.0001);
        }
    }
}
