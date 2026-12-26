use super::*;

const GRAIN: i32 = 1;
const FRUIT: i32 = 2;
const MITE: i32 = 3;
const POUDRE: i32 = 4;

fn semer(cibles: &mut Cibles) {
    // Grains de lumière en deux plans.
    for k in 0..2 {
        for j in 0..3 {
            for i in 0..6 {
                if let Some(indice) = creer(
                    cibles,
                    GRAIN,
                    [
                        128.0 * (i as f32 - 2.5),
                        116.0 * ((j - 1) as f32),
                        560.0 + 250.0 * k as f32,
                    ],
                    [20.0, 20.0, 20.0],
                    1,
                ) {
                    let c = &mut cibles[indice];
                    c.compte = true;
                    c.ronde = true;
                    c.solide = false;
                    c.points = 25;
                    c.marge = 10.0;
                    c.finit = 0.3;
                    c.b = (i + 6 * j) as f32;
                }
            }
        }
    }
}

fn fruit(cibles: &mut Cibles, i: i32) {
    if let Some(indice) = creer(
        cibles,
        FRUIT,
        [
            if i != 0 { 330.0 } else { -330.0 },
            if i != 0 { 128.0 } else { -128.0 },
            690.0,
        ],
        [40.0, 40.0, 38.0],
        1,
    ) {
        let c = &mut cibles[indice];
        c.compte = true;
        c.ronde = true;
        c.solide = false;
        c.points = 50;
        c.b = i as f32;
        c.marge = 16.0;
        c.finit = 0.4;
    }
}

fn chemin(p: &[f32; 8], c: &mut Cible) {
    let u = p[2 + c.b as usize];
    let x = 272.0 * (0.62 * u + 2.1 * c.b).sin();
    let y = 122.0 * (0.97 * u + 1.3 * c.b).sin();
    c.c += (f32::clamp((x - c.x) * 0.4, -1.0, 1.0) - c.c) * 0.2;
    c.d += (f32::clamp((y - c.y) * 0.4, -1.0, 1.0) - c.d) * 0.2;
    c.x = x;
    c.y = y;
    c.z = 685.0 + 46.0 * (0.5 * u + c.b).sin();
}

fn mite(cibles: &mut Cibles, p: &[f32; 8], i: usize) {
    if let Some(indice) = creer(cibles, MITE, [0.0, 0.0, 690.0], [74.0, 59.0, 50.0], 1) {
        let c = &mut cibles[indice];
        c.ronde = true;
        c.dure = true;
        c.b = i as f32;
        c.pousse = 150.0;
        c.marge = 40.0;
        c.finit = 0.8;
        chemin(p, c);
    }
}

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], _s: &mut Salle<'_>) {
    semer(cibles);
    for i in 0..2 {
        fruit(cibles, i);
    }
    for i in 0..3 {
        p[2 + i] = 2.0 * i as f32;
        mite(cibles, p, i);
    }
    p[1] = 2.6;
}

pub(super) fn pas(
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    s: &mut Salle<'_>,
    _b: &Boule,
    v: &Vitre,
    dt: f32,
) {
    p[0] = f32::max(0.0, p[0] - dt);
    let peur = p[0] > 0.0;
    let mut la = [false; 3];
    for c in cibles.iter_mut() {
        if vive(c) {
            if c.genre == MITE {
                let i = c.b as usize;
                la[i] = true;
                p[2 + i] += dt * (if peur { 0.45 } else { 1.0 });
                chemin(p, c);
                c.dure = !peur;
                c.compte = peur;
                c.a += ((if peur {
                    f32::min(1.0, 0.45 + p[0])
                } else {
                    0.0
                }) - c.a)
                    * f32::min(1.0, 7.0 * dt);
                c.points = 150 << i32::min(3, p[5] as i32);
            } else if c.genre == FRUIT {
                c.y = (if c.b > 0.5 { 128.0 } else { -128.0 }) + 7.0 * (2.0 * s.depuis + c.b).sin();
            }
        }
    }
    if !peur {
        p[5] = 0.0;
        p[6] += dt;
        for (i, presente) in la.into_iter().enumerate() {
            if !presente && p[6] > 1.2 {
                mite(cibles, p, i);
                p[6] = 0.0;
            }
        }
    }
    if compter(cibles, FRUIT) == 0 && !peur {
        p[7] += dt;
        if p[7] > 7.0 {
            p[7] = 0.0;
            for c in cibles.iter_mut() {
                if c.genre == FRUIT {
                    c.genre = 0;
                }
            }
            fruit(cibles, if hasard(s.tirage) < 0.5 { 0 } else { 1 });
        }
    }
    if compter(cibles, GRAIN) == 0 {
        for c in cibles.iter_mut() {
            if c.genre == GRAIN {
                c.genre = 0;
            }
        }
        s.etat.points += 200;
        semer(cibles);
    }
    if !peur {
        p[1] -= dt;
        if p[1] <= 0.0 && compter(cibles, POUDRE) < 2 {
            p[1] = f32::max(1.7, 3.0 - 0.1 * s.rang as f32);
            let mut k = (2.99 * hasard(s.tirage)) as i32;
            for indice in 0..cibles.len() {
                let est_mite = {
                    let c = &cibles[indice];
                    vive(c) && c.genre == MITE
                };
                if !est_mite {
                    continue;
                }
                let est_celle = k == 0;
                k -= 1;
                if !est_celle {
                    continue;
                }
                let (x, y, z, b_mite) = {
                    let c = &cibles[indice];
                    (c.x, c.y, c.z, c.b)
                };
                let destination = s.viser(v, 180.0, 90.0);
                if let Some(indice_g) =
                    s.lancer(cibles, POUDRE, [x, y, z - 50.0], destination, 1.9, 30.0)
                {
                    let g = &mut cibles[indice_g];
                    g.b = b_mite;
                    g.marge = 14.0;
                }
                break;
            }
        }
    }
}

pub(super) fn coup(
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    _s: &mut Salle<'_>,
    indice: usize,
    _b: &mut Boule,
    morte: bool,
) {
    let cible = cibles[indice];
    if cible.genre == FRUIT && morte {
        p[0] = 6.5;
        p[5] = 0.0;
    } else if cible.genre == MITE && morte {
        cibles[indice].compte = false;
        p[5] += 1.0;
        p[6] = 0.0;
    }
}
