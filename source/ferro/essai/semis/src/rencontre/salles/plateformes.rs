use super::*;

const COFFRET: i32 = 1;
const BRIQUE: i32 = 2;
const DIABLE: i32 = 3;
const CANARD: i32 = 4;
const TRESOR: i32 = 5;
const BOGUE: i32 = 6;
const CACHE: i32 = 7;

fn rangee(cibles: &mut Cibles) {
    // Deux étages de jouets, coffrets et briques.
    for i in 0..12 {
        let haut = i > 8;
        let coffre = if haut { i == 10 } else { (i & 1) != 0 };
        let x = if haut {
            -88.0 + 88.0 * (i - 9) as f32
        } else {
            -352.0 + 88.0 * i as f32
        };
        let y = if haut { -186.0 } else { -62.0 };
        if let Some(indice) = creer(
            cibles,
            if coffre { COFFRET } else { BRIQUE },
            [x, y, 680.0],
            [40.0, 40.0, 40.0],
            if coffre { 2 } else { 1 },
        ) {
            let c = &mut cibles[indice];
            c.compte = coffre;
            c.points = if coffre { 60 } else { 40 };
            c.marge = if coffre { 40.0 } else { 8.0 };
            c.finit = 0.6;
        }
    }
}

fn diable(cibles: &mut Cibles, i: usize) {
    if let Some(indice) = creer(
        cibles,
        DIABLE,
        [-245.0 + 245.0 * i as f32, 236.0, 600.0],
        [44.0, 70.0, 40.0],
        1,
    ) {
        let c = &mut cibles[indice];
        c.decor = true;
        c.b = i as f32;
        c.points = 120;
        c.marge = 26.0;
        c.finit = 0.8;
    }
}

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], s: &mut Salle<'_>) {
    rangee(cibles);
    for i in 0..3 {
        diable(cibles, i);
        p[2 + i] = -1.0;
    }
    p[1] = 4.0;
    let signe = if hasard(s.tirage) < 0.5 { -1.0 } else { 1.0 };
    let distance = if hasard(s.tirage) < 0.5 { 128.0 } else { 290.0 };
    if let Some(indice) = creer(
        cibles,
        CACHE,
        [signe * distance, 56.0, 600.0],
        [40.0, 40.0, 40.0],
        99,
    ) {
        let c = &mut cibles[indice];
        c.cachee = true;
        c.solide = false;
        c.points = 200;
        c.marge = 40.0;
    }
}

pub(super) fn pas(
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    s: &mut Salle<'_>,
    _b: &Boule,
    v: &Vitre,
    dt: f32,
) {
    if compter(cibles, COFFRET) == 0 {
        p[0] += dt;
        if p[0] > 0.8 {
            p[0] = 0.0;
            s.etat.points += 200;
            for c in cibles.iter_mut() {
                if vive(c) && c.genre == BRIQUE {
                    c.mort = 0.0;
                } else if c.genre == COFFRET || (c.genre == CANARD && !vive(c)) {
                    c.genre = 0;
                }
            }
            rangee(cibles);
        }
    }
    let mut la = [false; 3];
    for indice in 0..cibles.len() {
        if cibles[indice].genre != DIABLE {
            continue;
        }
        let i = cibles[indice].b as usize;
        la[i] = true;
        if !vive(&cibles[indice]) {
            continue;
        }
        let (u, origine_x, origine_y, origine_z) = {
            let c = &mut cibles[indice];
            let u = (s.depuis + 1.15 * c.b) % 3.45;
            let sorti = if u < 2.0 { 1.0 } else { 0.0 };
            c.a += (sorti - c.a) * f32::min(1.0, 9.0 * dt);
            c.y = 236.0 - 78.0 * c.a;
            c.decor = c.a < 0.55;
            c.tour = 9.0 * (6.0 * s.depuis + c.b).sin() * c.a;
            c.c += ((if u > 0.75 && u < 1.5 { 1.0 } else { 0.0 }) - c.c) * f32::min(1.0, 8.0 * dt);
            (u, c.x, c.y, c.z)
        };
        if u >= 1.5 && u - dt < 1.5 && compter(cibles, BOGUE) < 2 && hasard(s.tirage) < 0.60 {
            let destination = s.viser(v, 190.0, 80.0);
            if let Some(indice_bogue) = s.lancer(
                cibles,
                BOGUE,
                [origine_x, origine_y - 30.0, origine_z - 60.0],
                destination,
                1.75,
                34.0,
            ) {
                cibles[indice_bogue].marge = 10.0;
            }
        }
    }
    for i in 0..3 {
        if !la[i] {
            p[2 + i] += dt;
            if p[2 + i] > 1.6 {
                p[2 + i] = 0.0;
                diable(cibles, i);
            }
        }
    }
    if let Some(indice) = premiere(cibles, CANARD) {
        let c = &mut cibles[indice];
        c.y = 196.0 - 9.0 * (9.0 * c.age).sin().abs();
        c.tour = 5.0 * (9.0 * c.age).sin();
        if c.x.abs() > 560.0 {
            c.genre = 0;
        }
    } else {
        p[1] -= dt;
        if p[1] <= 0.0 {
            p[1] = 6.0;
            let sens = if hasard(s.tirage) < 0.5 { -1.0 } else { 1.0 };
            if let Some(indice_canard) = creer(
                cibles,
                CANARD,
                [-sens * 540.0, 196.0, 470.0],
                [52.0, 46.0, 34.0],
                1,
            ) {
                let k = &mut cibles[indice_canard];
                k.ronde = true;
                k.compte = true;
                k.vx = sens * 250.0;
                k.a = sens;
                k.points = 300;
                k.marge = 26.0;
                k.finit = 0.8;
            }
        }
    }
}

pub(super) fn coup(
    cibles: &mut Cibles,
    _p: &mut [f32; 8],
    s: &mut Salle<'_>,
    indice: usize,
    _b: &mut Boule,
    _morte: bool,
) {
    if cibles[indice].genre == CACHE {
        let c = &mut cibles[indice];
        c.genre = COFFRET;
        c.cachee = false;
        c.solide = true;
        c.vies = 1;
        c.toutes = 1;
        c.finit = 0.6;
    }
    if cibles[indice].genre != COFFRET {
        return;
    }
    cibles[indice].a = 1.0;
    let cible = cibles[indice];
    if let Some(indice_tresor) = creer(
        cibles,
        TRESOR,
        [cible.x, cible.y - 46.0, cible.z - 50.0],
        [36.0, 36.0, 30.0],
        1,
    ) {
        let k = &mut cibles[indice_tresor];
        k.cadeau = true;
        k.ronde = true;
        k.solide = false;
        k.points = 150;
        k.b = (2.99 * hasard(s.tirage)).floor();
        let u = k.z / 470.0;
        k.vz = -470.0;
        k.vx = (entre(s.tirage, -200.0, 200.0) - k.x) / u;
        k.vy = (entre(s.tirage, -90.0, 90.0) - k.y) / u;
        k.marge = 10.0;
        k.finit = 0.35;
    }
}
