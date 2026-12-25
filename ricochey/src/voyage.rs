//! VirageVoyage.hpp, branche Windows e1b625f. Deux arcs tangents prolongés
//! par des droites. L'abscisse du rail est une distance en centimètres.
use crate::{Ball, StepResult};
use std::ops::{Add, Mul, Sub};
const R: f64 = 4800.;
const DEMI: f64 = 800.;
pub const LONGUEUR: f64 = 2. * DEMI;
pub(crate) const LATERAL: f64 = 0.63;
#[derive(Clone, Copy, Debug, Default)]
pub struct V(pub f64, pub f64, pub f64);
impl Add for V {
    type Output = Self;
    fn add(self, b: Self) -> Self {
        Self(self.0 + b.0, self.1 + b.1, self.2 + b.2)
    }
}
impl Sub for V {
    type Output = Self;
    fn sub(self, b: Self) -> Self {
        Self(self.0 - b.0, self.1 - b.1, self.2 - b.2)
    }
}
impl Mul<f64> for V {
    type Output = Self;
    fn mul(self, b: f64) -> Self {
        Self(self.0 * b, self.1 * b, self.2 * b)
    }
}
impl V {
    pub fn dot(self, b: Self) -> f64 {
        self.0 * b.0 + self.1 * b.1 + self.2 * b.2
    }
}
pub struct Repere {
    pub centre: V,
    pub droite: V,
    pub avant: V,
}
fn centre(s: f64) -> V {
    V(R * (1. - (s / R).cos()), 0., R * (s / R).sin())
}
pub fn pose(s: f64) -> Repere {
    let u = s.min(LONGUEUR - s).clamp(0., DEMI);
    let a = u / R;
    let c = if s <= DEMI {
        centre(u)
    } else {
        centre(DEMI) * 2. - centre(u)
    };
    Repere {
        centre: c + V(0., 0., s - s.clamp(0., LONGUEUR)),
        droite: V(a.cos(), 0., -a.sin()),
        avant: V(a.sin(), 0., a.cos()),
    }
}
pub fn abscisse(mut p: V) -> f64 {
    let m = pose(DEMI);
    let suite = (p - m.centre).dot(m.avant) > 0.;
    if suite {
        p = m.centre * 2. - p;
    }
    let s = if p.2 <= 0. {
        p.2
    } else {
        R * p.2.atan2(R - p.0)
    };
    if suite { LONGUEUR - s } else { s }
}
#[derive(Default)]
struct Contact {
    temps: f64,
    normale: V,
    axe: u8,
}
impl Contact {
    fn proposer(&mut self, v: V, t: f64, n: V, axe: u8) {
        if t >= -1e-9 && t <= self.temps && v.dot(n) < -1e-8 {
            self.temps = t.max(0.);
            self.normale = n;
            self.axe = axe;
        }
    }
}
/// Intersection continue. L'ordre des essais départage deux contacts simultanés.
pub fn avancer(mut p: V, mut v: V, mut dt: f64, w: f64, h: f64) -> (V, V, u8) {
    let m = pose(DEMI);
    let fin = m.centre * 2.;
    let mut axes = 0;
    for _ in 0..4 {
        if dt <= 0. {
            break;
        }
        let mut hit = Contact {
            temps: dt,
            ..Default::default()
        };
        if v.1 != 0. {
            hit.proposer(
                v,
                (h.copysign(v.1) - p.1) / v.1,
                V(0., -v.1.signum(), 0.),
                2,
            );
        }
        for signe in [-1., 1.] {
            if v.0 != 0. {
                let t0 = (signe * w - p.0) / v.0;
                let t1 = (fin.0 + signe * w - p.0) / v.0;
                let n = V(-signe, 0., 0.);
                if p.2 + v.2 * t0 <= 0. {
                    hit.proposer(v, t0, n, 1);
                }
                if p.2 + v.2 * t1 >= fin.2 {
                    hit.proposer(v, t1, n, 1);
                }
            }
            let a = v.0 * v.0 + v.2 * v.2;
            if a == 0. {
                continue;
            }
            for suite in [false, true] {
                let origine = if suite {
                    fin - V(R, 0., 0.)
                } else {
                    V(R, 0., 0.)
                };
                let sens = if suite { signe } else { -signe };
                let r = R + sens * w;
                let delta = p - origine;
                let b = delta.0 * v.0 + delta.2 * v.2;
                let d = b * b - a * (delta.0 * delta.0 + delta.2 * delta.2 - r * r);
                if d <= 0. {
                    continue;
                }
                let t = (-b + sens * d.sqrt()) / a;
                if t < -1e-9 || t > hit.temps {
                    continue;
                }
                let q = p + v * t;
                if q.2 < 0. || q.2 > fin.2 || ((q - m.centre).dot(m.avant) > 0.) != suite {
                    continue;
                }
                hit.proposer(
                    v,
                    t,
                    V(q.0 - origine.0, 0., q.2 - origine.2) * (-sens / r),
                    1,
                );
            }
        }
        p = p + v * hit.temps;
        if hit.axe == 0 {
            break;
        }
        dt -= hit.temps;
        v = v - hit.normale * (2. * v.dot(hit.normale));
        axes |= hit.axe;
    }
    (p, v, axes)
}
/// Le moteur applique ensuite les événements de paroi et le plan de fond.
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_virage(
    b: Ball,
    s: f64,
    w: f64,
    h: f64,
    dt: f64,
    debut: f64,
    travel: f64,
) -> StepResult {
    let f = pose(s);
    let haut = V(0., 1., 0.);
    let p = f.centre + f.droite * (b.x * w) + haut * (b.y * h);
    let v = f.droite * (b.vx * w * LATERAL) + haut * (b.vy * h * LATERAL) + f.avant * b.vz as f64;
    let (p, v, mask) = avancer(p, v, dt, 0.92f32 as f64 * w, 0.78f32 as f64 * h);
    let suite = abscisse(p);
    let g = pose(suite);
    let q = p - g.centre;
    StepResult {
        ball: Ball {
            x: q.dot(g.droite) / w,
            y: q.1 / h,
            vx: v.dot(g.droite) / (w * LATERAL),
            vy: v.1 / (h * LATERAL),
            depth: (debut + suite - travel) as f32,
            vz: v.dot(g.avant) as f32,
            ..Default::default()
        },
        mask,
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn inverse_et_raccords() {
        for i in -2400..=5600 {
            let s = i as f64 / 2.;
            let f = pose(s);
            for x in [-184., 0., 184.] {
                assert!((abscisse(f.centre + f.droite * x) - s).abs() < 2e-10);
            }
        }
    }
    #[test]
    fn coin_et_vitesse() {
        let v = V(240., 240., 0.);
        let (_, v2, axes) = avancer(V(99., 99., -5.), v, 1. / 120., 100., 100.);
        assert_eq!(axes, 3);
        assert_eq!(v2.dot(v2), v.dot(v));
        assert!(v2.0 < 0. && v2.1 < 0.);
    }
}
