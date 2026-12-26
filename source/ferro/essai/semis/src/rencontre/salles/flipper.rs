use super::*;

const PARE: i32 = 1;
const BANDE: i32 = 2;
const VOLET: i32 = 3;
const LUNE: i32 = 4;

fn volets(cibles: &mut Cibles) {
    // Cinq volets en haut de la table.
    for i in 0..5 {
        if let Some(indice) = creer(
            cibles,
            VOLET,
            [-216.0 + 108.0 * i as f32, -178.0, 850.0],
            [45.0, 50.0, 12.0],
            1,
        ) {
            let c = &mut cibles[indice];
            c.compte = true;
            c.b = i as f32;
            c.finit = 0.45;
            c.marge = 10.0;
        }
    }
}

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], _s: &mut Salle<'_>) {
    p[0] = 1.0;
    volets(cibles);
    let px = [-205.0, 205.0, 0.0];
    let py = [-40.0, -40.0, 118.0];
    for i in 0..3 {
        if let Some(indice) = creer(cibles, PARE, [px[i], py[i], 735.0], [74.0, 74.0, 46.0], 1) {
            let c = &mut cibles[indice];
            c.ronde = true;
            c.dure = true;
            c.b = i as f32;
            c.pousse = 330.0;
            c.marge = 14.0;
        }
    }
    for i in 0..2 {
        if let Some(indice) = creer(
            cibles,
            BANDE,
            [if i != 0 { 356.0 } else { -356.0 }, 66.0, 340.0],
            [88.0, 124.0, 50.0],
            1,
        ) {
            let c = &mut cibles[indice];
            c.dure = true;
            c.b = if i != 0 { 1.0 } else { -1.0 };
            c.pousse = 160.0;
            c.marge = 12.0;
        }
    }
    if let Some(indice) = creer(cibles, LUNE, [0.0, -50.0, 880.0], [66.0, 66.0, 24.0], 999) {
        let c = &mut cibles[indice];
        c.compte = true;
        c.ronde = true;
        c.marge = 16.0;
    }
}

pub(super) fn pas(
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    s: &mut Salle<'_>,
    _b: &Boule,
    _v: &Vitre,
    dt: f32,
) {
    let tilt = p[2] > 0.0;
    if tilt {
        p[2] -= dt;
        p[0] = 1.0;
    }
    for c in cibles.iter_mut() {
        if c.genre == VOLET || c.genre == LUNE {
            c.decor = tilt;
        }
    }
    let k = if tilt { 0.0 } else { p[0] };
    for c in cibles.iter_mut() {
        if vive(c) {
            match c.genre {
                PARE => c.points = (60.0 * k) as i32,
                BANDE => c.points = (30.0 * k) as i32,
                VOLET => c.points = (100.0 * k) as i32,
                LUNE => {
                    c.points = (400.0 * k) as i32;
                    c.x = 250.0 * ((0.55 + 0.03 * (s.rang.min(8) as f32)) * s.depuis).sin();
                    c.y = -62.0 + 26.0 * (0.9 * s.depuis).sin();
                    c.a = f32::max(0.0, c.a - 1.4 * dt);
                }
                _ => {}
            }
        }
    }
    if compter(cibles, VOLET) == 0 {
        p[1] += dt;
        if p[1] > 0.7 {
            p[1] = 0.0;
            s.etat.points += (300.0 * k) as i32;
            p[0] = f32::min(5.0, k + 1.0);
            for c in cibles.iter_mut() {
                if c.genre == VOLET {
                    c.genre = 0;
                }
            }
            volets(cibles);
        }
    }
}

pub(super) fn coup(
    cibles: &mut Cibles,
    _p: &mut [f32; 8],
    s: &mut Salle<'_>,
    indice: usize,
    b: &mut Boule,
    _morte: bool,
) {
    let cible = cibles[indice];
    if cible.genre == LUNE {
        cibles[indice].a = 1.0;
    }
    if cible.genre == PARE && b.vz < 0.0 {
        // Il l'écarte vers la bande de ce côté : elle la prendra au retour.
        let cote = if b.x > cible.x { 1.0 } else { -1.0 };
        if cible.b < 1.5 && hasard(s.tirage) < 0.7 {
            b.vx = (cote * 335.0 - b.x) / 0.24;
        }
    } else if cible.genre == BANDE && b.vz > 0.0 {
        // Relancée vers le fond : elle vise juste.
        let mut but: Option<Cible> = None;
        let mut mieux: f32 = 1.0e9;
        for k in cibles.iter() {
            if vive(k) && (k.genre == VOLET || k.genre == LUNE) {
                let e = (k.x - b.x).abs() + 160.0 * hasard(s.tirage);
                if e < mieux {
                    mieux = e;
                    but = Some(*k);
                }
            }
        }
        if let Some(but) = but {
            let u = f32::max(0.2, (but.z - b.z) / b.vz);
            b.vx = (but.x - b.x) / u;
            b.vy = (but.y - b.y) / u;
        }
    }
}
