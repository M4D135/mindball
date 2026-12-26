use super::*;

const MEDECIN: i32 = 1;
const LANTERNE: i32 = 2;
const CORBEAU: i32 = 3;
const SERINGUE: i32 = 4;

// Le médecin se place, puis lanterne et corbeaux suivent ses positions.
fn placer(cibles: &mut Cibles, t: f32, vite: f32) {
    let Some(idx) = premiere(cibles, MEDECIN) else {
        return;
    };
    let mx = {
        let c = &mut cibles[idx];
        c.x = 225.0 * (0.44 * vite * t).sin();
        c.tour = -4.0 * (0.44 * vite * t).cos();
        c.x
    };
    for k in cibles.iter_mut() {
        if !vive(k) || k.danger || k.renvoyee {
            continue;
        }
        if k.genre == LANTERNE {
            let s = 1.2 * vite * t;
            k.x = (mx + 165.0 * s.sin()).clamp(-410.0, 410.0);
            k.y = 66.0 - 30.0 * s.sin().abs();
            k.z = 540.0;
            k.tour = -16.0 * s.cos();
        }
        if k.genre == CORBEAU {
            let s = 0.85 * vite * t + 2.094 * k.reste as f32;
            k.x = (mx + 250.0 * s.cos()).clamp(-400.0, 400.0);
            k.y = -96.0 + 58.0 * (1.6 * s).sin();
            k.z = 640.0 + 130.0 * s.sin();
            k.a = (9.0 * t + 2.0 * k.reste as f32).sin();
            k.tour = 12.0 * s.sin();
        }
    }
}

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], rang: i32) {
    if let Some(i) = creer(
        cibles,
        MEDECIN,
        [0.0, 34.0, 690.0],
        [92.0, 206.0, 70.0],
        10 + (rang / 3).min(3),
    ) {
        let c = &mut cibles[i];
        c.compte = true;
        c.marge = 88.0;
        c.finit = 1.9;
        c.points = 50;
    }
    if let Some(i) = creer(
        cibles,
        LANTERNE,
        [150.0, 40.0, 540.0],
        [38.0, 50.0, 32.0],
        1,
    ) {
        let c = &mut cibles[i];
        c.dure = true;
        c.marge = 62.0;
        c.points = 0;
        c.finit = 1.9;
    }
    for i in 0..3 {
        if let Some(k) = creer(cibles, CORBEAU, [0.0, -90.0, 640.0], [52.0, 30.0, 36.0], 1) {
            let c = &mut cibles[k];
            c.ronde = true;
            c.reste = i;
            c.points = 20;
            c.marge = 40.0;
            c.finit = 0.8;
        }
    }
    p[1] = 2.8;
    p[2] = 6.0;
    placer(cibles, 0.0, 1.0);
}

pub(super) fn pas(cibles: &mut Cibles, p: &mut [f32; 8], pas: &mut Pas<'_>) -> i32 {
    let Some(idx) = premiere(cibles, MEDECIN) else {
        return 0;
    };
    let dt = pas.dt;
    let rang = pas.rang;
    let depuis = pas.depuis;
    placer(cibles, depuis, 1.0 + 0.05 * (rang.min(8)) as f32);
    {
        let c = &mut cibles[idx];
        let cible = if c.vies * 2 <= c.toutes { 1.0 } else { 0.0 };
        c.b += (cible - c.b) * f32::min(1.0, 2.0 * dt);
    }
    let mut vole: i32 = 0;
    for k in cibles.iter_mut() {
        if vive(k) && (k.danger || k.renvoyee) {
            vole += 1;
            if k.genre == CORBEAU {
                k.a = (16.0 * k.age).sin();
            }
        }
    }
    // Une seule visée par pas, même sans tir. L’oiseau et la seringue visent le même point.
    let dest = pas.viser(180.0);
    let mut tirs = 0;
    p[2] -= dt;
    if p[2] <= 0.0 && vole < 2 {
        p[2] = f32::max(3.5, 6.5 - 0.3 * rang as f32);
        for (i, k) in cibles.iter_mut().enumerate() {
            if vive(k) && k.genre == CORBEAU && !k.danger && !k.renvoyee {
                k.danger = true;
                k.solide = false;
                k.age = 0.0;
                k.points = 0;
                k.vx = (dest[0] - k.x) / 1.8;
                k.vy = (dest[1] - k.y) / 1.8;
                k.vz = -k.z / 1.8;
                pas.lancers[0] = i as i32;
                tirs += 1;
                break;
            }
        }
    }
    p[1] -= dt;
    {
        let c = &mut cibles[idx];
        let ouvert = if p[1] < 0.95 { 1.0 } else { 0.0 };
        c.a += (ouvert - c.a) * f32::min(1.0, 5.0 * dt);
    }
    if p[1] <= 0.0 {
        if vole < 2 {
            let (ox, oy, oz) = {
                let c = &cibles[idx];
                (c.x + 124.0, c.y - 120.0, c.z - 110.0)
            };
            if pas
                .lancer(
                    cibles,
                    SERINGUE,
                    [ox, oy, oz],
                    dest,
                    1.6,
                    34.0,
                    tirs as usize,
                )
                .is_some()
            {
                tirs += 1;
            }
        }
        p[1] = f32::max(2.4, 4.2 - 0.2 * rang as f32) + entre(pas.tirage, 0.0, 0.7);
    }
    tirs
}
