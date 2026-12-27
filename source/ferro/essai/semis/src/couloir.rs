//! Repère commun à la perception et à la trajectoire de la boule.
pub(crate) const R: f64 = 2750.;
pub(crate) const DEMI: f64 = 800.;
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
        let u = s.min(LONGUEUR - s).clamp(0., DEMI);
        let (sin, cos) = (u / rayon).sin_cos();
        let mut x = rayon * (1. - cos);
        let mut z = rayon * sin;
        if s > DEMI {
            let (sd, cd) = (DEMI / rayon).sin_cos();
            x = rayon * (1. - cd) * 2. - x;
            z = rayon * sd * 2. - z;
        }
        z += s - s.clamp(0., LONGUEUR);
        Self { x, z, cos, sin }
    }

    pub(crate) fn monde(self, u: f32) -> (f64, f64) {
        (
            self.x + self.cos * f64::from(u),
            self.z - self.sin * f64::from(u),
        )
    }
}
