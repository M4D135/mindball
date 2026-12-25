//! Une corde tenue contre une caisse (`BilleTenue.hpp`) : la corde est
//! exprimée dans les axes de la caisse, repassée en cm avant de mesurer
//! les distances pour garder une bille sphérique.
use crate::nombres::{borner, max_std, min_std};
use crate::surfaces::{BRIQUE, FACES};
use crate::types::Obstacle;
use crate::volumes::P;
use std::sync::LazyLock;

fn plus(a: P, b: P) -> P {
    P {
        x: a.x + b.x,
        y: a.y + b.y,
        z: a.z + b.z,
    }
}
fn fois(p: P, k: f64) -> P {
    P {
        x: p.x * k,
        y: p.y * k,
        z: p.z * k,
    }
}
fn moins(a: P, b: P) -> P {
    P {
        x: a.x - b.x,
        y: a.y - b.y,
        z: a.z - b.z,
    }
}
fn croise(a: P, b: P) -> P {
    P {
        x: a.y * b.z - a.z * b.y,
        y: a.z * b.x - a.x * b.z,
        z: a.x * b.y - a.y * b.x,
    }
}
fn produit(a: P, b: P) -> f64 {
    a.x * b.x + a.y * b.y + a.z * b.z
}
fn carre(p: P) -> f64 {
    produit(p, p)
}

#[derive(Clone, Copy)]
struct Face {
    a: P,
    u: P,
    v: P,
}
fn sommet(i: usize) -> P {
    let s = BRIQUE[i];
    P {
        x: s[0] as f64 * 1e-6,
        y: s[1] as f64 * 1e-6,
        z: s[2] as f64 * 1e-6,
    }
}
static MAILLAGE: LazyLock<Vec<Face>> = LazyLock::new(|| {
    FACES
        .iter()
        .map(|v| {
            let a = sommet(v[0] as usize);
            Face {
                a,
                u: moins(sommet(v[1] as usize), a),
                v: moins(sommet(v[2] as usize), a),
            }
        })
        .collect()
});

fn intersection(o: P, direction: P, t: &Face) -> f64 {
    const ERREUR: f64 = 1e-8;
    let absent = f64::NAN;
    let h = croise(direction, t.v);
    let det = produit(t.u, h);
    if det.abs() < 1e-11 {
        return absent;
    }
    let s = moins(o, t.a);
    let u = produit(s, h) / det;
    if !(-ERREUR..=1. + ERREUR).contains(&u) {
        return absent;
    }
    let q = croise(s, t.u);
    let v = produit(direction, q) / det;
    if v >= -ERREUR && u + v <= 1. + ERREUR {
        produit(t.v, q) / det
    } else {
        absent
    }
}

fn point_segment(p: P, a: P, d: P) -> f64 {
    let w = moins(p, a);
    let t = if carre(d) > 0. {
        borner(produit(w, d) / carre(d), 0., 1.)
    } else {
        0.
    };
    carre(moins(w, fois(d, t)))
}

/// Distance de deux segments. Le minimum est sur une extrémité ou sur
/// la perpendiculaire commune lorsque ses deux pieds sont intérieurs.
fn proche_arete(a: P, b: P, u: P, v: P, r2: f64) -> bool {
    let d = moins(b, a);
    let e = moins(v, u);
    if point_segment(a, u, e) < r2
        || point_segment(b, u, e) < r2
        || point_segment(u, a, d) < r2
        || point_segment(v, a, d) < r2
    {
        return true;
    }
    let n = croise(d, e);
    let w = moins(u, a);
    let k = carre(n);
    if k <= 0. {
        return false;
    }
    let s = produit(croise(w, e), n);
    let t = produit(croise(w, d), n);
    s > 0. && s < k && t > 0. && t < k && produit(w, n) * produit(w, n) < r2 * k
}
fn proche_face(a: P, b: P, f: &Face, r2: f64) -> bool {
    let n = croise(f.u, f.v);
    let k = carre(n);
    let projection = |p: P| {
        let w = moins(p, f.a);
        if k <= 0. || produit(w, n) * produit(w, n) >= r2 * k {
            return false;
        }
        let s = produit(croise(w, f.v), n);
        let t = produit(croise(f.u, w), n);
        s >= 0. && t >= 0. && s + t <= k
    };
    if projection(a) || projection(b) {
        return true;
    }
    let t = intersection(a, moins(b, a), f);
    if (0. ..=1.).contains(&t) {
        return true;
    }
    let u = plus(f.a, f.u);
    let v = plus(f.a, f.v);
    proche_arete(a, b, f.a, u, r2) || proche_arete(a, b, u, v, r2) || proche_arete(a, b, v, f.a, r2)
}

/// La corde `a`-`b`, dans les axes de la caisse, passe-t-elle à moins de
/// `rayon` d'une face de la brique ? Garder les tirs licites devant ou
/// derrière la dalle : seule la partie du trajet à hauteur de la matière
/// est contrôlée ici.
pub fn longe(o: &Obstacle, mut a: P, mut b: P, rayon: f64) -> bool {
    if max_std(a.z, b.z) < -0.5 || min_std(a.z, b.z) > 0.5 {
        return false;
    }
    if a.z > b.z {
        std::mem::swap(&mut a, &mut b);
    }
    let d = moins(b, a);
    let depart = a;
    if a.z < -0.5 {
        a = plus(depart, fois(d, (-0.5 - depart.z) / d.z));
    }
    if b.z > 0.5 {
        b = plus(depart, fois(d, (0.5 - depart.z) / d.z));
    }
    let cm = |p: P| P {
        x: p.x * f64::from(o.largeur),
        y: p.y * f64::from(o.hauteur),
        z: p.z * f64::from(o.profondeur),
    };
    a = cm(a);
    b = cm(b);
    if min_std(a.x, b.x) > f64::from(o.largeur) * 0.5 + rayon
        || max_std(a.x, b.x) < -f64::from(o.largeur) * 0.5 - rayon
        || min_std(a.y, b.y) > f64::from(o.hauteur) * 0.5 + rayon
        || max_std(a.y, b.y) < -f64::from(o.hauteur) * 0.5 - rayon
    {
        return false;
    }
    let limite = rayon - 0.0001; // tangence libre, arrondi de la visée float
    MAILLAGE.iter().any(|f| {
        proche_face(
            a,
            b,
            &Face {
                a: cm(f.a),
                u: cm(f.u),
                v: cm(f.v),
            },
            limite * limite,
        )
    })
}
