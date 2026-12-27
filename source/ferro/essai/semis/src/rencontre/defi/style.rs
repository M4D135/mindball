use super::super::{Boule, actes::Vitre};

const Z_FACE: f32 = 820.0;
const VX_MAX: f32 = 520.0;
const VY_MAX: f32 = 340.0;

fn h01(mut n: i64) -> f32 {
    n = n.wrapping_mul(0x9E37_79B9_7F4A_7C15u64 as i64);
    n ^= n >> 33;
    n = n.wrapping_mul(0xFF51_AFD7_ED56_C351u64 as i64);
    n ^= n >> 33;
    ((n as u64 & 0xFFFF_FFFF) as f32) / 4_294_967_295.0
}

fn clamp(v: f32, lo: f32, hi: f32) -> f32 {
    v.clamp(lo, hi)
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

fn style(id: i32) -> (f32, f32, f32, f32, f32) {
    // vitesse, accélération, erreur, demi-largeur, demi-hauteur
    match id {
        0 => (330.0, 1500.0, 28.0, 44.0, 36.0),
        1 => (260.0, 1100.0, 48.0, 38.0, 32.0),
        2 => (300.0, 1800.0, 55.0, 34.0, 28.0),
        3 => (290.0, 1300.0, 22.0, 36.0, 30.0),
        4 => (240.0, 900.0, 42.0, 40.0, 34.0),
        5 => (190.0, 700.0, 52.0, 52.0, 44.0),
        6 => (280.0, 1200.0, 62.0, 36.0, 30.0),
        7 => (230.0, 1600.0, 48.0, 38.0, 32.0),
        8 => (270.0, 1100.0, 38.0, 38.0, 32.0),
        9 => (250.0, 1000.0, 45.0, 42.0, 36.0),
        18 => (300.0, 1400.0, 65.0, 36.0, 30.0),
        _ => (260.0, 1100.0, 45.0, 38.0, 32.0),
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
    let vitesse = clamp(vit_base + rang_f * 11.0, 0.0, 380.0);
    let erreur = clamp(err_base - rang_f * 3.0, 12.0, 70.0);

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
            // Anticipation imparfaite, tenue par intervalles de 0,5 s.
            let q = (t.max(0.0) * 2.0) as i32;
            let ex = (h01(id as i64 * 1_000_003 + rang as i64 * 9176 + q as i64 * 131) - 0.5)
                * 2.0
                * erreur;
            let ey = (h01(id as i64 * 999_331 + rang as i64 * 7919 + q as i64 * 137 - 17) - 0.5)
                * 2.0
                * erreur
                * 0.7;
            match id {
                1 => {
                    // Rythme : pauses puis rattrapages.
                    let puls = (t * 1.4 * std::f32::consts::TAU).sin();
                    if puls < -0.55 {
                        px = cx;
                        py = cy;
                    }
                }
                2 => {
                    // Bonds latéraux brefs.
                    if ((t * 1.7) as i32) % 3 == 1 {
                        px += 55.0 * (if q % 2 == 0 { 1.0 } else { -1.0 });
                    }
                }
                4 => {
                    px += (t * 2.2).sin() * 34.0;
                    py += (t * 1.6).cos() * 22.0;
                }
                6 => {
                    // Feinte : cible miroir pendant un temps, puis vraie cible.
                    if q % 3 == 0 {
                        px = -px;
                        py = -py;
                    }
                }
                7 => {
                    // Attente puis détente.
                    if ((t * 0.9) as i32) % 4 != 3 {
                        px = cx * 0.6;
                        py = cy * 0.6;
                    }
                }
                8 => {
                    // Miroir : symétrie imparfaite autour du centre.
                    px = -px * 0.85 + balle.x * 0.15;
                    py = -py * 0.85 + balle.y * 0.15;
                }
                9 => {
                    // Défense : resserre vers le centre.
                    px *= 0.82;
                    py *= 0.82;
                }
                18 => {
                    // Erratique, sans perdre toute lecture de la balle.
                    px += (h01(id as i64 * 31 + q as i64 * 7) - 0.5) * 70.0;
                    py += (h01(id as i64 * 37 + q as i64 * 11) - 0.5) * 50.0;
                }
                _ => {}
            }
            px += ex;
            py += ey;
            tx = px;
            ty = py;
        }
    } else if balle.la {
        tx = balle.x * 0.35;
        ty = balle.y * 0.35;
    }

    // Lissage : inertie perceptible, jamais de suivi parfait.
    let k = clamp(dt * 3.2, 0.0, 1.0);
    let sx = etat[4] + (tx - etat[4]) * k;
    let sy = etat[5] + (ty - etat[5]) * k;
    etat[4] = sx;
    etat[5] = sy;

    let dx = sx - cx;
    let dy = sy - cy;
    let dist = (dx * dx + dy * dy).sqrt();
    let dead = 6.0_f32;
    if dist > dead && dt > 0.0 {
        let want = vitesse * clamp((dist - dead) / 18.0, 0.0, 1.0);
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
    cx += vx * dt;
    cy += vy * dt;
    cx = clamp(cx, -cadre[0] + demi_x, cadre[0] - demi_x);
    cy = clamp(cy, -cadre[1] + demi_y, cadre[1] - demi_y);
    etat[0] = cx;
    etat[1] = cy;
    etat[2] = vx;
    etat[3] = vy;
    etat[6] = t;
    etat[7] = 0.0;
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
    let t = (b.z.max(780.0) / b.vz.abs().max(1.0)).clamp(0.25, 2.0);
    let ox = clamp(decentre[0], -1.0, 1.0) * 24.0;
    let oy = clamp(decentre[1], -1.0, 1.0) * 18.0;
    let (mut tx, mut ty);
    let seed = h01(id as i64 * 1_000_003 + rang as i64 * 9176 + numero as i64 * 131);

    if numero <= 0 {
        // Premier retour : aile éloignée du centre.
        let cote = if seed < 0.5 { -1.0 } else { 1.0 };
        tx = cote * cadre[0] * (0.62 + seed * 0.12);
        ty = if !(0.25..0.75).contains(&seed) {
            cadre[1] * 0.45
        } else {
            -cadre[1] * 0.45
        };
    } else {
        // Croisés alternés, rythme variable.
        let cote = if numero % 2 == 0 { 1.0 } else { -1.0 } * if seed < 0.35 { -1.0 } else { 1.0 };
        let lat = 0.38 + seed * 0.30;
        tx = cote * cadre[0] * lat;
        ty = if numero % 4 >= 2 {
            cadre[1] * 0.48
        } else {
            -cadre[1] * 0.48
        };
        match id {
            1 => {
                // Dub : alternance de tempo latéral.
                if numero % 2 == 0 {
                    tx *= 0.55;
                } else {
                    tx *= 1.35;
                }
            }
            2 => {
                if numero % 3 == 0 {
                    tx += 70.0 * cote;
                    ty *= 0.4;
                }
            }
            3 => {
                tx = cote * cadre[0] * 0.52;
                ty = cadre[1] * (if numero % 2 == 0 { 0.55 } else { -0.55 });
            }
            4 => {
                tx += (seed - 0.5) * 110.0;
                ty += ((seed * 3.0).fract() - 0.5) * 70.0;
            }
            5 => {
                tx *= 0.62;
                ty *= 0.62;
            }
            6 => {
                // Feinte : coup lent vers un côté, puis coup franc inverse.
                if numero % 3 == 0 {
                    tx *= 0.45;
                    ty *= 0.3;
                } else {
                    tx = -tx;
                }
            }
            7 => {
                if numero % 3 == 1 {
                    tx *= 1.45;
                    ty *= 0.75;
                }
            }
            8 => {
                tx = -v.x * 0.9 + tx * 0.38;
                ty = -v.y * 0.9 + ty * 0.38;
            }
            9 => {
                tx *= 0.70;
                ty *= 0.70;
            }
            18 => {
                tx += (h01(numero as i64 * 97 + id as i64) - 0.5) * 160.0;
                ty += (h01(numero as i64 * 113 + id as i64 * 3) - 0.5) * 90.0;
            }
            _ => {}
        }
        // Quelques rebonds : viser au-delà d'un mur, puis loi du miroir.
        if numero % 5 == 3 || (id == 0 && numero % 4 == 2) {
            tx = tx.signum() * (cadre[0] + 45.0 + seed * 60.0);
        }
        if numero % 7 == 5 {
            ty = ty.signum() * (cadre[1] + 35.0 + seed * 40.0);
        }
    }

    // Écart de contact : léger, sans annuler la lecture du coup.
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
    [clamp(vx, -VX_MAX, VX_MAX), clamp(vy, -VY_MAX, VY_MAX)]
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

    #[test]
    fn garde_reste_dans_le_cadre() {
        let mut etat = [0.0; 8];
        let b = balle();
        let mut r = [0.0; 4];
        for i in 0..60 {
            let bb = Boule {
                x: 80.0 * (i as f32 % 3.0 - 1.0),
                ..b
            };
            r = garde(
                3,
                0,
                i as f32 * 0.016,
                0.016,
                &bb,
                [422.0, 220.0],
                &mut etat,
            );
        }
        assert!(r[0].abs() <= 422.0 - r[2] + 0.001);
        assert!(r[1].abs() <= 220.0 - r[3] + 0.001);
        assert!(r[2] > 0.0 && r[3] > 0.0);
    }

    #[test]
    fn premier_retour_vise_une_aile() {
        let b = balle();
        let v = Vitre {
            x: 0.0,
            y: 0.0,
            demi: 38.0,
        };
        for id in [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 18] {
            let r = retour(id, 0, 0, &b, &v, [422.0, 220.0], [0.0, 0.0]);
            assert!(r[0].abs() >= 180.0, "id {id}: {r:?}");
            assert!(r[0].abs() <= VX_MAX && r[1].abs() <= VY_MAX);
        }
    }

    #[test]
    fn retours_limites_et_deterministes() {
        let b = balle();
        let v = Vitre {
            x: 0.0,
            y: 0.0,
            demi: 38.0,
        };
        for n in 0..40 {
            let a = retour(18, 7, n, &b, &v, [422.0, 220.0], [0.5, -0.5]);
            let c = retour(18, 7, n, &b, &v, [422.0, 220.0], [0.5, -0.5]);
            assert_eq!(a, c);
            assert!(a[0].abs() <= VX_MAX && a[1].abs() <= VY_MAX);
        }
    }

    #[test]
    fn styles_distincts() {
        let b = balle();
        let v = Vitre {
            x: 0.0,
            y: 0.0,
            demi: 38.0,
        };
        let mut vus = Vec::new();
        for id in [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 18] {
            let r = [1, 2, 3, 4, 5].map(|n| retour(id, 0, n, &b, &v, [422.0, 220.0], [0.0, 0.0]));
            assert!(!vus.contains(&r), "doublon {id}: {r:?}");
            vus.push(r);
        }
    }
}
