// Rendu logiciel. Toutes les distances sont en mètres jusqu'à la projection.
use crate::model::{Ball, Block, Impact, Item, R, View, X, Y};
use std::f32::consts::TAU;
#[path = "render/walls.rs"]
mod walls;
type C = u32;
type P = (f32, f32);
const EYE: f32 = 4.4;
const WHITE: C = 0xffffff;
const CYAN: C = 0x45f2ff;
const AMBER: C = 0xffaf45;
fn mineral(kind: u8) -> Option<C> {
    match kind {
        5 => Some(CYAN),
        6 => Some(AMBER),
        _ => None,
    }
}
#[inline(always)]
fn mix8(a: C, b: C, f: u32) -> C {
    let g = 256 - f;
    let rb = ((a & 0xff00ff) * g + (b & 0xff00ff) * f) >> 8;
    let gg = ((a & 0xff00) * g + (b & 0xff00) * f) >> 8;
    (rb & 0xff00ff) | (gg & 0xff00)
}
#[inline(always)]
fn mix(a: C, b: C, f: f32) -> C {
    mix8(a, b, (f.clamp(0., 1.) * 256.) as u32)
}
#[inline(always)]
fn add(a: C, b: C) -> C {
    let rb = (a & 0xff00ff) + (b & 0xff00ff);
    let g = (a & 0xff00) + (b & 0xff00);
    let carry = (rb & 0x1000100) | (g & 0x10000);
    ((rb & 0xff00ff) | (g & 0xff00) | (carry - (carry >> 8))) & WHITE
}
#[inline(always)]
fn dim(c: C, f: f32) -> C {
    mix(0, c, f)
}
#[inline(always)]
fn sq(x: f32) -> f32 {
    x * x
}
fn point(a: P, b: P, q: f32) -> P {
    (a.0 + (b.0 - a.0) * q, a.1 + (b.1 - a.1) * q)
}
fn offset(a: P, x: f32, y: f32) -> P {
    (a.0 + x, a.1 + y)
}
fn rect(p: P, w: f32, h: f32) -> [P; 4] {
    [
        offset(p, -w, -h),
        offset(p, w, -h),
        offset(p, w, h),
        offset(p, -w, h),
    ]
}
struct Frame<'a> {
    buf: &'a mut [C],
    w: usize,
    h: usize,
    cx: f32,
    cy: f32,
    k: f32,
    accent: C,
}
impl Frame<'_> {
    #[inline]
    fn zoom(&self, z: f32) -> f32 {
        self.k * EYE / (EYE + z.max(-1.))
    }
    #[inline]
    fn at(&self, x: f32, y: f32, z: f32) -> P {
        let s = self.zoom(z);
        (self.cx + x * s, self.cy - y * s)
    }
    fn pixels(&mut self, c: P, rx: f32, ry: f32, mut f: impl FnMut(C, f32, f32) -> C) {
        if rx <= 0. || ry <= 0. {
            return;
        }
        let x0 = ((c.0 - rx) as usize).min(self.w);
        let x1 = ((c.0 + rx).ceil() as usize).min(self.w);
        if x1 <= x0 {
            return;
        }
        for y in (c.1 - ry) as usize..((c.1 + ry).ceil() as usize).min(self.h) {
            let base = y * self.w;
            let dy = y as f32 + 0.5 - c.1;
            for (i, p) in self.buf[base + x0..base + x1].iter_mut().enumerate() {
                *p = f(*p, (i + x0) as f32 + 0.5 - c.0, dy);
            }
        }
    }
    fn glow(&mut self, c: P, rx: f32, ry: f32, col: C, alpha: f32) {
        let ix = 1. / rx;
        let iy = 1. / ry;
        self.pixels(c, rx, ry, |b, x, y| {
            let v = (1. - sq(x * ix) - sq(y * iy)).max(0.);
            add(b, dim(col, alpha * sq(v)))
        });
    }
    fn oval(&mut self, c: P, rx: f32, ry: f32, col: C, alpha: f32) {
        self.pixels(c, rx + 1., ry + 1., |b, x, y| {
            mix(
                b,
                col,
                alpha * (0.5 + (1. - (sq(x / rx) + sq(y / ry)).sqrt()) * rx.min(ry)).clamp(0., 1.),
            )
        });
    }
    fn line(&mut self, a: P, b: P, width: f32, col: C, alpha: f32) {
        let dx = b.0 - a.0;
        let dy = b.1 - a.1;
        let l2 = (dx * dx + dy * dy).max(0.001);
        let r = 0.5 + width * 0.5;
        let center = point(a, b, 0.5);
        // Restreindre chaque ligne de l'image à la bande du segment.
        let extent = dx.abs() * 0.5 + r;
        let half = if dy.abs() > 0. {
            r * l2.sqrt() / dy.abs()
        } else {
            extent
        };
        let slope = if dy.abs() > 0. { dx / dy } else { 0. };
        let height = dy.abs() * 0.5 + r;
        for i in (center.1 - height) as usize..((center.1 + height).ceil() as usize).min(self.h) {
            let y = i as f32 + 0.5 - center.1;
            let left = ((y * slope - half).max(-extent) + center.0) as usize;
            let right = (((y * slope + half).min(extent) + center.0).ceil() as usize).min(self.w);
            if left >= right {
                continue;
            }
            for (j, p) in self.buf[i * self.w + left..i * self.w + right]
                .iter_mut()
                .enumerate()
            {
                let x = (j + left) as f32 + 0.5 - center.0;
                let k = ((dx * x + dy * y) / l2).clamp(-0.5, 0.5);
                let d2 = sq(x - k * dx) + sq(y - k * dy);
                if d2 < r * r {
                    *p = mix(*p, col, alpha * (r - d2.sqrt()).min(1.));
                }
            }
        }
    }
    fn face(&mut self, pts: &[P], col: C, alpha: f32) {
        let mut y0 = self.h as f32;
        let mut y1 = 0f32;
        for &(_, y) in pts {
            y0 = y0.min(y);
            y1 = y1.max(y);
        }
        for y in y0 as usize..(y1.ceil() as usize).min(self.h) {
            let py = y as f32 + 0.5;
            let mut l = self.w as f32;
            let mut r = 0f32;
            let mut a = pts[pts.len() - 1];
            for &b in pts {
                if (b.1 > py) != (a.1 > py) {
                    let x = a.0 + (b.0 - a.0) * (py - a.1) / (b.1 - a.1);
                    l = l.min(x);
                    r = r.max(x);
                }
                a = b;
            }
            if l >= r {
                continue;
            }
            let i = y * self.w;
            for x in l as usize..(r.ceil() as usize).min(self.w) {
                let cover = (r - x as f32).min(1.).min(x as f32 + 1. - l);
                self.buf[i + x] = mix(self.buf[i + x], col, alpha * cover);
            }
        }
    }
    fn frame(&mut self, pts: &[P], width: f32, col: C, a: f32) {
        for i in 0..pts.len() {
            self.line(pts[i], pts[(i + 1) % pts.len()], width, col, a)
        }
    }
    fn emblem(&mut self, p: P, r: f32, kind: u8) {
        if r < 1.6 {
            return;
        }
        let stroke = (r * 0.25).max(1.15);
        for (width, col) in [(stroke * 1.95, 0x081323), (stroke, WHITE)] {
            if kind == 5 {
                self.frame(
                    &[
                        offset(p, 0., -r),
                        offset(p, r * 0.84, 0.),
                        offset(p, 0., r),
                        offset(p, -r * 0.84, 0.),
                    ],
                    width,
                    col,
                    1.,
                );
            } else {
                for dy in [-0.95, -0.05] {
                    let a = offset(p, 0., r * dy);
                    for sx in [-0.85, 0.85] {
                        self.line(a, offset(a, r * sx, r * 0.76), width, col, 1.);
                    }
                }
            }
        }
    }
    fn ball(&mut self, p: P, r: f32, hot: bool, tint: u8) {
        let (rim, core, light) = if tint == 5 {
            (CYAN, 0x04688c, 0x58fdfa)
        } else if tint == 6 {
            (AMBER, 0xb64c0c, 0xffdb69)
        } else if hot {
            (0xff7621, 0x97202b, 0xffdf74)
        } else {
            (0x65eaff, 0x482983, 0xff9af5)
        };
        self.glow(p, r * 1.72, r * 1.72, rim, 0.43);
        self.pixels(p, r + 1., r + 1., |bg, x, y| {
            let (u, v) = (x / r, y / r);
            let d = sq(u) + sq(v);
            let z = (1. - d).max(0.).sqrt();
            if d > 1. + 1.2 / r {
                return bg;
            }
            let horizon = 1. / (1. + 168. * sq(v + 0.09 * u));
            let sheen = 1. / (1. + 16. * sq(v + 0.53 + 0.13 * u));
            let mut c = mix(0x120e2c, core, 0.18 + 0.42 * z - 0.50 * v);
            c = add(c, dim(light, sheen * (0.26 + 0.21 * u)));
            c = add(
                c,
                dim(mix(rim, light, 0.5 + u), horizon * (0.58 + 0.45 * u.abs())),
            );
            let beam = (1. - (v.abs() - u.abs() * 0.56).abs() * r * 0.45).max(0.);
            c = add(c, dim(WHITE, 0.65 * beam * (0.40 + u.abs())));
            let spec = 1. / (1. + 32. * (sq(u + 0.33) + sq(v + 0.37)));
            c = add(c, dim(0xefffff, 1.58 * sq(spec) + 0.26 * spec));
            c = add(c, dim(rim, sq(1. - z) * 1.3));
            c = mix(c, WHITE, (d - 1.) * r * 0.55 + 1.35);
            mix(bg, c, (1. - d) * r * 0.5 + 0.55)
        });
        self.glow(
            offset(p, r * 0.48, r * 0.08),
            r * 0.44,
            r * 0.44,
            0xfff9ef,
            0.82,
        );
        self.oval(
            offset(p, -0.31 * r, -0.37 * r),
            r * 0.14,
            r * 0.15,
            WHITE,
            0.98,
        );
        self.oval(
            offset(p, 0.41 * r, 0.06 * r),
            r * 0.11,
            r * 0.09,
            WHITE,
            0.96,
        );
        self.oval(
            offset(p, -0.52 * r, 0.08 * r),
            r * 0.08,
            r * 0.11,
            WHITE,
            0.92,
        );
    }
    fn pearl(&mut self, b: &Ball, v: &View) {
        let p = self.at(b.x, b.y, b.z);
        let r = self.zoom(b.z) * R;
        if !v.comfort {
            for j in (1..=7).rev() {
                let dt = j as f32 * 0.012;
                let q = self.at(b.x - b.vx * dt, b.y - b.vy * dt, b.z - b.vz * dt);
                self.glow(
                    q,
                    r,
                    r,
                    mineral(v.tint).unwrap_or(if v.fire > 0. { 0xff7c24 } else { 0x748cdd }),
                    0.16 * (1. - 9. * dt),
                );
            }
        }
        self.ball(p, r, v.fire > 0., v.tint);
        if mineral(v.tint).is_some() {
            // À distance, le repère suit la boule en dessous du disque.
            let mark = (r * 0.29).max(3.2);
            let d = if r >= 11. { 0.51 * r } else { r + mark + 1. };
            self.emblem(offset(p, 0., d), mark, v.tint);
        }
    }
    fn block(&mut self, b: &Block, v: &View) {
        let z = b.z - b.hz;
        let s = self.zoom(z);
        let p = self.at(b.x, b.y, z);
        let (w, h) = (s * b.hx, s * b.hy);
        let front = rect(p, w, h);
        let z2 = b.z + b.hz;
        let k = self.zoom(z2);
        let far = rect(self.at(b.x, b.y, z2), b.hx * k, b.hy * k);
        let c = match b.kind {
            1 => 0xffb55b,
            2 => 0x68fcb8,
            3 => 0xff395e,
            4 => 0xff68de,
            5 => CYAN,
            6 => AMBER,
            _ => self.accent,
        };
        let dark = mix(0x17203e, c, 0.18);
        for i in 0..4 {
            let j = (i + 1) % 4;
            if [
                far[0].1 < front[0].1,
                far[1].0 > front[1].0,
                far[2].1 > front[2].1,
                far[3].0 < front[3].0,
            ][i]
            {
                self.face(
                    &[front[i], front[j], far[j], far[i]],
                    dim(dark, [0.95, 0.58, 0.34, 0.73][i]),
                    0.97,
                );
                if mineral(b.kind).is_some() {
                    self.face(&[front[i], front[j], far[j]], c, 0.32);
                    self.line(front[i], far[j], 1., c, 0.73);
                }
                self.line(far[i], far[j], 1., c, 0.58);
                self.line(front[i], far[i], 1., WHITE, 0.66);
            }
        }
        if mineral(b.kind).is_some() {
            self.crystal(p, w, h, b, v, c);
            return;
        }
        let bevel = (w.min(h) * 0.37).min(0.27 * s);
        let inner = rect(p, w - bevel, h - bevel);
        self.face(&front, dark, 0.9);
        let edge = [
            mix(c, 0x93f1c0, 0.42),
            mix(c, 0xffad81, 0.69),
            mix(c, 0x9762d7, 0.47),
            mix(c, WHITE, 0.35),
        ];
        for i in 0..4 {
            let j = (i + 1) % 4;
            self.face(&[inner[i], inner[j], front[j], front[i]], edge[i], 0.87);
            self.line(inner[i], front[i], 0.9, WHITE, 0.9);
        }
        let a = w - bevel;
        let d = h - bevel;
        let sheen = 0.28 * libm::cosf(v.travel * 0.31 + b.z * 0.27 + b.x);
        self.pixels(p, a, d, |bg, x, y| {
            let u = x / a;
            let v = y / d;
            let wave = (1. - (u + v * 0.30 + 0.38 + sheen).abs()).max(0.);
            let refraction = (1. - (u - 0.41 * v - 0.18 + sheen).abs() * 1.7).max(0.);
            let mut glass = mix(dark, 0x121829, 0.4 + 0.45 * v);
            glass = add(glass, dim(c, 0.2 * sq(wave) + 0.19 * sq(v)));
            glass = add(glass, dim(0xff9075, 0.32 * sq(u) + 0.23 * refraction));
            glass = add(glass, dim(0x825c93, 0.37 * sq(v)));
            if v < -0.75 + 0.16 * u {
                glass = add(glass, 0x0c1218);
            }
            mix(bg, glass, 0.88)
        });
        self.frame(&inner, 2., c, 0.62);
        self.frame(&inner, 0.8, WHITE, 0.91);
        self.line(front[2], front[3], 2., dim(c, 0.69), 0.73);
        self.frame(&front, 1.25, 0xf5ffff, 0.94);
        let r = w.min(h) * 0.58;
        match b.kind {
            1 => {
                for side in [-1., 1.] {
                    let q = offset(p, side * r * 0.25, -r * 0.18);
                    self.line(offset(p, -side * r * 0.7, -r), q, 1.4, c, 0.95);
                    self.line(q, offset(p, -side * r * 0.3, r), 1.2, c, 0.95);
                }
            }
            2 => {
                for side in [-1., 1.] {
                    for y in [-1., 1.] {
                        self.line(
                            offset(p, side * r * 0.3, y * r * 0.48),
                            offset(p, side * r * 0.85, 0.),
                            1.8,
                            c,
                            1.,
                        );
                    }
                }
            }
            3 => self.guardian(p, w, h, v),
            4 => {
                self.glow(p, r * 2., r * 2., c, 0.72);
                self.ball(p, r * 0.82, true, 0);
            }
            _ => {}
        }
    }
    fn crystal(&mut self, p: P, w: f32, h: f32, b: &Block, v: &View, c: C) {
        let size = w.min(h);
        if size <= 0. {
            return;
        }
        let body = rect(p, w, h);
        let shade = if b.kind == 5 { 0x072441 } else { 0x44112b };
        let gleam = if b.kind == 5 { 0x8cfff3 } else { 0xffe189 };
        let phase = b.x * 1.63 + b.y * 2.7;
        let t = if v.comfort { 0. } else { v.t };
        let shine = 0.63 * libm::sinf(t * 1.66 + phase);
        // Plans de clivage, réseau de veines obliques et reflets du couloir.
        self.pixels(p, w, h, |bg, x, y| {
            let u = x / w;
            let v = y / h;
            let a = (u + 0.38 * v).abs();
            let d = (v - 0.45 * u).abs();
            let wall = a.max(d);
            let cut = (a - 0.68 * d).abs();
            let edge = (cut - 0.32).abs().min((a + d * 0.72 - 0.9).abs());
            let vein = 1. / (1. + sq(edge * size * 0.96));
            let slab = if cut < 0.32 { 0.15 } else { 0.38 };
            let flash = 1. / (1. + sq(8. * (u + v * 0.37 - shine)));
            let base = mix(shade, c, slab + 0.27 * wall - 0.11 * v);
            let lit = add(base, dim(gleam, 0.43 * vein + 0.24 * flash));
            mix(bg, lit, 0.95)
        });
        let mut tips = [p; 8];
        let mut corners = [p; 8];
        for i in 0..4 {
            let j = (i + 1) % 4;
            let split = point(body[i], body[j], 0.5 + 0.14 * libm::sinf(phase + i as f32));
            corners[2 * i] = body[i];
            corners[2 * i + 1] = split;
            tips[2 * i] = point(body[i], p, 0.47);
            tips[2 * i + 1] = point(split, p, 0.19);
        }
        for i in 0..8 {
            let j = (i + 1) % 8;
            let lum = 0.5 + 0.47 * libm::cosf(i as f32 * 2.21 + phase + t * 0.69);
            let tone = mix(shade, gleam, lum);
            self.face(&[corners[i], corners[j], tips[j]], tone, 0.83);
            self.face(&[corners[i], tips[i], tips[j]], c, 0.16 + 0.43 * (1. - lum));
            self.line(corners[i], tips[j], 0.82, WHITE, 0.29 + 0.50 * lum);
            self.line(tips[i], point(p, tips[i], 0.39), 0.87, gleam, 0.48);
        }
        self.frame(&body, 2.4, c, 0.97);
        self.frame(&body, 0.84, WHITE, 0.79);
        self.frame(&tips, 0.92, gleam, 0.80);
        let glint = point(tips[0], tips[1], 0.64 + 0.43 * shine);
        self.glow(glint, size * 0.59, size * 0.31, gleam, 0.56);
        self.line(
            offset(glint, -size * 0.31, 0.),
            offset(glint, size * 0.31, 0.),
            0.86,
            WHITE,
            0.89,
        );
        let r = size * 0.62;
        let badge = [
            offset(p, 0., -r),
            offset(p, r * 0.89, -0.52 * r),
            offset(p, r * 0.89, 0.52 * r),
            offset(p, 0., r),
            offset(p, -r * 0.89, 0.52 * r),
            offset(p, -r * 0.89, -0.52 * r),
        ];
        self.face(&badge, shade, 0.90);
        self.frame(&badge, 1.15, c, 0.93);
        self.emblem(p, r * 0.64, b.kind);
    }
    fn guardian(&mut self, p: P, w: f32, h: f32, v: &View) {
        let r = w.min(h);
        for s in [-1., 1.] {
            let q = offset(p, s * w * 0.46, -0.10 * h);
            let wing = [
                offset(p, s * w * 0.18, -h * 0.32),
                offset(p, s * w * 0.94, -h * 0.93),
                offset(p, s * w * 0.72, h * 0.44),
                offset(p, s * w * 0.28, h * 0.75),
            ];
            self.face(&wing, 0x391336, 0.98);
            self.frame(&wing, 1.5, 0xff5877, 1.);
            self.glow(q, r * 0.62, r * 0.44, 0xff1849, 0.95);
            self.line(
                offset(q, -s * w * 0.17, h * 0.10),
                offset(q, s * w * 0.15, -h * 0.08),
                r * 0.08,
                0xffedd7,
                1.,
            );
        }
        let beat = if v.comfort { 0. } else { v.bass.clamp(0., 1.) };
        self.ball(p, r * (0.31 + 0.04 * beat), true, 0);
    }
    fn item(&mut self, b: &Item, v: &View) {
        let p = self.at(b.x, b.y, b.z);
        let r = self.zoom(b.z) * 0.39;
        let c = [0x4afbe8, 0xf389ff, 0xff8a30, 0x82fb86, 0xffeb74][b.kind as usize % 5];
        let mut a = [p; 6];
        for (i, q) in a.iter_mut().enumerate() {
            let t = TAU * (i as f32 / 6. + 0.08) + v.t * 0.5;
            *q = offset(p, libm::cosf(t) * r, libm::sinf(t) * r);
        }
        self.glow(p, r * 2., r * 2., c, 0.68);
        self.face(&a, dim(c, 0.35), 0.94);
        self.frame(&a, 1.7, c, 1.);
        for q in a {
            self.line(q, p, 1., c, 0.52)
        }
        self.glow(p, r * 0.73, r * 0.73, c, 0.71);
        let stroke = (r * 0.13).max(1.0);
        match b.kind {
            0 => {
                self.line(
                    offset(p, -0.55 * r, 0.),
                    offset(p, 0.55 * r, 0.),
                    stroke,
                    WHITE,
                    1.,
                );
                for dx in [-0.5, 0.5] {
                    self.line(
                        offset(p, dx * r, -0.24 * r),
                        offset(p, dx * r, 0.24 * r),
                        stroke,
                        WHITE,
                        1.,
                    )
                }
            }
            1 => {
                for (x, y) in [(0., -0.34), (-0.31, 0.21), (0.31, 0.21)] {
                    self.oval(offset(p, x * r, y * r), 0.20 * r, 0.20 * r, WHITE, 1.)
                }
            }
            2 => {
                let tip = offset(p, 0.17 * r, -0.62 * r);
                self.face(
                    &[
                        offset(p, -0.36 * r, 0.09 * r),
                        tip,
                        offset(p, 0.34 * r, 0.12 * r),
                        offset(p, 0., 0.43 * r),
                    ],
                    WHITE,
                    0.94,
                );
            }
            3 => {
                self.line(
                    offset(p, -0.38 * r, 0.),
                    offset(p, 0.38 * r, 0.),
                    stroke * 1.6,
                    WHITE,
                    1.,
                );
                self.line(
                    offset(p, 0., -0.38 * r),
                    offset(p, 0., 0.38 * r),
                    stroke * 1.6,
                    WHITE,
                    1.,
                );
            }
            _ => self.oval(p, r * 0.23, r * 0.23, WHITE, 1.),
        }
    }
    fn impact(&mut self, h: &Impact, v: &View) {
        let t = (h.age * 1.6).clamp(0., 1.);
        if t >= 1. {
            return;
        }
        let p = self.at(h.x, h.y, h.z);
        let r = self.zoom(h.z) * (0.18 + 1.4 * t);
        let c = match h.kind {
            1 => 0xffb861,
            2 => 0xc2ffff,
            3 => 0xff4268,
            4 => 0x77ffa9,
            5 | 7 => CYAN,
            6 | 8 => AMBER,
            9 => 0xff5348,
            _ => self.accent,
        };
        let f = sq(1. - t) * if v.comfort { 0.25 } else { 1. };
        self.glow(p, r, r, c, f * 0.8);
        if (5..=8).contains(&h.kind) {
            // La pousse attire les éclats. La rupture les projette vers l'extérieur.
            let burst = h.kind >= 7;
            let scale = self.zoom(h.z);
            let reach = if burst {
                0.12 + 1.71 * t
            } else {
                0.85 * (1. - t)
            };
            let count = if v.comfort { 5 } else { 12 };
            for j in 0..count {
                let a = 2.4 * j as f32 + 0.53 * h.x;
                let x = libm::cosf(a);
                let y = libm::sinf(a);
                let d = reach * scale * (0.62 + 0.36 * libm::cosf(a * 5.));
                let q = offset(
                    p,
                    d * x,
                    d * y + if burst { t * t * scale * 0.46 } else { 0. },
                );
                let length = (0.16 - 0.085 * t) * scale;
                let tip = offset(q, x * length, y * length);
                let tail = offset(q, -x * length, -y * length);
                let side = offset(q, -0.35 * y * length, 0.35 * x * length);
                self.face(&[tail, tip, side], c, f);
                self.line(tip, tail, 1.25, WHITE, f);
            }
            return;
        }
        for j in 0..14 {
            let a = 2.4 * j as f32 + 0.35 * t;
            let d = r * (0.55 + 0.4 * libm::sinf(j as f32 * 1.68).abs());
            let q = offset(p, d * libm::cosf(a), d * libm::sinf(a));
            self.line(q, point(q, p, 0.24), 1.6, c, f);
        }
    }
    fn paddle(&mut self, v: &View) {
        let p = self.at(v.px, v.py, 0.);
        let (w, h) = (self.k * v.pw, self.k * v.ph);
        let k = (self.k / 100.).max(0.6);
        let c = if let Some(col) = mineral(v.tint) {
            col
        } else if v.fire > 0. {
            0xff9358
        } else if v.wide > 0. {
            0x65ffc5
        } else {
            0x75edff
        };
        self.pixels(p, w, h, |b, x, y| {
            let a = x / w + 0.44 * y / h;
            let streak = (1. - (a + 0.51).abs() * 4.).max(0.);
            add(
                mix(b, 0x135c81, 0.16),
                dim(c, 0.055 + 0.067 * streak + 0.08 * sq(y / h)),
            )
        });
        let pulse = if v.comfort { 0. } else { v.bass.clamp(0., 1.) };
        // Seul le cadre vibre, au plus un millimètre, sans déplacer le centre.
        let delta = if v.comfort {
            0.
        } else {
            self.k * 0.001 * pulse * libm::sinf(TAU * 12. * v.t)
        };
        let rail = rect(p, w + delta, h - delta);
        self.frame(&rail, 13. * k, c, 0.12 * pulse);
        self.frame(&rail, 8. * k, 0x103152, 0.43);
        self.frame(&rail, 5. * k, c, 0.74);
        self.frame(&rail, 2.1 * k, WHITE, 0.9);
        if mineral(v.tint).is_some() {
            let mark = offset(p, 0., -h);
            self.oval(mark, 12. * k, 12. * k, 0x0d1525, 0.97);
            self.emblem(mark, 7. * k, v.tint);
        }
        for &q in &rail {
            self.glow(q, 12. * k, 12. * k, c, 0.46);
            self.line(
                offset(q, -6. * k, 0.),
                offset(q, 6. * k, 0.),
                1.2,
                WHITE,
                0.98,
            );
            self.line(
                offset(q, 0., -6. * k),
                offset(q, 0., 6. * k),
                1.2,
                WHITE,
                0.98,
            );
        }
    }
}
enum Sprite<'a> {
    Ball(&'a Ball),
    Block(&'a Block),
    Item(&'a Item),
    Hit(&'a Impact),
}
pub fn draw(dst: &mut [u32], w: usize, h: usize, v: &View) {
    if w == 0 || h == 0 || w > dst.len() / h {
        return;
    }
    let cx = w as f32 * 0.5;
    let cy = h as f32 * 0.5;
    let k = (cx / X).min(cy / Y);
    let mut f = Frame {
        buf: dst,
        w,
        h,
        cx,
        cy,
        k,
        accent: walls::accent(v.world),
    };
    walls::draw(&mut f, v);
    let mut shapes =
        Vec::with_capacity(v.blocks.len() + v.balls.len() + v.items.len() + v.hits.len());
    for b in &v.blocks {
        if b.z + b.hz < 0. {
            continue;
        }
        shapes.push((b.z - b.hz, Sprite::Block(b)));
        let p = f.at(b.x, -Y, b.z);
        let s = f.zoom(b.z);
        let rx = (b.hx + 0.4) * s;
        let ry = (b.hz * Y / (b.z + EYE) + 0.18) * s;
        f.pixels(p, rx, ry, |bg, x, y| {
            dim(bg, 0.28 + 0.72 * (sq(x / rx) + sq(y / ry)))
        });
    }
    for b in &v.balls {
        shapes.push((b.z - R, Sprite::Ball(b)));
        let p = f.at(b.x, -Y, b.z);
        let s = f.zoom(b.z) * R;
        f.glow(
            p,
            1.45 * s,
            0.5 * s,
            mineral(v.tint).unwrap_or(f.accent),
            0.47,
        );
    }
    for i in &v.items {
        shapes.push((i.z, Sprite::Item(i)));
    }
    for h in &v.hits {
        shapes.push((h.z, Sprite::Hit(h)));
    }
    shapes.sort_by(|a, b| b.0.total_cmp(&a.0));
    for (_, s) in shapes {
        match s {
            Sprite::Ball(b) => f.pearl(b, v),
            Sprite::Block(b) => f.block(b, v),
            Sprite::Item(b) => f.item(b, v),
            Sprite::Hit(i) => f.impact(i, v),
        }
    }
    f.paddle(v);
}
