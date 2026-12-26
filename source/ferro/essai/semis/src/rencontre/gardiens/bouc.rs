use super::*;

// Le bouc (messe noire) : tant que trois de ses cinq cierges brûlent, rien ne l'atteint ; à mi-vie il en rallume trois.
// Tete : a gueule, b colère, c et d regard ; Corne : b de quel côté ; Cierge : a flamme
const TETE: i32 = 1;
const CORNE: i32 = 2;
const CIERGE: i32 = 3;
const BRAISE: i32 = 4;

fn allumer(cibles: &mut Cibles, i: i32, retard: f32) {
    if let Some(idx) = creer(cibles, CIERGE, [0.0, 0.0, 500.0], [21.0, 50.0, 21.0], 1) {
        cibles[idx].compte = true;
        cibles[idx].reste = i;
        cibles[idx].compteur = -retard;
        cibles[idx].points = 20;
        cibles[idx].marge = 26.0;
        cibles[idx].finit = 0.6;
    }
}

fn placer(cibles: &mut Cibles, t: f32, dt: f32) {
    // les cornes suivent la tête, les cierges tournent en étoile
    let Some(idx) = premiere(cibles, TETE) else {
        return;
    };
    let an = cibles[idx].tour * std::f32::consts::PI / 180.0;
    let (tx, ty, tz, t_tour) = (
        cibles[idx].x,
        cibles[idx].y,
        cibles[idx].z,
        cibles[idx].tour,
    );
    for k in cibles.iter_mut() {
        if !vive(k) {
            continue;
        }
        if k.genre == CORNE {
            let dx = 108.0 * k.b;
            let dy = -138.0;
            k.x = tx + dx * an.cos() - dy * an.sin();
            k.y = ty + dx * an.sin() + dy * an.cos();
            k.z = tz + 18.0;
            k.tour = t_tour;
        }
        if k.genre == CIERGE {
            let q = (-90.0 + 72.0 * (k.reste as f32)) * std::f32::consts::PI / 180.0 + 0.16 * t;
            k.compteur += dt;
            k.x = 300.0 * q.cos();
            k.y = 16.0 + 158.0 * q.sin() + 6.0 * (1.6 * t + (k.reste as f32)).sin();
            k.z = 500.0 + 30.0 * q.sin();
            k.a = (2.0 * k.compteur).clamp(0.0, 1.0);
        }
    }
}

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], rang: i32, _tirage: &mut u32) {
    if let Some(idx) = creer(
        cibles,
        TETE,
        [0.0, 20.0, 660.0],
        [84.0, 122.0, 92.0],
        9 + (rang / 3).min(3),
    ) {
        cibles[idx].compte = true;
        cibles[idx].ronde = true;
        cibles[idx].dure = true;
        cibles[idx].marge = 66.0;
        cibles[idx].finit = 1.9;
        cibles[idx].points = 50;
    }
    for k in 0..2 {
        if let Some(idx) = creer(cibles, CORNE, [0.0, 0.0, 690.0], [76.0, 84.0, 34.0], 1) {
            cibles[idx].dure = true;
            cibles[idx].ronde = true;
            cibles[idx].b = if k != 0 { 1.0 } else { -1.0 };
            cibles[idx].marge = 26.0;
            cibles[idx].finit = 1.9;
            cibles[idx].points = 0;
        }
    }
    for i in 0..5 {
        allumer(cibles, i, 0.0);
    }
    p[1] = 2.6;
    placer(cibles, 0.0, 0.5);
}

pub(super) fn pas(cibles: &mut Cibles, p: &mut [f32; 8], pas: &mut Pas<'_>) -> i32 {
    let Some(idx) = premiere(cibles, TETE) else {
        return 0;
    };
    let t = pas.depuis;
    let n = compter(cibles, CIERGE);
    cibles[idx].dure = n >= 3;
    if p[2] == 0.0 && cibles[idx].vies * 2 <= cibles[idx].toutes {
        p[2] = 1.0;
        for (f, i) in manquantes::<5>(cibles, CIERGE).take(3).enumerate() {
            allumer(cibles, i, 0.25 * f as f32);
        }
    }
    cibles[idx].x = 105.0 * (0.46 * t).sin();
    cibles[idx].y = 26.0 + 20.0 * (0.8 * t).sin();
    cibles[idx].tour = 7.0 * (0.61 * t).sin();
    regard(&mut cibles[idx], pas.boule, 260.0, 200.0, 5.0, pas.dt);
    let vise = if cibles[idx].dure { 0.15 } else { 1.0 };
    cibles[idx].b += (vise - cibles[idx].b) * f32::min(1.0, 2.0 * pas.dt);
    placer(cibles, t, pas.dt);
    p[1] -= pas.dt;
    let vise = if p[1] < 0.9 { 1.0 } else { 0.0 };
    cibles[idx].a += (vise - cibles[idx].a) * f32::min(1.0, 5.0 * pas.dt);
    let mut tirs = 0;
    if p[1] <= 0.0 {
        let origin = [cibles[idx].x, cibles[idx].y + 88.0, cibles[idx].z - 130.0];
        let cible = pas.viser(180.0);
        if pas
            .lancer(cibles, (BRAISE, 40.0), origin, cible, 1.75, tirs as usize)
            .is_some()
        {
            tirs += 1;
        }
        p[1] = f32::max(2.4, 4.2 - 0.2 * (pas.rang as f32)) + entre(pas.tirage, 0.0, 0.8);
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
        for k in cibles.iter_mut() {
            if vive(k) {
                k.mort = 0.0;
            }
        }
    }
    0
}
