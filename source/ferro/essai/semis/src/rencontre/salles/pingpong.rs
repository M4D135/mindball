use super::*;

const PALET: i32 = 1;
const BUT: i32 = 2;

fn place(s: &mut Salle<'_>, x: &mut f32, y: &mut f32) {
    // Toujours loin de l'endroit d'avant, jamais trop.
    let x0 = *x;
    let y0 = *y;
    let mut mieux: f32 = 1.0e9;
    for k in 0..8 {
        let px = -249.0 + 166.0 * (k & 3) as f32;
        let py = if (k & 4) != 0 { 112.0 } else { -112.0 };
        let e = ((px - x0).hypot(py - y0) - 250.0).abs() + 90.0 * hasard(s.tirage);
        if e < mieux {
            mieux = e;
            *x = px;
            *y = py;
        }
    }
}

fn but(cibles: &mut Cibles, p: &mut [f32; 8], s: &mut Salle<'_>) {
    let mut x = 0.0;
    let mut y = 0.0;
    place(s, &mut x, &mut y);
    if let Some(indice) = creer(cibles, BUT, [x, y, 930.0], [84.0, 84.0, 14.0], 1) {
        let c = &mut cibles[indice];
        c.compte = true;
        c.b = x;
        c.c = y;
        c.points = 100;
        c.marge = 14.0;
        c.finit = 0.5;
        c.a = p[2];
    }
}

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], s: &mut Salle<'_>) {
    if let Some(indice) = creer(cibles, PALET, [0.0, 0.0, 800.0], [74.0, 74.0, 20.0], 1) {
        let c = &mut cibles[indice];
        c.dure = true;
        c.marge = 30.0;
    }
    p[1] = 2.0;
    p[4] = -1.0;
    but(cibles, p, s);
}

pub(super) fn pas(
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    s: &mut Salle<'_>,
    b: &Boule,
    _v: &Vitre,
    dt: f32,
) {
    p[1] += dt;
    p[0] = 10.0 * s.etat.blessures as f32 + p[2] + f32::min(0.99, p[1] / 1.4);
    if let Some(indice) = premiere(cibles, PALET) {
        let palet = cibles[indice];
        let vite = 80.0 + 16.0 * p[2] + 5.0 * (s.rang.min(8) as f32);
        let vient = b.vz > 0.0 && b.z < palet.z;
        let tx = if vient { b.x } else { 0.0 };
        let ty = if vient { b.y } else { 0.0 };
        let dx = tx - palet.x;
        let dy = ty - palet.y;
        let l = f32::max(1.0, dx.hypot(dy));
        let deplacement = f32::min(l, (if vient { vite } else { 120.0 }) * dt);
        let c = &mut cibles[indice];
        c.x = f32::clamp(c.x + dx / l * deplacement, -s.mx + 92.0, s.mx - 92.0);
        c.y = f32::clamp(c.y + dy / l * deplacement, -s.my + 92.0, s.my - 92.0);
        c.a = p[2];
        c.b += (f32::clamp((b.x - c.x) / 260.0, -1.0, 1.0) - c.b) * f32::min(1.0, 6.0 * dt);
        c.c += (f32::clamp((b.y - c.y) / 180.0, -1.0, 1.0) - c.c) * f32::min(1.0, 6.0 * dt);
    }
    if let Some(indice) = premiere(cibles, BUT) {
        let k = f32::min(1.0, 3.2 * dt);
        let c = &mut cibles[indice];
        c.x += (c.b - c.x) * k;
        c.y += (c.c - c.y) * k;
    }
    if compter(cibles, BUT) == 0 {
        p[3] += dt;
        if p[3] > 0.55 {
            p[3] = 0.0;
            but(cibles, p, s);
        }
    }
}

pub(super) fn coup(
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    s: &mut Salle<'_>,
    indice: usize,
    _b: &mut Boule,
    morte: bool,
) {
    let genre = cibles[indice].genre;
    if genre == PALET
        && let Some(i) = premiere(cibles, BUT)
    {
        let but = &mut cibles[i];
        place(s, &mut but.b, &mut but.c);
    }
    if genre == BUT && morte {
        p[2] = f32::min(5.0, p[2] + 1.0);
        p[1] = 0.0;
        p[3] = 0.0;
    }
}
