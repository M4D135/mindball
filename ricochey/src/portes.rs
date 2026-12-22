//! Géométrie des ouvertures et obstacles mobiles de Regles.inc.
use crate::pilote::V;
#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct Trou {
    pub forme: u8,
    pub mode: u8,
    pub axe: u8,
    pub contour: bool,
    pub rotation: f32,
    pub x: f32,
    pub y: f32,
    pub largeur: f32,
    pub hauteur: f32,
    pub periode: f32,
    pub amplitude: f32,
    pub phase: f32,
    pub ouverture: f32,
    pub fermeture: f32,
    pub transition: f32,
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct Obstacle {
    pub prisme: bool,
    pub arrondi: bool,
    pub mode: u8,
    pub x: f32,
    pub y: f32,
    pub x2: f32,
    pub y2: f32,
    pub largeur: f32,
    pub hauteur: f32,
    pub amplitude: f32,
    pub vitesse: f32,
    pub phase: f32,
    pub angle: f32,
    pub trajet: f32,
    pub pause: f32,
}

#[unsafe(export_name = "ricochey_porte_adapter")]
pub extern "C" fn adapter(h: Trou, demi: V) -> Trou {
    let mut a = h;
    let hw = demi.x as f32;
    let hh = demi.y as f32;
    let scale = hw / 360.0f32;
    let mut lim_x = hw;
    let mut lim_y = hh;
    let mut demi_x = h.largeur * 0.5f32;
    let mut demi_y = h.hauteur * 0.5f32;
    if h.contour && demi_x > 0.0f32 && demi_y > 0.0f32 && hw > 100.0f32 && hh > 100.0f32 {
        let rive = 38.0f32;
        let angle = h.rotation * (std::f32::consts::PI / 180.0f32);
        let c = angle.cos().abs();
        let s = angle.sin().abs();
        let contour_x = demi_x * c + demi_y * s;
        let contour_y = demi_y * c + demi_x * s;
        lim_x -= rive;
        lim_y -= rive;
        let remise = f32::min(1.0f32, f32::min(lim_x / contour_x, lim_y / contour_y));
        a.largeur *= remise;
        a.hauteur *= remise;
        demi_x = contour_x * remise;
        demi_y = contour_y * remise;
    }
    let max_cx = f32::max(0.0f32, lim_x - demi_x);
    let max_cy = f32::max(0.0f32, lim_y - demi_y);
    a.x = (h.x * scale).clamp(-max_cx, max_cx);
    a.y = h.y.clamp(-max_cy, max_cy);
    if h.axe == 1 {
        let max_amp = f32::max(0.0f32, max_cx - a.x.abs());
        a.amplitude = f32::min(h.amplitude * scale, max_amp);
    } else if h.axe == 2 {
        let max_amp = f32::max(0.0f32, max_cy - a.y.abs());
        a.amplitude = f32::min(h.amplitude, max_amp);
    }
    a
}

#[unsafe(export_name = "ricochey_porte_ouvrir")]
pub extern "C" fn ouvrir(h: Trou, temps: f32, demi: V) -> Trou {
    let mut e = adapter(h, demi);
    let periode = if h.periode != 0.0f32 {
        h.periode
    } else {
        3.0f32
    };
    let omega = 2.0f32 * std::f32::consts::PI / periode;
    let wave = (omega * temps + h.phase).sin();
    match h.mode {
        1 => {
            let factor = 0.08f32 + 0.92f32 * (0.5f32 + 0.5f32 * wave);
            if h.axe == 2 {
                e.hauteur *= factor;
            } else {
                e.largeur *= factor;
            }
        }
        2 => {
            let offset = e.amplitude * wave;
            if h.axe == 2 {
                e.y += offset;
            } else {
                e.x += offset;
            }
        }
        3 => {
            let facteur = 0.78f32 + 0.22f32 * wave;
            e.hauteur *= facteur;
        }
        4 => {
            let factor = 1.0f32 - 0.62f32 * (0.5f32 + 0.5f32 * wave);
            e.largeur *= factor;
            e.hauteur *= factor;
        }
        5 => {
            let open_time = f32::max(0.1f32, h.ouverture);
            let close_time = f32::max(0.1f32, h.fermeture);
            let trans_time = f32::max(0.05f32, h.transition);
            let cycle = open_time + close_time + trans_time * 2.0f32;
            let mut cycle_time = (temps + h.phase) % cycle;
            if cycle_time < 0.0f32 {
                cycle_time += cycle;
            }
            let mut factor: f32;
            if cycle_time < open_time {
                factor = 1.0f32;
            } else if cycle_time < open_time + trans_time {
                factor = 1.0f32 - (cycle_time - open_time) / trans_time;
            } else if cycle_time < open_time + trans_time + close_time {
                factor = 0.0f32;
            } else {
                factor = (cycle_time - open_time - trans_time - close_time) / trans_time;
            }
            let x = factor.clamp(0.0f32, 1.0f32);
            factor = smoothstep(0.0f32, 1.0f32, x);
            if h.axe == 2 {
                e.hauteur *= factor;
            } else {
                e.largeur *= factor;
            }
        }
        _ => {}
    }
    e
}

fn smoothstep(a: f32, b: f32, x: f32) -> f32 {
    if x <= a {
        return 0.0f32;
    }
    if x >= b {
        return 1.0f32;
    }
    let t = (x - a) / (b - a);
    t * t * (3.0f32 - 2.0f32 * t)
}

#[unsafe(export_name = "ricochey_porte_admet")]
pub extern "C" fn admet(h: Trou, p: V, rayon: f32) -> bool {
    let mut dx = (p.x - f64::from(h.x)) as f32;
    let mut dy = (p.y - f64::from(h.y)) as f32;
    if f64::from(h.rotation.abs()) > 1e-8 {
        let angle = (-h.rotation).to_radians();
        let cos = angle.cos();
        let sin = angle.sin();
        (dx, dy) = (dx * cos - dy * sin, dx * sin + dy * cos);
    }
    let half_w = h.largeur * 0.5f32;
    let half_h = h.hauteur * 0.5f32;
    match h.forme {
        1 => {
            let ax = half_w - rayon;
            let ay = half_h - rayon;
            if !(ax > 0.0f32 && ay > 0.0f32) {
                return false;
            }

            dx * dx / (ax * ax) + dy * dy / (ay * ay) <= 1.0f32
        }
        2 => {
            if dy > half_h - rayon {
                return false;
            }

            let edge = (half_w * half_w + 4.0f32 * half_h * half_h).sqrt();
            ((-2.0f32 * half_h * dx + half_w * (dy + half_h)) / edge) >= rayon
                && ((2.0f32 * half_h * dx + half_w * (dy + half_h)) / edge) >= rayon
        }
        3 => {
            dx.abs() * half_h + dy.abs() * half_w
                <= half_w * half_h - rayon * (half_w * half_w + half_h * half_h).sqrt()
        }
        _ => {
            let d = distance_rectangle(h, dx, dy);
            d <= -rayon
        }
    }
}

/// Le chant du rectangle est usiné sur quatre plans par coin.
/// Les valeurs décimales sont celles des plans du maillage original.
#[allow(clippy::excessive_precision)]
#[unsafe(export_name = "ricochey_porte_distance_rectangle")]
pub extern "C" fn distance_rectangle(h: Trou, dx: f32, dy: f32) -> f32 {
    let x = dx.abs() - h.largeur * 0.5;
    let y = dy.abs() - h.hauteur * 0.5;
    let rect = x.max(y);
    let r = rayon_coin(h);
    if r <= 0. {
        return rect;
    }
    let u = x + r;
    let v = y + r;
    let a = (0.98078528 * u + 0.195090322 * v).max(0.195090322 * u + 0.98078528 * v);
    let b = (0.831469612 * u + 0.555570233 * v).max(0.555570233 * u + 0.831469612 * v);
    rect.max(a.max(b) - 0.98078528 * r)
}

#[unsafe(export_name = "ricochey_porte_rayon_coin")]
pub extern "C" fn rayon_coin(h: Trou) -> f32 {
    if h.forme == 0 {
        (h.largeur.min(h.hauteur) * 0.065).clamp(0., 26.)
    } else {
        0.
    }
}

#[unsafe(export_name = "ricochey_porte_centre")]
pub extern "C" fn centre(h: Trou) -> V {
    let mut ox = 0.0f64;
    let mut oy = 0.0f64;
    if h.forme == 2 {
        oy = (h.hauteur / 6.0) as f64;
    }
    if f64::from(h.rotation.abs()) > 1e-8 {
        let a = (h.rotation as f64) * (std::f64::consts::PI / 180.0f64);
        let c = a.cos();
        let s = a.sin();
        let rx = c * ox - s * oy;
        let ry = s * ox + c * oy;
        ox = rx;
        oy = ry;
    }
    V {
        x: h.x as f64 + ox,
        y: h.y as f64 + oy,
    }
}

#[unsafe(export_name = "ricochey_porte_deplacer")]
pub extern "C" fn deplacer(o: Obstacle, temps: f32, demi: V) -> V {
    let scale_x = if o.prisme {
        1.0f32
    } else {
        demi.x as f32 / 360.0f32
    };
    let max_x = f32::max(
        0.0f32,
        demi.x as f32 - f32::min(o.largeur * 0.5f32, demi.x as f32),
    );
    let max_y = f32::max(
        0.0f32,
        demi.y as f32 - f32::min(o.hauteur * 0.5f32, demi.y as f32),
    );
    let adapt = |x: f32, y: f32| V {
        x: (x * scale_x).clamp(-max_x, max_x) as f64,
        y: y.clamp(-max_y, max_y) as f64,
    };
    let start = adapt(o.x, o.y);
    let mut c = start;
    match o.mode {
        1 => {
            let end = adapt(o.x2, o.y2);
            let travel = f32::max(0.1f32, o.trajet);
            let pause = f32::max(0.0f32, o.pause);
            let cycle = 2.0f32 * (travel + pause);
            let mut ct = (temps + o.phase) % cycle;
            if ct < 0.0f32 {
                ct += cycle;
            }
            let mut alpha = 0.0f32;
            if ct < travel {
                alpha = ct / travel;
            } else if ct < travel + pause {
                alpha = 1.0f32;
            } else if ct < travel + pause + travel {
                alpha = 1.0f32 - (ct - travel - pause) / travel;
            }
            alpha = smoothstep(0.0f32, 1.0f32, alpha.clamp(0.0f32, 1.0f32));
            c.x = start.x + (end.x - start.x) * f64::from(alpha);
            c.y = start.y + (end.y - start.y) * f64::from(alpha);
        }
        2 => {
            c.x += (o.amplitude * scale_x * (o.vitesse * temps + o.phase).sin()) as f64;
        }
        3 => {
            c.y += (o.amplitude * (o.vitesse * temps + o.phase).sin()) as f64;
        }
        _ => {}
    }
    c.x = (c.x as f32).clamp(-max_x, max_x) as f64;
    c.y = (c.y as f32).clamp(-max_y, max_y) as f64;
    c
}

#[unsafe(export_name = "ricochey_porte_contient")]
pub extern "C" fn contient(o: Obstacle, temps: f32, demi: V, p: V, rayon: f32) -> bool {
    let c = deplacer(o, temps, demi);
    let mut dx = (p.x - c.x) as f32;
    let mut dy = (p.y - c.y) as f32;
    if f64::from(o.angle.abs()) > 1e-8 {
        let a = (-o.angle) * (std::f32::consts::PI / 180.0f32);
        let cos = a.cos();
        let sin = a.sin();
        let rx = dx * cos - dy * sin;
        dy = dx * sin + dy * cos;
        dx = rx;
    }
    let half_w = f32::max(1.0f32, o.largeur * 0.5f32 + rayon);
    let half_h = f32::max(1.0f32, o.hauteur * 0.5f32 + rayon);
    if o.arrondi {
        dx * dx / (half_w * half_w) + dy * dy / (half_h * half_h) <= 1.0f32
    } else {
        dx.abs() <= half_w && dy.abs() <= half_h
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    const ECRAN: V = V { x: 360., y: 480. };
    #[test]
    fn facettes_du_coin() {
        let h = Trou {
            largeur: 400.,
            hauteur: 400.,
            ..Default::default()
        };
        assert_eq!(rayon_coin(h), 26.);
        assert!(distance_rectangle(h, 198., 198.) > 0.);
        assert!(distance_rectangle(h, 182., 182.) < 0.);
        assert!(!admet(h, V { x: 198., y: 198. }, 0.));
        assert!(admet(Trou { forme: 4, ..h }, V { x: 198., y: 198. }, 0.));
    }
    #[test]
    fn porte_fermee_puis_ouverte() {
        let h = Trou {
            mode: 5,
            axe: 2,
            largeur: 300.,
            hauteur: 280.,
            ouverture: 1.,
            fermeture: 1.,
            transition: 0.5,
            ..Default::default()
        };
        for (t, y) in [
            (-1., 0.),
            (0., 280.),
            (1.25, 140.),
            (2., 0.),
            (2.75, 140.),
            (3., 280.),
        ] {
            let v = ouvrir(h, t, ECRAN);
            assert_eq!(v.hauteur, y);
            assert_eq!(admet(v, centre(v), 42.), y >= 84.);
        }
    }
    #[test]
    fn aller_retour_et_pause() {
        let o = Obstacle {
            mode: 1,
            x: -100.,
            x2: 100.,
            trajet: 1.,
            pause: 0.5,
            largeur: 60.,
            hauteur: 20.,
            angle: 90.,
            ..Default::default()
        };
        for (t, x) in [
            (0., -100.),
            (0.5, 0.),
            (1.25, 100.),
            (2., 0.),
            (-0.2, -100.),
        ] {
            assert_eq!(deplacer(o, t, ECRAN).x, x);
            assert!(contient(o, t, ECRAN, V { x, y: 28. }, 0.));
            assert!(!contient(o, t, ECRAN, V { x: x + 28., y: 0. }, 0.));
        }
    }
}
