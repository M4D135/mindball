//! Tests de visibilité et de collision de RICOCHEY C1.
use crate::surfaces::{ARBRE, BRIQUE, FACES, RACINES, SOMMETS, TRIANGLES};
use std::sync::LazyLock;

#[derive(Clone, Copy, Debug, Default)]
#[repr(C)]
pub struct P {
    pub x: f64,
    pub y: f64,
    pub z: f64,
}

#[derive(Clone, Copy, Debug, Default)]
#[repr(C)]
pub struct Compte {
    pub noeuds: u32,
    pub triangles: u32,
    pub incomplet: bool,
}

use std::f64::consts::PI;
const RAD: f64 = PI / 180.;
const MARGE: f64 = 2e-6;

#[derive(Clone, Copy)]
struct Face {
    a: P,
    u: P,
    v: P,
}

#[inline]
fn moins(a: P, b: P) -> P {
    P {
        x: a.x - b.x,
        y: a.y - b.y,
        z: a.z - b.z,
    }
}
#[inline]
fn croise(a: P, b: P) -> P {
    P {
        x: a.y * b.z - a.z * b.y,
        y: a.z * b.x - a.x * b.z,
        z: a.x * b.y - a.y * b.x,
    }
}
#[inline]
fn produit(a: P, b: P) -> f64 {
    a.x * b.x + a.y * b.y + a.z * b.z
}

pub fn local(centre: P, taille: P, rotation: P, p: P) -> P {
    let ax = rotation.x * RAD;
    let ay = rotation.y * RAD;
    let az = rotation.z * RAD;
    let cx = ax.cos();
    let sx = ax.sin();
    let cy = ay.cos();
    let sy = ay.sin();
    let cz = az.cos();
    let sz = az.sin();
    let x = p.x - centre.x;
    let y = p.y - centre.y;
    let z = p.z - centre.z;
    let u = cz * x + sz * y;
    let v = -sz * x + cz * y;
    P {
        x: (cy * u - sy * z) / taille.x,
        y: (cx * v + sx * (sy * u + cy * z)) / taille.y,
        z: (-sx * v + cx * (sy * u + cy * z)) / taille.z,
    }
}

// Plans des facettes de la sphère (96 secteurs, 48 bandes)
#[derive(Clone, Copy)]
struct Bande {
    inverse_norme: f64,
    y: f64,
    limite: f64,
}

static AZIMUT: LazyLock<[P; 96]> = LazyLock::new(|| {
    let mut out = [P::default(); 96];
    let n = 96u32;
    for (j, cellule) in out.iter_mut().enumerate() {
        let angle = (j as f64 + 0.5) * 2. * PI / n as f64;
        *cellule = P {
            x: angle.cos(),
            y: 0.,
            z: angle.sin(),
        };
    }
    out
});

static BANDES: LazyLock<[Bande; 48]> = LazyLock::new(|| {
    let mut out = [Bande {
        inverse_norme: 0.,
        y: 0.,
        limite: 0.,
    }; 48];
    let m = 48u32;
    let n = 96u32;
    for (k, cellule) in out.iter_mut().enumerate() {
        let a = (k as f64 / m as f64 - 0.5) * PI;
        let b = ((k as f64 + 1.) / m as f64 - 0.5) * PI;
        let y0 = 0.5 * a.sin();
        let y1 = 0.5 * b.sin();
        let cos_secteur = (PI / n as f64).cos();
        let r0 = 0.5 * a.cos() * cos_secteur;
        let r1 = 0.5 * b.cos() * cos_secteur;
        let pente = (r1 - r0) / (y1 - y0);
        let i = 1. / 1f64.hypot(pente);
        *cellule = Bande {
            inverse_norme: i,
            y: -pente * i,
            limite: (r0 - pente * y0) * i,
        };
    }
    out
});

// Normales des anneaux Cône/Cylindre (48 secteurs)
static NORMALES: LazyLock<[P; 48]> = LazyLock::new(|| {
    let mut out = [P::default(); 48];
    for (i, cellule) in out.iter_mut().enumerate() {
        let theta = (i as f64 + 0.5) * 2. * PI / 48.;
        *cellule = P {
            x: theta.cos(),
            y: theta.sin(),
            z: 0.,
        };
    }
    out
});

pub fn coupe(forme: u32, a: P, b: P) -> bool {
    let mut lo = 0.;
    let mut hi = 1.;
    // Demi-espace n.p <= d restreint le segment [a,b]
    let mut demi_espace = |n: P, d: f64| -> bool {
        let f = |p: P| n.x * p.x + n.y * p.y + n.z * p.z - d;
        let gauche = f(a);
        let droite = f(b);
        let eps = 2e-6;
        let x = gauche + eps;
        let y = droite + eps;
        if x > 0. && y > 0. {
            return false;
        }
        if x <= 0. && y <= 0. {
            return true;
        }
        let t = x / (x - y);
        if x > 0. {
            if t > lo {
                lo = t;
            }
        } else {
            if t < hi {
                hi = t;
            }
        }
        lo <= hi
    };

    if forme == 4 {
        // Sphère : raccourcis externe/interne puis plans des facettes
        let d = P {
            x: b.x - a.x,
            y: b.y - a.y,
            z: b.z - a.z,
        };
        let l2 = d.x * d.x + d.y * d.y + d.z * d.z;
        let t = if l2 > 0. {
            let v = -(a.x * d.x + a.y * d.y + a.z * d.z) / l2;
            v.clamp(0., 1.)
        } else {
            0.
        };

        let q = P {
            x: a.x + t * d.x,
            y: a.y + t * d.y,
            z: a.z + t * d.z,
        };
        let r2 = q.x * q.x + q.y * q.y + q.z * q.z;
        if r2 >= 0.25 {
            return false;
        }
        if r2 < 0.499 * 0.499 {
            return true;
        }
        for bande in BANDES.iter() {
            for dir in AZIMUT.iter() {
                let n = P {
                    x: dir.x * bande.inverse_norme,
                    y: bande.y,
                    z: dir.z * bande.inverse_norme,
                };
                if !demi_espace(n, bande.limite) {
                    return false;
                }
            }
        }
        return true;
    }

    for n in [
        P {
            x: 1.,
            y: 0.,
            z: 0.,
        },
        P {
            x: -1.,
            y: 0.,
            z: 0.,
        },
        P {
            x: 0.,
            y: 1.,
            z: 0.,
        },
        P {
            x: 0.,
            y: -1.,
            z: 0.,
        },
        P {
            x: 0.,
            y: 0.,
            z: 1.,
        },
        P {
            x: 0.,
            y: 0.,
            z: -1.,
        },
    ] {
        if !demi_espace(n, 0.5) {
            return false;
        }
    }
    if forme == 0 {
        return true;
    }
    if forme == 1 {
        for n in [
            P {
                x: 1.,
                y: 0.,
                z: -0.5,
            },
            P {
                x: -1.,
                y: 0.,
                z: -0.5,
            },
            P {
                x: 0.,
                y: 1.,
                z: -0.5,
            },
            P {
                x: 0.,
                y: -1.,
                z: -0.5,
            },
        ] {
            if !demi_espace(n, 0.25) {
                return false;
            }
        }
        return true;
    }
    // Cône (2) / Cylindre (3)
    let r = 0.5 * (PI / 48.).cos();
    let cone = forme == 2;
    for n in NORMALES.iter() {
        let mut n = *n;
        if cone {
            n.z = -r;
        }
        if !demi_espace(n, if cone { r * 0.5 } else { r }) {
            return false;
        }
    }
    true
}

fn sommet_brique(i: usize) -> P {
    let s = BRIQUE[i];
    P {
        x: s[0] as f64 * 1e-6,
        y: s[1] as f64 * 1e-6,
        z: s[2] as f64 * 1e-6,
    }
}

fn sommet_bumper(i: usize) -> P {
    let s = SOMMETS[i];
    P {
        x: s[0] as f64 * 1e-6,
        y: s[1] as f64 * 1e-6,
        z: s[2] as f64 * 1e-6,
    }
}

static MAILLAGE: LazyLock<Vec<Face>> = LazyLock::new(|| {
    let mut t = Vec::with_capacity(FACES.len());
    for v in FACES.iter() {
        let a = sommet_brique(v[0] as usize);
        t.push(Face {
            a,
            u: moins(sommet_brique(v[1] as usize), a),
            v: moins(sommet_brique(v[2] as usize), a),
        });
    }
    t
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

fn racines(o: P, d: P, min: f64, max: f64) -> Vec<f64> {
    let mut r = Vec::new();
    for face in MAILLAGE.iter() {
        let t = intersection(o, d, face);
        if t > min && t < max {
            r.push(t);
        }
    }
    r.sort_by(|a, b| a.partial_cmp(b).unwrap());
    r.dedup_by(|suivante, precedente| *suivante - *precedente < 1e-7);
    r
}

fn dedans_brique(p: P) -> bool {
    for d in [
        P {
            x: 3.17,
            y: 0.239,
            z: 0.647,
        },
        P {
            x: 0.281,
            y: 4.812,
            z: 0.975,
        },
        P {
            x: 0.581,
            y: 0.213,
            z: 3.737,
        },
    ] {
        let r = racines(p, d, -MARGE, 2.);
        if r.is_empty() || r[0] < MARGE || r.len().is_multiple_of(2) {
            return false;
        }
    }
    true
}

pub fn brique_dedans(p: P) -> bool {
    dedans_brique(p)
}

pub fn brique_coupe(a: P, b: P) -> bool {
    if !coupe(0, a, b) {
        return false;
    }
    if dedans_brique(a) {
        return true;
    }
    let d = moins(b, a);
    if produit(d, d) < 1e-20 {
        return false;
    }
    if dedans_brique(b) {
        return true;
    }
    let mut r = racines(a, d, 0., 1.);
    let mut gauche = 0.;
    r.push(1.);
    for droite in r {
        let t = (gauche + droite) * 0.5;
        if droite - gauche > 1e-7 {
            let q = P {
                x: a.x + t * d.x,
                y: a.y + t * d.y,
                z: a.z + t * d.z,
            };
            if dedans_brique(q) {
                return true;
            }
        }
        gauche = droite;
    }
    false
}

// Arbre du bumper : 9 i32 par nœud (ax,ay,az,bx,by,bz,premier,quantite,droite)
fn intervalle(n: &[i32; 9], p: P, d: P, lo: &mut f64, hi: &mut f64, delta: f64) -> bool {
    let mini = [
        1e-6 * n[0] as f64 - delta,
        1e-6 * n[1] as f64 - delta,
        1e-6 * n[2] as f64 - delta,
    ];
    let maxi = [
        1e-6 * n[3] as f64 + delta,
        1e-6 * n[4] as f64 + delta,
        1e-6 * n[5] as f64 + delta,
    ];
    let point = [p.x, p.y, p.z];
    let vitesse = [d.x, d.y, d.z];
    for i in 0..3 {
        if vitesse[i].abs() < 1e-15 {
            if point[i] < mini[i] || point[i] > maxi[i] {
                return false;
            }
        } else {
            let mut a = (mini[i] - point[i]) / vitesse[i];
            let mut b = (maxi[i] - point[i]) / vitesse[i];
            if a > b {
                std::mem::swap(&mut a, &mut b);
            }
            if a > *lo {
                *lo = a;
            }
            if b < *hi {
                *hi = b;
            }
            if *lo > *hi {
                return false;
            }
        }
    }
    true
}

pub fn bumper_possible(a: P, b: P, delta: f64) -> bool {
    let d = moins(b, a);
    for r in RACINES.iter() {
        let mut lo = 0.;
        let mut hi = 1.;
        let n = &ARBRE[*r as usize];
        if intervalle(n, a, d, &mut lo, &mut hi, delta + 4e-6) {
            return true;
        }
    }
    false
}

const BUDGET_NOEUDS: u32 = 4096;
const BUDGET_TRIANGLES: u32 = 4096;

fn parcours(
    r: usize,
    p: P,
    d: P,
    compte: &mut Compte,
    ts: &mut [f64; 64],
    taille: &mut usize,
) -> bool {
    if compte.noeuds >= BUDGET_NOEUDS {
        compte.incomplet = true;
        return false;
    }
    compte.noeuds += 1;
    let n = &ARBRE[r];
    let mut lo = -MARGE;
    let mut hi = 2.;
    if !intervalle(n, p, d, &mut lo, &mut hi, 4e-6) {
        return true;
    }
    let quantite = n[7] as usize;
    if quantite == 0 {
        let premier = n[6] as usize;
        let droite = n[8] as usize;
        return parcours(premier, p, d, compte, ts, taille)
            && parcours(droite, p, d, compte, ts, taille);
    }
    let premier = n[6] as usize;
    for t in &TRIANGLES[premier..premier + quantite] {
        if compte.triangles >= BUDGET_TRIANGLES {
            compte.incomplet = true;
            return false;
        }
        compte.triangles += 1;
        let a = sommet_bumper(t[0] as usize);
        let face = Face {
            a,
            u: moins(sommet_bumper(t[1] as usize), a),
            v: moins(sommet_bumper(t[2] as usize), a),
        };
        let t_ray = intersection(p, d, &face);
        if t_ray > -MARGE && t_ray < MARGE {
            return false;
        }
        if !(MARGE..2.).contains(&t_ray) {
            continue;
        }
        if *taille == 64 {
            compte.incomplet = true;
            return false;
        }
        ts[*taille] = t_ray;
        *taille += 1;
    }
    true
}

pub fn bumper_dedans(p: P, compte: &mut Compte) -> bool {
    for racine in RACINES.iter() {
        let r = *racine as usize;
        let mut lo = 0.;
        let mut hi = 0.;
        let n = &ARBRE[r];
        if !intervalle(
            n,
            p,
            P {
                x: 0.,
                y: 0.,
                z: 0.,
            },
            &mut lo,
            &mut hi,
            4e-6,
        ) {
            continue;
        }
        let mut interieur = true;
        for d in [
            P {
                x: 3.17,
                y: 0.239,
                z: 0.647,
            },
            P {
                x: 0.281,
                y: 4.812,
                z: 0.975,
            },
            P {
                x: 0.581,
                y: 0.213,
                z: 3.737,
            },
        ] {
            let mut ts = [0.; 64];
            let mut taille = 0usize;
            if !parcours(r, p, d, compte, &mut ts, &mut taille) {
                interieur = false;
                break;
            }
            let slice = &mut ts[..taille];
            slice.sort_by(|a, b| a.partial_cmp(b).unwrap());
            let mut fin = usize::from(taille != 0);
            for i in 1..taille {
                if slice[i] - slice[fin - 1] >= 1e-7 {
                    slice[fin] = slice[i];
                    fin += 1;
                }
            }
            if fin % 2 == 0 {
                interieur = false;
                break;
            }
        }
        if interieur {
            return true;
        }
        if compte.incomplet {
            return false;
        }
    }
    false
}

// 26 plans-support prudents de la brique mobile, avec marge 4e-6
struct Plan {
    n: P,
    d: f64,
}

static PLANS_BRIQUE: LazyLock<Vec<Plan>> = LazyLock::new(|| {
    let mut p = Vec::with_capacity(26);
    for x in -1..=1 {
        for y in -1..=1 {
            for z in -1..=1 {
                if x == 0 && y == 0 && z == 0 {
                    continue;
                }
                let k = 1. / ((x * x + y * y + z * z) as f64).sqrt();
                let n = P {
                    x: x as f64 * k,
                    y: y as f64 * k,
                    z: z as f64 * k,
                };
                let mut d: f64 = -1.;
                for v in BRIQUE.iter() {
                    let pt = P {
                        x: v[0] as f64 * 1e-6,
                        y: v[1] as f64 * 1e-6,
                        z: v[2] as f64 * 1e-6,
                    };
                    let val = produit(n, pt);
                    if val > d {
                        d = val;
                    }
                }
                p.push(Plan { n, d: d + 4e-6 });
            }
        }
    }
    p
});

pub fn brique_possible(a: P, b: P, delta: f64) -> bool {
    let mut lo = 0.;
    let mut hi = 1.;
    for pl in PLANS_BRIQUE.iter() {
        let x = produit(pl.n, a) - pl.d - delta;
        let y = produit(pl.n, b) - pl.d - delta;
        if x > 0. && y > 0. {
            return false;
        }
        if x <= 0. && y <= 0. {
            continue;
        }
        let t = x / (x - y);
        if x > 0. {
            if t > lo {
                lo = t;
            }
        } else {
            if t < hi {
                hi = t;
            }
        }
        if lo > hi {
            return false;
        }
    }
    true
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn coins_et_traversees_de_la_brique() {
        let coin = |z| P {
            x: 0.49,
            y: 0.49,
            z,
        };
        assert!(coupe(0, coin(0.13), coin(0.19)));
        assert!(!brique_coupe(coin(0.13), coin(0.19)));
        assert!(brique_coupe(coin(-0.13), coin(-0.19)));
        assert!(brique_dedans(P::default()));
        assert!(brique_coupe(
            P {
                x: -0.372169167,
                y: -0.203094806,
                z: -0.482049290
            },
            P {
                x: -0.364293487,
                y: -0.196624005,
                z: -0.469164351
            }
        ));
    }
    #[test]
    fn budget_epuise_ne_valide_pas_de_contact() {
        let mut compte = Compte {
            noeuds: BUDGET_NOEUDS,
            ..Compte::default()
        };
        let mut ts = [0.; 64];
        assert!(!parcours(
            0,
            P::default(),
            P::default(),
            &mut compte,
            &mut ts,
            &mut 0
        ));
        assert!(compte.incomplet);
        assert_eq!((compte.noeuds, compte.triangles), (BUDGET_NOEUDS, 0));
    }
}
