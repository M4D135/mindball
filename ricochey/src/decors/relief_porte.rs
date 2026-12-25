//! Maillage purement visuel des deux faces d'un sas (`ReliefPorte.hpp`) :
//! les triangles sont découpés sur une grille de 29, pour que le relief
//! passe sans jonction en T. Les masques de jeu gardent le contour de
//! `crate::maillage`.
use crate::maillage::Sommet;
use crate::nombres::{max_std, min_std};

#[derive(Clone, Copy, Debug, Default)]
struct Point {
    x: f32,
    y: f32,
}
#[derive(Clone, Copy, Debug, Default)]
struct Polygone {
    p: [Point; 8],
    n: usize,
}
#[derive(Clone, Copy, Debug)]
struct Triangle {
    a: Point,
    b: Point,
    c: Point,
    case_xy: usize,
}
#[derive(Clone, Copy, Debug, Default)]
struct Cellule {
    aire_double: f64,
    pleine: bool,
}

/// Découpe convexe par une droite du quadrillage. Un triangle intersecté
/// par un rectangle donne au plus sept sommets, même sur une arête commune.
fn decouper(suite: &mut Polygone, coupe: f32, vertical: bool) -> Polygone {
    let mut avant = Polygone::default();
    let mut apres = Polygone::default();
    let coord = |p: Point| if vertical { p.x } else { p.y };
    if suite.n != 0 {
        let mut u = suite.p[suite.n - 1];
        for i in 0..suite.n {
            let v = suite.p[i];
            let (a, b) = (coord(u), coord(v));
            if (a < coupe && b > coupe) || (a > coupe && b < coupe) {
                let t = (coupe - a) / (b - a);
                let q = if vertical {
                    Point {
                        x: coupe,
                        y: u.y + (v.y - u.y) * t,
                    }
                } else {
                    Point {
                        x: u.x + (v.x - u.x) * t,
                        y: coupe,
                    }
                };
                avant.p[avant.n] = q;
                avant.n += 1;
                apres.p[apres.n] = q;
                apres.n += 1;
            }
            if b <= coupe {
                avant.p[avant.n] = v;
                avant.n += 1;
            }
            if b >= coupe {
                apres.p[apres.n] = v;
                apres.n += 1;
            }
            u = v;
        }
    }
    *suite = apres;
    avant
}
fn aire(a: Point, b: Point, c: Point) -> f64 {
    f64::from(b.x - a.x) * f64::from(c.y - a.y) - f64::from(b.y - a.y) * f64::from(c.x - a.x)
}

/// Densifie les deux faces de `source` (triangles de `crate::maillage`) ;
/// les sommets hors faces, repérés par `t[3]`, sont repris tels quels.
pub fn densifier(source: &[Sommet]) -> Vec<Sommet> {
    if source.is_empty() || !source.len().is_multiple_of(3) {
        return source.to_vec();
    }
    let (mut x0, mut y0, mut x1, mut y1, mut epaisseur) = (1.0e9, 1.0e9, -1.0e9, -1.0e9, 0.);
    let mut face = None;
    for v in source {
        if v.n[2] < -0.5 {
            face = Some(*v);
            x0 = min_std(x0, v.p[0]);
            y0 = min_std(y0, v.p[1]);
            x1 = max_std(x1, v.p[0]);
            y1 = max_std(y1, v.p[1]);
        }
        epaisseur = max_std(epaisseur, v.p[2]);
    }
    let Some(face) = face else {
        return source.to_vec();
    };
    if x0 >= x1 || y0 >= y1 || epaisseur <= 0. {
        return source.to_vec();
    }
    const MAX_AXE: i32 = 64;
    let nx = ((x1 - x0) / 29.).ceil() as i32;
    let nx = nx.clamp(1, MAX_AXE);
    let ny = ((y1 - y0) / 29.).ceil() as i32;
    let ny = ny.clamp(1, MAX_AXE);
    let (dx, dy) = ((x1 - x0) / nx as f32, (y1 - y0) / ny as f32);
    let x_axe = |i: i32| if i == nx { x1 } else { x0 + i as f32 * dx };
    let y_axe = |j: i32| if j == ny { y1 } else { y0 + j as f32 * dy };
    let (nx, ny) = (nx as usize, ny as usize);
    let mut cases = vec![Cellule::default(); nx * ny];
    let mut morceaux: Vec<Triangle> = Vec::with_capacity(nx * ny * 4 + source.len() / 6);
    // Les deux faces d'origine sont symétriques et leurs UV sont affines.
    // Ne jamais soustraire une deuxième fois les ouvertures qui se croisent.
    for k in (0..source.len()).step_by(3) {
        if source[k].n[2] >= -0.5 {
            continue;
        }
        let mut reste = Polygone::default();
        for i in 0..3 {
            reste.p[reste.n] = Point {
                x: source[k + i].p[0],
                y: source[k + i].p[1],
            };
            reste.n += 1;
        }
        let bas = reste.p[..3]
            .iter()
            .map(|p| p.y)
            .fold(f32::INFINITY, min_std);
        let mut j = ((bas - y0) / dy) as i32;
        if j < 0 {
            j = 0;
        }
        while (j as usize) < ny && reste.n >= 3 {
            let mut ligne = decouper(&mut reste, y_axe(j + 1), false);
            if ligne.n < 3 {
                j += 1;
                continue;
            }
            let gauche = ligne.p[..ligne.n]
                .iter()
                .map(|p| p.x)
                .fold(f32::INFINITY, min_std);
            let mut i = ((gauche - x0) / dx) as i32;
            if i < 0 {
                i = 0;
            }
            while (i as usize) < nx && ligne.n >= 3 {
                let part = decouper(&mut ligne, x_axe(i + 1), true);
                for t in 2..part.n {
                    let (a, b, c) = (part.p[0], part.p[t - 1], part.p[t]);
                    let aire2 = aire(a, b, c);
                    if aire2 <= 0. {
                        continue;
                    }
                    cases[j as usize * nx + i as usize].aire_double += aire2;
                    morceaux.push(Triangle {
                        a,
                        b,
                        c,
                        case_xy: j as usize * nx + i as usize,
                    });
                }
                i += 1;
            }
            j += 1;
        }
    }
    // Une cellule traversée par une lèvre reste plane, jusque sur les
    // diagonales. Aucune jonction en T ne peut se décoller au passage
    // du front. Pour les cellules pleines, partager les mêmes nœuds.
    let pas = nx + 1;
    let mut poids = vec![1.; pas * (ny + 1)];
    for j in 0..ny {
        for i in 0..nx {
            let cellule = &mut cases[j * nx + i];
            let plein = 2.
                * f64::from(x_axe(i as i32 + 1) - x_axe(i as i32))
                * f64::from(y_axe(j as i32 + 1) - y_axe(j as i32));
            cellule.pleine = (cellule.aire_double - plein).abs() <= plein * 2.0e-6;
            if !cellule.pleine {
                let k = j * pas + i;
                poids[k] = 0.;
                poids[k + 1] = 0.;
                poids[k + pas] = 0.;
                poids[k + pas + 1] = 0.;
            }
        }
    }
    for j in 0..=ny {
        for i in 0..=nx {
            if i == 0 || j == 0 || i == nx || j == ny {
                poids[j * pas + i] = 0.;
            }
        }
    }
    for j in 1..ny {
        for i in 1..nx {
            let k = j * pas + i;
            if poids[k] != 0.
                && (poids[k + 1] == 0.
                    || poids[k - 1] == 0.
                    || poids[k + pas] == 0.
                    || poids[k - pas] == 0.)
            {
                poids[k] = 0.62;
            }
        }
    }
    let mut sortie: Vec<Sommet> = Vec::with_capacity(nx * ny * 12 + source.len() * 2);
    let (u, v) = (face.p[3] - 0.01 * face.p[0], face.n[3] - 0.01 * face.p[1]);
    let sommet = |p: Point, w: f32| Sommet {
        p: [p.x, p.y, 0., 0.01 * p.x + u],
        n: [0., 0., -1. - w, 0.01 * p.y + v],
        t: [1., 0., 0., 0.],
    };
    let mut triangle = |a: Sommet, b: Sommet, c: Sommet| {
        sortie.push(a);
        sortie.push(b);
        sortie.push(c);
        let mut a = a;
        let mut b = b;
        let mut c = c;
        a.p[2] = epaisseur;
        b.p[2] = epaisseur;
        c.p[2] = epaisseur;
        a.n[2] *= -1.;
        b.n[2] *= -1.;
        c.n[2] *= -1.;
        sortie.push(c);
        sortie.push(b);
        sortie.push(a);
    };
    for j in 0..ny {
        for i in 0..nx {
            if !cases[j * nx + i].pleine {
                continue;
            }
            let k = j * pas + i;
            let a = sommet(
                Point {
                    x: x_axe(i as i32),
                    y: y_axe(j as i32),
                },
                poids[k],
            );
            let b = sommet(
                Point {
                    x: x_axe(i as i32 + 1),
                    y: y_axe(j as i32),
                },
                poids[k + 1],
            );
            let c = sommet(
                Point {
                    x: x_axe(i as i32 + 1),
                    y: y_axe(j as i32 + 1),
                },
                poids[k + pas + 1],
            );
            let d = sommet(
                Point {
                    x: x_axe(i as i32),
                    y: y_axe(j as i32 + 1),
                },
                poids[k + pas],
            );
            if (i + j) % 2 != 0 {
                triangle(a, b, d);
                triangle(b, c, d);
            } else {
                triangle(a, b, c);
                triangle(a, c, d);
            }
        }
    }
    for m in &morceaux {
        if !cases[m.case_xy].pleine {
            triangle(sommet(m.a, 0.), sommet(m.b, 0.), sommet(m.c, 0.));
        }
    }
    sortie.extend(source.iter().copied().filter(|p| p.t[3] != 0.));
    sortie
}
