//! Borne d'arcade fantôme (`ArcadeFantome.hpp`), client Mac seulement.
use super::{Sommet, bande, boite, pt, sommet};

/// Une borne entière, avant sa mise à l'échelle. `p.w` porte la matière et,
/// sur l'écran, l'abscisse ; `n.w` l'ordonnée de l'écran.
pub fn vitrine() -> Vec<Sommet> {
    let mut m = Vec::new();
    let mut bloc = |p: [f32; 3], t: [f32; 3], code| {
        boite(&mut m, pt(p[0], p[1], p[2]), pt(t[0], t[1], t[2]), code);
    };
    // Coque, bandeau et porte de service.
    bloc([0.075, 0., 0.], [0.60, 0.91, 0.86], 0.);
    bloc([-0.014, 0.34, 0.], [0.50, 0.225, 0.90], 0.);
    bloc([-0.265, 0.35, 0.], [0.052, 0.13, 0.61], 0.);
    for i in -2..=2 {
        bloc([-0.296, 0.349, i as f32 * 0.093], [0.012, 0.026, 0.069], 4.);
    }
    bloc([-0.04, 0.46, 0.], [0.66, 0.05, 1.], 0.);
    // Pupitre, manche et boutons.
    bloc([-0.28, 0.14, 0.], [0.30, 0.065, 0.83], 1.);
    bloc([-0.43, 0.145, 0.], [0.021, 0.034, 0.78], 3.);
    bloc([-0.362, 0.063, -0.163], [0.054, 0.115, 0.047], 1.);
    bloc([-0.362, 0.013, -0.163], [0.073, 0.032, 0.070], 3.);
    for z in [0.05, 0.148, 0.248] {
        bloc([-0.328, 0.096, z], [0.061, 0.033, 0.054], 3.);
    }
    // Cadre de l'écran et enseigne.
    for signe in [-1., 1.] {
        bloc([-0.237, -0.145, signe * 0.383], [0.068, 0.46, 0.094], 1.);
    }
    for cote in [-0.364, 0.071] {
        bloc([-0.237, cote, 0.], [0.068, 0.053, 0.69], 1.);
    }
    bloc([-0.228, -0.415, 0.], [0.070, 0.082, 0.843], 3.);
    let tube = |u: u8, v: u8| {
        let (a, b) = (f32::from(u) / 12., f32::from(v) / 8.);
        let (x, y) = (2. * a - 1., 2. * b - 1.);
        let souple = 0.083 * (x * x + 0.78 * y * y);
        let p = pt(-0.329 + souple, -0.145 + 0.207 * y, 0.337 * x);
        sommet(p, 2. + a * 0.48, pt(-1., 0.31 * y, 0.37 * x), b)
    };
    for u in 0..12 {
        for v in 0..8 {
            bande(
                &mut m,
                [
                    tube(u, v),
                    tube(u + 1, v),
                    tube(u, v + 1),
                    tube(u + 1, v + 1),
                ],
            );
        }
    }
    m
}
