// Centre de la sphère dans le repère du bloc. Un simple pavé agrandi
// introduirait de la matière invisible aux coins des ouvertures.
use crate::model::{Ball, Block, R};

pub(super) type V = [f32; 3];
fn dot(a: V, b: V) -> f32 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}

pub(super) fn impact(b: Ball, o: Block, movement: V, from: f32, dt: f32) -> Option<(f32, V)> {
    let v = [b.vx - movement[0], b.vy - movement[1], b.vz - movement[2]];
    let mut p = [b.x - o.x, b.y - o.y, b.z - o.z];
    let h = [o.hx, o.hy, o.hz];
    for i in [2, 0, 1] {
        p[i] -= movement[i] * from;
        if p[i].abs() > h[i] + R + v[i].abs() * dt {
            return None;
        }
    }
    // Entre deux franchissements des plans du bloc, la distance au
    // point le plus proche est la norme d'une fonction affine.
    let mut cuts = [0.; 8];
    let mut n = 1;
    for i in 0..3 {
        if v[i].abs() < 1e-7 {
            continue;
        }
        for face in [-h[i], h[i]] {
            let time = (face - p[i]) / v[i];
            if time > 0. && time < dt {
                cuts[n] = time;
                n += 1;
            }
        }
    }
    cuts[n] = dt;
    cuts[..=n].sort_unstable_by(f32::total_cmp);
    for pair in cuts[..=n].windows(2) {
        let (lo, hi) = (pair[0], pair[1]);
        let mut d = [0.; 3];
        let mut u = [0.; 3];
        for i in 0..3 {
            let mid = p[i] + v[i] * (lo + hi) * 0.5;
            if mid.abs() > h[i] {
                d[i] = p[i] + v[i] * lo - h[i].copysign(mid);
                u[i] = v[i];
            }
        }
        let dv = dot(d, u);
        if dv >= -1e-7 {
            continue;
        }
        let gap = dot(d, d) - R * R;
        let disc = dv * dv - dot(u, u) * gap;
        if disc < 0. {
            continue;
        }
        let t = gap.max(0.) / (-dv + disc.sqrt());
        if lo + t > hi + 1e-7 {
            continue;
        }
        for i in 0..3 {
            d[i] += u[i] * t;
        }
        let len = dot(d, d).sqrt();
        if len > 1e-6 {
            return Some(((lo + t).min(dt), d.map(|x| x / len)));
        }
    }
    None
}

pub(super) fn reflect(b: &mut Ball, n: V, movement: V, speed: f32) {
    // Réflexion dans le repère de la face mobile. Le plafond de vitesse
    // empêche une succession de chocs avec les coulisses d'emballer le jeu.
    let k = 2.
        * dot(
            [b.vx - movement[0], b.vy - movement[1], b.vz - movement[2]],
            n,
        );
    b.vx -= k * n[0];
    b.vy -= k * n[1];
    b.vz -= k * n[2];
    let gain = (speed * 1.16 / (b.vx * b.vx + b.vy * b.vy + b.vz * b.vz).sqrt()).min(1.);
    b.vx *= gain;
    b.vy *= gain;
    b.vz *= gain;
    // Un ricochet rasant ne doit pas immobiliser la boule sur le même
    // plan. Garder son sens après le choc et dévier les tirs trop plats.
    let minimum = speed * 0.52;
    if b.vz.abs() < minimum {
        let lateral = (b.vx * b.vx + b.vy * b.vy).sqrt();
        let k = (speed * 0.90 / lateral).min(1.);
        b.vx *= k;
        b.vy *= k;
        b.vz = minimum.copysign(b.vz);
    }
    b.x += 0.0001 * n[0];
    b.y += 0.0001 * n[1];
    b.z += 0.0001 * n[2];
}
