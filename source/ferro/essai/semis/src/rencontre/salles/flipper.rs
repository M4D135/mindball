use super::*;

const PARE: i32 = 1;
const BANDE: i32 = 2;
const VOLET: i32 = 3;
const LUNE: i32 = 4;
const FLIP: i32 = 5;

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
    for i in 0..2 {
        let cote = if i == 0 { -1.0 } else { 1.0 };
        if let Some(indice) = creer(
            cibles,
            FLIP,
            [cote * 125.0, 0.0, 170.0],
            [58.0, 16.0, 18.0],
            1,
        ) {
            let c = &mut cibles[indice];
            c.dure = true;
            c.b = cote;
            c.marge = 10.0;
        }
    }
    p[3] = 0.0;
    p[4] = 0.0;
    p[5] = 0.0;
    p[6] = 0.0;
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
    v: &Vitre,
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
    // Un geste latéral déclenche le batteur du même côté. Un geste
    // vertical lance les deux. La course de 140 ms se joue en profondeur.
    if dt > 0.0 {
        let dvx = (v.x - p[3]) / dt;
        let dvy = (v.y - p[4]) / dt;
        for c in cibles.iter_mut().filter(|c| c.genre == FLIP) {
            let timer = &mut p[if c.b < 0.0 { 5 } else { 6 }];
            if tilt {
                *timer = 0.0;
            } else if *timer <= 0.0 && (dvx * c.b > 450.0 || dvy.abs() > 650.0) {
                *timer = 0.14;
            }
            *timer = (*timer - dt).max(0.0);
            let course = (1.0 - *timer / 0.14).clamp(0.0, 1.0);
            c.a = (course * std::f32::consts::PI).sin().max(0.0);
            let bord = (s.mx - c.lx - 3.0).max(0.0);
            let ecart = (s.rayon + c.lx + 24.0).min(bord);
            let centre = v.x.clamp(ecart - bord, bord - ecart);
            c.x = centre + ecart * c.b;
            let hauteur = (s.my - c.ly - 3.0).max(0.0);
            c.y = v.y.clamp(-hauteur, hauteur);
            c.z = 170.0 + 55.0 * c.a;
        }
        p[3] = v.x;
        p[4] = v.y;
    }
    for c in cibles.iter_mut() {
        if vive(c) {
            match c.genre {
                PARE => c.points = (60.0 * k) as i32,
                BANDE => c.points = (30.0 * k) as i32,
                VOLET => c.points = (100.0 * k) as i32,
                FLIP => c.points = (25.0 * k) as i32,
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
    p: &mut [f32; 8],
    _s: &mut Salle<'_>,
    indice: usize,
    b: &mut Boule,
    _morte: bool,
) {
    let cible = cibles[indice];
    if cible.genre == LUNE {
        cibles[indice].a = 1.0;
        return;
    }
    if cible.genre == FLIP {
        let dx = b.x - cible.x;
        let dy = b.y - cible.y;
        let tip = (cible.b * dx / cible.lx.max(1.0)).clamp(-1.0, 1.0);
        let yoff = (dy / cible.ly.max(1.0)).clamp(-1.0, 1.0);
        // Le moteur a déjà réfléchi le tir sur la face touchée. Une
        // seconde inversion ici lui ferait traverser la pièce.
        let force = cible.a;
        b.vx = cible.b * (70.0 + 110.0 * force + (100.0 + 160.0 * force) * tip) + b.vx * 0.25;
        b.vy = 160.0 * yoff + b.vy * 0.25 - 85.0 * force;
        // Du côté de la vitre, la pente du talon chasse le tir vers
        // l'intérieur. Au bord, il ne reboucle plus sur la même pièce.
        if b.vz < 0.0 {
            b.vx = -cible.b * (380.0 + 100.0 * force) + b.vx * 0.1;
            b.vy = (-cible.y * 1.3 + b.vy * 0.35).clamp(-260.0, 260.0);
        }
        b.vx = b.vx.clamp(-520.0, 520.0);
        b.vy = b.vy.clamp(-340.0, 340.0);
        return;
    }
    if cible.genre == PARE {
        // Pare-chocs : rebond radial au point de contact.
        let dx = b.x - cible.x;
        let dy = b.y - cible.y;
        let d = dx.hypot(dy).max(1.0);
        b.vx = dx / d * cible.pousse + b.vx * 0.3;
        b.vy = dy / d * cible.pousse + b.vy * 0.3;
        if p[2] <= 0.0 {
            p[0] = (p[0] + 0.25).min(5.0);
        }
        b.vx = b.vx.clamp(-520.0, 520.0);
        b.vy = b.vy.clamp(-340.0, 340.0);
        return;
    }
    if cible.genre == BANDE {
        // La bande repousse vers l’intérieur.
        b.vx = -cible.b * 220.0 + b.vx * 0.25;
        b.vy *= 0.4;
        b.vx = b.vx.clamp(-520.0, 520.0);
        b.vy = b.vy.clamp(-340.0, 340.0);
    }
}
