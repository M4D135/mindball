// Vitrine des huit gardiens. Les facettes partagent le même tampon de
// profondeur, y compris les cristaux qui s'entrecroisent sur un seul socle.
use crate::hud::text;
use libm::{cosf, sinf};
use std::f32::consts::TAU;

pub(crate) const PIECES: [(&str, u32); 8] = [
    ("PRISME POLAIRE", 0x58eaff),
    ("COEUR DE BRAISE", 0xff6353),
    ("JUMELLES", 0x70ffae),
    ("ROSE DES VENTS", 0xf4a4ff),
    ("SABLIER", 0xffb03f),
    ("CATHEDRALE", 0x8881ff),
    ("COURONNE", 0xff4b9e),
    ("SOLEIL DOUBLE", 0xffeb70),
];
const WHITE: u32 = 0xf3fbff;
const MINT: u32 = 0x70ffde;
const SLATE: u32 = 0x94b0cb;
type Point = [f32; 3];

fn mix(a: u32, b: u32, t: f32) -> u32 {
    let n = (t.clamp(0., 1.) * 256.) as u32;
    let m = 256 - n;
    let rb = ((a & 0xff00ff) * m + (b & 0xff00ff) * n) >> 8;
    let g = ((a & 0xff00) * m + (b & 0xff00) * n) >> 8;
    (rb & 0xff00ff) | (g & 0xff00)
}

struct Canvas<'a> {
    pixels: &'a mut [u32],
    width: usize,
    height: usize,
    depth: Vec<f32>,
}
impl Canvas<'_> {
    fn rect(&mut self, x: i32, y: i32, w: i32, h: i32, c: u32) {
        let x0 = x.max(0) as usize;
        let x1 = ((x + w).max(0) as usize).min(self.width);
        if x1 <= x0 {
            return;
        }
        for row in (y.max(0) as usize)..((y + h).max(0) as usize).min(self.height) {
            let base = row * self.width;
            self.pixels[base + x0..base + x1].fill(c);
        }
    }
    fn label(&mut self, x: i32, y: i32, s: &str, k: usize, c: u32) {
        let left = x - ((s.len() * 6 - 1) * k / 2) as i32;
        text(
            self.pixels,
            self.width,
            left.max(0) as usize,
            y.max(0) as usize,
            s,
            k,
            c,
        );
    }
    fn halo(&mut self, x: f32, y: f32, rx: f32, ry: f32, c: u32, intensity: f32) {
        for j in (y - ry) as usize..((y + ry + 1.) as usize).min(self.height) {
            let fy = (j as f32 - y) / ry;
            for i in (x - rx) as usize..((x + rx + 1.) as usize).min(self.width) {
                let fx = (i as f32 - x) / rx;
                let k = (1. - fx * fx - fy * fy).max(0.);
                let p = &mut self.pixels[j * self.width + i];
                *p = mix(*p, c, k * k * intensity);
            }
        }
    }
    fn face(&mut self, a: Point, b: Point, c: Point, color: u32, open: bool) {
        let u = [b[0] - a[0], b[1] - a[1], b[2] - a[2]];
        let v = [c[0] - a[0], c[1] - a[1], c[2] - a[2]];
        let nx = u[1] * v[2] - u[2] * v[1];
        let ny = u[2] * v[0] - u[0] * v[2];
        let nz = u[0] * v[1] - u[1] * v[0];
        if nz.abs() < 0.01 {
            return;
        }
        let inv = nz.signum() / (nx * nx + ny * ny + nz * nz).sqrt();
        let key = ((-0.57 * nx - 0.74 * ny + 0.36 * nz) * inv).max(0.);
        let glint = ((-0.36 * nx - 0.40 * ny + 0.84 * nz) * inv).clamp(0., 1.);
        let edge = 1. - nz * inv;
        let base = if open {
            let glass = mix(0x0c143a, color, 0.27 + key * 0.83 + edge * 0.26);
            mix(glass, WHITE, glint.powi(15) * 0.92 + edge * edge * 0.23)
        } else {
            mix(0x142337, 0x334962, key * 0.62 + edge * 0.25)
        };
        let line = if open {
            mix(color, WHITE, 0.68)
        } else {
            0x52667c
        };
        let extent = nz.abs()
            / ((u[0].abs() + u[1].abs())
                .max(v[0].abs() + v[1].abs())
                .max(0.01));
        let x0 = a[0].min(b[0]).min(c[0]) as usize;
        let x1 = ((a[0].max(b[0]).max(c[0]) + 1.) as usize).min(self.width);
        let y0 = a[1].min(b[1]).min(c[1]) as usize;
        let y1 = ((a[1].max(b[1]).max(c[1]) + 1.) as usize).min(self.height);
        for y in y0..y1 {
            let dy = y as f32 + 0.5 - a[1];
            for x in x0..x1 {
                let dx = x as f32 + 0.5 - a[0];
                let r = (dx * v[1] - dy * v[0]) / nz;
                let s = (dy * u[0] - dx * u[1]) / nz;
                let margin = r.min(s).min(1. - r - s);
                if margin < 0. {
                    continue;
                }
                let z = a[2] + r * u[2] + s * v[2];
                let idx = y * self.width + x;
                if z > self.depth[idx] {
                    self.depth[idx] = z;
                    let light = if open {
                        mix(base, WHITE, 0.22 * (1. - r) * (1. - s) * key)
                    } else {
                        base
                    };
                    self.pixels[idx] = mix(
                        light,
                        line,
                        (1. - margin * extent).max(0.) * if open { 0.56 } else { 0.24 },
                    );
                }
            }
        }
    }
    fn gem(&mut self, x: f32, y: f32, size: f32, index: usize, time: f32, open: bool) {
        let color = PIECES[index].1;
        let yaw = 0.38 + time * 0.68;
        let (sy, cy) = (sinf(yaw), cosf(yaw));
        let tilt = 0.28 + 0.11 * sinf(time * 0.72);
        let (st, ct) = (sinf(tilt), cosf(tilt));
        let mut stone =
            |sides: usize, rings: &[(f32, f32, f32)], offset: f32, lean: f32, star: f32| {
                let vertex = |j: usize, (height, radius, twist): (f32, f32, f32)| {
                    let angle = TAU * (j as f32 + twist) / (sides as f32);
                    let r = if j.is_multiple_of(2) {
                        radius
                    } else {
                        radius * star
                    };
                    let a = cosf(angle) * r + offset + lean * height;
                    let b = sinf(angle) * r;
                    let depth = cy * b - sy * a;
                    let z = depth * ct + height * st;
                    let scale = size / (1. - 0.09 * z);
                    [
                        x + (cy * a + sy * b) * scale,
                        y - (height * ct - depth * st) * scale,
                        z,
                    ]
                };
                for pair in rings.windows(2) {
                    for j in 0..sides {
                        let k = (j + 1) % sides;
                        let [a, b, c, d] = [
                            vertex(j, pair[0]),
                            vertex(k, pair[0]),
                            vertex(k, pair[1]),
                            vertex(j, pair[1]),
                        ];
                        self.face(a, b, c, color, open);
                        self.face(a, c, d, color, open);
                    }
                }
            };
        match index {
            0 => stone(
                6,
                &[
                    (-1., 0., 0.),
                    (-0.49, 0.52, 0.),
                    (0.49, 0.52, 0.),
                    (1., 0., 0.),
                ],
                0.,
                0.,
                1.,
            ),
            1 => stone(
                8,
                &[
                    (-0.95, 0., 0.),
                    (0.21, 0.94, 0.),
                    (0.57, 0.56, 0.5),
                    (0.57, 0., 0.),
                ],
                0.,
                0.,
                1.,
            ),
            2 => {
                for d in [-1., 1.] {
                    stone(
                        5,
                        &[
                            (-0.9, 0., 0.),
                            (-0.39, 0.36, 0.),
                            (0.49, 0.36, 0.),
                            (0.9, 0., 0.),
                        ],
                        0.33 * d,
                        0.41 * d,
                        1.,
                    );
                }
            }
            3 => stone(
                12,
                &[(-0.74, 0., 0.), (0., 1.04, 0.), (0.74, 0., 0.)],
                0.,
                0.,
                0.4,
            ),
            4 => stone(
                5,
                &[
                    (-0.94, 0., 0.),
                    (-0.72, 0.7, 0.),
                    (0., 0.17, 0.5),
                    (0.72, 0.7, 1.),
                    (0.94, 0., 1.),
                ],
                0.,
                0.,
                1.,
            ),
            5 => {
                for i in 0..5 {
                    let a = TAU * i as f32 / 5.;
                    let x0 = 0.44 * cosf(a);
                    stone(
                        4,
                        &[
                            (-0.75, 0., 0.),
                            (-0.46, 0.29, 0.),
                            (0.11, 0.29, 0.),
                            (0.5, 0., 0.),
                        ],
                        x0,
                        x0,
                        1.,
                    );
                }
                stone(
                    5,
                    &[
                        (-0.92, 0., 0.),
                        (-0.45, 0.42, 0.),
                        (0.51, 0.35, 0.),
                        (1., 0., 0.),
                    ],
                    0.,
                    0.,
                    1.,
                );
            }
            6 => {
                stone(
                    8,
                    &[
                        (-0.84, 0., 0.),
                        (-0.25, 0.7, 0.),
                        (0., 0.41, 0.),
                        (0., 0., 0.),
                    ],
                    0.,
                    0.,
                    1.,
                );
                for i in -1..=1 {
                    let d = i as f32;
                    stone(
                        4,
                        &[
                            (-0.39, 0., 0.),
                            (0., 0.32, 0.),
                            (0.79 - 0.22 * d.abs(), 0., 0.),
                        ],
                        d * 0.46,
                        d * 0.44,
                        1.,
                    );
                }
            }
            _ => stone(
                10,
                &[
                    (-0.99, 0., 0.),
                    (-0.42, 0.73, 0.),
                    (0., 0.98, 0.5),
                    (0.42, 0.73, 1.),
                    (0.99, 0., 1.),
                ],
                0.,
                0.,
                0.64,
            ),
        }
    }
}

pub fn draw(
    dst: &mut [u32],
    w: usize,
    h: usize,
    unlocked: u8,
    selected: u8,
    t: f32,
    comfort: bool,
) {
    if w == 0 || h == 0 || h > dst.len() / w {
        return;
    }
    let t = if comfort || !t.is_finite() { 0. } else { t };
    let (wf, hf) = (w as f32, h as f32);
    let id = usize::from(selected.min(7));
    let owned = unlocked & (1 << id) != 0;
    let (name, tint) = PIECES[id];
    let color = if owned { tint } else { 0x7897ad };
    let mut c = Canvas {
        pixels: &mut dst[..w * h],
        width: w,
        height: h,
        depth: vec![f32::NEG_INFINITY; w * h],
    };
    for (j, p) in c.pixels.chunks_exact_mut(w).enumerate() {
        let q = (j as f32 / hf - 0.36).abs();
        p.fill(mix(0x040912, 0x101f36, 1. - q * 1.55));
    }
    let k = (w / 340).min(h / 188).max(1);
    let headline = (w / 200).min(h / 100).max(1);
    let left = (wf * 0.075) as usize;
    let right = w - left;
    let top = (hf * 0.055) as usize;
    text(c.pixels, w, left, top, "COLLECTION", headline, WHITE);
    text(
        c.pixels,
        w,
        right.saturating_sub(30 * headline),
        top,
        &format!("{} / 8", unlocked.count_ones()),
        headline,
        MINT,
    );
    let rule = (hf * 0.155) as i32;
    c.rect(left as i32, rule, (right - left) as i32, 1, 0x355372);
    let rows = if wf < hf * 1.07 { 2 } else { 1 };
    let cols = 8 / rows;
    let (cx, cy) = (wf * 0.5, hf * if rows == 1 { 0.359 } else { 0.342 });
    let size = (hf * if rows == 1 { 0.172 } else { 0.146 }).min(wf * 0.34);
    c.halo(
        cx,
        cy,
        2.1 * size,
        1.34 * size,
        color,
        if owned { 0.18 } else { 0.08 },
    );
    c.halo(cx, cy + size * 1.11, size * 1.17, size * 0.105, color, 0.42);
    c.halo(cx, cy + size * 1.11, size * 0.65, size * 0.023, WHITE, 0.4);
    c.gem(cx, cy - size * 0.033 * sinf(t * 1.4), size, id, t, owned);
    let title = format!("{:02}  /  {}", id + 1, name);
    let m = (w / (title.len() * 7)).min(h / 138).max(1);
    c.label(
        w as i32 / 2,
        (cy + size * 1.35) as i32,
        &title,
        m,
        if owned { color } else { SLATE },
    );
    let start = hf * if rows == 1 { 0.69 } else { 0.615 };
    let gap = (hf * 0.89 - start) / rows as f32;
    let pitch = ((right - left) as f32 / cols as f32).min(gap * 1.42);
    let span = pitch.min(gap);
    for (i, &(_, hue)) in PIECES.iter().enumerate() {
        let open = unlocked & (1 << i) != 0;
        let x = cx + pitch * ((i % cols) as f32 + 0.5 - cols as f32 * 0.5);
        let y = start + gap * ((i / cols) as f32 + 0.5);
        let selected = i == id;
        let w0 = (pitch * 0.89) as i32;
        let h0 = (gap * 0.91) as i32;
        let x0 = x as i32 - w0 / 2;
        let y0 = y as i32 - h0 / 2;
        c.rect(
            x0,
            y0,
            w0,
            h0,
            if selected {
                mix(0x10233a, color, 0.12)
            } else {
                0x0b1628
            },
        );
        if selected {
            for a in [x0, x0 + w0 - 1] {
                c.rect(a, y0, 1, h0, color);
            }
            c.rect(x0, y0, w0, 1, color);
            c.rect(x0, y0 + h0 - k as i32, w0, k as i32, color);
        }
        let shade = if open { hue } else { 0x54718d };
        if open {
            c.halo(x, y, span * 0.52, span * 0.48, shade, 0.19);
        }
        c.gem(
            x,
            y - span * 0.074,
            span * 0.30,
            i,
            if selected { t } else { 0. },
            open,
        );
        let small = k.min((span / 50.) as usize).max(1);
        c.label(
            x as i32,
            y0 + h0 - (11 * small) as i32,
            &format!("{:02}", i + 1),
            small,
            if selected { WHITE } else { shade },
        );
    }
    c.label(
        w as i32 / 2,
        (hf * 0.935) as i32,
        "FLECHES  CHANGER     A / ECHAP  RETOUR",
        k,
        SLATE,
    );
}
