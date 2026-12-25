//! Préparation des formes du décor (`ReliefSolide.hpp`) : une arête est
//! coupée au milieu selon sa longueur seule, donc les deux faces partagent
//! la coupe. Les sommets, creux des briques, normales et UV viennent du
//! modèle réel.
use super::Sommet;
use crate::decors::relief;
use crate::nombres::{hypot3, max_std};
use ferro_rendu::V4;

fn milieu(a: V4, b: V4) -> V4 {
    V4(std::array::from_fn(|i| (a.0[i] + b.0[i]) * 0.5))
}
fn distance(a: &Sommet, b: &Sommet) -> f32 {
    let (x, y, z) = (
        a.p.0[0] - b.p.0[0],
        a.p.0[1] - b.p.0[1],
        a.p.0[2] - b.p.0[2],
    );
    x * x + y * y + z * z
}
fn triangle(resultat: &mut Vec<Sommet>, a: Sommet, b: Sommet, c: Sommet, niveau: i32) {
    let (ab, bc, ca) = (distance(&a, &b), distance(&b, &c), distance(&c, &a));
    if niveau < 12 && max_std(max_std(ab, bc), ca) > 0.08 * 0.08 {
        let couper = |resultat: &mut Vec<Sommet>, x: Sommet, y: Sommet, z: Sommet| {
            let m = Sommet {
                p: milieu(x.p, y.p),
                n: milieu(x.n, y.n),
            };
            triangle(resultat, x, m, z, niveau + 1);
            triangle(resultat, m, y, z, niveau + 1);
        };
        if ab >= bc && ab >= ca {
            couper(resultat, a, b, c);
        } else if bc >= ca {
            couper(resultat, b, c, a);
        } else {
            couper(resultat, c, a, b);
        }
    } else {
        resultat.push(a);
        resultat.push(b);
        resultat.push(c);
    }
}

/// Subdivise chaque triangle de `sommets` jusqu'à des arêtes de 0,08.
pub fn densifier(sommets: &[Sommet]) -> Vec<Sommet> {
    let mut resultat = Vec::new();
    for i in (0..sommets.len()).step_by(3) {
        if i + 2 >= sommets.len() {
            break;
        }
        triangle(&mut resultat, sommets[i], sommets[i + 1], sommets[i + 2], 0);
    }
    resultat
}

/// L'onde peut soulever un objet de centre `centre` et de taille `taille`.
pub fn atteint(centre: V4, taille: V4, onde: V4) -> bool {
    if onde.0[3] <= 0.001 || onde.0[3] >= 1.001 {
        return false;
    }
    let d = hypot3(
        centre.0[0] - onde.0[0],
        centre.0[1] - onde.0[1],
        centre.0[2] - onde.0[2],
    );
    let r = 0.5 * hypot3(taille.0[0], taille.0[1], taille.0[2]);
    let front = relief::rayon(onde.0[3] - 0.001);
    d - r < front && d + r > front - relief::Reglage::de(super::Plateforme::Mac).train
}

/// L'onde peut soulever une dalle de cote `z` et d'épaisseur `epaisseur`.
pub fn dalle(z: f32, epaisseur: f32, onde: V4) -> bool {
    if onde.0[3] <= 0.001 || onde.0[3] >= 1.001 {
        return false;
    }
    let rayon = relief::rayon(onde.0[3] - 0.001);
    z < onde.0[2] + rayon && z + epaisseur > onde.0[2] - rayon
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn face_unitaire_densifiee() {
        let n = V4([0., 0., -1., 0.]);
        let face = [
            Sommet {
                p: V4([-0.5, -0.5, -0.5, 0.]),
                n,
            },
            Sommet {
                p: V4([-0.5, 0.5, -0.5, 0.]),
                n,
            },
            Sommet {
                p: V4([0.5, 0.5, -0.5, 0.]),
                n,
            },
        ];
        let v = densifier(&face);
        assert!(v.len() > 3 && v.len().is_multiple_of(3));
        for t in v.chunks_exact(3) {
            let (a, b, c) = (t[0].p.0, t[1].p.0, t[2].p.0);
            assert!((b[1] - a[1]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[1] - a[1]) > 0.);
            assert!(t.iter().all(|s| s.p.0[2] == -0.5 && s.n.0[2] == -1.));
        }
    }
    #[test]
    fn seuils_d_onde() {
        let onde = V4([0., 0., 0., 0.5]);
        assert!(atteint(
            V4([0., 0., 900., 0.]),
            V4([10., 10., 10., 0.]),
            onde
        ));
        assert!(!atteint(
            V4([0., 0., 900., 0.]),
            V4([10., 10., 10., 0.]),
            V4([0., 0., 0., 0.])
        ));
        assert!(dalle(0., 100., onde));
        assert!(!dalle(10_000., 100., onde));
    }
}
