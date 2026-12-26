use super::*;

// La chenille (champignons) : neuf anneaux qui serpentent derrière une tête triste au chapeau de champignon.
// Tete : a joues gonflées, b colère, c et d regard ; Anneau : a pas des pattes, b rang 0 à 1
const TETE: i32 = 1;
const ANNEAU: i32 = 2;
const ROND: i32 = 3;
const PETIT: i32 = 4;
const K_ANNEAUX: i32 = 9;

fn chemin(t: f32) -> [f32; 3] {
    [
        318.0 * (0.42 * t).sin(),
        -2.0 + 100.0 * (0.71 * t + 0.8).sin(),
        640.0 + 130.0 * (0.27 * t + 0.4).sin(),
    ]
}

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], rang: i32, _tirage: &mut u32) {
    p[0] = 13.0;
    p[1] = 2.6;
    for i in 0..=K_ANNEAUX {
        let decal = if i != 0 { 0.16 } else { 0.0 };
        let [x, y, z] = chemin(p[0] - 0.66 * (i as f32) - decal);
        let idx = if i != 0 {
            creer(cibles, ANNEAU, [x, y, z], [53.0, 53.0, 53.0], 1)
        } else {
            creer(
                cibles,
                TETE,
                [x, y, z],
                [72.0, 72.0, 68.0],
                4 + (rang / 3).min(3),
            )
        };
        if let Some(idx) = idx {
            cibles[idx].compte = true;
            cibles[idx].ronde = true;
            cibles[idx].reste = i;
            cibles[idx].compteur = i as f32;
            cibles[idx].points = if i != 0 { 20 } else { 50 };
            cibles[idx].marge = if i != 0 { 24.0 } else { 62.0 };
            cibles[idx].finit = if i != 0 { 0.7 } else { 1.9 };
            cibles[idx].b = if i != 0 {
                i as f32 / (K_ANNEAUX as f32)
            } else {
                0.0
            };
            cibles[idx].dure = i == 0;
        }
    }
}

pub(super) fn pas(cibles: &mut Cibles, p: &mut [f32; 8], pas: &mut Pas<'_>) -> i32 {
    let n = compter(cibles, ANNEAU);
    let tete = premiere(cibles, TETE);
    p[0] += pas.dt * (1.0 + 0.05 * (pas.rang.min(8) as f32)) * if n > 4 { 1.0 } else { 1.4 };
    for c in cibles.iter_mut() {
        if !vive(c) {
            continue;
        }
        if c.genre == PETIT {
            if c.y < 214.0 {
                c.vy += 420.0 * pas.dt;
            } else {
                c.vy = 0.0;
            }
            c.y = f32::min(c.y, 214.0);
            if c.age > 6.0 {
                c.mort = 0.0;
            }
            continue;
        }
        if c.genre > ANNEAU {
            continue;
        }
        c.compteur += (c.reste as f32 - c.compteur).clamp(-1.7 * pas.dt, 1.7 * pas.dt); // ceux de derrière rattrapent
        let decal = if c.genre == ANNEAU { 0.16 } else { 0.0 };
        let quand = p[0] - 0.66 * c.compteur - decal;
        let [x, y, z] = chemin(quand);
        let [x2, y2, _z2] = chemin(quand + 0.05);
        c.x = x;
        c.y = y;
        c.z = z;
        let signe = if x2 > c.x { 1.0 } else { -1.0 };
        c.tour = ((y2 - c.y).atan2((x2 - c.x).abs() + 9.0) * 40.0 * signe).clamp(-40.0, 40.0);
        if c.genre == ANNEAU {
            c.a = (7.0 * p[0] - 1.1 * c.compteur).sin();
            c.y += 5.0 * c.a;
        }
    }
    let Some(idx) = tete else {
        return 0;
    };
    cibles[idx].dure = n > 4;
    let vise = if n > 4 { 0.0 } else { 1.0 };
    cibles[idx].b += (vise - cibles[idx].b) * f32::min(1.0, 2.0 * pas.dt);
    cibles[idx].z -= 40.0;
    regard(&mut cibles[idx], pas.boule, 260.0, 200.0, 6.0, pas.dt);
    p[1] -= pas.dt;
    let vise = if p[1] < 0.75 { 1.0 } else { 0.0 };
    cibles[idx].a += (vise - cibles[idx].a) * f32::min(1.0, 7.0 * pas.dt);
    let mut tirs = 0;
    if p[1] <= 0.0 {
        let origin = [cibles[idx].x, cibles[idx].y + 26.0, cibles[idx].z - 80.0];
        let cible = pas.viser(180.0);
        if pas
            .lancer(cibles, (ROND, 44.0), origin, cible, 1.9, tirs as usize)
            .is_some()
        {
            tirs += 1;
        }
        p[1] = f32::max(2.3, 3.8 - 0.17 * (pas.rang as f32)) + entre(pas.tirage, 0.0, 0.7);
    }
    tirs
}

pub(super) fn coup(
    cibles: &mut Cibles,
    _p: &mut [f32; 8],
    _pas: &mut Pas<'_>,
    indice: usize,
    morte: bool,
) -> i32 {
    if cibles[indice].genre == TETE && morte {
        let mut k = 0.0;
        for a in cibles.iter_mut() {
            if vive(a) && a.genre == ANNEAU {
                a.mort = 0.0;
                k += 0.12;
                a.finit += k;
                a.vies = 0;
            }
        } // sans tête, tout éclate
    }
    if cibles[indice].genre != ANNEAU || !morte {
        return 0;
    }
    let reste = cibles[indice].reste;
    for a in cibles.iter_mut() {
        if vive(a) && a.genre == ANNEAU && a.reste > reste {
            a.reste -= 1;
        }
    }
    let (x, y, z, b) = (
        cibles[indice].x,
        cibles[indice].y,
        cibles[indice].z,
        cibles[indice].b,
    );
    if let Some(idx) = creer(cibles, PETIT, [x, y, z], [26.0, 28.0, 26.0], 1) {
        cibles[idx].decor = true;
        cibles[idx].vy = -170.0;
        cibles[idx].finit = 0.8;
        cibles[idx].a = b;
    }
    0
}
