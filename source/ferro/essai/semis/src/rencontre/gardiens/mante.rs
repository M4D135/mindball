use super::*;

const TETE: i32 = 1;
const PATTE: i32 = 2;
const SOLIDE: i32 = 3;
const THORAX: i32 = 4;
const AILES: i32 = 5;

// La tête se place, puis pattes, thorax et ailes suivent ses positions.
fn placer(cibles: &mut Cibles, t: f32) {
    let Some(idx) = premiere(cibles, TETE) else {
        return;
    };
    let (hx, hy, usure) = {
        let c = &mut cibles[idx];
        c.x = 70.0 * (0.5 * t).sin();
        c.y = -84.0 + 10.0 * (0.9 * t).sin();
        c.tour = 7.0 * (0.7 * t).sin() + 9.0 * c.c;
        let usure = 30.0 * (1.0 - c.vies as f32 / (c.toutes.max(1)) as f32);
        (c.x, c.y, usure)
    };
    for k in cibles.iter_mut() {
        if !vive(k) {
            continue;
        }
        if k.genre == PATTE {
            k.x = hx + k.b * (54.0 + usure + 158.0 * k.a);
            k.y = hy + 26.0 + 62.0 * k.a;
            k.z = 545.0 + 20.0 * k.a;
            k.tour = k.b * (-7.0 + 34.0 * k.a) + 2.0 * (1.3 * t + k.b).sin();
        } else if k.genre == THORAX {
            k.x = hx * 0.7;
            k.y = 118.0;
            k.tour = 3.0 * (0.5 * t).sin();
        } else if k.genre == AILES {
            k.x = hx * 0.7;
            k.y = 10.0;
        }
    }
}

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], rang: i32) {
    if let Some(i) = creer(cibles, AILES, [0.0, 10.0, 780.0], [310.0, 190.0, 14.0], 1) {
        let c = &mut cibles[i];
        c.decor = true;
        c.marge = 12.0;
        c.finit = 1.9;
    }
    if let Some(i) = creer(cibles, THORAX, [0.0, 118.0, 700.0], [92.0, 122.0, 62.0], 1) {
        let c = &mut cibles[i];
        c.decor = true;
        c.marge = 28.0;
        c.finit = 1.9;
    }
    if let Some(i) = creer(
        cibles,
        TETE,
        [0.0, -84.0, 650.0],
        [98.0, 66.0, 52.0],
        10 + (rang / 3).min(3),
    ) {
        let c = &mut cibles[i];
        c.compte = true;
        c.ronde = true;
        c.marge = 104.0;
        c.finit = 1.9;
        c.points = 50;
    }
    for k in 0..2 {
        if let Some(i) = creer(cibles, PATTE, [0.0, 0.0, 545.0], [46.0, 108.0, 30.0], 1) {
            let c = &mut cibles[i];
            c.dure = true;
            c.b = if k == 1 { 1.0 } else { -1.0 };
            c.marge = 36.0;
            c.points = 0;
            c.finit = 1.9;
        }
    }
    p[1] = 3.0;
    placer(cibles, 0.0);
}

pub(super) fn pas(cibles: &mut Cibles, p: &mut [f32; 8], pas: &mut Pas<'_>) -> i32 {
    let Some(idx) = premiere(cibles, TETE) else {
        return 0;
    };
    let dt = pas.dt;
    let rang = pas.rang;
    let depuis = pas.depuis;
    let cycle = 2.6 - 0.06 * (rang.min(8)) as f32;
    p[2] += dt;
    if p[2] > cycle {
        p[2] = 0.0;
        p[3] = 1.0 - p[3];
    }

    for k in cibles.iter_mut() {
        if vive(k) && k.genre == PATTE {
            let ouvert = if (k.b > 0.0) == (p[3] > 0.5) && p[2] < 2.0 {
                1.0
            } else {
                0.0
            };
            k.a += (ouvert - k.a) * f32::min(1.0, 5.5 * dt);
        }
    }
    regard(&mut cibles[idx], pas.boule, 300.0, 200.0, 4.0, dt);
    placer(cibles, depuis);
    p[1] -= dt;
    {
        let c = &mut cibles[idx];
        let ouvert = if p[1] < 1.0 { 1.0 } else { 0.0 };
        c.a += (ouvert - c.a) * f32::min(1.0, 5.0 * dt);
    }
    if p[1] <= 0.0 {
        let (ox, oy, oz) = {
            let c = &cibles[idx];
            (c.x, c.y + 92.0, c.z - 130.0)
        };
        let dest = pas.viser(180.0);
        let tirs = i32::from(
            pas.lancer(cibles, (SOLIDE, 36.0), [ox, oy, oz], dest, 1.8, 0)
                .is_some(),
        );
        p[1] = f32::max(2.5, 4.2 - 0.2 * rang as f32) + entre(pas.tirage, 0.0, 0.7);
        return tirs;
    }
    0
}
