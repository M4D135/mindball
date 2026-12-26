use super::*;

// Le roi champignon : chaque coup le fait rétrécir ou grandir ; petit, il détale. Sa cour saute devant lui.
// Roi : a il va cracher, b taille, c et d regard ; Cour : b quel visage
const ROI: i32 = 1;
const COUR: i32 = 2;
const VESSE: i32 = 3;
const K_SOL: f32 = 252.0;

fn sujet(cibles: &mut Cibles, i: i32) {
    if let Some(idx) = creer(
        cibles,
        COUR,
        [0.0, K_SOL - 48.0, 490.0],
        [42.0, 48.0, 42.0],
        1,
    ) {
        cibles[idx].ronde = true;
        cibles[idx].reste = i;
        cibles[idx].b = i as f32;
        cibles[idx].marge = 22.0;
        cibles[idx].points = 10;
        cibles[idx].finit = 0.6;
    }
}

// Sur le Mac le jeu calcule ce cosinus séparément. Le coupler au sinus
// du saut change parfois le dernier bit de l’inclinaison.
#[cfg_attr(target_os = "macos", inline(never))]
fn inclinaison(phase: f32) -> f32 {
    7.0 * phase.cos()
}

fn placer(cibles: &mut Cibles, p: &[f32; 8], t: f32) {
    let Some(idx) = premiere(cibles, ROI) else {
        return;
    };
    let s = cibles[idx].b;
    cibles[idx].lx = 142.0 * s;
    cibles[idx].ly = 168.0 * s;
    cibles[idx].lz = 124.0 * s;
    cibles[idx].marge = 46.0 * s;
    cibles[idx].x = 235.0 * p[6].sin();
    cibles[idx].y = K_SOL - cibles[idx].ly - 52.0 * s * p[7].sin().abs();
    cibles[idx].tour = inclinaison(p[7]);
    for k in cibles.iter_mut() {
        if vive(k) && k.genre == COUR {
            let u = 2.5 * t + 1.9 * (k.reste as f32);
            k.x = -315.0 + 210.0 * (k.reste as f32) + 40.0 * (0.8 * t + (k.reste as f32)).sin();
            k.y = K_SOL - k.ly - 105.0 * u.sin().abs();
            k.z = 470.0 + 45.0 * ((k.reste & 1) as f32);
            k.a = u.sin().abs();
            k.tour = 10.0 * u.cos();
        }
    }
}

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], rang: i32, _tirage: &mut u32) {
    if let Some(idx) = creer(
        cibles,
        ROI,
        [0.0, 84.0, 680.0],
        [142.0, 168.0, 124.0],
        9 + (rang / 3).min(3),
    ) {
        cibles[idx].compte = true;
        cibles[idx].ronde = true;
        cibles[idx].b = 1.0;
        cibles[idx].finit = 1.9;
        cibles[idx].points = 50;
    }
    p[4] = 1.0;
    p[1] = 2.8;
    for i in 0..4 {
        sujet(cibles, i);
    }
    placer(cibles, p, 0.0);
}

pub(super) fn pas(cibles: &mut Cibles, p: &mut [f32; 8], pas: &mut Pas<'_>) -> i32 {
    let Some(idx) = premiere(cibles, ROI) else {
        return 0;
    };
    let vite = 1.0 + 0.05 * (pas.rang.min(8) as f32);
    let petit = (1.0 - cibles[idx].b) / 0.38;
    cibles[idx].b += (p[4] - cibles[idx].b).clamp(-0.38 * pas.dt * 1.4, 0.38 * pas.dt * 1.4);
    p[6] += pas.dt * vite * (0.52 + 0.50 * petit);
    p[7] += pas.dt * vite * (2.7 + 1.9 * petit);
    if p[2] == 0.0 && cibles[idx].vies * 2 <= cibles[idx].toutes {
        p[2] = 1.0;
        for i in manquantes::<4>(cibles, COUR) {
            sujet(cibles, i);
        }
    }
    placer(cibles, p, pas.depuis);
    regard(&mut cibles[idx], pas.boule, 300.0, 200.0, 5.0, pas.dt);
    p[1] -= pas.dt;
    let vise = if p[1] < 0.85 { 1.0 } else { 0.0 };
    cibles[idx].a += (vise - cibles[idx].a) * f32::min(1.0, 6.0 * pas.dt);
    for k in cibles.iter_mut() {
        if vive(k) && k.genre == VESSE && k.danger {
            k.y += 95.0 * (3.1 * k.age).cos() * pas.dt; // elle flotte
        }
    }
    let mut tirs = 0;
    if p[1] <= 0.0 {
        let origin = [
            cibles[idx].x,
            cibles[idx].y + 50.0 * cibles[idx].b,
            cibles[idx].z - 120.0,
        ];
        let x =
            (pas.vitre.x + entre(pas.tirage, -190.0, 190.0)).clamp(-pas.mx + 95.0, pas.mx - 95.0);
        let y =
            (pas.vitre.y + entre(pas.tirage, -90.0, 90.0)).clamp(-pas.my + 100.0, pas.my - 90.0);
        if pas
            .lancer(cibles, (VESSE, 46.0), origin, [x, y], 2.2, tirs as usize)
            .is_some()
        {
            tirs += 1;
        }
        p[1] = f32::max(2.6, 4.3 - 0.2 * (pas.rang as f32)) + entre(pas.tirage, 0.0, 0.7);
    }
    tirs
}

pub(super) fn coup(
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    _pas: &mut Pas<'_>,
    indice: usize,
    _morte: bool,
) -> i32 {
    if cibles[indice].genre == ROI {
        p[4] = if p[4] > 0.9 { 0.62 } else { 1.0 };
    }
    0
}
