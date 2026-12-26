use super::*;

const BETE: i32 = 1;
const GOUTTE: i32 = 2;
const MERE: i32 = 3;

// Chaque bête glisse vers sa place dans le rang.
fn poser(cibles: &mut Cibles, p: &[f32; 8], doux: f32) {
    let (p0, p3, p4) = (p[0], p[3], p[4]);
    for c in cibles.iter_mut() {
        if vive(c) && c.genre == BETE {
            let x = p0 + 116.0 * (c.c - 2.5);
            let y = -172.0 + 104.0 * c.d;
            let z = 760.0 - p3;
            c.x += (x - c.x) * doux;
            c.y += (y - c.y) * doux;
            c.z += (z - c.z) * doux;
            c.a = (p4 + c.c + c.d) % 2.0;
        }
    }
}

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], _rang: i32) {
    p[1] = 1.0;
    p[2] = 0.8;
    p[5] = 7.0;
    p[6] = 2.2;
    for i in 0..18 {
        if let Some(idx) = creer(cibles, BETE, [0.0, 0.0, 760.0], [51.0, 44.0, 36.0], 1) {
            let c = &mut cibles[idx];
            c.compte = true;
            c.c = (i % 6) as f32;
            c.d = (i / 6) as f32;
            c.b = c.d;
            c.points = 90 - 20 * (c.d as i32);
            c.marge = 14.0;
            c.finit = 0.5;
        }
    }
    poser(cibles, p, 1.0);
}

pub(super) fn pas(cibles: &mut Cibles, p: &mut [f32; 8], pas: &mut Pas<'_>) -> i32 {
    let n = compter(cibles, BETE);
    let bord = pas.mx - 78.0;
    let dt = pas.dt;
    let rang = pas.rang;
    p[2] -= dt;
    if p[2] <= 0.0 {
        p[2] = f32::max(0.13, 0.74 * n as f32 / 18.0 - 0.012 * rang as f32);
        p[4] = 1.0 - p[4];
        let mut tourne = false;
        for c in cibles.iter() {
            if vive(c) && c.genre == BETE {
                let x = p[0] + 30.0 * p[1] + 116.0 * (c.c - 2.5);
                tourne = tourne || x.abs() > bord;
            }
        }
        if tourne {
            p[1] = -p[1];
            p[3] = f32::min(390.0, p[3] + 52.0);
        } else {
            p[0] += 30.0 * p[1];
        }
    }
    poser(cibles, p, f32::min(1.0, 20.0 * dt));
    let mut tirs = 0;
    p[6] -= dt;
    if p[6] <= 0.0 && compter(cibles, GOUTTE) < 2 && n != 0 {
        let k = (n as f32 * 0.999 * hasard(pas.tirage)) as usize;
        if let Some(c) = cibles.iter().filter(|c| vive(c) && c.genre == BETE).nth(k) {
            let origine = [c.x, c.y + 20.0, c.z - 40.0];
            let sorte = c.b;
            let dest = pas.viser(180.0);
            if let Some(g) = pas.lancer(cibles, (GOUTTE, 28.0), origine, dest, 1.85, 0) {
                cibles[g].b = sorte;
                cibles[g].marge = 14.0;
                tirs = 1;
            }
        }
        p[6] = f32::max(1.3, 2.4 - 0.08 * rang as f32);
    }
    if let Some(idx) = premiere(cibles, MERE) {
        let c = &mut cibles[idx];
        c.y = -205.0 + 9.0 * (3.0 * c.age).sin();
        c.tour = 7.0 * (2.0 * c.age).sin();
        if c.x.abs() > 620.0 {
            c.genre = 0;
        }
    } else {
        p[5] -= dt;
        if p[5] <= 0.0 {
            p[5] = 8.0;
            let s = if hasard(pas.tirage) < 0.5 { 1.0 } else { -1.0 };
            if let Some(idx) = creer(
                cibles,
                MERE,
                [-s * 600.0, -205.0, 925.0],
                [74.0, 34.0, 40.0],
                1,
            ) {
                let c = &mut cibles[idx];
                c.ronde = true;
                c.vx = s * 210.0;
                c.points = 300;
                c.marge = 20.0;
                c.finit = 0.8;
            }
        }
    }
    tirs
}
