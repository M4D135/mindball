//! Port de RicocheyGateGeometry. La précision des étapes de construction et
//! l'ordre des primitives font partie du format transmis aux deux moteurs GPU.
use crate::portes::{Trou, rayon_coin};
use std::ffi::c_void;

const EPS: f64 = 1e-4_f32 as f64;
const AIRE: f64 = 0.0001;
const UV: f32 = 0.01;
const FACETTES: usize = 64;
const BANDES: usize = 18;

#[derive(Clone, Copy, Debug)]
struct Point(f64, f64);
type Polygone = Vec<Point>;
fn pt(x: f32, y: f32) -> Point {
    Point(x.into(), y.into())
}
impl Point {
    fn moins(self, b: Self) -> Self {
        Self(self.0 - b.0, self.1 - b.1)
    }
    fn croix(self, b: Self) -> f64 {
        self.0 * b.1 - self.1 * b.0
    }
    fn vers(self, b: Self, t: f64) -> Self {
        Self(self.0 + (b.0 - self.0) * t, self.1 + (b.1 - self.1) * t)
    }
    fn proche(self, b: Self) -> bool {
        let d = self.moins(b);
        d.0.abs() <= EPS && d.1.abs() <= EPS
    }
}
fn aretes(p: &[Point]) -> impl Iterator<Item = (Point, Point)> + '_ {
    p.iter().copied().zip(p.iter().copied().cycle().skip(1))
}
fn aire2(p: &[Point]) -> f64 {
    aretes(p).map(|(a, b)| a.croix(b)).sum()
}
fn valide(p: &[Point]) -> bool {
    p.len() >= 3 && aire2(p).abs() > AIRE * 2.
}
fn nettoyer(mut p: Polygone) -> Polygone {
    p.dedup_by(|a, b| a.proche(*b));
    if p.len() > 1 && p[0].proche(p[p.len() - 1]) {
        p.pop();
    }
    while p.len() >= 3 {
        let n = p.len();
        let Some(i) = (0..n).find(|&i| {
            p[i].moins(p[(i + n - 1) % n])
                .croix(p[(i + 1) % n].moins(p[i]))
                .abs()
                <= AIRE
        }) else {
            break;
        };
        p.remove(i);
    }
    p
}
fn cadre(g: f32, d: f32, h: f32, b: f32) -> Polygone {
    vec![pt(g, h), pt(d, h), pt(d, b), pt(g, b)]
}
fn contour(t: Trou, budget: usize) -> Polygone {
    let (x, y) = (t.x, t.y);
    let (w, h) = (t.largeur * 0.5, t.hauteur * 0.5);
    let r = rayon_coin(t);
    let droit = t.rotation.abs() <= 1e-8;
    let mut p = Vec::with_capacity(budget + 3);
    if r > 0. {
        // Coordonnées du quart de cercle utilisées par les niveaux d'origine.
        #[expect(
            clippy::approx_constant,
            reason = "Les coordonnées décimales du modèle sont tronquées à neuf chiffres"
        )]
        let quart = [
            (0., -1.),
            (0.382683432, -0.923879533),
            (0.707106781, -0.707106781),
            (0.923879533, -0.382683432),
            (1., 0.),
        ];
        let coins = [
            (w - r, -h + r),
            (w - r, h - r),
            (-w + r, h - r),
            (-w + r, -h + r),
        ];
        for (i, (cx, cy)) in coins.into_iter().enumerate() {
            for (u, v) in quart {
                let (a, b) = match i {
                    0 => (u, v),
                    1 => (-v, u),
                    2 => (-u, -v),
                    _ => (v, -u),
                };
                p.push(Point(
                    x as f64 + (cx as f64 + a * r as f64),
                    y as f64 + (cy as f64 + b * r as f64),
                ));
            }
        }
    } else if t.forme == 1 {
        for i in 0..budget {
            let a = std::f32::consts::TAU * i as f32 / budget as f32;
            p.push(pt(x + a.cos() * w, y + a.sin() * h));
        }
    } else {
        let angles = match t.forme {
            2 => vec![pt(x, y - h), pt(x + w, y + h), pt(x - w, y + h)],
            3 => vec![pt(x, y - h), pt(x + w, y), pt(x, y + h), pt(x - w, y)],
            _ if droit => return cadre(x - w, x + w, y - h, y + h),
            _ => cadre(x - w, x + w, y - h, y + h),
        };
        let n = budget.div_ceil(angles.len());
        for (a, b) in aretes(&angles) {
            for i in 0..n {
                p.push(a.vers(b, (i as f32 / n as f32) as f64));
            }
        }
    }
    if !droit {
        let angle = (t.rotation as f64).to_radians();
        let (s, c) = (angle.sin(), angle.cos());
        let centre = pt(x, y);
        for q in &mut p {
            let Point(u, v) = q.moins(centre);
            *q = Point(centre.0 + (c * u - s * v), centre.1 + (s * u + c * v));
        }
    }
    p
}
fn intervalle(p: &[Point], y: f32) -> Option<(f32, f32)> {
    let y = y as f64;
    let (mut g, mut d) = (f32::MAX, -f32::MAX);
    for (a, b) in aretes(p) {
        if y < a.1.min(b.1) || y > a.1.max(b.1) {
            continue;
        }
        let dy = (b.1 - a.1) as f32;
        if dy.abs() < 1e-4 {
            g = g.min(a.0.min(b.0) as f32);
            d = d.max(a.0.max(b.0) as f32);
        } else {
            let f = ((y - a.1) / dy as f64).clamp(0., 1.) as f32;
            let x = a.vers(b, f as f64).0 as f32;
            g = g.min(x);
            d = d.max(x);
        }
    }
    (g != f32::MAX).then_some((g, d))
}

fn couper(p: &[Point], a: Point, b: Point, sens: f64) -> Polygone {
    let Some(&dernier) = p.last() else {
        return vec![];
    };
    let mut prec = dernier;
    let score = |q: Point| b.moins(a).croix(q.moins(a)) * sens;
    let mut s = score(prec);
    let mut sortie = Vec::with_capacity(p.len() + 1);
    for &q in p {
        let t = score(q);
        if (s >= -AIRE) != (t >= -AIRE) && (s - t).abs() > 1e-8 {
            sortie.push(prec.vers(q, (s / (s - t)).clamp(0., 1.)));
        }
        if t >= -AIRE {
            sortie.push(q)
        }
        prec = q;
        s = t;
    }
    nettoyer(sortie)
}
// Chaque demi-plan extrait un fragment extérieur. Le reliquat à la fin
// est l'intersection. L'ordre des bords fixe celui des triangles.
fn decouper(p: Polygone, masque: &[Point], mut dehors: Option<&mut Vec<Polygone>>) -> Polygone {
    let mut reste = nettoyer(p);
    if !valide(&reste) {
        return vec![];
    }
    let sens = aire2(masque).signum();
    for (a, b) in aretes(masque) {
        if let Some(ref mut morceaux) = dehors {
            let partie = couper(&reste, a, b, -sens);
            if valide(&partie) {
                morceaux.push(partie)
            }
        }
        reste = couper(&reste, a, b, sens);
        if !valide(&reste) {
            return vec![];
        }
    }
    reste
}

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C, align(16))]
pub struct Sommet {
    pub p: [f32; 4],
    pub n: [f32; 4],
    pub t: [f32; 4],
}
struct Ouverture {
    bord: Polygone,
    boite: Polygone,
    etendue: [f64; 4],
    dimensions: [f32; 4],
    arrondi: bool,
    rectangle: bool,
}
impl Ouverture {
    fn creer(t: Trou) -> Option<Self> {
        let (x, y) = (t.x, t.y);
        let (w, h) = (t.largeur * 0.5, t.hauteur * 0.5);
        if ![x, y, w, h, t.rotation].into_iter().all(f32::is_finite)
            || w as f64 <= EPS
            || h as f64 <= EPS
        {
            return None;
        }
        let bord = contour(t, FACETTES);
        if !valide(&bord) {
            return None;
        }
        let droit = t.rotation.abs() <= 1e-8;
        let centre = pt(x, y);
        let Point(rx, ry) = if droit {
            pt(w, h)
        } else {
            // Le jeu mesure l'enveloppe sur 12 points, même pour les ellipses.
            contour(t, 12).into_iter().fold(Point(1., 1.), |e, p| {
                let d = p.moins(centre);
                Point(e.0.max(d.0.abs()), e.1.max(d.1.abs()))
            })
        };
        let etendue = [centre.0 - rx, centre.0 + rx, centre.1 - ry, centre.1 + ry];
        let [g, d, haut, bas] = etendue.map(|v| v as f32);
        let arrondi = rayon_coin(t) > 0.;
        Some(Self {
            bord,
            boite: cadre(g, d, haut, bas),
            etendue,
            dimensions: [x - w, x + w, y - h, y + h],
            arrondi,
            rectangle: t.forme == 0 && !arrondi && droit,
        })
    }
}
struct Mur {
    limites: Polygone,
    trous: Vec<Ouverture>,
    epaisseur: f32,
}
impl Mur {
    fn face(&self, p: Polygone, out: &mut Vec<Sommet>) {
        let mut p = nettoyer(p);
        if !valide(&p) {
            return;
        }
        if aire2(&p) < 0. {
            p.reverse()
        }
        for (z, n) in [(0., -1.), (self.epaisseur, 1.)] {
            for i in 1..p.len() - 1 {
                for q in [p[0], p[i], p[i + 1]] {
                    let uv = q.moins(self.limites[0]);
                    out.push(Sommet {
                        p: [q.0 as f32, q.1 as f32, z, (uv.0 * UV as f64) as f32],
                        n: [0., -0., n, (uv.1 * UV as f64) as f32],
                        t: [1., -0., 0., 0.],
                    });
                }
            }
            p.reverse();
        }
    }
    fn patch(&self, p: Polygone, precedents: usize, out: &mut Vec<Sommet>) {
        let portion = decouper(p, &self.limites, None);
        if portion.is_empty() {
            return;
        }
        let mut pieces = vec![portion];
        let masques = self
            .trous
            .iter()
            .map(|o| &o.bord)
            .chain(self.trous[..precedents].iter().map(|o| &o.boite));
        for masque in masques {
            if !valide(masque) {
                continue;
            }
            let mut suite = vec![];
            for morceau in pieces {
                decouper(morceau, masque, Some(&mut suite));
            }
            pieces = suite;
            if pieces.is_empty() {
                return;
            }
        }
        for morceau in pieces {
            self.face(morceau, out)
        }
    }
    fn remplir(&self, i: usize, o: &Ouverture, out: &mut Vec<Sommet>) {
        if o.arrondi {
            return self.patch(o.boite.clone(), i, out);
        }
        if o.rectangle {
            return;
        }
        let [g, d, h, b] = o.etendue.map(|v| v as f32);
        let y = |k: usize| h + (b - h) * (k as f32 / BANDES as f32);
        for k in 0..BANDES {
            let (y0, y1) = (y(k), y(k + 1));
            let a = intervalle(&o.bord, y0 + 0.02);
            let z = intervalle(&o.bord, y1 - 0.02);
            let (Some((g0, d0)), Some((g1, d1))) = (a.or(z), z.or(a)) else {
                self.patch(cadre(g, d, y0, y1), i, out);
                continue;
            };
            if g0.min(g1) > g + 0.5 {
                self.patch(vec![pt(g, y0), pt(g0, y0), pt(g1, y1), pt(g, y1)], i, out);
            }
            if d0.max(d1) < d - 0.5 {
                self.patch(vec![pt(d0, y0), pt(d, y0), pt(d, y1), pt(d1, y1)], i, out);
            }
        }
    }
    fn manche(&self, a: Point, b: Point, out: &mut Vec<Sommet>) {
        let v = b.moins(a);
        let longueur = (v.0 * v.0 + v.1 * v.1).sqrt();
        let l = longueur as f32;
        if l <= EPS as f32 {
            return;
        }
        // Repère du tunnel d'origine (profondeur, x, -y), puis repère GPU.
        let (x, y, z) = (v.0, -b.1 - (-a.1), self.epaisseur as f64);
        #[expect(
            clippy::eq_op,
            reason = "Conserver le produit vectoriel et les zéros signés du tampon d’origine"
        )]
        let (nx, ny, nz) = (x * y - y * x, y * z - 0. * y, 0. * x - x * z);
        let norme = (nx * nx + ny * ny + nz * nz).sqrt();
        let sommet = |p: Point, profondeur: f32, u: f32| Sommet {
            p: [p.0 as f32, p.1 as f32, profondeur, u * UV],
            n: [
                (ny / norme) as f32,
                (-nz / norme) as f32,
                (nx / norme) as f32,
                profondeur * UV,
            ],
            t: [(x / longueur) as f32, (-y / longueur) as f32, 0., 1.],
        };
        let p = sommet(a, 0., 0.);
        let q = sommet(b, self.epaisseur, l);
        out.extend([p, sommet(b, 0., l), q, p, q, sommet(a, self.epaisseur, 0.)]);
    }
    fn manches(&self, o: &Ouverture, out: &mut Vec<Sommet>) {
        let (min, max) = (self.limites[0], self.limites[2]);
        let [g, d, h, b] = o.dimensions;
        let (g, d, h, b) = (
            g.max(min.0 as f32),
            d.min(max.0 as f32),
            h.max(min.1 as f32),
            b.min(max.1 as f32),
        );
        if d - g <= 6. || b - h <= 6. {
            return;
        }
        if o.arrondi {
            let bord = decouper(o.bord.clone(), &self.limites, None);
            for (p, q) in aretes(&bord) {
                let au_bord = |x: f64, y: f64, v: f64| (x - v).abs() <= 3. && (y - v).abs() <= 3.;
                if ![min, max]
                    .iter()
                    .any(|e| au_bord(p.0, q.0, e.0) || au_bord(p.1, q.1, e.1))
                {
                    self.manche(p, q, out);
                }
            }
        } else if o.rectangle {
            let masque = [
                h as f64 <= min.1 + 3.,
                d as f64 >= max.0 - 3.,
                b as f64 >= max.1 - 3.,
                g as f64 <= min.0 + 3.,
            ];
            for ((p, q), exclu) in aretes(&cadre(g, d, h, b)).zip(masque) {
                if !exclu {
                    self.manche(p, q, out)
                }
            }
        } else {
            for (p, q) in aretes(&o.bord) {
                self.manche(p, q, out)
            }
        }
    }
}

/// Reconstruit les deux faces et le tunnel de chaque ouverture. Les dimensions
/// w et h sont les demi-tailles utilisées par le moteur de jeu.
pub fn maillage(w: f32, h: f32, epaisseur: f32, trous: &[Trou]) -> Vec<Sommet> {
    let mut out = vec![];
    if ![w, h, epaisseur].into_iter().all(f32::is_finite) || w <= 0.25 || h <= 0.25 {
        return out;
    }
    let mur = Mur {
        limites: cadre(-w, w, -h, h),
        epaisseur: epaisseur.clamp(40., 700.),
        trous: trous.iter().copied().filter_map(Ouverture::creer).collect(),
    };
    let mut coupes = vec![-h, h];
    for o in &mur.trous {
        for &y in &o.etendue[2..] {
            coupes.push((y as f32).clamp(-h, h))
        }
    }
    coupes.sort_by(f32::total_cmp);
    let largeur = |x: f64| x.clamp(-(w as f64), w as f64);
    for tranche in coupes.windows(2) {
        let (y0, y1) = (tranche[0], tranche[1]);
        if y1 - y0 < 0.5 {
            continue;
        }
        let milieu = ((y0 + y1) * 0.5) as f64;
        let mut plages = vec![];
        for o in &mur.trous {
            let [g, d, haut, bas] = o.etendue;
            if haut <= milieu && milieu <= bas {
                plages.push((largeur(g), largeur(d)))
            }
        }
        plages.sort_by(|a, b| a.0.total_cmp(&b.0));
        let mut x = -w;
        for (g, d) in plages {
            if g > (x + 0.5) as f64 {
                mur.patch(cadre(x, g as f32, y0, y1), 0, &mut out)
            }
            x = x.max(d as f32);
        }
        if w > x + 0.5 {
            mur.patch(cadre(x, w, y0, y1), 0, &mut out)
        }
    }
    for (i, o) in mur.trous.iter().enumerate() {
        mur.remplir(i, o, &mut out)
    }
    for o in &mur.trous {
        mur.manches(o, &mut out)
    }
    out
}

/// # Safety
/// Le tableau contient n ouvertures lisibles pour la durée de l'appel.
/// Le rappel copie les sommets avant de rendre la main, sans garder leur adresse.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ricochey_maillage_porte(
    w: f32,
    h: f32,
    e: f32,
    trous: *const Trou,
    n: usize,
    cible: *mut c_void,
    copier: unsafe extern "C" fn(*mut c_void, *const Sommet, usize),
) {
    if n != 0 && (trous.is_null() || n > (isize::MAX as usize) / size_of::<Trou>()) {
        return;
    }
    let entrees = if n == 0 {
        &[]
    } else {
        unsafe { std::slice::from_raw_parts(trous, n) }
    };
    let resultat = maillage(w, h, e, entrees);
    if !resultat.is_empty() {
        unsafe { copier(cible, resultat.as_ptr(), resultat.len()) }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn deux_faces_et_epaisseur_bornee() {
        let mur = maillage(360., 480., 5., &[]);
        assert_eq!(mur.len(), 12);
        assert_eq!(mur[0].p, [-360., -480., 0., 0.]);
        assert!(mur[..6].iter().all(|v| v.n[2] == -1. && v.p[2] == 0.));
        assert!(mur[6..].iter().all(|v| v.n[2] == 1. && v.p[2] == 40.));
        assert!(maillage(0., 480., 40., &[]).is_empty());
        let trou = Trou {
            x: f32::NAN,
            largeur: 100.,
            hauteur: 100.,
            ..Trou::default()
        };
        assert_eq!(mur, maillage(360., 480., 40., &[trou]));
    }
    #[test]
    fn triangle_et_ellipse_du_test_original() {
        let triangle = Trou {
            forme: 2,
            x: -120.,
            y: 80.,
            largeur: 420.,
            hauteur: 380.,
            rotation: 17.,
            ..Trou::default()
        };
        let rond = Trou {
            forme: 1,
            x: 170.,
            y: -120.,
            largeur: 260.,
            hauteur: 300.,
            ..Trou::default()
        };
        let m = maillage(360., 480., 900., &[triangle, rond]);
        assert_eq!(m.len(), 2080 * 3);
        assert_eq!(m.iter().filter(|v| v.t[3] == 1.).count(), (66 + 64) * 6);
        for v in m {
            assert!(v.p[2] == 0. || v.p[2] == 700.);
            assert!((v.n[0] * v.t[0] + v.n[1] * v.t[1] + v.n[2] * v.t[2]).abs() < 1e-5);
        }
    }
    #[test]
    fn bord_du_mur_sans_paroi_parasite() {
        let trou = Trou {
            x: 300.,
            largeur: 200.,
            hauteur: 180.,
            ..Trou::default()
        };
        let m = maillage(360., 480., 150., &[trou]);
        let mut tunnel = 0;
        for face in m.chunks_exact(3).filter(|f| f[0].t[3] == 1.) {
            assert!(face.iter().any(|v| v.p[0] < 357.));
            tunnel += 1;
        }
        assert!(tunnel > 0);
    }
}
