//! Repère commun à la perception et à la trajectoire de la boule.
pub(crate) const R: f64 = 10000.;
pub(crate) const DEMI: f64 = 1600.;
pub(crate) const LONGUEUR: f64 = 2. * DEMI;

#[derive(Clone, Copy)]
pub(crate) struct Repere {
    pub(crate) x: f64,
    pub(crate) z: f64,
    pub(crate) cos: f64,
    pub(crate) sin: f64,
}

impl Repere {
    // Même construction en double précision que viragevoyage::pose.
    pub(crate) fn nouveau(s: f64, rayon: f64) -> Self {
        // Le tracé historique de Voyage conserve ses deux arcs de 8 m.
        let demi = if rayon == R { DEMI } else { 800. };
        let longueur = 2. * demi;
        let u = s.min(longueur - s).clamp(0., demi);
        let (sin, cos) = (u / rayon).sin_cos();
        let mut x = rayon * (1. - cos);
        let mut z = rayon * sin;
        if s > demi {
            let (sd, cd) = (demi / rayon).sin_cos();
            x = rayon * (1. - cd) * 2. - x;
            z = rayon * sd * 2. - z;
        }
        z += s - s.clamp(0., longueur);
        Self { x, z, cos, sin }
    }

    pub(crate) fn monde(self, u: f32) -> (f64, f64) {
        (
            self.x + self.cos * f64::from(u),
            self.z - self.sin * f64::from(u),
        )
    }
}
