//! Masques de réfraction C1. Le repère tangent est calculé dans la même
//! précision que la physique du tunnel, puis transmis aux calculs en f32.
use crate::voyage::{Repere, pose};
#[derive(Clone, Copy, Debug, Default)]
#[repr(C)]
pub struct Zone {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub w: f32,
}
impl Zone {
    fn boite(self) -> Self {
        Self {
            x: 0.5 * (self.x + self.z),
            y: 0.5 * (self.y + self.w),
            z: 0.5 * (self.z - self.x),
            w: 0.5 * (self.w - self.y),
        }
    }
    fn coins() -> Self {
        Self {
            x: f32::INFINITY,
            y: f32::INFINITY,
            z: f32::NEG_INFINITY,
            w: f32::NEG_INFINITY,
        }
    }
}
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Camera {
    pub oeil: Zone,
    pub largeur: f32,
    pub hauteur: f32,
    pub focale: f32,
    pub monde: f32,
}
impl Camera {
    fn actif(self, fond: f32) -> bool {
        self.oeil.w > 0. && fond > self.oeil.w && self.oeil.z < self.oeil.w + 1600.
    }
    fn relatif(self, x: f32, z: f32) -> [f32; 2] {
        let repere = |z: f32| pose(f64::from(z) - f64::from(self.oeil.w));
        let monde = |r: &Repere, x: f32| r.centre + r.droite * f64::from(x);
        let oeil = repere(self.oeil.z);
        let d = monde(&repere(z), x) - monde(&oeil, self.oeil.x);
        [d.dot(oeil.droite) as f32, d.dot(oeil.avant) as f32]
    }
    fn invalide(self) -> bool {
        self.largeur <= 0. || self.hauteur <= 0. || self.monde <= 0.
    }
    fn bille(self, b: Zone, taille: Zone) -> Option<Zone> {
        let [dx, z] = if self.actif(b.z) {
            self.relatif(b.x, b.z)
        } else {
            [b.x - self.oeil.x, b.z - self.oeil.z]
        };
        if z <= 2. || self.invalide() {
            return None;
        }
        let echelle = self.focale / self.monde;
        let aspect = self.hauteur / self.largeur;
        let dy = b.y - self.oeil.y;
        let x = 0.5 + 0.5 * dx * echelle * aspect / z;
        let y = 0.5 + 0.5 * dy * echelle / z;
        let monde = 0.5 * taille.x.max(taille.y).max(taille.z);
        let projete = 0.5 * echelle * monde / 2f32.max(z - monde);
        let rayon = 0.075f32
            .max(projete * ((1. + dx.abs() / z) * aspect * 1.15).hypot(1. + dy.abs() / z) + 0.012);
        if x + rayon / 1.15 < 0. || x - rayon / 1.15 > 1. || y + rayon < 0. || y - rayon > 1. {
            return None;
        }
        Some(Zone {
            x,
            y,
            z: rayon,
            w: 0.,
        })
    }
    // Protéger les huit coins des deux faces, jamais seulement le centre.
    fn courbe(self, q: Zone, face: f32, dos: f32) -> Zone {
        let mut r = Zone::coins();
        for z in [face, dos] {
            for cote in [q.x - q.z, q.x + q.z] {
                let [x, p] = self.relatif(cote, z);
                let sy = 0.5 * self.focale / (self.monde * 2f32.max(p));
                let u = 0.5 + x * sy * self.hauteur / self.largeur;
                r.x = r.x.min(u);
                r.z = r.z.max(u);
                r.y = r.y.min(0.5 + (q.y - q.w - self.oeil.y) * sy);
                r.w = r.w.max(0.5 + (q.y + q.w - self.oeil.y) * sy);
            }
        }
        r
    }
    fn passage(self, h: Zone, rotation: f32, face: f32, epaisseur: f32) -> Option<Zone> {
        let z = face - self.oeil.z;
        if z + epaisseur <= 2. || self.invalide() {
            return None;
        }
        let a = rotation * std::f32::consts::PI / 180.;
        let co = a.cos().abs();
        let si = a.sin().abs();
        let rx = 0.5 * (co * h.z + si * h.w) + 12.;
        let ry = 0.5 * (si * h.z + co * h.w) + 12.;
        let r = if self.actif(face + epaisseur) {
            self.courbe(
                Zone {
                    x: h.x,
                    y: h.y,
                    z: rx,
                    w: ry,
                },
                face,
                face + epaisseur,
            )
        } else {
            let mut r = Zone::coins();
            for d in [2f32.max(z), 2f32.max(z + epaisseur)] {
                let sy = 0.5 * self.focale / (self.monde * d);
                let sx = sy * self.hauteur / self.largeur;
                r.x = r.x.min(0.5 + (h.x - rx - self.oeil.x) * sx);
                r.z = r.z.max(0.5 + (h.x + rx - self.oeil.x) * sx);
                r.y = r.y.min(0.5 + (h.y - ry - self.oeil.y) * sy);
                r.w = r.w.max(0.5 + (h.y + ry - self.oeil.y) * sy);
            }
            r
        };
        if r.z <= 0. || r.x >= 1. || r.w <= 0. || r.y >= 1. {
            return None;
        }
        Some(
            Zone {
                x: r.x.clamp(0., 1.),
                y: r.y.clamp(0., 1.),
                z: r.z.clamp(0., 1.),
                w: r.w.clamp(0., 1.),
            }
            .boite(),
        )
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_optique_actif(c: Camera, fond: f32) -> bool {
    c.actif(fond)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_optique_bille(c: Camera, b: Zone, taille: Zone) -> Zone {
    c.bille(b, taille).unwrap_or_default()
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_optique_passage(
    c: Camera,
    h: Zone,
    rotation: f32,
    z: f32,
    epaisseur: f32,
) -> Zone {
    c.passage(h, rotation, z, epaisseur).unwrap_or(Zone {
        z: -1.,
        ..Default::default()
    })
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_optique_raquette(c: Camera, q: Zone, z: f32, demi: f32) -> Zone {
    c.courbe(q, z - demi, z + demi).boite()
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_optique_union(v: Zone, p: Zone, plein: bool) -> Zone {
    let dx = (p.x - 0.5).abs() + p.z;
    let dy = (p.y - 0.5).abs() + p.w;
    if (1.05 * dx).hypot(dy) < 0.245 {
        return Zone {
            z: -1.,
            ..Default::default()
        };
    }
    if !plein {
        return p;
    }
    Zone {
        x: (v.x - v.z).min(p.x - p.z),
        y: (v.y - v.w).min(p.y - p.w),
        z: (v.x + v.z).max(p.x + p.z),
        w: (v.y + v.w).max(p.y + p.w),
    }
    .boite()
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn pres_du_bord() {
        let c = Camera {
            oeil: Zone::default(),
            largeur: 600.,
            hauteur: 600.,
            monde: 300.,
            focale: 300.,
        };
        let b = Zone {
            x: 105.,
            y: 0.,
            z: 100.,
            w: 0.,
        };
        let r = c.bille(b, Zone::default()).unwrap();
        assert!(r.x > 1.);
        assert_eq!(r.z, 0.075);
        assert!(c.bille(Zone { x: 140., ..b }, Zone::default()).is_none());
    }
    #[test]
    fn sas_central() {
        let p = Zone {
            x: 0.5,
            y: 0.5,
            z: 0.08,
            w: 0.05,
        };
        assert!(ricochey_optique_union(Zone::default(), p, false).z < 0.);
        let u = ricochey_optique_union(Zone { x: 0.1, ..p }, Zone { x: 0.9, ..p }, true);
        assert!(u.z > 0.47);
    }
}
