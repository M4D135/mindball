use super::super::{Boule, actes::Vitre};

const Z_FACE: f32 = 820.0;
const VX_MAX: f32 = 520.0;
const VY_MAX: f32 = 340.0;

fn h01(n: i64) -> f32 {
    let mut x = (n as u64).wrapping_mul(0x9E37_79B9_7F4A_7C15);
    x ^= x >> 33;
    x = x.wrapping_mul(0xFF51_AFD7_ED56_C351);
    x ^= x >> 33;
    ((x & 0xFFFF_FFFF) as f32) / 4_294_967_295.0
}

fn clamp(v: f32, lo: f32, hi: f32) -> f32 {
    v.clamp(lo, hi)
}
fn signe(v: f32) -> f32 {
    if v < 0.0 { -1.0 } else { 1.0 }
}

fn miroir(mut p: f32, demi: f32) -> f32 {
    if demi <= 0.0 {
        return 0.0;
    }
    let span = 2.0 * demi;
    p = (p + demi).rem_euclid(2.0 * span);
    if p > span {
        2.0 * span - p - demi
    } else {
        p - demi
    }
}

// vitesse, acceleration, erreur, demi-largeur, demi-hauteur
fn style(id: i32) -> (f32, f32, f32, f32, f32) {
    match id {
        0 => (224.0, 1200.0, 38.0, 99.0, 64.0), // bouche : large, lente, centre
        1 => (330.0, 1700.0, 34.0, 95.0, 62.0), // enceintes : battements pause/rattrapage
        2 => (307.0, 1900.0, 45.0, 88.0, 58.0), // chat : bonds latéraux brefs
        3 => (390.0, 2000.0, 16.0, 82.0, 54.0), // oeil : précise, étroite, rapide
        4 => (230.0, 900.0, 38.0, 98.0, 66.0),  // chenille : serpenteur lent
        5 => (190.0, 700.0, 44.0, 112.0, 76.0), // champignon : énorme, arcs lents
        6 => (340.0, 1900.0, 40.0, 90.0, 60.0), // masques : feinte miroir puis vraie cible
        7 => (360.0, 2400.0, 36.0, 92.0, 60.0), // mante : attend au centre, détente
        8 => (340.0, 1800.0, 32.0, 100.0, 68.0), // raquette : miroir de la balle
        9 => (280.0, 1200.0, 34.0, 104.0, 70.0), // médecin : défensive, resserre le centre
        11 => (320.0, 1800.0, 28.0, 96.0, 64.0), // automate : pas quantifiés, un axe à la fois
        18 => (300.0, 1500.0, 48.0, 86.0, 56.0), // bouc : erratique, lent malgré tout
        _ => (260.0, 1100.0, 40.0, 92.0, 60.0),
    }
}

fn caps(id: i32) -> (f32, f32) {
    match id {
        0 | 4 | 9 => (360.0, 230.0),
        5 => (300.0, 190.0),
        1 | 6 => (480.0, 300.0),
        2 | 7 => (500.0, 320.0),
        3 => (VX_MAX, VY_MAX),
        8 => (460.0, 300.0),
        11 => (440.0, 280.0),
        18 => (480.0, 310.0),
        _ => (420.0, 280.0),
    }
}

pub(super) fn garde(
    id: i32,
    rang: i32,
    t: f32,
    dt: f32,
    balle: &Boule,
    cadre: [f32; 2],
    etat: &mut [f32; 8],
) -> [f32; 4] {
    let (vit_base, accel, err_base, demi_x, demi_y) = style(id);
    let rang_f = clamp(rang as f32, 0.0, 7.0);
    // Après plusieurs parades, la garde récupère plus lentement.
    // Les angles restent jouables, même contre le dernier adversaire.
    let fatigue = (etat[7] * 0.16).min(0.78);
    // D'abord le temps de viser dans l'ouverture, puis une garde qui
    // se replace plus vite. Les parades successives la fatiguent toujours.
    let vitesse = (vit_base * (0.82 + 0.045 * rang_f) + rang_f * 3.0) * (1.0 - fatigue);
    let erreur = clamp(err_base - rang_f * 2.5, 18.0, 70.0);
    let mut cx = etat[0];
    let mut cy = etat[1];
    let mut vx = etat[2];
    let mut vy = etat[3];
    let mut tx = 0.0_f32;
    let mut ty = 0.0_f32;
    if balle.la && balle.vz > 0.0 {
        let tt = (Z_FACE - balle.z) / balle.vz;
        if tt >= 0.0 {
            let mut px = miroir(balle.x + balle.vx * tt, cadre[0]);
            let mut py = miroir(balle.y + balle.vy * tt, cadre[1]);
            let q = (t.max(0.0) * 2.0) as i32;
            let ex = (h01(id as i64 * 1_000_003 + rang as i64 * 9176 + q as i64 * 131) - 0.5)
                * 2.0
                * erreur;
            let ey = (h01(id as i64 * 999_331 + rang as i64 * 7919 + q as i64 * 137 - 17) - 0.5)
                * 2.0
                * erreur
                * 0.7;
            match id {
                0 => {
                    px *= 0.9;
                    py *= 0.9;
                }
                1 => {
                    if ((t * 2.0) as i32) % 2 == 0 {
                        px = cx;
                        py = cy;
                    }
                } // pause sur la pulsation
                2 => {
                    if q % 3 == 1 {
                        let d = if (q / 3) % 2 == 0 { 1.0 } else { -1.0 };
                        px += 80.0 * d;
                        py += 40.0 * d;
                    } else {
                        px = cx * 0.6 + px * 0.4;
                        py = cy * 0.6 + py * 0.4;
                    }
                }
                4 => {
                    px += (t * 2.2).sin() * 34.0;
                    py += (t * 1.6).cos() * 22.0;
                }
                5 => {
                    px = px * 0.7 + (t * 1.1).sin() * 26.0;
                    py = py * 0.7 + (t * 0.9).cos() * 18.0;
                }
                6 => {
                    if q % 3 == 0 {
                        px = -px;
                        py = -py;
                    }
                } // feinte miroir
                7 => {
                    if tt > 0.57 {
                        px = cx * 0.5;
                        py = cy * 0.5;
                    }
                } // embuscade
                8 => {
                    px = px * 0.28 + balle.x * 0.72;
                    py = py * 0.28 + balle.y * 0.72;
                }
                9 => {
                    px *= 0.75;
                    py *= 0.75;
                }
                11 => {
                    px = (px / 90.0).round() * 90.0;
                    py = (py / 60.0).round() * 60.0;
                    if q % 2 == 0 {
                        py = cy;
                    } else {
                        px = cx;
                    }
                }
                18 => {
                    px += (h01(id as i64 * 31 + q as i64 * 7) - 0.5) * 80.0;
                    py += (h01(id as i64 * 37 + q as i64 * 11) - 0.5) * 60.0;
                }
                _ => {}
            }
            tx = px + ex;
            ty = py + ey;
        }
    } else if balle.la {
        tx = balle.x * 0.35 + fatigue * cadre[0] * (t * 1.75).sin();
        ty = balle.y * 0.35;
    }
    let ks = match id {
        3 | 7 => 5.0,
        11 => 4.5,
        _ => 3.2,
    };
    let k = clamp(dt * ks, 0.0, 1.0);
    let sx = etat[4] + (tx - etat[4]) * k;
    let sy = etat[5] + (ty - etat[5]) * k;
    etat[4] = sx;
    etat[5] = sy;
    let dx = sx - cx;
    let dy = sy - cy;
    let dist = (dx * dx + dy * dy).sqrt();
    if dist > 6.0 && dt > 0.0 {
        let want = vitesse * clamp((dist - 6.0) / 18.0, 0.0, 1.0);
        let dvx = (dx / dist) * want - vx;
        let dvy = (dy / dist) * want - vy;
        let max_dv = accel * dt;
        let dv = (dvx * dvx + dvy * dvy).sqrt();
        if dv > max_dv && dv > 0.0 {
            let s = max_dv / dv;
            vx += dvx * s;
            vy += dvy * s;
        } else {
            vx += dvx;
            vy += dvy;
        }
    } else {
        vx *= 1.0 - clamp(dt * 6.0, 0.0, 1.0);
        vy *= 1.0 - clamp(dt * 6.0, 0.0, 1.0);
    }
    cx = clamp(cx + vx * dt, -cadre[0] + demi_x, cadre[0] - demi_x);
    cy = clamp(cy + vy * dt, -cadre[1] + demi_y, cadre[1] - demi_y);
    etat[0] = cx;
    etat[1] = cy;
    etat[2] = vx;
    etat[3] = vy;
    etat[6] = t;
    [cx, cy, demi_x, demi_y]
}

pub(super) fn retour(
    id: i32,
    rang: i32,
    numero: i32,
    b: &Boule,
    v: &Vitre,
    cadre: [f32; 2],
    decentre: [f32; 2],
) -> [f32; 2] {
    let t = clamp(820.0 / b.vz.abs().max(1.0), 0.6, 1.0);
    let ox = clamp(decentre[0], -1.0, 1.0) * 24.0;
    let oy = clamp(decentre[1], -1.0, 1.0) * 18.0;
    let seed = h01(id as i64 * 1_000_003 + rang as i64 * 9176 + numero as i64 * 131);
    // La première nuit, chaque étape élargit la palette de retours.
    // Les nuits suivantes reprennent plus haut, sans dépasser les plafonds.
    let niveau = rang.clamp(0, 7) as f32 / 7.0;
    let (cx, cy) = caps(id);
    let cx = cx * (0.86 + 0.14 * niveau);
    let cy = cy * (0.86 + 0.14 * niveau);
    if numero <= 0 {
        let cote = if seed < 0.5 { -1.0 } else { 1.0 };
        let tx = cote * cadre[0] * (0.64 + seed * 0.10) - ox;
        let ty = (if seed < 0.5 {
            cadre[1] * 0.5
        } else {
            -cadre[1] * 0.5
        }) - oy;
        return [
            clamp((tx - b.x) / t, -cx, cx),
            clamp((ty - b.y) / t, -cy, cy),
        ];
    }
    let side = if numero % 2 == 0 { 1.0 } else { -1.0 };
    let up = if (numero / 2) % 2 == 0 { 1.0 } else { -1.0 };
    let mut tx = side * cadre[0] * 0.58;
    let mut ty = up * cadre[1] * 0.55;
    match id {
        0 => {
            tx *= 0.88;
            ty *= 0.45;
        } // lob lent central
        1 => {
            if numero % 2 == 0 {
                tx *= 0.5;
                ty *= 0.5;
            } else {
                tx *= 1.15;
                ty *= 0.8;
            }
        } // tempo doux puis fort
        2 => {
            if numero % 3 == 1 {
                tx = -side * cadre[0] * 0.95;
                ty = up * cadre[1] * 0.9;
            } else {
                tx *= 0.75;
                ty *= 0.6;
            }
        } // bond inverse
        3 => {
            tx = side * cadre[0] * 0.92;
            ty = up * cadre[1] * 0.92;
        } // coins precis
        4 => {
            tx = cadre[0] * (numero as f32).sin() * 0.45;
            ty = cadre[1] * (numero as f32).cos() * 0.45;
        } // serpenteur
        5 => {
            tx *= 0.45;
            ty *= 0.4;
        } // lent, laisse le temps
        6 => {
            if numero % 3 == 0 {
                tx *= 0.87;
                ty *= 0.3;
            } else {
                tx = -tx * 1.15;
                ty = -ty * 1.1;
            }
        } // appeau puis croise
        7 => {
            if numero % 3 != 2 {
                tx *= 0.87;
                ty *= 0.73;
            } else {
                tx = side * cadre[0];
                ty = up * cadre[1] * 0.95;
            }
        } // attente puis frappe
        8 => {
            tx = -v.x * 0.85 + side * cadre[0] * 0.58;
            ty = -v.y * 0.85 + up * cadre[1] * 0.56;
        } // miroir de la vitre
        9 => {
            tx *= 0.5;
            ty *= 0.45;
        } // defensif
        11 => {
            let g = numero % 4;
            tx = side * cadre[0] * (if g == 1 { 0.9 } else { 0.45 });
            ty = up * cadre[1] * (if g == 2 { 0.9 } else { 0.45 });
        } // grille pas a pas
        18 => {
            tx += (h01(numero as i64 * 97 + id as i64) - 0.5) * 180.0;
            ty += (h01(numero as i64 * 113 + id as i64 * 3) - 0.5) * 100.0;
        }
        _ => {}
    }
    if numero % 5 == 3
        || (id == 3 && numero % 4 == 2)
        || (id == 2 && numero % 3 == 1)
        || (id == 11 && numero % 4 == 3)
    {
        tx = signe(tx) * (cadre[0] + 50.0 + seed * 50.0); // rebond latéral calculé
    }
    if numero % 7 == 5 || (id == 3 && numero % 4 == 3) {
        ty = signe(ty) * (cadre[1] + 40.0 + seed * 35.0); // rebond haut/bas calculé
    }
    // Dès le milieu du parcours, une parade sur trois peut jouer
    // dans l'espace libre. Les autres gardent la signature du rival.
    if numero % 3 == 2 && rang >= 3 {
        let lecture = (niveau - 2.0 / 7.0) * 0.75;
        tx -= lecture * clamp(v.x, -cadre[0], cadre[0]);
        ty -= lecture * clamp(v.y, -cadre[1], cadre[1]);
    }
    tx -= ox;
    ty -= oy;
    let mut vx = (tx - b.x) / t;
    let mut vy = (ty - b.y) / t;
    if !vx.is_finite() {
        vx = 0.0;
    }
    if !vy.is_finite() {
        vy = 0.0;
    }
    [clamp(vx, -cx, cx), clamp(vy, -cy, cy)]
}

#[cfg(test)]
mod tests {
    use super::*;

    fn balle() -> Boule {
        Boule {
            x: 0.0,
            y: 0.0,
            z: 0.0,
            vx: 0.0,
            vy: 0.0,
            vz: 1150.0,
            la: true,
            feu: false,
        }
    }
    fn vitre() -> Vitre {
        Vitre {
            x: 0.0,
            y: 0.0,
            demi: 38.0,
        }
    }

    #[test]
    fn garde_reste_dans_le_cadre_et_large() {
        for id in [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 18] {
            let mut etat = [0.0; 8];
            let mut r = [0.0; 4];
            for i in 0..60 {
                let bb = Boule {
                    x: 80.0 * (i as f32 % 3.0 - 1.0),
                    ..balle()
                };
                r = garde(
                    id,
                    0,
                    i as f32 * 0.016,
                    0.016,
                    &bb,
                    [350.0, 220.0],
                    &mut etat,
                );
            }
            assert!(r[0].abs() <= 350.0 - r[2] + 0.001, "id {id}");
            assert!(r[1].abs() <= 220.0 - r[3] + 0.001, "id {id}");
            assert!(r[2] >= 82.0 && r[3] >= 54.0, "id {id}: {r:?}");
        }
    }

    #[test]
    fn garde_mobile() {
        let mut etat = [0.0; 8];
        let bb = Boule {
            x: 200.0,
            z: 700.0,
            ..balle()
        };
        let mut r = [0.0; 4];
        for i in 0..30 {
            r = garde(
                7,
                0,
                i as f32 * 0.016,
                0.016,
                &bb,
                [350.0, 220.0],
                &mut etat,
            );
        }
        assert!(r[0].abs() > 10.0 || r[1].abs() > 10.0, "{r:?}");
    }

    #[test]
    fn premier_retour_vise_une_aile() {
        for id in [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 18] {
            let r = retour(id, 0, 0, &balle(), &vitre(), [422.0, 220.0], [0.0, 0.0]);
            assert!(r[0].abs() >= 180.0, "id {id}: {r:?}");
            assert!(r[0].abs() <= VX_MAX && r[1].abs() <= VY_MAX);
        }
    }

    #[test]
    fn retours_limites_et_deterministes() {
        for n in 0..40 {
            let a = retour(18, 7, n, &balle(), &vitre(), [422.0, 220.0], [0.5, -0.5]);
            let c = retour(18, 7, n, &balle(), &vitre(), [422.0, 220.0], [0.5, -0.5]);
            assert_eq!(a, c);
            assert!(a[0].abs() <= VX_MAX && a[1].abs() <= VY_MAX);
        }
    }

    #[test]
    fn le_rival_apprend_a_jouer_dans_le_cote_decouvert() {
        let viser = |rang, x| {
            let v = Vitre { x, ..vitre() };
            retour(9, rang, 2, &balle(), &v, [422., 220.], [0.; 2])[0]
        };
        assert_eq!(viser(0, 180.), viser(0, -180.));
        let ecart = |rang| viser(rang, -180.) - viser(rang, 180.);
        assert!(ecart(3) > 0. && ecart(7) > ecart(3));
        assert_eq!(ecart(7), ecart(100));
    }

    #[test]
    fn les_plafonds_restent_jouables_a_toutes_les_etapes() {
        for id in [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 18] {
            let (x, y) = caps(id);
            for rang in 0..=8 {
                for n in 0..30 {
                    let [vx, vy] = retour(id, rang, n, &balle(), &vitre(), [422., 220.], [0.; 2]);
                    assert!(vx.abs() <= x && vy.abs() <= y);
                }
            }
        }
    }

    #[test]
    fn styles_distincts() {
        let mut vus = Vec::new();
        for id in [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 18] {
            let r = [1, 2, 3, 4, 5]
                .map(|n| retour(id, 0, n, &balle(), &vitre(), [422.0, 220.0], [0.0, 0.0]));
            assert!(!vus.contains(&r), "doublon {id}: {r:?}");
            vus.push(r);
        }
    }

    #[test]
    fn retours_alternent_cotes_et_mur() {
        let s: Vec<[f32; 2]> = (1..=4)
            .map(|n| retour(0, 0, n, &balle(), &vitre(), [422.0, 220.0], [0.0, 0.0]))
            .collect();
        assert!(
            s[0][0] < 0.0 && s[1][0] > 0.0 && s[2][0] < 0.0 && s[3][0] > 0.0,
            "{s:?}"
        );
        assert!(retour(0, 0, 3, &balle(), &vitre(), [422.0, 220.0], [0.0, 0.0])[0] <= -300.0); // mur latéral
        assert!(retour(3, 0, 1, &balle(), &vitre(), [422.0, 220.0], [0.0, 0.0])[0].abs() >= 400.0); // oeil coin
    }
}
