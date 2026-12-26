use super::*;

// Le bouffon aux trois masques (Neon) : un bonneteau. Le vrai montre son œil, puis les trois se croisent ; il faut le frapper, lui.
// Masque : a ouvert, b lequel (0 rit, 1 pleure, 2 tire la langue), c éclat de rire
// p0 : quel masque est le vrai ; p1 : phase (0 il se montre, 1 échanges, 2 à toi) ; p2 : temps de phase ; p3, p4 : les places échangées ; p5 : échanges à faire
const MASQUE: i32 = 1;
const GRELOT: i32 = 2;
const BONNET: i32 = 3;
const K_ECART: f32 = 226.0;
const K_ECHANGE: f32 = 0.55;
const K_MONTRER: f32 = 1.25;

fn lisse(x: f32) -> f32 {
    let x = x.clamp(0.0, 1.0);
    x * x * (3.0 - 2.0 * x)
}

fn manche(p: &mut [f32; 8], rang: i32, tirage: &mut u32) {
    p[1] = 0.0;
    p[2] = 0.0;
    let retrait = if hasard(tirage) < 0.4 { 1.0 } else { 0.0 };
    p[5] = (2 + rang / 2).min(4) as f32 - retrait;
}

fn echange(p: &mut [f32; 8], tirage: &mut u32) {
    let a = (hasard(tirage) * 2.99) as i32;
    p[3] = a as f32;
    let delta = if hasard(tirage) < 0.5 { 1 } else { 2 };
    p[4] = ((a + delta) % 3) as f32;
    p[2] = 0.0;
}

fn vrai(cibles: &mut Cibles, p: &mut [f32; 8], rang: i32, lequel: i32) {
    let mut v = 7 + (rang / 3).min(3);
    let mut t = v;
    for c in cibles.iter() {
        if vive(c) && c.genre == MASQUE && c.compte {
            v = c.vies;
            t = c.toutes;
        }
    }
    for c in cibles.iter_mut() {
        if vive(c) && c.genre == MASQUE {
            let lui = c.reste == lequel;
            c.compte = lui;
            c.dure = !lui;
            c.vies = if lui { v } else { 99 };
            c.toutes = if lui { t } else { 99 };
        }
    }
    p[0] = lequel as f32;
}

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], rang: i32, tirage: &mut u32) {
    if let Some(idx) = creer(cibles, BONNET, [0.0, -70.0, 800.0], [330.0, 150.0, 60.0], 1) {
        cibles[idx].decor = true;
        cibles[idx].marge = 34.0;
        cibles[idx].finit = 1.9;
    }
    for i in 0..3 {
        if let Some(idx) = creer(
            cibles,
            MASQUE,
            [K_ECART * ((i - 1) as f32), 16.0, 640.0],
            [92.0, 116.0, 50.0],
            99,
        ) {
            cibles[idx].ronde = true;
            cibles[idx].reste = i;
            cibles[idx].compteur = i as f32;
            cibles[idx].b = i as f32;
            cibles[idx].marge = 42.0;
            cibles[idx].finit = 1.9;
            cibles[idx].points = 60;
        }
    }
    vrai(cibles, p, rang, (hasard(tirage) * 2.99) as i32);
    manche(p, rang, tirage);
}

pub(super) fn pas(cibles: &mut Cibles, p: &mut [f32; 8], pas: &mut Pas<'_>) -> i32 {
    let t = pas.depuis;
    p[2] += pas.dt;
    if p[1] == 0.0 && p[2] > K_MONTRER {
        p[1] = 1.0;
        echange(p, pas.tirage);
    } else if p[1] == 1.0 && p[2] >= K_ECHANGE {
        for c in cibles.iter_mut() {
            if vive(c) && c.genre == MASQUE {
                let k = c.compteur;
                if k == p[3] {
                    c.compteur = p[4];
                } else if k == p[4] {
                    c.compteur = p[3];
                }
            }
        }
        p[5] -= 1.0;
        if p[5] > 0.0 {
            echange(p, pas.tirage);
        } else {
            p[1] = 2.0;
            p[2] = 0.0;
        }
    } else if p[1] == 2.0 && p[2] > 6.0 {
        manche(p, pas.rang, pas.tirage);
    }
    for c in cibles.iter_mut() {
        if !vive(c) || c.genre != MASQUE {
            continue;
        }
        let mut x = K_ECART * (c.compteur - 1.0);
        let mut z = 640.0;
        let mut y = 16.0;
        if p[1] == 1.0 && (c.compteur == p[3] || c.compteur == p[4]) {
            let angle = lisse(p[2] / K_ECHANGE) * std::f32::consts::PI;
            let autre = K_ECART * ((if c.compteur == p[3] { p[4] } else { p[3] }) - 1.0);
            let s = if c.compteur == p[3] { -1.0 } else { 1.0 };
            x = 0.5 * (x + autre) + 0.5 * (x - autre) * angle.cos();
            z += s * 105.0 * angle.sin();
            y += s * 34.0 * angle.sin();
        }
        c.x = x;
        c.z = z;
        c.y = y + 9.0 * (1.7 * t + 2.1 * c.b).sin();
        c.tour = 4.0 * (1.1 * t + 1.7 * c.b).sin() + 12.0 * c.c * (16.0 * t).sin();
        let montre = c.compte && p[1] == 0.0 && p[2] > 0.2;
        let vise = if montre { 1.0 } else { 0.0 };
        c.a += (vise - c.a) * f32::min(1.0, 9.0 * pas.dt);
        c.c = f32::max(0.0, c.c - 1.1 * pas.dt);
    }
    0
}

pub(super) fn coup(
    cibles: &mut Cibles,
    p: &mut [f32; 8],
    pas: &mut Pas<'_>,
    indice: usize,
    morte: bool,
) -> i32 {
    if cibles[indice].genre != MASQUE || morte {
        return 0;
    }
    if cibles[indice].compte {
        vrai(cibles, p, pas.rang, (hasard(pas.tirage) * 2.99) as i32);
        manche(p, pas.rang, pas.tirage);
        return 0;
    }
    if p[1] < 2.0 {
        return 0; // pendant qu'ils se croisent, un faux ne compte pas
    }
    cibles[indice].c = 1.0;
    let n = compter(cibles, GRELOT);
    let mut tirs = 0;
    if n < 2 {
        let origin = [
            cibles[indice].x,
            cibles[indice].y + 40.0,
            cibles[indice].z - 70.0,
        ];
        let x = entre(pas.tirage, -pas.mx + 110.0, pas.mx - 110.0);
        let y = entre(pas.tirage, -pas.my + 95.0, pas.my - 95.0);
        if pas
            .lancer(cibles, (GRELOT, 36.0), origin, [x, y], 1.7, tirs as usize)
            .is_some()
        {
            tirs += 1;
        }
    }
    manche(p, pas.rang, pas.tirage);
    tirs
}
