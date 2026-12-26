//! Règles des rencontres. Les fiches gardent leur nom, leur dessin et leurs
//! sons dans le jeu. Les tirs sont annoncés dans l’ordre.
use super::actes::Vitre;
use super::{Boule, Cible, NB_CIBLES, vive};
use crate::bonus::hasard;
mod bouc;
mod chat;
mod chenille;
mod duel;
mod enceintes;
mod envahisseurs;
mod mante;
mod masques;
mod medecin;
mod roi;

pub(super) type Cibles = [Cible; NB_CIBLES];

const ENCEINTES: i32 = 1;
const CHAT: i32 = 2;
const CHENILLE: i32 = 4;
const ROI: i32 = 5;
const MASQUES: i32 = 6;
const BOUC: i32 = 18;
const FRINGALE: i32 = 0;
const PRUNELLE: i32 = 3;
const MANTE: i32 = 7;
const DUEL: i32 = 8;
const MEDECIN: i32 = 9;
const ENVAHISSEURS: i32 = 13;

const BURGER: i32 = 1;
const CORNICHON: i32 = 2;

const OEIL: i32 = 1;
const PETALE: i32 = 2;
const LARME: i32 = 3;

pub(super) fn entre(tirage: &mut u32, bas: f32, haut: f32) -> f32 {
    bas + (haut - bas) * hasard(tirage)
}

pub(super) fn creer(
    cibles: &mut Cibles,
    genre: i32,
    [x, y, z]: [f32; 3],
    [lx, ly, lz]: [f32; 3],
    vies: i32,
) -> Option<usize> {
    let i = cibles.iter().position(|c| c.genre == 0)?;
    cibles[i] = Cible {
        genre,
        x,
        y,
        z,
        lx,
        ly,
        lz,
        vies,
        toutes: vies,
        ..Cible::default()
    };
    Some(i)
}

pub(super) fn premiere(cibles: &Cibles, genre: i32) -> Option<usize> {
    cibles.iter().position(|c| c.genre == genre && vive(c))
}

pub(super) fn compter(cibles: &Cibles, genre: i32) -> usize {
    cibles
        .iter()
        .filter(|c| c.genre == genre && vive(c))
        .count()
}

// Les numéros manquants se calculent avant de réintroduire les cibles.
fn manquantes<const N: usize>(cibles: &Cibles, genre: i32) -> impl Iterator<Item = i32> + use<N> {
    let mut presents = [false; N];
    for c in cibles.iter().filter(|c| vive(c) && c.genre == genre) {
        if let Some(place) = presents.get_mut(c.reste as usize) {
            *place = true;
        }
    }
    presents
        .into_iter()
        .enumerate()
        .filter_map(|(i, present)| (!present).then_some(i as i32))
}

struct Pas<'a> {
    tirage: &'a mut u32,
    rang: i32,
    depuis: f32,
    mx: f32,
    my: f32,
    boule: &'a Boule,
    vitre: &'a Vitre,
    dt: f32,
    lancers: &'a mut [i32; 2],
}

pub(super) fn viser(
    tirage: &mut u32,
    vitre: &Vitre,
    mx: f32,
    my: f32,
    largeur: f32,
    hauteur: f32,
) -> [f32; 2] {
    // Même sans place pour le tir, X et Y sont tirés avant le prochain délai.
    let x = (vitre.x + entre(tirage, -largeur, largeur)).clamp(90.0 - mx, mx - 90.0);
    let y = (vitre.y + entre(tirage, -hauteur, hauteur)).clamp(80.0 - my, my - 80.0);
    [x, y]
}

pub(super) fn projectile(
    cibles: &mut Cibles,
    genre: i32,
    origine: [f32; 3],
    [x, y]: [f32; 2],
    duree: f32,
    taille: f32,
) -> Option<usize> {
    let i = creer(cibles, genre, origine, [taille; 3], 1)?;
    let c = &mut cibles[i];
    c.danger = true;
    c.ronde = true;
    c.solide = false;
    c.points = 0;
    c.vx = (x - c.x) / duree;
    c.vy = (y - c.y) / duree;
    c.vz = -c.z / duree;
    Some(i)
}

impl Pas<'_> {
    fn viser(&mut self, largeur: f32) -> [f32; 2] {
        viser(self.tirage, self.vitre, self.mx, self.my, largeur, 90.0)
    }
    fn lancer(
        &mut self,
        cibles: &mut Cibles,
        (genre, taille): (i32, f32),
        origine: [f32; 3],
        destination: [f32; 2],
        duree: f32,
        numero: usize,
    ) -> Option<usize> {
        let i = projectile(cibles, genre, origine, destination, duree, taille)?;
        self.lancers[numero] = i as i32;
        Some(i)
    }
}

// Regard lissé vers la boule, borné entre -1 et 1.
pub(super) fn regard(c: &mut Cible, b: &Boule, div_x: f32, div_y: f32, taux: f32, dt: f32) {
    let k = f32::min(1.0, taux * dt);
    c.c += (f32::clamp((b.x - c.x) / div_x, -1.0, 1.0) - c.c) * k;
    c.d += (f32::clamp((b.y - c.y) / div_y, -1.0, 1.0) - c.d) * k;
}

// Un pétale numéroté, borné entre 0 et 5 par l'appelant.
fn petale(cibles: &mut Cibles, i: i32) {
    if let Some(indice) = creer(cibles, PETALE, [0.0, 0.0, 548.0], [40.0, 50.0, 18.0], 1) {
        cibles[indice].reste = i;
        cibles[indice].c = i as f32 / 6.0;
        cibles[indice].marge = 30.0;
        cibles[indice].points = 10;
        cibles[indice].finit = 0.6;
    }
}

// Position de l'œil et des pétales autour de lui, à l'instant donné.
fn placer(cibles: &mut Cibles, indice: usize, t: f32) {
    let c = &mut cibles[indice];
    c.x = 150.0 * (0.5 * t).sin();
    c.y = 16.0 * (0.9 * t).sin();
    let (x_oeil, y_oeil) = (c.x, c.y);
    for p in cibles.iter_mut().filter(|p| p.genre == PETALE && vive(p)) {
        // Arrondi du jeu d’origine. π/3 décalerait le centre des pétales.
        #[expect(clippy::approx_constant)]
        const ANGLE_PETALE: f32 = 1.0472;
        let a = 0.42 * t + ANGLE_PETALE * p.reste as f32;
        let k = f32::min(1.0, p.age / 0.6 + if t <= 0.0 { 1.0 } else { 0.0 });
        p.x = x_oeil + 212.0 * k * a.cos();
        p.y = y_oeil * 0.5 + 178.0 * k * a.sin();
        p.tour = a * 57.29578 + 90.0;
    }
}

fn monter_fringale(cibles: &mut Cibles, p: &mut [f32; 8], rang: i32) {
    if let Some(indice) = creer(
        cibles,
        BURGER,
        [0.0, -10.0, 640.0],
        [212.0, 176.0, 170.0],
        12 + i32::min(rang / 2, 4),
    ) {
        cibles[indice].compte = true;
        cibles[indice].ronde = true;
        cibles[indice].marge = 34.0;
        cibles[indice].finit = 1.9;
        cibles[indice].a = 6.0;
        cibles[indice].points = 50;
        p[1] = 2.2;
    }
}

fn monter_prunelle(cibles: &mut Cibles, p: &mut [f32; 8], rang: i32) {
    if let Some(indice) = creer(
        cibles,
        OEIL,
        [0.0, 0.0, 700.0],
        [134.0, 134.0, 134.0],
        9 + i32::min(rang / 3, 3),
    ) {
        cibles[indice].compte = true;
        cibles[indice].ronde = true;
        cibles[indice].marge = 88.0;
        cibles[indice].finit = 1.9;
        cibles[indice].points = 50;
        for i in 0..6 {
            petale(cibles, i);
        }
        p[1] = 3.0;
        p[3] = 4.5;
        placer(cibles, indice, 0.0);
    }
}

fn pas_fringale(cibles: &mut Cibles, p: &mut [f32; 8], pas: &mut Pas) -> i32 {
    let (rang, dt) = (pas.rang, pas.dt);
    let Some(indice) = premiere(cibles, BURGER) else {
        return 0;
    };
    let c = &mut cibles[indice];
    let t = pas.depuis;
    let vite = 1.0 + 0.05 * i32::min(rang, 10) as f32;
    c.x = 0.46 * pas.mx * (0.62 * vite * t).sin();
    c.y = 38.0 - 62.0 * (1.45 * vite * t).sin().abs();
    c.z = 650.0 + 70.0 * (0.41 * t).sin();
    c.tour = 9.0 * (0.62 * vite * t).cos();
    c.a = (6.0 * c.vies as f32 / c.toutes as f32).ceil();
    regard(c, pas.boule, 300.0, 220.0, 6.0, dt);
    // La bouche annonce le tir une demi-seconde à l’avance.
    p[1] -= dt;
    c.b += ((if p[1] < 0.55 { 1.0 } else { 0.12 }) - c.b) * f32::min(1.0, 9.0 * dt);
    if p[1] > 0.0 {
        return 0;
    }
    let n = if rang >= 4 && c.vies * 2 < c.toutes {
        2
    } else {
        1
    };
    let origine = [c.x, c.y + 26.0, c.z - 150.0];
    let mut nombre = 0;
    for i in 0..n {
        let duree = 1.75 / vite + 0.35 * i as f32;
        let vise = pas.viser(190.0);
        nombre += usize::from(
            pas.lancer(cibles, (CORNICHON, 34.0), origine, vise, duree, nombre)
                .is_some(),
        );
    }
    p[1] = (4.2 - 0.16 * rang as f32).max(2.4) + entre(pas.tirage, 0.0, 0.8);
    nombre as i32
}

fn pas_prunelle(cibles: &mut Cibles, p: &mut [f32; 8], pas: &mut Pas) -> i32 {
    let (rang, dt) = (pas.rang, pas.dt);
    let Some(indice) = premiere(cibles, OEIL) else {
        return 0;
    };
    placer(cibles, indice, pas.depuis);
    p[3] -= dt;
    if p[3] < -1.6 {
        p[3] = entre(pas.tirage, 5.0, 7.0) - 0.2 * i32::min(rang, 8) as f32;
    }
    let c = &mut cibles[indice];
    c.a = f32::clamp(c.a + (if p[3] < 0.0 { dt } else { -dt }) / 0.6, 0.0, 1.0);
    c.dure = c.a > 0.6;
    // À mi-vie, jusqu’à trois pétales reviennent une seule fois.
    if p[2] == 0.0 && c.vies * 2 <= c.toutes {
        p[2] = 1.0;
        for i in manquantes::<6>(cibles, PETALE).take(3) {
            petale(cibles, i);
        }
    }
    let c = &mut cibles[indice];
    regard(c, pas.boule, 300.0, 200.0, 5.0, dt);
    if c.a < 0.2 || p[1] < 0.8 {
        p[1] -= dt;
    }
    c.b += ((if p[1] < 0.8 { 1.0 } else { 0.0 }) - c.b) * f32::min(1.0, 5.0 * dt);
    if p[1] > 0.0 {
        return 0;
    }
    let origine = [c.x, c.y + 70.0, c.z - 150.0];
    let vise = pas.viser(180.0);
    let lance = pas
        .lancer(cibles, (LARME, 34.0), origine, vise, 1.8, 0)
        .is_some();
    p[1] = (4.0 - 0.18 * rang as f32).max(2.4) + entre(pas.tirage, 0.0, 0.7);
    i32::from(lance)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_gardien_monter(
    id: i32,
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    rang: i32,
    tirage: &mut u32,
) {
    match id {
        ENCEINTES => enceintes::monter(cibles, p, rang, tirage),
        CHAT => chat::monter(cibles, p, rang, tirage),
        CHENILLE => chenille::monter(cibles, p, rang, tirage),
        ROI => roi::monter(cibles, p, rang, tirage),
        MASQUES => masques::monter(cibles, p, rang, tirage),
        BOUC => bouc::monter(cibles, p, rang, tirage),
        FRINGALE => monter_fringale(cibles, p, rang),
        PRUNELLE => monter_prunelle(cibles, p, rang),
        MANTE => mante::monter(cibles, p, rang),
        DUEL => duel::monter(cibles, p, rang),
        MEDECIN => medecin::monter(cibles, p, rang),
        ENVAHISSEURS => envahisseurs::monter(cibles, p, rang),
        _ => {}
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_gardien_pas(
    id: i32,
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    tirage: &mut u32,
    rang: i32,
    depuis: f32,
    mx: f32,
    my: f32,
    b: &Boule,
    v: &Vitre,
    dt: f32,
    lancers: &mut [i32; 2],
) -> i32 {
    let mut pas = Pas {
        tirage,
        rang,
        depuis,
        mx,
        my,
        boule: b,
        vitre: v,
        dt,
        lancers,
    };
    match id {
        ENCEINTES => enceintes::pas(cibles, p, &mut pas),
        CHAT => chat::pas(cibles, p, &mut pas),
        CHENILLE => chenille::pas(cibles, p, &mut pas),
        ROI => roi::pas(cibles, p, &mut pas),
        MASQUES => masques::pas(cibles, p, &mut pas),
        BOUC => bouc::pas(cibles, p, &mut pas),
        FRINGALE => pas_fringale(cibles, p, &mut pas),
        PRUNELLE => pas_prunelle(cibles, p, &mut pas),
        MANTE => mante::pas(cibles, p, &mut pas),
        DUEL => duel::pas(cibles, p, &mut pas),
        MEDECIN => medecin::pas(cibles, p, &mut pas),
        ENVAHISSEURS => envahisseurs::pas(cibles, p, &mut pas),
        _ => 0,
    }
}

// Le choc a déjà été enregistré par la simulation. Une riposte éventuelle
// est annoncée ensuite, dans le même ordre que les autres événements du jeu.
#[unsafe(no_mangle)]
pub extern "C" fn trip_gardien_coup(
    id: i32,
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    tirage: &mut u32,
    rang: i32,
    depuis: f32,
    mx: f32,
    my: f32,
    boule: &Boule,
    indice: i32,
    morte: bool,
    lancers: &mut [i32; 2],
) -> i32 {
    let indice = indice as usize;
    if indice >= NB_CIBLES {
        return 0;
    }
    let mut pas = Pas {
        tirage,
        rang,
        depuis,
        mx,
        my,
        boule,
        vitre: &Vitre::default(),
        dt: 0.0,
        lancers,
    };
    match id {
        ENCEINTES => enceintes::coup(cibles, p, &mut pas, indice, morte),
        CHAT => chat::coup(cibles, p, &mut pas, indice, morte),
        CHENILLE => chenille::coup(cibles, p, &mut pas, indice, morte),
        ROI => roi::coup(cibles, p, &mut pas, indice, morte),
        MASQUES => masques::coup(cibles, p, &mut pas, indice, morte),
        BOUC => bouc::coup(cibles, p, &mut pas, indice, morte),
        _ => 0,
    }
}

#[cfg(test)]
mod tests;
