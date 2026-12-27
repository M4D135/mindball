use super::*;

const ANNEAU: i32 = 1;
const EPINE: i32 = 2;
const RESSORT: i32 = 3;
const ETOILE: i32 = 4;
const K_ALLURE: f32 = 900.0;

fn courbe(k: i32, u: f32) -> (f32, f32) {
    const T: f32 = std::f32::consts::TAU;
    match k & 3 {
        0 => (-250.0 + 500.0 * u, 60.0 - 150.0 * (0.5 * T * u).sin()),
        1 => (235.0 * (0.8 * T * u).cos(), -120.0 + 240.0 * u),
        2 => (185.0 * (T * u).sin(), 112.0 * (T * u).cos()),
        _ => (250.0 - 500.0 * u, 100.0 * (T * u).sin()),
    }
}

fn anneau(cibles: &mut Cibles, x: f32, y: f32, z: f32, u: f32) -> Option<usize> {
    if let Some(indice) = creer(cibles, ANNEAU, [x, y, z], [50.0, 50.0, 16.0], 1) {
        let c = &mut cibles[indice];
        c.cadeau = true;
        c.ronde = true;
        c.solide = false;
        c.points = 25;
        c.a = u;
        c.vz = -K_ALLURE;
        c.finit = 0.28;
        c.marge = 8.0;
        Some(indice)
    } else {
        None
    }
}

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], s: &mut Salle<'_>) {
    for i in 0..3 {
        if let Some(indice) = creer(
            cibles,
            RESSORT,
            [
                -255.0 + 255.0 * i as f32,
                if i == 1 { 60.0 } else { -50.0 },
                850.0,
            ],
            [66.0, 66.0, 42.0],
            1,
        ) {
            let c = &mut cibles[indice];
            c.dure = true;
            c.ronde = true;
            c.pousse = 240.0;
            c.points = 60;
            c.marge = 16.0;
            c.b = i as f32;
        }
    }
    // Laisser au premier service (0,35 s) le temps de quitter la vitre.
    p[1] = 0.85;
    p[3] = (3.99 * hasard(s.tirage)).floor();
}

pub(super) fn pas(
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    s: &mut Salle<'_>,
    _b: &Boule,
    v: &Vitre,
    dt: f32,
) {
    p[1] -= dt;
    if p[1] <= 0.0 {
        // Un anneau de plus dans la guirlande.
        let i = p[2] as i32;
        let k = p[3] as i32;
        let (mut x, y) = courbe(k, i as f32 / 7.0);
        if (s.rang & 1) != 0 {
            x = -x;
        }
        anneau(cibles, x, y, 1500.0, i as f32 / 8.0);
        if i == 4 && p[4] >= 1.0 {
            let epine_x = f32::clamp(
                if x > 0.0 { x - 265.0 } else { x + 265.0 },
                -s.mx + 60.0,
                s.mx - 60.0,
            );
            let epine_y = f32::clamp(-y, -170.0, 170.0);
            if let Some(indice_epine) = creer(
                cibles,
                EPINE,
                [epine_x, epine_y, 1500.0],
                [48.0, 48.0, 44.0],
                1,
            ) {
                let e = &mut cibles[indice_epine];
                e.decor = true;
                e.ronde = true;
                e.vz = -K_ALLURE;
                e.marge = 12.0;
                e.finit = 0.4;
            }
        }
        p[1] = 0.145;
        p[2] += 1.0;
        if p[2] >= 8.0 {
            p[2] = 0.0;
            p[3] = ((k + 1 + (1.99 * hasard(s.tirage)) as i32) & 3) as f32;
            p[4] += 1.0;
            p[1] = f32::max(0.55, 1.05 - 0.05 * s.rang as f32);
        }
    }
    for indice in 0..cibles.len() {
        if !vive(&cibles[indice]) {
            continue;
        }
        let (genre, reste, compteur, z) = {
            let c = &cibles[indice];
            (c.genre, c.reste, c.compteur, c.z)
        };
        if genre == ANNEAU && reste != 0 {
            // Ceux qu'on a lâchés rebondissent et reviennent.
            let c = &mut cibles[indice];
            c.vz -= 800.0 * dt;
            c.vy += 260.0 * dt;
            if c.x.abs() > s.mx - 50.0 {
                c.x = f32::copysign(s.mx - 50.0, c.x);
                c.vx *= -0.75;
            }
            if c.y.abs() > s.my - 50.0 {
                c.y = f32::copysign(s.my - 50.0, c.y);
                c.vy *= -0.75;
            }
            if c.z < -200.0 {
                c.genre = 0;
            }
        } else if genre == ANNEAU && z < -60.0 && compteur == 0.0 {
            cibles[indice].compteur = 1.0;
            p[0] = 0.0;
        } else if genre == EPINE && z <= 0.0 && compteur == 0.0 {
            let d = f32::min(v.demi, 82.0);
            cibles[indice].compteur = 1.0;
            let (x, y, lx, ly) = {
                let c = &cibles[indice];
                (c.x, c.y, c.lx, c.ly)
            };
            if (x - v.x).abs() > d + 0.55 * lx || (y - v.y).abs() > d + 0.55 * ly {
                continue;
            }
            s.etat.blessures += 1;
            s.etat.suite = 0;
            p[0] = 0.0;
            let copie = {
                let c = &mut cibles[indice];
                c.mort = 0.0;
                *c
            };
            s.dire(BLESSE, &copie);
            s.etat.points = i32::max(0, s.etat.points - 150);
            for i in 0..6 {
                #[expect(
                    clippy::approx_constant,
                    reason = "Préserver l’angle arrondi des anneaux du jeu d’origine"
                )]
                let a = 1.0472 * i as f32 + 0.4;
                if let Some(indice_nouveau) = anneau(cibles, v.x, v.y, 4.0, i as f32 / 6.0) {
                    let k = &mut cibles[indice_nouveau];
                    k.reste = 1;
                    k.vz = 660.0;
                    k.vx = 170.0 * a.cos();
                    k.vy = 120.0 * a.sin() - 120.0;
                }
            }
        } else if genre == EPINE && z < -260.0 {
            cibles[indice].genre = 0;
        }
    }
}

pub(super) fn coup(
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    s: &mut Salle<'_>,
    indice: usize,
    _b: &mut Boule,
    _morte: bool,
) {
    if cibles[indice].genre != ANNEAU {
        return;
    }
    p[0] += 1.0;
    if p[0] >= 10.0 {
        p[0] = 0.0;
        let x = entre(s.tirage, -190.0, 190.0);
        let y = entre(s.tirage, -90.0, 90.0);
        if let Some(indice_etoile) = creer(cibles, ETOILE, [x, y, 1400.0], [54.0, 54.0, 30.0], 1) {
            let k = &mut cibles[indice_etoile];
            k.cadeau = true;
            k.ronde = true;
            k.solide = false;
            k.vz = -700.0;
            k.points = 250;
            k.marge = 14.0;
            k.finit = 0.4;
        }
    }
}
