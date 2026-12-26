use super::*;

const OMBRE: i32 = 1;
const PORTE: i32 = 2;
const LAMBEAU: i32 = 3;

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], rang: i32) {
    if let Some(i) = creer(
        cibles,
        OMBRE,
        [120.0, 40.0, 800.0],
        [74.0, 206.0, 42.0],
        7 + (rang / 3).min(3),
    ) {
        let c = &mut cibles[i];
        c.compte = true;
        c.marge = 112.0;
        c.finit = 1.9;
        c.points = 60;
    }
    if let Some(i) = creer(cibles, PORTE, [-60.0, 10.0, 640.0], [95.0, 95.0, 9.0], 99) {
        let c = &mut cibles[i];
        c.dure = true;
        c.marge = 14.0;
        c.points = 0;
        c.finit = 1.9;
    }
    p[1] = 3.2;
}

pub(super) fn pas(cibles: &mut Cibles, p: &mut [f32; 8], pas: &mut Pas<'_>) -> i32 {
    let Some(ci) = premiere(cibles, OMBRE) else {
        return 0;
    };
    let dt = pas.dt;
    let rang = pas.rang;
    let t = pas.depuis;
    // La porte intercepte une boule qui approche, puis revient lentement vers l’ombre.
    if let Some(pi) = premiere(cibles, PORTE) {
        let c = &cibles[ci];
        let b = pas.boule;
        let (bx, by, vite) = if b.vz > 0.0 && b.z < 640.0 {
            let u = (640.0 - b.z) / b.vz;
            let (x, y) = (pas.mx - 100.0, pas.my - 100.0);
            (
                (b.x + b.vx * u).clamp(-x, x),
                (b.y + b.vy * u).clamp(-y, y),
                80.0 + 9.0 * rang.min(8) as f32,
            )
        } else {
            (-0.4 * c.x, 10.0, 130.0)
        };
        let fissures = if c.vies <= 2 {
            2.0
        } else if c.vies * 2 <= c.toutes {
            1.0
        } else {
            0.0
        };
        let porte = &mut cibles[pi];
        let l = (bx - porte.x).hypot(by - porte.y);
        let k = if l > 1.0 {
            f32::min(1.0, vite * dt / l)
        } else {
            0.0
        };
        porte.x += (bx - porte.x) * k;
        porte.y += (by - porte.y) * k;
        porte.tour +=
            (((bx - porte.x) * 0.05).clamp(-7.0, 7.0) - porte.tour) * f32::min(1.0, 3.0 * dt);
        porte.a = fissures;
        porte.decor = porte.a > 1.5;
        p[4] += ((-0.5 * porte.x).clamp(-120.0, 120.0) - p[4]) * f32::min(1.0, 0.9 * dt);
    }
    let c = &mut cibles[ci];
    c.x = p[4] + 190.0 * (0.5 * t + 0.7).sin();
    c.y = 40.0 + 5.0 * (1.1 * t).sin();
    c.tour = 3.0 * (0.6 * t).sin();
    c.z = 800.0 - 60.0 * (1.0 - c.vies as f32 / c.toutes as f32) + 34.0 * (-2.0 * c.choc).exp();
    regard(c, pas.boule, 300.0, 200.0, 2.5, dt);
    p[1] -= dt;
    c.a += ((if p[1] < 1.1 { 1.0 } else { 0.0 }) - c.a) * f32::min(1.0, 3.0 * dt);
    if p[1] > 0.0 {
        return 0;
    }
    let origine = [c.x + 96.0, c.y - 190.0, c.z - 90.0];
    let dest = pas.viser(180.0);
    let lance = pas.lancer(cibles, (LAMBEAU, 38.0), origine, dest, 1.9, 0);
    p[1] = f32::max(2.6, 4.6 - 0.2 * rang as f32) + entre(pas.tirage, 0.0, 0.8);
    i32::from(lance.is_some())
}
