//! Vue tangentielle des deux arcs du couloir. Le plan de chaque section
//! reste droit dans la simulation. Seule sa projection tourne à l'écran.
use super::piste::lerp;
use super::projection::Vue;

#[derive(Clone, Copy)]
pub(super) struct Repere {
    x: f64,
    z: f64,
    cos: f64,
    sin: f64,
}

impl Repere {
    // Même construction en double précision que viragevoyage::pose.
    fn nouveau(s: f64, rayon: f64) -> Self {
        let u = s.min(1600. - s).clamp(0., 800.);
        let (sin, cos) = (u / rayon).sin_cos();
        let mut x = rayon * (1. - cos);
        let mut z = rayon * sin;
        if s > 800. {
            let (sd, cd) = (800. / rayon).sin_cos();
            x = rayon * (1. - cd) * 2. - x;
            z = rayon * sd * 2. - z;
        }
        z += s - s.clamp(0., 1600.);
        Self { x, z, cos, sin }
    }

    fn monde(self, u: f32) -> (f64, f64) {
        (
            self.x + self.cos * f64::from(u),
            self.z - self.sin * f64::from(u),
        )
    }
}

pub(super) struct Courbe<'a> {
    vue: &'a Vue,
    axe: (f32, f32),
    gain: f32,
    rayon: f64,
    oeil: Repere,
    origine: (f64, f64),
    lateral: f32,
}

impl<'a> Courbe<'a> {
    pub(super) fn nouvelle(vue: &'a Vue) -> Self {
        let sens = (vue.monde[3] * 0.1) as i32;
        let (gain, rayon) = if sens == 0 {
            (1., 4800.)
        } else {
            (vue.monde[3] - sens as f32 * 10., 2750.)
        };
        let axe = match sens {
            ..=1 => (1., 0.),
            2 => (0., -1.),
            3 => (-1., 0.),
            4 => (0., 1.),
            _ => (0., 0.),
        };
        let [x, y, z, depart] = vue.oeil;
        let lateral = x * axe.0 + y * axe.1;
        let oeil = Repere::nouveau(f64::from(z) - f64::from(depart), rayon);
        Self {
            vue,
            axe,
            gain,
            rayon,
            oeil,
            origine: oeil.monde(lateral),
            lateral,
        }
    }

    #[inline]
    pub(super) fn section(&self, z: f32) -> Repere {
        Repere::nouveau(f64::from(z) - f64::from(self.vue.oeil[3]), self.rayon)
    }

    #[inline]
    pub(super) fn relatif(&self, objet: Repere, x: f32, y: f32, z: f32) -> [f32; 3] {
        let (ax, ay) = self.axe;
        let u = x * ax + y * ay;
        let (px, pz) = objet.monde(u);
        let dx = px - self.origine.0;
        let dz = pz - self.origine.1;
        let cote = (dx * self.oeil.cos - dz * self.oeil.sin) as f32;
        let avant = (dx * self.oeil.sin + dz * self.oeil.cos) as f32;
        let correction = self.gain * (cote - (u - self.lateral));
        [
            x - self.vue.oeil[0] + ax * correction,
            y - self.vue.oeil[1] + ay * correction,
            lerp(z - self.vue.oeil[2], avant, self.gain),
        ]
    }
}

// L'œil et les deux faces suffisent aux huit coins du sas ou de la raquette.
#[unsafe(no_mangle)]
pub extern "C" fn trip_cadre_virage(vue: &Vue, boite: &[f32; 6], sortie: &mut [f32; 4]) {
    let courbe = Courbe::nouvelle(vue);
    let [x, y, rx, ry, face, dos] = *boite;
    let [largeur, hauteur, focale, _] = vue.projection;
    let (mut x0, mut y0, mut x1, mut y1) = (
        f32::INFINITY,
        f32::INFINITY,
        f32::NEG_INFINITY,
        f32::NEG_INFINITY,
    );
    for z in [face, dos] {
        let section = courbe.section(z);
        for cote in [x - rx, x + rx] {
            for haut in [y - ry, y + ry] {
                let [px, py, pz] = courbe.relatif(section, cote, haut, z);
                let sy = 0.5 * focale / (vue.monde[1] * pz.max(2.));
                let u = 0.5 + px * sy * hauteur / largeur;
                let v = 0.5 + py * sy;
                x0 = x0.min(u);
                y0 = y0.min(v);
                x1 = x1.max(u);
                y1 = y1.max(v);
            }
        }
    }
    *sortie = [x0, y0, x1, y1];
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn le_cadre_contient_les_deux_faces_et_reste_asymetrique() {
        for sens in 1..=4 {
            let v = Vue {
                projection: [1440., 900., 520., 0.],
                monde: [462., 260., 0., (sens * 10 + 1) as f32],
                oeil: [0., 0., 150., 200.],
            };
            let mut r = [0.; 4];
            trip_cadre_virage(&v, &[0., 0., 35., 65., 1010., 1420.], &mut r);
            let [x0, y0, x1, y1] = r;
            assert!(x0 < x1 && y0 < y1);
            let (cx, cy) = (x0 + x1 - 1., y0 + y1 - 1.);
            assert!(match sens {
                1 => cx > 0.,
                2 => cy < 0.,
                3 => cx < 0.,
                _ => cy > 0.,
            });
            let c = Courbe::nouvelle(&v);
            for z in [1010., 1420.] {
                for x in [-35., 35.] {
                    for y in [-65., 65.] {
                        let [a, b, d] = c.relatif(c.section(z), x, y, z);
                        let u = 0.5 + a / d * 0.625;
                        let v = 0.5 + b / d;
                        assert!((x0 - 1e-6..=x1 + 1e-6).contains(&u));
                        assert!((y0 - 1e-6..=y1 + 1e-6).contains(&v));
                    }
                }
            }
        }
    }
}
