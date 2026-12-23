//! Bobines de l'atelier magnétique (`AtelierMagnetique.hpp`), client Mac
//! seulement.
use super::{Pt, Sommet, bande, boite, pt, sommet};
use crate::nombres::{borner, min_std, sinus_cosinus};
use std::f32::consts::TAU;

/// Au loin, la version allégée suffit : l'écart passe sous le pixel.
pub fn simplifie(z_proche: f32, focale: f32, ecran_h: f32, h: f32) -> bool {
    if z_proche < 2200. {
        return false;
    }
    (3.4 * focale * ecran_h) / (2. * h * z_proche) < 0.72
}

/// Tube balayé : `point` rend position et normale pour l'abscisse et le
/// cosinus et le sinus du tour.
fn tube(
    m: &mut Vec<Sommet>,
    etapes: u8,
    flancs: u8,
    code: f32,
    point: impl Fn(f32, f32, f32) -> (Pt, Pt),
) {
    let v = |i: u8, j: u8| {
        let (t, a) = (
            f32::from(i) / f32::from(etapes),
            TAU * f32::from(j) / f32::from(flancs),
        );
        let (sin, cos) = sinus_cosinus(a);
        let (p, n) = point(t, cos, sin);
        sommet(p, code, n, 0.)
    };
    for i in 0..etapes {
        for j in 0..flancs {
            bande(m, [v(i, j), v(i + 1, j), v(i, j + 1), v(i + 1, j + 1)]);
        }
    }
}
fn anneau(m: &mut Vec<Sommet>, loin: bool, x: f32, r: f32, k: f32, code: f32) {
    let (etapes, flancs) = if loin { (12, 4) } else { (20, 5) };
    tube(m, etapes, flancs, code, |t, u, v| {
        let (s, c) = sinus_cosinus(t * TAU);
        (
            pt(x + k * u, (r + k * v) * c, (r + k * v) * s),
            pt(u, v * c, v * s),
        )
    });
}

/// Balancier mobile : pivot, leviers et contrepoids. Le client ne demande
/// jamais la version `loin`.
pub fn masselotte(loin: bool) -> Vec<Sommet> {
    let mut m = Vec::new();
    boite(&mut m, pt(0., 0., 0.), pt(0.58, 0.096, 0.09), 0.);
    for s in [-1., 1.] {
        boite(&mut m, pt(0.06, s * 0.18, 0.), pt(0.13, 0.24, 0.069), 0.);
        boite(&mut m, pt(0.06, s * 0.315, 0.), pt(0.27, 0.115, 0.179), 0.);
        boite(
            &mut m,
            pt(-0.079, s * 0.315, 0.),
            pt(0.012, 0.026, 0.106),
            3.,
        );
    }
    anneau(&mut m, loin, 0., 0.071, 0.021, 2.);
    m
}
/// Bobine fixe et son bâti. `loin` réduit le nombre de facettes.
pub fn bobine(loin: bool) -> Vec<Sommet> {
    let mut m = Vec::new();
    for s in [-1., 1.] {
        boite(&mut m, pt(0.135, s * 0.35, 0.), pt(0.36, 0.044, 0.53), 0.);
        boite(&mut m, pt(0.213, 0., s * 0.269), pt(0.16, 0.74, 0.042), 0.);
        // Isolateur de porcelaine : cinq jupes sur un noyau continu.
        let (etapes, flancs) = if loin { (15, 6) } else { (25, 8) };
        tube(&mut m, etapes, flancs, 2., |t, u, v| {
            let x = -0.116 + 0.233 * t;
            let phase = t * 5. - (t * 5.).floor();
            let bord = borner(min_std(phase * 6., (1. - phase) * 1.45), 0., 1.);
            let r = 0.017 + 0.020 * bord;
            let pente = if phase < 0.146 { -0.52 } else { 0.19 };
            (pt(x, s * 0.296 + u * r, 0.158 + v * r), pt(pente, u, v))
        });
        for k in [-1., 1.] {
            boite(
                &mut m,
                pt(k * 0.121, s * 0.296, 0.158),
                pt(0.025, 0.045, 0.045),
                0.,
            );
        }
        anneau(&mut m, loin, s * 0.226, 0.196, 0.026, 0.);
        anneau(&mut m, loin, s * 0.253, 0.193, 0.012, 2.);
    }
    // Ruban de cuivre, six tours.
    let (etapes, flancs) = if loin { (60, 4) } else { (120, 6) };
    tube(&mut m, etapes, flancs, 1., |t, u, v| {
        let (s, c) = sinus_cosinus(t * TAU * 6.);
        let r = 0.192 + 0.024 * v;
        (
            pt(-0.20 + 0.42 * t + 0.024 * u, r * c, r * s),
            pt(u, v * c, v * s),
        )
    });
    // Câble d'alimentation, derrière la bobine.
    let (etapes, flancs) = if loin { (8, 4) } else { (18, 5) };
    tube(&mut m, etapes, flancs, 4., |t, u, v| {
        let (x, y, z) = (0.20 + 0.105 * t, -0.296 + 0.356 * t * t, 0.158 + 0.185 * t);
        (
            pt(x + 0.018 * u, y + 0.019 * v, z - 0.026 * v * t),
            pt(u, v, -0.7 * v * t),
        )
    });
    m
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn detail_selon_la_distance() {
        assert!(!simplifie(1300., 511.53, 690., 260.));
        assert!(!simplifie(3100., 511.53, 690., 260.));
        assert!(simplifie(4000., 511.53, 690., 260.));
        assert!(bobine(true).len() < bobine(false).len());
    }
}
