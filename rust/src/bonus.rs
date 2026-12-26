//! Semis, les salles de verre. La simulation reste celle de la bibliothèque Rust.
use crate::{hud::text, model::Input};
use semis::{
    niveaux,
    salle::{Commandes, Cristal, Partie, Phase},
};

pub struct Bonus {
    game: Partie,
    seed: u64,
    trail: [[f64; 3]; 12],
    count: usize,
}

impl Bonus {
    pub fn new(seed: u64) -> Self {
        let rules = niveaux::lire(niveaux::SALLES).expect("Salles de Semis intégrées");
        Self {
            game: Partie::nouvelle(rules, seed),
            seed,
            trail: [[0.; 3]; 12],
            count: 0,
        }
    }

    pub fn step(&mut self, input: Input) {
        if self.game.phase == Phase::Fin && input.action {
            *self = Self::new(self.seed.wrapping_add(1));
            return;
        }
        let p = &mut self.game;
        // Avancer avant le service empêcherait de lancer sur le front du clic.
        p.pas(Commandes {
            x: input.x as f64,
            y: input.y as f64,
            lance: input.action,
            avance: input.held && p.phase == Phase::Vol,
            echange: false,
        });
        if let Some(v) = &p.vol {
            self.trail.rotate_right(1);
            self.trail[0] = v.p;
            self.count = (self.count + 1).min(self.trail.len());
        } else {
            self.count = 0;
        }
    }

    pub fn score(&self) -> u32 {
        self.game.score.min(u32::MAX as u64) as u32
    }

    pub fn draw(&self, dst: &mut [u32], w: usize, h: usize) {
        let Some(pixels) = w.checked_mul(h).and_then(|n| dst.get_mut(..n)) else {
            return;
        };
        if pixels.is_empty() {
            return;
        }
        let p = &self.game;
        let mut screen = Screen {
            pixels,
            w,
            h,
            scale: (w as f32 / 6.92).min(h as f32 / 4.2),
            z: p.z as f32,
        };
        let tint = color(p.file[0]);
        let lights = [
            0x52beff, 0xa38bff, 0x24f7be, 0xff658c, 0x6ab3ed, 0xffa55a, 0x8e71ff,
        ];
        screen.tunnel(
            p.grille.longueur as f32,
            lights[p.salle as usize % lights.len()],
        );
        let mut blocks = Vec::with_capacity(96);
        p.horizon(|c| blocks.push(c));
        p.cristaux(|c| blocks.push(c));
        blocks.sort_unstable_by_key(|c| std::cmp::Reverse(c.case[2]));
        for c in blocks {
            screen.crystal(c);
        }
        if p.phase == Phase::Service {
            let mut from = None;
            p.prevoir(2, |e| {
                let point = screen.project(e.p);
                if let Some((x, y)) = from {
                    let dx: f32 = point.0 - x;
                    let dy: f32 = point.1 - y;
                    let steps = (dx.hypot(dy) / (screen.scale * 0.095).max(5.)) as i32;
                    for i in 1..steps {
                        let t = i as f32 / steps as f32;
                        screen.orb(
                            x + dx * t,
                            y + dy * t,
                            (screen.scale * 0.011).max(1.2),
                            WHITE,
                        );
                    }
                    screen.orb(
                        point.0,
                        point.1,
                        (screen.scale * 0.025).max(2.),
                        if e.genre == 1 { 0xff7357 } else { WHITE },
                    );
                }
                from = Some((point.0, point.1));
            });
        }
        if let Some(v) = &p.vol {
            let tint = color(v.couleur);
            for i in (1..self.count).rev().step_by(2) {
                let (x, y, k) = screen.project(self.trail[i]);
                screen.orb(x, y, k * (12 - i) as f32 * 0.014, mix(0x102243, tint, 0.65));
            }
            let (x, y, k) = screen.project(v.p);
            screen.orb(x, y, k * p.reglages.rayon[0] as f32, tint);
            if p.phase == Phase::Vol
                && v.v[2] < 0.
                && let Some((_, false, landing, _)) = p.avenir(p.cran)
            {
                let (x, y, _) = screen.project([landing.p[0], landing.p[1], p.z]);
                screen.aim(x, y, screen.scale * 0.125, WHITE, false);
            }
        }
        if matches!(p.phase, Phase::Vol | Phase::Service | Phase::Envol) {
            let (x, y, k) = screen.project([p.vitre[0], p.vitre[1], p.z]);
            screen.aim(x, y, k * p.reglages.corps[0] as f32, tint, true);
            if p.phase == Phase::Service {
                screen.orb(x, y, k * p.reglages.rayon[0] as f32, tint);
            }
        }
        screen.hud(p);
    }
}

const WHITE: u32 = 0xf5ffff;
const EYE: f32 = 5.8;
const ASPECT: f32 = 146.666 / 140.666;
fn color(id: u8) -> u32 {
    match id {
        1 => 0x25d7ff,
        2 => 0xffa629,
        3 => 0xff478f,
        _ => 0x74ff90,
    }
}
fn mix(a: u32, b: u32, t: f32) -> u32 {
    let s = (t.clamp(0., 1.) * 256.) as u32;
    let rb = ((a & 0xff00ff) * (256 - s) + (b & 0xff00ff) * s) >> 8;
    let g = ((a & 0xff00) * (256 - s) + (b & 0xff00) * s) >> 8;
    (rb & 0xff00ff) | (g & 0xff00)
}

struct Screen<'a> {
    pixels: &'a mut [u32],
    w: usize,
    h: usize,
    scale: f32,
    z: f32,
}
impl Screen<'_> {
    fn project(&self, p: [f64; 3]) -> (f32, f32, f32) {
        let k = self.scale * EYE / (EYE + p[2] as f32 - self.z).max(1.);
        (
            self.w as f32 * 0.5 + (p[0] as f32 - 3.) * k,
            self.h as f32 * 0.5 + (p[1] as f32 - 1.5) * k * ASPECT,
            k,
        )
    }

    // Intersection du rayon de chaque pixel avec les quatre parois du tunnel.
    // Les rampes lumineuses et les jointures suivent la progression dans la salle.
    fn tunnel(&mut self, door: f32, tint: u32) {
        let (w, h) = (self.w, self.h);
        let panel = mix(0x24386c, tint, 0.35);
        let light = mix(0x8abaff, tint, 0.83);
        let (sx, sy) = (
            1. / (self.scale * 3.284),
            1. / (self.scale * 1.773 * ASPECT),
        );
        for y in 0..h {
            let dy = (y as f32 + 0.5 - h as f32 * 0.5).abs() * sy;
            let shade = (1. - (y.min(h - 1 - y) as f32 * 10. / h as f32)).max(0.) * 0.84;
            let row = &mut self.pixels[w * y..w * (y + 1)];
            for x in 0..w.div_ceil(2) {
                let dx = (w as f32 * 0.5 - x as f32 - 0.5) * sx;
                let d = dx.max(dy).max(0.001);
                let u = dx.min(dy) / d;
                let z = EYE * (1. / d - 1.) + self.z;
                let cross = (z - z.round()).abs();
                let rail = (u - 0.855).abs();
                let tile = if dx > dy { u * 1.5 } else { u * 3. };
                let seam = (tile - tile.round()).abs();
                let mut lum = 0.16 + u * 0.15 + (1. - d) * 0.26 + 0.15 * cross;
                if dx > dy {
                    lum *= 0.74;
                }
                if cross < 0.042 || seam < 0.014 {
                    lum *= 0.22;
                }
                let mut col = mix(0x030619, panel, lum);
                let halo = 0.002 / (0.006 + rail * rail * 4.);
                col = mix(col, light, halo);
                if rail < 0.011 && cross > 0.095 {
                    col = mix(light, WHITE, if rail < 0.005 { 0.65 } else { 0.1 });
                }
                if u > 0.986 || (cross < 0.014 && z.round().rem_euclid(4.) == 0.) {
                    col = mix(col, light, 0.54);
                }
                if (z - door).abs() < 0.17 {
                    col = mix(light, WHITE, 0.67);
                }
                if z > door + 0.17 && z < door + 12. {
                    col = mix(col, 0x21143f, 0.55);
                }
                if d < 0.2 {
                    col = mix(0x151137, col, d * 5.);
                }
                if shade > 0. {
                    col = mix(col, 0x030619, shade);
                }
                row[x] = col;
                row[w - 1 - x] = col;
            }
        }
    }

    fn rect(&mut self, x: f32, y: f32, w: f32, h: f32, color: u32) {
        let a = (x.round() as usize).min(self.w);
        let b = ((x + w).round() as usize).min(self.w);
        if a >= b {
            return;
        }
        for j in (y.round() as usize)..((y + h).round() as usize).min(self.h) {
            self.pixels[j * self.w + a..j * self.w + b].fill(color);
        }
    }

    fn crystal(&mut self, c: Cristal) {
        if c.max[2] as f32 <= self.z - 2.5 {
            return;
        }
        let (l, t, k) = self.project(c.min);
        let (r, b, _) = self.project([c.max[0], c.max[1], c.min[2]]);
        let (x, y) = ((l + r) * 0.5, (t + b) * 0.5);
        let e = c.eclat as f32;
        let grow = (c.age as f32 * 6.).min(1.) * (1. - e);
        let (a, d) = ((r - l) * 0.495 * grow, (b - t) * 0.495 * grow);
        if a < 0.5 || d < 0.5 {
            return;
        }
        let tint = mix(color(c.couleur), WHITE, (c.note as f32 * 0.65 + e).min(1.));
        if e > 0. {
            for i in 0..7 {
                let angle = i as f32 * 2.4 + c.case[0] as f32 * 3. + c.case[1] as f32;
                let (sy, sx) = angle.sin_cos();
                let u = x + sx * e * k;
                let v = y + (sy * e + e * e * 0.45) * k;
                self.rect(u, v, a * 0.13, d * 0.23, tint);
            }
        }
        // Seules les faces latérales tournées vers le point de fuite sont visibles.
        let (_, _, far_k) = self.project(c.max);
        let (cx, cy) = (self.w as f32 * 0.5, self.h as f32 * 0.5);
        let ratio = far_k / k;
        let x_edge = (x - cx).abs() - a;
        let y_edge = (y - cy).abs() - d;
        let columns = (x_edge * (1. - ratio)).ceil() as i32;
        let rows = (y_edge * (1. - ratio)).ceil() as i32;
        if c.voisins & (if x > cx { 1 } else { 2 }) == 0 {
            for i in 0..columns {
                let t = i as f32 / columns as f32;
                let v = 1. - t * (1. - ratio);
                self.rect(
                    cx + (x - cx).signum() * x_edge * v,
                    cy + (y - d - cy) * v,
                    1.1,
                    2. * d * v,
                    mix(0x040d22, tint, 0.42 - 0.28 * t),
                );
            }
        }
        if c.voisins & (if y > cy { 4 } else { 8 }) == 0 {
            for i in 0..rows {
                let t = i as f32 / rows as f32;
                let v = 1. - t * (1. - ratio);
                self.rect(
                    cx + (x - a - cx) * v,
                    cy + (y - cy).signum() * y_edge * v,
                    2. * a * v,
                    1.1,
                    mix(0x040d22, tint, 0.52 - 0.28 * t),
                );
            }
        }
        let bevel = (a.min(d) * 0.135).max(1.);
        let dark = mix(0x070b20, tint, 0.20);
        for j in ((y - d) as usize)..(((y + d) as usize).min(self.h)) {
            let py = j as f32 + 0.5 - y;
            let v = py / d;
            for i in ((x - a) as usize)..(((x + a) as usize).min(self.w)) {
                let px = i as f32 + 0.5 - x;
                let u = px / a;
                let edge = (a - px.abs()).min(d - py.abs());
                let chamfer = a + d - px.abs() - py.abs() - bevel;
                if chamfer < 0. {
                    continue;
                }
                let f = edge.min(chamfer);
                let mut col = if f < 1. {
                    mix(tint, WHITE, 0.55)
                } else if f < bevel {
                    mix(dark, tint, if py < 0. && v < u { 0.93 } else { 0.35 })
                } else {
                    let sheen = if u + 0.55 * v > 0.05 { 0. } else { 0.12 };
                    mix(dark, tint, 0.38 - v * 0.22 + sheen)
                };
                let (s, m) = (px.abs() / a.min(d), py.abs() / a.min(d));
                let rune = match c.couleur {
                    1 => s + m,
                    2 => s.max(m) * 1.25,
                    3 => (s * s + m * m) * 3.65,
                    _ => s.min(m) * 2. + s.max(m) * 0.8,
                };
                if (rune - 0.31).abs() < 0.052 {
                    col = mix(tint, WHITE, 0.68);
                }
                self.pixels[j * self.w + i] = col;
            }
        }
    }

    fn orb(&mut self, x: f32, y: f32, r: f32, col: u32) {
        let r = r.max(1.);
        let span = r * 1.45;
        for j in (y - span) as usize..((y + span).ceil() as usize).min(self.h) {
            let v = (j as f32 + 0.5 - y) / r;
            for i in (x - span) as usize..((x + span).ceil() as usize).min(self.w) {
                let u = (i as f32 + 0.5 - x) / r;
                let rr = u * u + v * v;
                let pixel = &mut self.pixels[j * self.w + i];
                if rr <= 1. {
                    let shine = (u + 0.34).powi(2) + (v + 0.41).powi(2);
                    let base = mix(0x03082c, col, 0.88 - 0.34 * v - 0.26 * rr);
                    *pixel = mix(
                        base,
                        WHITE,
                        (rr - 0.84).max(0.) * 5. + 0.037 / (0.024 + shine),
                    );
                } else if rr < 2.1 {
                    *pixel = mix(*pixel, col, (2.1 - rr) * 0.36);
                }
            }
        }
    }

    fn aim(&mut self, x: f32, y: f32, r: f32, tint: u32, glass: bool) {
        let k = (self.scale * 0.012).max(1.);
        for j in (y - r) as usize..((y + r).ceil() as usize).min(self.h) {
            for i in (x - r) as usize..((x + r).ceil() as usize).min(self.w) {
                let dx = r - (i as f32 + 0.5 - x).abs();
                let dy = r - (j as f32 + 0.5 - y).abs();
                let edge = dx.min(dy);
                let dist = dx.max(dy);
                let pixel = &mut self.pixels[j * self.w + i];
                if edge < 2.5 * k && dist < r * 0.32 {
                    *pixel = if edge < k { WHITE } else { tint };
                } else if glass {
                    *pixel = mix(
                        *pixel,
                        tint,
                        if edge < k {
                            0.75
                        } else {
                            0.06 + 0.15 / (1. + edge.abs())
                        },
                    );
                }
            }
        }
    }

    fn hud(&mut self, p: &Partie) {
        let k = (self.w / 365).min(self.h / 215).max(1);
        let room = format!("SALLE {:02}", p.salle + 1);
        text(
            self.pixels,
            self.w,
            k * 6,
            k * 5,
            &format!("{:06}", p.score),
            k,
            WHITE,
        );
        text(
            self.pixels,
            self.w,
            self.w.saturating_sub((room.len() * 6 + 5) * k),
            5 * k,
            &room,
            k,
            WHITE,
        );
        for i in 0..p.reglages.vies {
            let c = if i < p.vies { 0x79ffdb } else { 0x42546d };
            self.rect(
                (6 + 7 * i) as f32 * k as f32,
                15. * k as f32,
                5. * k as f32,
                2. * k as f32,
                c,
            );
        }
        for (i, c) in p.file.iter().enumerate() {
            let delta = (i as f32 - 1.) * 12.;
            self.orb(
                self.w as f32 * 0.5 + delta * k as f32,
                9. * k as f32,
                if i == 0 { 4. } else { 2.8 } * k as f32,
                color(*c),
            );
        }
        let caption = match p.phase {
            Phase::Service if p.salle == 0 => "MEME COULEUR  /  CLIC POUR LANCER",
            Phase::Service => "CLIC POUR LANCER",
            Phase::Vol if p.salle == 0 => "MAINTENIR POUR AVANCER",
            Phase::Fin => "CLIC POUR REJOUER",
            _ => return,
        };
        let x = self.w.saturating_sub((caption.len() * 6 - 1) * k) / 2;
        text(
            self.pixels,
            self.w,
            x,
            self.h.saturating_sub(13 * k),
            caption,
            k,
            WHITE,
        );
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use semis::pilote::{Force, Pilote};

    #[test]
    fn serve_and_advance_work_on_one_button() {
        let mut b = Bonus::new(0);
        let mut input = Input {
            action: true,
            held: true,
            ..Input::default()
        };
        b.step(input);
        assert_eq!(b.game.phase, Phase::Vol);
        input.action = false;
        for _ in 0..80 {
            b.step(input);
        }
        assert!(b.game.z > 0.);
        for _ in 0..720 {
            b.step(input);
        }
        assert_eq!(b.game.phase, Phase::Service);
        assert_eq!(b.game.salle, 1);
        assert_eq!(b.score(), 680);
        assert_eq!(b.game.vies, 5);
        assert_eq!(b.count, 0);
    }

    #[test]
    fn replay_resets_all_state() {
        let mut b = Bonus::new(1);
        b.game.phase = Phase::Fin;
        b.game.score = 500;
        b.game.vies = 0;
        b.step(Input {
            action: true,
            ..Input::default()
        });
        assert_eq!(b.game.vies, b.game.reglages.vies);
        assert_eq!(b.score(), 0);
        assert_eq!(b.game.phase, Phase::Service);
    }

    #[test]
    fn rooms_are_playable_at_any_resolution() {
        let mut b = Bonus::new(8);
        let mut pilot = Pilote::nouveau(8, Force::Un, 0.);
        assert_eq!(b.game.reglages.modeles.len(), 7);
        for room in 0..7 {
            b.game.aller(room);
            for tick in 0..360 {
                let c = pilot.commandes(&b.game);
                b.step(Input {
                    x: c.x as f32,
                    y: c.y as f32,
                    action: c.lance,
                    held: c.avance,
                });
                if tick % 90 != 0 {
                    continue;
                }
                for (w, h) in [(0, 0), (1, 1), (161, 92), (90, 157)] {
                    let mut pixels = vec![u32::MAX; w * h + 2];
                    b.draw(&mut pixels, w, h);
                    assert!(pixels[..w * h].iter().all(|pixel| *pixel <= 0xffffff));
                    assert_eq!(&pixels[w * h..], &[u32::MAX; 2]);
                }
            }
        }
        assert!(b.game.bilan.renvois > 0);
        assert!(b.score() > 0);
    }
}
