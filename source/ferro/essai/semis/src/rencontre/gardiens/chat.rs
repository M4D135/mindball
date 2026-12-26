use super::*;

// Le chat qui sourit (Buvard) : il s'efface, seul son sourire reste, et il reparaît ailleurs. Neuf vies, neuf lunes.
// Tete : a corps, b sourire et yeux, c clin d'œil, d il va lancer ; Lunes : a combien brillent
const TETE: i32 = 1;
const FAUX: i32 = 2;
const PELOTE: i32 = 3;
const LUNES: i32 = 4;
const K_PLACES: [[f32; 2]; 5] = [
    [0.0, 4.0],
    [-196.0, -6.0],
    [196.0, -6.0],
    [-128.0, 56.0],
    [128.0, 56.0],
];

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], rang: i32, _tirage: &mut u32) {
    if let Some(idx) = creer(
        cibles,
        TETE,
        [0.0, 4.0, 640.0],
        [164.0, 132.0, 104.0],
        9 + (rang / 3).min(3),
    ) {
        cibles[idx].compte = true;
        cibles[idx].ronde = true;
        cibles[idx].marge = 74.0;
        cibles[idx].finit = 1.9;
        cibles[idx].points = 50;
        cibles[idx].a = 1.0;
        cibles[idx].b = 1.0;
        let (vies, toutes) = (cibles[idx].vies, cibles[idx].toutes);
        if let Some(lidx) = creer(cibles, LUNES, [0.0, -226.0, 640.0], [156.0, 15.0, 15.0], 1) {
            cibles[lidx].decor = true;
            cibles[lidx].a = vies as f32;
            cibles[lidx].b = toutes as f32;
        }
    }
    p[1] = 2.4;
}

pub(super) fn pas(cibles: &mut Cibles, p: &mut [f32; 8], pas: &mut Pas<'_>) -> i32 {
    let Some(idx) = premiere(cibles, TETE) else {
        return 0;
    };
    let v = 4.2 - 0.15 * (pas.rang.min(8) as f32);
    let t = pas.depuis;
    p[0] += pas.dt;
    let u = p[0];
    let cran = |x: f32| x.clamp(0.0, 1.0);
    cibles[idx].a = if u < v {
        1.0
    } else if u < v + 1.9 {
        cran(1.0 - (u - v) / 0.5)
    } else {
        cran((u - v - 1.9) / 0.5)
    };
    cibles[idx].b = if u < v + 1.05 {
        1.0
    } else if u < v + 1.4 {
        cran(1.0 - (u - v - 1.05) / 0.35)
    } else {
        cran((u - v - 1.4) / 0.45)
    };
    if u >= v + 1.4 && p[3] == 0.0 {
        // plus rien de lui : il change de place
        p[3] = 1.0;
        let mut k: i32;
        loop {
            k = (hasard(pas.tirage) * 4.99) as i32;
            if k != p[2] as i32 || *pas.tirage == 0 {
                break;
            }
        }
        p[2] = k as f32;
        p[4] = entre(pas.tirage, -50.0, 60.0);
        let (vies, toutes) = (cibles[idx].vies, cibles[idx].toutes);
        if vies * 2 <= toutes {
            for i in 1..=2 {
                let q = (k + i * 2) % 5;
                if let Some(fidx) = creer(
                    cibles,
                    FAUX,
                    [K_PLACES[q as usize][0], K_PLACES[q as usize][1], 745.0],
                    [128.0, 104.0, 60.0],
                    1,
                ) {
                    cibles[fidx].dure = true;
                    cibles[fidx].ronde = true;
                    cibles[fidx].marge = 60.0;
                    cibles[fidx].finit = 0.5;
                    cibles[fidx].b = 1.0;
                }
            }
        }
    }
    if u >= v + 1.0 {
        for f in cibles.iter_mut() {
            if vive(f) && f.genre == FAUX && f.age > 2.0 {
                f.mort = 0.0;
            }
        }
    }
    if u >= v + 2.4 {
        p[0] = 0.0;
        p[3] = 0.0;
    }
    let pi = (p[2] as i32).clamp(0, 4) as usize;
    cibles[idx].x = K_PLACES[pi][0] + 34.0 * (0.9 * t).sin();
    cibles[idx].y = K_PLACES[pi][1] + 14.0 * (1.3 * t).sin();
    cibles[idx].z = 640.0 + p[4];
    cibles[idx].tour = 5.0 * (0.7 * t).sin();
    cibles[idx].decor = cibles[idx].a <= 0.45;
    cibles[idx].c = if compter(cibles, FAUX) > 0 && (t % 1.9) < 0.4 {
        1.0
    } else {
        0.0
    };
    if let Some(lidx) = premiere(cibles, LUNES) {
        let (cx, cz, vies) = (cibles[idx].x, cibles[idx].z, cibles[idx].vies);
        cibles[lidx].x += (cx * 0.8 - cibles[lidx].x) * f32::min(1.0, 3.0 * pas.dt);
        cibles[lidx].z = cz;
        cibles[lidx].a = vies as f32;
    }
    for f in cibles.iter_mut() {
        if vive(f) && f.genre == PELOTE && f.danger {
            f.x += 170.0 * (5.4 * f.age).cos() * pas.dt; // elle zigzague
        }
    }
    if cibles[idx].a > 0.99 {
        p[1] -= pas.dt;
    }
    let vise = if p[1] < 0.6 && cibles[idx].a > 0.5 {
        1.0
    } else {
        0.0
    };
    cibles[idx].d += (vise - cibles[idx].d) * f32::min(1.0, 8.0 * pas.dt);
    let mut tirs = 0;
    if p[1] <= 0.0 {
        let origin = [cibles[idx].x, cibles[idx].y + 40.0, cibles[idx].z - 110.0];
        let cible = pas.viser(170.0);
        if pas
            .lancer(cibles, (PELOTE, 36.0), origin, cible, 1.9, tirs as usize)
            .is_some()
        {
            tirs += 1;
        }
        p[1] = f32::max(2.2, 3.4 - 0.14 * (pas.rang as f32));
    }
    tirs
}

pub(super) fn coup(
    cibles: &mut Cibles,
    _p: &mut [f32; 8],
    _pas: &mut Pas<'_>,
    indice: usize,
    _morte: bool,
) -> i32 {
    if cibles[indice].genre == FAUX {
        cibles[indice].dure = false;
        cibles[indice].mort = 0.0;
    }
    0
}
