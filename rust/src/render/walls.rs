use super::*;
use std::cell::RefCell;
pub(super) fn accent(world: u8) -> C {
    [
        0x79e8ff, 0x33fff2, 0xa0ffb3, 0xf958e3, 0xffcb70, 0xb0deff, 0xffdb5f, 0xffb76b, 0xff6081,
        0xffd988, 0x9de2d1,
    ][world as usize % 11]
}
const W: usize = 512;
const H: usize = 256;
// Une surface se répète sur 12 m. Les deux côtés du couloir se répondent.
struct Maps {
    world: u8,
    layers: [Vec<C>; 3],
}
thread_local! {static MAPS:RefCell<Option<Maps>>=const{RefCell::new(None)};}
#[inline]
fn fract(x: f32) -> f32 {
    x - x.floor()
}
fn cell(x: f32) -> f32 {
    (fract(x) - 0.5).abs() * 2.
}
fn band(x: f32, width: f32) -> f32 {
    1. / (1. + sq(x / width))
}
fn hash(a: i32, b: i32) -> f32 {
    let n = (a as u32).wrapping_mul(1234567) ^ (b as u32).wrapping_mul(35304337);
    let r = (n ^ (n >> 11)).wrapping_mul(0x9e3779b9);
    (r ^ (r >> 15)) as f32 / 4294967296.
}
fn crystal(u: f32, v: f32, layer: usize) -> C {
    let x = cell(u);
    let y = if layer == 0 { cell(v) } else { cell(v * 2.) };
    let a = (x + 0.24 * y).abs();
    let b = (y - 0.18 * x).abs();
    let t = a.min(b);
    let s = a.max(b);
    let d = cell(0.85 * s + 0.56 * t);
    let q = cell(1.43 * s - 0.92 * t);
    let z = cell(d * 0.68 + q * 0.44 + 0.43 * t);
    let mut c = mix(0x080d29, 0x515597, 0.17 + 0.73 * q);
    let facet = cell(0.85 * d + 0.78 * (s - t));
    let plane = cell(t * 0.77 - q * 0.6);
    c = mix(c, 0x0d788e, 0.60 * facet);
    c = mix(c, 0x10799a, (s - d).abs() * 0.79);
    c = add(c, dim(0x278b98, sq(1. - z) * d));
    c = add(c, dim(0x782365, 0.73 * band(q - 0.61, 0.10)));
    if d < 0.24 {
        c = dim(c, 0.58 + d);
    }
    if z < 0.20 {
        c = mix(c, 0x0b1c38, 0.54);
    }
    if plane < 0.24 {
        c = dim(c, 0.39 + plane);
    }
    if facet < 0.32 {
        c = mix(c, 0x253168, 0.47);
    }
    c = add(c, dim(0x1e837c, 0.57 * band(plane - 0.54, 0.14)));
    c = add(c, dim(0x87568c, 0.54 * band(facet - 0.41, 0.08)));
    let f = (s - 0.78 * t - 0.37).abs();
    add(
        add(
            c,
            dim(
                0x6bbfee,
                0.87 * band(f, 0.018) + 0.23 * band(d - 0.35, 0.063),
            ),
        ),
        dim(0xff9fa9, 0.62 * band(z - 0.48, 0.021)),
    )
}
fn motif(world: u8, layer: usize, u: f32, v: f32) -> C {
    let wall = layer == 0;
    let top = layer == 1;
    let x = cell(3. * u);
    let y = cell(v);
    let a = accent(world);
    match world {
        0 => crystal(u, v, layer),
        1 => {
            let bend = 0.11 * libm::sinf(TAU * (u * 2. + v * 0.7));
            let e = cell(v + bend);
            let d = cell(5. * u + 2. * bend);
            let coral = cell(14. * u + bend * 3.);
            let ring = (sq(coral) + sq(cell(v * 7. + bend))).sqrt();
            let base = mix(0x071844, 0x00baba, 0.38 + 0.6 * x - 0.25 * e);
            let c = mix(
                base,
                mix(0xeb5990, 0xffbe65, d),
                0.84 * band(ring - 0.54, 0.18) * (0.4 + e),
            );
            let wave = cell(8. * u + 0.34 * libm::cosf(v * TAU * 3.));
            let strand = cell(6. * v + 0.25 * libm::sinf(u * TAU * 4.));
            let c = add(
                c,
                dim(
                    0x81ffef,
                    0.47 * band(d - e, 0.09) + 0.48 * band(wave + strand - 1.6, 0.085),
                ),
            );
            if !wall || e < 0.45 {
                return c;
            }
            let polyps = (sq(cell(u * 31. + 0.7 * e)) + sq(cell(v * 13. + 0.3 * wave))).sqrt();
            add(
                mix(c, 0x56103c, 0.51 * d),
                dim(0xff9b58, band(polyps - 0.65, 0.22) * e),
            )
        }
        2 => {
            let stem = cell(u * 4.);
            let q = (sq(stem) + sq((v - 0.36) * 8.)).sqrt();
            let c = mix(0x062233, 0x167755, v);
            if wall && q < 0.95 {
                let fleck = sq(cell(14. * u)) + sq(cell(v * 9.));
                let rim = band(v - 0.412 + 0.035 * stem, 0.017);
                let mut c = mix(0x472954, 0xf78562, 0.42 + 0.53 * (1. - q) - 0.25 * stem);
                c = add(c, dim(0xffea91, 0.91 * band(fleck, 0.19) + 0.65 * rim));
                if v > 0.418 - 0.03 * stem {
                    dim(c, 0.53 + 0.23 * cell(stem * 9.))
                } else {
                    c
                }
            } else if wall && v > 0.36 && stem < 0.18 + 0.13 * sq(v) {
                mix(
                    0x442749,
                    0xffdeb1,
                    1. - stem * 3. - 0.49 * band(v - 0.42, 0.059),
                )
            } else {
                let r = (sq(cell(10. * u)) + sq(cell(5. * v))).sqrt();
                let cap = (sq(cell(7. * u + v)) + sq(cell(4. * v))).sqrt();
                if !wall && !top && cap < 0.69 {
                    let tint = mix(0xeba54f, 0xaf55b0, cell(u * 3.));
                    return add(
                        dim(tint, 1. - 0.52 * cap),
                        dim(
                            0xffdb94,
                            0.43 * band(cap - 0.49, 0.06) + 0.53 * band(r, 0.18),
                        ),
                    );
                }
                add(
                    c,
                    dim(
                        if top { 0x2eaded } else { 0xc2efa0 },
                        0.86 * band(r, 0.28) * x,
                    ),
                )
            }
        }
        3 => {
            let e = (x + y * 0.5 - 0.91).abs();
            let col = mix(0x7628ff, 0xff3f94, v);
            let c = add(
                0x100b2e,
                dim(col, 0.16 * x + 0.82 * band(e, 0.045) + 0.37 * band(e, 0.20)),
            );
            add(c, dim(0x45eeff, band(cell(v * 3.), 0.09)))
        }
        4 | 5 => {
            let snow = world == 5;
            let peak = 0.61 - 0.26 * x - 0.13 * cell(u * 7.) - 0.035 * cell(u * 19.);
            let sky = if snow {
                mix(0x112c50, 0xe3c8ce, v * 1.46)
            } else {
                mix(0x286a93, 0xffac53, v * 1.82)
            };
            if wall && !snow {
                // Stipe courbé et couronne découpée au premier plan.
                let a = fract(u * 2.) - 0.48;
                let b = v - 0.25;
                let stalk = (a - 0.32 * b + 0.20 * b * b).abs();
                if b > 0. && b < 0.60 && stalk < 0.013 + 0.026 * b {
                    return mix(0x2d2331, 0x8c562d, 0.4 * cell(b * 49.) + 0.28 * stalk * 51.);
                }
                for i in [0.085, 0.009, -0.092] {
                    let d = b - 4.1 * a * a - i + 0.43 * a.abs();
                    let leaf = 0.045 - 0.17 * a.abs() + 0.012 * cell(a * 31.);
                    if d.abs() < leaf {
                        return mix(0x142932, 0x21584a, 0.72 * cell(a * 41.));
                    }
                }
            }
            if top || wall && v < (if snow { peak } else { 0.52 }) {
                let cloud = cell(v * 6. + 0.56 * cell(3. * u) + 0.15 * cell(11. * u));
                let c = add(sky, dim(0xffb792, 0.16 * band(cloud, 0.32)));
                add(
                    c,
                    dim(0xffc48b, 0.84 * band(x, 0.35) * band(v - 0.39, 0.24)),
                )
            } else if snow {
                let e = if wall { v - peak } else { y * 0.2 };
                let ridge = cell(u * 11. + e * 3.);
                let edge = if e < 0.10 + 0.08 * ridge { 0.38 } else { 0. };
                mix(
                    0x132d55,
                    0xd7e9f4,
                    (0.56 + edge + 0.29 * ridge) * (1. - e * 1.9),
                )
            } else {
                let d = v * 5. + libm::sinf(u * TAU * 3.) * 0.15;
                let foam = cell(v * 9. + 0.39 * cell(u * 5.) + 0.12 * cell(u * 33.));
                let sand = if wall {
                    (v - 0.66) * 5.
                } else {
                    0.69 + 0.31 * cell(2. * v + u)
                };
                let c = mix(0x127d9c, 0xdbad74, sand.max(0.));
                add(
                    c,
                    dim(
                        0xffe6b1,
                        0.39 * band(cell(d), 0.20) + 0.36 * band(foam, 0.22),
                    ),
                )
            }
        }
        6 | 7 => {
            let wood = world == 7;
            let plank = cell(if wall { v * 12. } else { v * 16. });
            if wood {
                let grain = cell(v * 29. + 0.46 * cell(3. * u) + 0.08 * cell(13. * u));
                let base = mix(
                    0x351e24,
                    0xb66839,
                    0.34 + 0.28 * plank + 0.17 * grain + 0.22 * x,
                );
                if wall && x < 0.62 && y < 0.53 {
                    if x < 0.060 || y < 0.052 {
                        return 0x613720;
                    }
                    let sunset = mix(0xf6a653, 0x2c2641, (v - 0.38) * 3.);
                    return add(
                        sunset,
                        dim(0xffc461, 0.75 * band(y, 0.36) * band(x - 0.24, 0.21)),
                    );
                }
                let beam = cell(u * 4.);
                let light = if top {
                    0.68 * band(x, 0.21) * band(y, 0.29)
                } else {
                    0.
                };
                return add(
                    dim(base, (2.3 - 1.78 * beam).min(1.) * (0.89 + 0.11 * plank)),
                    dim(0xffef97, light),
                );
            }
            if !wall {
                let led = band(x - 0.86, 0.10) * band(plank, 0.54);
                let base = if top { 0x230f18 } else { 0x472218 };
                let c = mix(0xffac24, 0x25d88a, cell(v * 5.));
                return add(
                    base,
                    dim(
                        c,
                        0.94 * led + 0.18 * band(x - 0.86, 0.19) + 0.26 * band(y, 0.074),
                    ),
                );
            }
            if x < 0.76 {
                let r = (sq(x * 1.6) + sq(cell(v * 2.) * 1.16)).sqrt();
                let mut c = mix(0x110e1a, 0x74564a, 0.19 + 0.43 * r);
                if r < 0.45 {
                    c = mix(
                        0x190f1a,
                        0xcd783a,
                        0.28 + 0.32 * (1. - r * 2.) + 0.11 * plank,
                    )
                }
                return add(
                    c,
                    dim(
                        0xf8c161,
                        0.92 * band(r - 0.96, 0.051)
                            + 0.42 * band(r - 0.42, 0.063)
                            + 0.28 * band(r - 0.76, 0.028),
                    ),
                );
            }
            if v < 0.33 {
                0x0b7655
            } else if v < 0.66 {
                0xe4c548
            } else {
                0xbf3b31
            }
        }
        8 => {
            let v = v + 0.075 * libm::sinf(TAU * 3. * u);
            let r = (sq(x) + sq(cell(v * 2.))).sqrt();
            let c = mix(0x290620, 0xcd3359, 0.73 * r);
            let e = cell(v * 3. + 0.65 * cell(4. * u) + 0.21 * cell(u * 11.));
            let c = mix(c, 0x350535, 0.83 * band(e - 0.59, 0.07));
            let c = add(c, dim(0xcb4733, 0.43 * band(e - 0.43, 0.09)));
            add(
                c,
                dim(
                    0xff956b,
                    0.67 * band(r - 0.78, 0.13) + 0.34 * band(x - 0.4, 0.13),
                ),
            )
        }
        9 => {
            let arch = if wall {
                ((sq(x) + sq((v - 0.45).min(0.) * 2.)).sqrt() - 0.78).abs()
            } else {
                (x - y).abs()
            };
            let color = mix(0x35216b, 0x933f50, cell(u * 7. + v * 2.));
            if wall && x < 0.62 && v > 0.26 && v < 0.8 {
                let lens = (sq(x * 1.78) + sq(y * 1.82)).sqrt();
                let angle = libm::atan2f(fract(u * 3.) - 0.5, v - 0.5);
                let rose = libm::cosf(angle * 6.).abs();
                return add(
                    mix(0x2d1935, 0xb34873, rose * 0.91),
                    dim(a, band(lens - 0.93, 0.061) + 0.45 * band(rose - 0.44, 0.15)),
                );
            }
            add(
                dim(color, 0.31 + 0.66 * cell(v * 6.)),
                dim(a, 0.93 * band(arch, 0.055)),
            )
        }
        _ => {
            if top {
                return if x < 0.42 && y < 0.16 {
                    0xcbffe9
                } else {
                    mix(0x11151d, 0x557265, band(y, 0.44))
                };
            }
            if wall {
                let c = mix(0x18202b, 0x81918a, 0.25 + 0.5 * v);
                if x < 0.43 && v > 0.18 {
                    if x < 0.32 && v < 0.44 && v > 0.23 {
                        return if cell(x * 9.) < 0.39 {
                            0x1d2121
                        } else {
                            0x7d9191
                        };
                    }
                    if (x - 0.32).abs() < 0.052 && (v - 0.62).abs() < 0.03 {
                        return 0xcd9d62;
                    }
                    return dim(c, 0.46);
                }
                return dim(c, 0.72 + 0.27 * cell(v * 8.));
            }
            if ((u * 10.) as i32 + (v * 8.) as i32) & 1 == 0 {
                0x485453
            } else {
                0x172125
            }
        }
    }
}
impl Maps {
    fn new(world: u8) -> Self {
        let layers = std::array::from_fn(|layer| {
            let mut out = Vec::with_capacity(W * H);
            for j in 0..H {
                for i in 0..W {
                    let c = motif(
                        world,
                        layer,
                        (i as f32 + 0.5) / W as f32,
                        (j as f32 + 0.5) / H as f32,
                    );
                    out.push(add(c, dim(0x090b0f, hash(i as i32, j as i32))));
                }
            }
            // Le long du couloir, la taille du texel projeté varie avec
            // le carré de la profondeur. Filtrage 4 × 2 pour le lointain.
            let mut start = 0;
            for level in 0..3 {
                let w = W >> (2 * level);
                let h = H >> level;
                for y in (0..h).step_by(2) {
                    for x in (0..w).step_by(4) {
                        let i = start + x + w * y;
                        let pair = |j| mix8(out[j], out[j + w], 128);
                        let left = mix8(pair(i), pair(i + 1), 128);
                        let right = mix8(pair(i + 2), pair(i + 3), 128);
                        out.push(mix8(left, right, 128));
                    }
                }
                start += w * h;
            }
            out
        });
        Self { world, layers }
    }
    #[inline(always)]
    fn filtered(b: &[C], x: usize, y: usize, level: u32) -> C {
        let w = W >> (2 * level);
        let h = H >> level;
        let start = (W * H - w * h) * 8 / 7;
        let x = (x >> (2 * level)).wrapping_sub(128);
        let y = (y >> level).saturating_sub(128).min((h - 1) * 256 - 1);
        let i = (x >> 8) & (w - 1);
        let j = start + (y >> 8) * w;
        let a = j + i;
        let c = j + ((i + 1) & (w - 1));
        let fx = (x & 255) as u32;
        let fy = (y & 255) as u32;
        mix8(mix8(b[a], b[c], fx), mix8(b[a + w], b[c + w], fx), fy)
    }
    #[inline(always)]
    fn sample(&self, layer: usize, r: &Ray, y: usize) -> C {
        let b = &self.layers[layer];
        let first = Self::filtered(b, r.x, y, r.level);
        if r.blend == 0 {
            return first;
        }
        mix8(first, Self::filtered(b, r.x, y, r.level + 1), r.blend)
    }
}
struct Ray {
    x: usize,
    inv: f32,
    light: u32,
    fog: C,
    level: u32,
    blend: u32,
}
impl Ray {
    fn new(r: f32, v: &View, extent: f32) -> Self {
        let inv = 1. / r.max(0.0001);
        let z = EYE * (inv - 1.);
        let t = z + v.travel;
        let x = (fract(t / 12.) * (W * 256) as f32) as usize;
        let e = cell(t / 7.);
        let lamp = 0.67 + 0.19 * e + 0.16 * band(e - 0.94, 0.021);
        let fog = 1. / (1. + sq(0.025 * z));
        let light = (lamp * fog * 256.).min(256.) as u32;
        let area = (EYE * W as f32 / 12.) * inv * inv / extent;
        let lod = (libm::log2f(area) * 0.5).clamp(0., 3.);
        let level = lod as u32;
        let blend = ((lod - level as f32) * 256.) as u32;
        Self {
            x,
            inv,
            light,
            fog: dim(accent(v.world), 0.19 * (1. - fog) * fog),
            level,
            blend,
        }
    }
}
pub(super) fn draw(f: &mut Frame, v: &View) {
    let ex = X * f.k;
    let ey = Y * f.k;
    let xs: Vec<_> = (0..f.w)
        .map(|x| {
            let u = (x as f32 + 0.5 - f.cx) / ex;
            (u, Ray::new(u.abs(), v, ex))
        })
        .collect();
    MAPS.with(|maps| {
        let mut m = maps.borrow_mut();
        if m.as_ref().map(|q| q.world) != Some(v.world) {
            *m = Some(Maps::new(v.world));
        }
        let tex = m.as_ref().unwrap();
        for (y, row) in f.buf.chunks_exact_mut(f.w).take(f.h).enumerate() {
            let sy = (y as f32 + 0.5 - f.cy) / ey;
            let ry = Ray::new(sy.abs(), v, ey);
            let plane = if sy < 0. { 1 } else { 2 };
            for (p, (sx, rx)) in row.iter_mut().zip(&xs) {
                let (layer, r, t) = if sx.abs() > sy.abs() {
                    (0, rx, sy)
                } else {
                    (plane, &ry, *sx)
                };
                let s = ((1. + t * r.inv) * (H * 128) as f32) as usize;
                let c = tex.sample(layer, r, s);
                *p = add(mix8(0, c, r.light), r.fog);
            }
        }
    });
    let bass = if v.comfort { 0. } else { v.bass.clamp(0., 1.) };
    let c = (f.cx, f.cy);
    for corner in rect(c, ex, ey) {
        let near = point(c, corner, 0.065);
        f.line(near, corner, 8. + 6. * bass, f.accent, 0.14);
        f.line(near, corner, 2.4 + 1.5 * bass, f.accent, 0.66);
        f.line(near, corner, 0.9, WHITE, 0.79);
        for n in 0..7 {
            let z = 8. * (1. - fract(v.travel / 8.) + n as f32);
            let scale = EYE / (EYE + z);
            let p = point(c, corner, scale);
            let size = f.k * scale;
            f.glow(
                p,
                0.52 * size,
                0.48 * size,
                f.accent,
                (0.32 + bass * 0.52) * scale,
            );
            f.line(p, point(c, corner, scale * 0.95), 2.6, WHITE, 0.75 * scale);
        }
    }
}
