use super::*;

// Le mur du son (herbe) : neuf enceintes de fête de rue, et un lion dont la gueule est le haut-parleur.
// Caisse : a charge, b abîmée, c couleur + 4 × modèle, d battement ; Lion : a éveil, b charge, d battement
const CAISSE: i32 = 1;
const LION: i32 = 2;
const ONDE: i32 = 3;
const CADRE: i32 = 4;
const GUIRLANDE: i32 = 5;

pub(super) fn monter(cibles: &mut Cibles, p: &mut [f32; 8], rang: i32, _tirage: &mut u32) {
    for i in 0..9 {
        let x = 182.0 * ((i % 3 - 1) as f32);
        let y = 138.0 * ((i / 3 - 1) as f32) + 22.0;
        let lion = i == 4;
        let idx = if lion {
            creer(
                cibles,
                LION,
                [x, y, 650.0],
                [98.0, 88.0, 80.0],
                5 + (rang / 3).min(3),
            )
        } else {
            creer(cibles, CAISSE, [x, y, 690.0], [87.0, 65.0, 62.0], 2)
        };
        if let Some(idx) = idx {
            cibles[idx].compte = true;
            cibles[idx].reste = i;
            cibles[idx].points = 30;
            cibles[idx].finit = if lion { 1.9 } else { 1.1 };
            cibles[idx].marge = if lion { 46.0 } else { 16.0 };
            cibles[idx].ronde = lion;
            cibles[idx].dure = lion;
            if !lion {
                let modele = if i / 3 == 0 {
                    2.0
                } else if i / 3 == 1 {
                    1.0
                } else {
                    0.0
                };
                cibles[idx].c = ((i + i / 3) % 3) as f32 + 4.0 * modele;
            }
        }
    }
    if let Some(idx) = creer(
        cibles,
        GUIRLANDE,
        [0.0, -204.0, 660.0],
        [278.0, 26.0, 12.0],
        1,
    ) {
        cibles[idx].decor = true;
        cibles[idx].reste = -1;
    }
    p[1] = -1.0;
    p[2] = 1.4;
}

pub(super) fn pas(cibles: &mut Cibles, p: &mut [f32; 8], pas: &mut Pas<'_>) -> i32 {
    let periode = 60.0 / 70.0;
    let t = pas.depuis;
    let bat = (-5.0 * (t % periode)).exp();
    let dx = 54.0 * (0.52 * t).sin();
    let n = compter(cibles, CAISSE);
    let mut charge: Option<usize> = None;
    for (idx, c) in cibles.iter_mut().enumerate() {
        if !vive(c) || c.genre == ONDE {
            continue;
        }
        c.x = if c.reste < 0 {
            0.0
        } else {
            182.0 * ((c.reste % 3 - 1) as f32)
        } + dx;
        c.d = bat;
        if c.genre == LION {
            c.dure = n > 3;
            let vise = if n > 3 { 0.0 } else { 1.0 };
            c.a += (vise - c.a) * f32::min(1.0, 3.0 * pas.dt);
            if n <= 3 {
                c.z += (600.0 - c.z) * f32::min(1.0, pas.dt);
            }
        }
        if c.genre <= LION {
            if p[1] as i32 == c.reste {
                charge = Some(idx);
            } else if c.genre == LION {
                c.b = f32::max(0.0, c.b - 4.0 * pas.dt);
            } else {
                c.a = f32::max(0.0, c.a - 4.0 * pas.dt);
            }
        }
    }
    p[2] -= pas.dt;
    let mut tirs = 0;
    if p[1] < 0.0 && p[2] <= 0.0 {
        // une enceinte prend son souffle
        let d = (hasard(pas.tirage) * 8.99) as i32;
        for k in 0..9 {
            let place = (d + k * 2) % 9;
            if cibles.iter().any(|c| {
                vive(c) && c.reste == place && (c.genre == CAISSE || (c.genre == LION && !c.dure))
            }) {
                p[1] = place as f32;
                break;
            }
        }
    } else if p[1] >= 0.0 && charge.is_none() {
        p[1] = -1.0;
        p[2] = 0.6;
    } else if let Some(charge_idx) = charge {
        if cibles[charge_idx].genre == LION {
            cibles[charge_idx].b += pas.dt / (2.0 * periode);
        } else {
            cibles[charge_idx].a += pas.dt / (2.0 * periode);
        }
        let monte = if cibles[charge_idx].genre == LION {
            cibles[charge_idx].b
        } else {
            cibles[charge_idx].a
        };
        if monte >= 1.0 {
            let (x, y, z, reste) = (
                cibles[charge_idx].x,
                cibles[charge_idx].y,
                cibles[charge_idx].z,
                cibles[charge_idx].reste,
            );
            let cible = pas.viser(170.0);
            if pas
                .lancer(
                    cibles,
                    ONDE,
                    [x, y, z - 80.0],
                    cible,
                    1.7,
                    46.0,
                    tirs as usize,
                )
                .is_some()
            {
                tirs += 1;
            }
            if pas.rang >= 5
                && let Some(idx) = cibles
                    .iter()
                    .position(|c| vive(c) && c.genre == CAISSE && c.reste == 8 - reste)
            {
                let (x2, y2, z2) = (cibles[idx].x, cibles[idx].y, cibles[idx].z);
                let cible2 = pas.viser(170.0);
                if pas
                    .lancer(
                        cibles,
                        ONDE,
                        [x2, y2, z2 - 80.0],
                        cible2,
                        2.1,
                        46.0,
                        tirs as usize,
                    )
                    .is_some()
                {
                    tirs += 1;
                }
            }
            p[1] = -1.0;
            p[2] = f32::max(0.9, 2.5 - 0.18 * (pas.rang as f32));
        }
    }
    tirs
}

pub(super) fn coup(
    cibles: &mut Cibles,
    _p: &mut [f32; 8],
    pas: &mut Pas<'_>,
    indice: usize,
    morte: bool,
) -> i32 {
    if cibles[indice].genre != CAISSE {
        return 0;
    }
    cibles[indice].b = 1.0;
    cibles[indice].tour = entre(pas.tirage, -5.0, 5.0);
    if morte {
        let (x, y, z, lx, ly, lz, reste, tour) = (
            cibles[indice].x,
            cibles[indice].y,
            cibles[indice].z,
            cibles[indice].lx,
            cibles[indice].ly,
            cibles[indice].lz,
            cibles[indice].reste,
            cibles[indice].tour,
        );
        if let Some(idx) = creer(cibles, CADRE, [x, y, z], [lx, ly, lz], 1) {
            cibles[idx].decor = true;
            cibles[idx].reste = reste;
            cibles[idx].tour = tour;
        }
    }
    0
}
