//! Conduite automatique de RicocheyAutoPilotBrain.cpp.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct V {
    pub x: f64,
    pub y: f64,
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct Etat {
    pub balle: V,
    pub vitesse_balle: V,
    pub distance: f64,
    pub tick: i64,
    pub profondeur: f32,
    pub vitesse_profondeur: f32,
    pub vitesse: f32,
    pub reste: f32,
    pub bonus: f32,
    pub niveau: i32,
    pub renvois: i32,
    /// Mode de course : 3 pour l'Infini.
    pub mode: u8,
}
#[repr(C)]
#[derive(Clone, Copy, Debug)]
pub struct Commande {
    pub x: f32,
    pub y: f32,
    pub avance: bool,
    pub turbo: bool,
}
#[repr(C)]
#[derive(Clone, Copy, Debug)]
pub struct Aimant {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub portee: f32,
    pub force: f32,
}
#[repr(C)]
#[derive(Clone, Copy, Debug)]
pub struct Porte {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub nombre: usize,
}
#[repr(C)]
#[derive(Clone, Copy, Debug)]
pub struct Passage {
    pub centre: V,
    pub largeur: f32,
    pub hauteur: f32,
    pub admis: bool,
}
pub trait Niveau {
    fn longueur(&self) -> f32;
    fn nb_aimants(&self) -> usize;
    fn aimant(&self, i: usize) -> Aimant;
    fn nb_portes(&self) -> usize;
    fn porte(&self, i: usize) -> Porte;
    fn passage(&self, i: usize, trou: usize, temps: f32, demi: V) -> Passage;
    fn slider(&self, _porte: usize, _trou: usize) -> Option<Slider> {
        None
    }
}

/// Un trou de mode `slider`, tel qu'il est écrit dans le niveau.
#[derive(Clone, Copy, Debug)]
pub struct Slider {
    pub verticale: bool,
    pub trou: crate::portes::Trou,
}

/// Vitesse de la raquette tenue par le pilote, en unités par seconde.
pub const HUMAN_PADDLE_SPEED: f32 = 2600.0;

const BALL_BOUND_X: f32 = 0.92;
const BALL_BOUND_Y: f32 = 0.78;
const CATCH_NET_RATIO: f32 = 0.62;
const KICK_OFFSET_GAIN: f32 = 1.10;
const MAX_KICK_SIDE_VELOCITY: f32 = 1.80;
const THROTTLE_WALL_DISTANCE: f32 = 800.0;
const ANTI_PIN_WALL_DISTANCE: f32 = 300.0;
const ANTI_PIN_OFFSET: f32 = 0.2;
const ANTI_PIN_LATERAL_SPEED: f32 = 0.05;
const MIN_AIM_DISTANCE: f32 = 150.0;
const MIN_DEPTH_VELOCITY: f32 = 1120.0;
const MAX_DEPTH_VELOCITY: f32 = 2950.0;
const SLOT_SCAN_STEP: f32 = 0.10;
const SLOT_SCAN_HORIZON: f32 = 8.0;
const SLOT_SLACK: f32 = 0.05;
const PADDLE_HALF_EXTENT: f32 = 105.0;
const BALL_GAMEPLAY_RADIUS: f32 = 40.0;
const FIXED_DELTA_SECONDS: f64 = 1.0 / 120.0;
const KINDA_SMALL_NUMBER: f32 = 1.0e-4;

// Demi-raquette effective (difficulte NORMALE)
fn effective_paddle_half(niveau: f32, bonus: f32, demi: &V) -> f32 {
    let stage_scale = (1.0_f32 - 0.01_f32 * (niveau / 2.0_f32).floor()).max(0.45_f32);
    let max_x = (demi.x.max(45.0)) as f32;
    let max_y = (demi.y.max(45.0)) as f32;
    let lim = max_x.min(max_y);
    (PADDLE_HALF_EXTENT * stage_scale * bonus).clamp(45.0_f32, lim)
}

// Point de chute predit avec aimants et rebonds
fn predict_landing(e: &Etat, n: &impl Niveau, demi: &V) -> V {
    if e.vitesse_profondeur >= 0.0 {
        return e.balle;
    }
    let depth_rate = e.vitesse_profondeur - e.vitesse;
    if depth_rate >= 0.0 {
        return e.balle;
    }
    let dt = FIXED_DELTA_SECONDS as f32;
    let ball_scale = 0.52_f32 + e.vitesse * 0.00022_f32;
    let scale_x = (demi.x as f32 - BALL_GAMEPLAY_RADIUS).max(40.0_f32);
    let scale_y = (demi.y as f32 - BALL_GAMEPLAY_RADIUS).max(40.0_f32);
    let mut x = e.balle.x as f32;
    let mut y = e.balle.y as f32;
    let mut vx = e.vitesse_balle.x as f32;
    let mut vy = e.vitesse_balle.y as f32;
    let mut depth = e.profondeur;
    let mut travel_sim = e.distance;
    let mut guard = 0;
    while depth > 0.0 && guard < 6000 {
        guard += 1;
        if n.nb_aimants() > 0 {
            let ball_z = travel_sim + depth as f64;
            let mut touched = false;
            for i in 0..n.nb_aimants() {
                let m = n.aimant(i);
                let reach = m.portee.max(40.0_f32);
                let depth_distance = (ball_z - m.z as f64).abs() as f32;
                if depth_distance > reach {
                    continue;
                }
                touched = true;
                let pull = (1.0_f32 - depth_distance / reach) * m.force * dt;
                let ball_world_x = x * scale_x;
                let ball_world_y = -y * scale_y;
                let magnet_world_x = m.x * ((demi.x as f32) / 360.0_f32);
                let delta_x = magnet_world_x - ball_world_x;
                let delta_y = m.y - ball_world_y;
                let length = (delta_x * delta_x + delta_y * delta_y).sqrt();
                if length > 1.0_f32 {
                    vx += pull * (delta_x / length) / scale_x;
                    vy += pull * (-delta_y / length) / scale_y;
                }
            }
            if touched {
                vx = vx.clamp(-0.72_f32, 0.72_f32);
                vy = vy.clamp(-0.62_f32, 0.62_f32);
            }
        }
        x += vx * ball_scale * dt;
        y += vy * ball_scale * dt;
        if x < -BALL_BOUND_X {
            x = -BALL_BOUND_X;
            vx = vx.abs();
        } else if x > BALL_BOUND_X {
            x = BALL_BOUND_X;
            vx = -vx.abs();
        }
        if y < -BALL_BOUND_Y {
            y = -BALL_BOUND_Y;
            vy = vy.abs();
        } else if y > BALL_BOUND_Y {
            y = BALL_BOUND_Y;
            vy = -vy.abs();
        }
        depth += depth_rate * dt;
        travel_sim += e.vitesse as f64 * dt as f64;
    }
    V {
        x: x as f64,
        y: y as f64,
    }
}

// Prochaine porte non franchie devant la balle
fn select_next_gate(n: &impl Niveau, ball_abs_depth: f64) -> Option<usize> {
    let mut best: Option<usize> = None;
    let mut best_z = f32::MAX;
    for i in 0..n.nb_portes() {
        let z = n.porte(i).z;
        let zf = z as f64;
        if zf > ball_abs_depth && z < best_z {
            best_z = z;
            best = Some(i);
        }
    }
    best
}

// Meilleure ouverture a l'instant absolu (admis d'abord, sinon plus grande)
fn best_hole_center_at(
    n: &impl Niveau,
    gate_idx: usize,
    abs_time: f32,
    demi: &V,
    ball_authored: &V,
) -> (V, bool) {
    let gate = n.porte(gate_idx);
    let mut fallback = V {
        x: gate.x as f64,
        y: gate.y as f64,
    };
    let mut fallback_margin = -1.0_f32;
    let mut found = false;
    let mut best_score = -f32::MAX;
    let mut best = fallback;
    for hole in 0..gate.nombre {
        let p = n.passage(gate_idx, hole, abs_time, *demi);
        let center = p.centre;
        let margin = 0.5_f32 * p.largeur.min(p.hauteur);
        if margin > fallback_margin {
            fallback_margin = margin;
            fallback = center;
        }
        if !p.admis {
            continue;
        }
        let score = margin * 0.01_f32
            - ((center.x - ball_authored.x).abs() as f32
                + (center.y - ball_authored.y).abs() as f32)
                * 0.002_f32;
        if score > best_score {
            best_score = score;
            best = center;
            found = true;
        }
    }
    if found {
        (best, true)
    } else {
        (fallback, false)
    }
}

// Visee fold-aware : plus petit offset admissible
fn aim_velocity(landing: f32, target: f32, lateral_time: f32, limit: f32) -> (f32, bool) {
    if lateral_time <= KINDA_SMALL_NUMBER {
        return (0.0_f32, false);
    }
    let period = 4.0_f32 * limit;
    let mut found = false;
    let mut best_velocity = 0.0_f32;
    let mut best_offset = f32::MAX;
    for fold in -2..=2 {
        let shift = period * fold as f32;
        let candidates = [target + shift, 2.0_f32 * limit - target + shift];
        for &candidate in &candidates {
            let need = (candidate - landing) / lateral_time;
            if need.abs() <= MAX_KICK_SIDE_VELOCITY && need.abs() < best_offset {
                best_offset = need.abs();
                best_velocity = need;
                found = true;
            }
        }
    }
    if !found {
        best_velocity = ((target - landing) / lateral_time)
            .clamp(-MAX_KICK_SIDE_VELOCITY, MAX_KICK_SIDE_VELOCITY);
    }
    (best_velocity, found)
}

pub fn piloter(e: &Etat, n: &impl Niveau, demi: V, _raquette: V, _dt: f32) -> Commande {
    let mut out = Commande {
        x: 0.0,
        y: 0.0,
        avance: true,
        turbo: false,
    };

    let scale_x = (demi.x as f32 - BALL_GAMEPLAY_RADIUS).max(40.0_f32);
    let scale_y = (demi.y as f32 - BALL_GAMEPLAY_RADIUS).max(40.0_f32);
    let paddle_half = effective_paddle_half(e.niveau as f32, e.bonus, &demi);
    let paddle_lim_x = (demi.x as f32 - paddle_half).max(1.0_f32);
    let paddle_lim_y = (demi.y as f32 - paddle_half).max(1.0_f32);
    let coverage = paddle_half + BALL_GAMEPLAY_RADIUS;
    let catch_net = (CATCH_NET_RATIO * (paddle_half - BALL_GAMEPLAY_RADIUS)).max(12.0_f32);

    let landing = predict_landing(e, n, &demi);
    let landing_world_x = landing.x as f32 * scale_x;
    let landing_world_y = landing.y as f32 * scale_y;

    let ball_abs_depth = e.distance + e.profondeur as f64;
    let gate_index = select_next_gate(n, ball_abs_depth);

    let mut paddle_target_x = landing_world_x;
    let mut paddle_target_y = landing_world_y;

    if let Some(gi) = gate_index {
        let gate = n.porte(gi);
        let time_now = (e.tick as f64 * FIXED_DELTA_SECONDS) as f32;
        let wall_distance = gate.z - e.distance as f32;
        let depth_velocity_after_catch = e
            .vitesse_profondeur
            .abs()
            .clamp(MIN_DEPTH_VELOCITY, MAX_DEPTH_VELOCITY);
        let ball_scale = 0.52_f32 + e.vitesse * 0.00022_f32;
        let incoming = e.vitesse_profondeur < 0.0_f32;

        let mut catch_delay = 0.0_f32;
        let natural_arrival: f32;
        if incoming {
            let closing = (e.vitesse - e.vitesse_profondeur).max(50.0_f32);
            catch_delay = e.profondeur.max(0.0_f32) / closing;
            natural_arrival =
                catch_delay + wall_distance.max(MIN_AIM_DISTANCE) / depth_velocity_after_catch;
        } else {
            natural_arrival = (gate.z - ball_abs_depth as f32).max(MIN_AIM_DISTANCE)
                / e.vitesse_profondeur.max(50.0_f32);
        }

        let ball_authored = V {
            x: landing_world_x as f64,
            y: (-landing_world_y) as f64,
        };
        let mut target_authored = V {
            x: gate.x as f64,
            y: gate.y as f64,
        };
        let mut aim_time = time_now + natural_arrival;
        let mut slot_time = -1.0_f32;

        if gate.nombre > 0 {
            let mut first_admitted = -1.0_f32;
            let mut first_admitted_center = target_authored;
            let slot_scan_count = (SLOT_SCAN_HORIZON / SLOT_SCAN_STEP) as i32;
            for sample in 0..=slot_scan_count {
                let t = time_now + natural_arrival + sample as f32 * SLOT_SCAN_STEP;
                let (center, admitted) = best_hole_center_at(n, gi, t, &demi, &ball_authored);
                if !admitted {
                    continue;
                }
                if first_admitted < 0.0_f32 {
                    first_admitted = t;
                    first_admitted_center = center;
                }
                let cand_norm_x = ((center.x as f32) / scale_x).clamp(-BALL_BOUND_X, BALL_BOUND_X);
                let cand_norm_y =
                    ((-(center.y as f32)) / scale_y).clamp(-BALL_BOUND_Y, BALL_BOUND_Y);
                let cand_lat_time = ball_scale * (t - time_now - catch_delay).max(0.05_f32);
                let (_, feas_x) =
                    aim_velocity(landing.x as f32, cand_norm_x, cand_lat_time, BALL_BOUND_X);
                let (_, feas_y) =
                    aim_velocity(landing.y as f32, cand_norm_y, cand_lat_time, BALL_BOUND_Y);
                if feas_x && feas_y {
                    slot_time = t;
                    target_authored = center;
                    break;
                }
            }
            if slot_time < 0.0_f32 && first_admitted >= 0.0_f32 {
                slot_time = first_admitted;
                target_authored = first_admitted_center;
            }
            if slot_time >= 0.0_f32 {
                aim_time = slot_time;
            } else {
                let (c, _) = best_hole_center_at(n, gi, aim_time, &demi, &ball_authored);
                target_authored = c;
            }
        }

        // À la paroi, tir direct et miroir ont la même longueur. Garder le
        // créneau et la phase float, mais évaluer le sinus en double pour la
        // seule cible de visée sur cet axe.
        if gate.nombre == 1
            && let Some(slider) = n.slider(gi, 0)
            && (e.mode == 3
                || if slider.verticale {
                    landing.y.abs() == f64::from(BALL_BOUND_Y)
                } else {
                    landing.x.abs() == f64::from(BALL_BOUND_X)
                })
        {
            let mut opening = crate::portes::adapter(slider.trou, demi);
            let period = if slider.trou.periode != 0.0 {
                slider.trou.periode
            } else {
                3.0
            };
            let phase = 2.0_f32 * std::f32::consts::PI / period * aim_time + slider.trou.phase;
            let wave = f64::from(phase).sin() as f32;
            if slider.verticale {
                opening.y += opening.amplitude * wave;
            } else {
                opening.x += opening.amplitude * wave;
            }
            target_authored = crate::portes::centre(opening);
        }

        let target_norm_x =
            ((target_authored.x as f32) / scale_x).clamp(-BALL_BOUND_X, BALL_BOUND_X);
        let target_norm_y =
            ((-(target_authored.y as f32)) / scale_y).clamp(-BALL_BOUND_Y, BALL_BOUND_Y);
        let lateral_time = ball_scale * (aim_time - time_now - catch_delay).max(0.05_f32);
        let (want_vx, _) =
            aim_velocity(landing.x as f32, target_norm_x, lateral_time, BALL_BOUND_X);
        let (want_vy, _) =
            aim_velocity(landing.y as f32, target_norm_y, lateral_time, BALL_BOUND_Y);

        paddle_target_x = landing_world_x - want_vx * coverage / KICK_OFFSET_GAIN;
        paddle_target_y = landing_world_y - want_vy * coverage / KICK_OFFSET_GAIN;

        let remaining_span = (n.longueur() - e.distance as f32).max(0.0_f32);
        let time_crunch = e.reste < remaining_span / 420.0_f32 + 6.0_f32;
        if gate.nombre == 0 {
            out.avance = !(incoming && wall_distance < THROTTLE_WALL_DISTANCE);
        } else if incoming {
            if time_crunch {
                out.avance = true;
            } else if wall_distance < THROTTLE_WALL_DISTANCE {
                out.avance = false;
            } else if slot_time < 0.0_f32 || slot_time <= time_now + natural_arrival + SLOT_SLACK {
                out.avance = true;
            } else {
                let coast_arrival = time_now
                    + e.profondeur.max(0.0_f32) / (-e.vitesse_profondeur).max(50.0_f32)
                    + wall_distance.max(MIN_AIM_DISTANCE) / depth_velocity_after_catch;
                out.avance = if slot_time <= coast_arrival + SLOT_SLACK {
                    false
                } else {
                    e.renvois % 3 == 2
                };
            }
        } else {
            out.avance = time_crunch || wall_distance >= THROTTLE_WALL_DISTANCE;
        }
    }

    // Filet de securite catch
    paddle_target_x =
        landing_world_x + (paddle_target_x - landing_world_x).clamp(-catch_net, catch_net);
    paddle_target_y =
        landing_world_y + (paddle_target_y - landing_world_y).clamp(-catch_net, catch_net);

    out.x = paddle_target_x / paddle_lim_x;
    out.y = paddle_target_y / paddle_lim_y;

    // Anti-blocage
    let near_unpassed_wall = if let Some(gi) = gate_index {
        n.porte(gi).z - (e.distance as f32) < ANTI_PIN_WALL_DISTANCE
    } else {
        false
    };
    let point_blank_ping_pong = e.profondeur < 60.0_f32 && e.vitesse_profondeur < 0.0_f32;
    if (near_unpassed_wall || point_blank_ping_pong)
        && e.vitesse_balle.x.abs() < f64::from(ANTI_PIN_LATERAL_SPEED)
        && e.vitesse_balle.y.abs() < f64::from(ANTI_PIN_LATERAL_SPEED)
    {
        out.x += if (e.tick / 8) % 2 == 0 {
            ANTI_PIN_OFFSET
        } else {
            -ANTI_PIN_OFFSET
        };
    }

    // À l'arrêt devant une ouverture, une prise en butée peut renvoyer la
    // balle au même point : chercher la bande du côté de la butée.
    if e.mode == 3
        && near_unpassed_wall
        && e.vitesse == 0.0_f32
        && let Some(gi) = gate_index
        && n.porte(gi).z - e.distance as f32 >= 2.0 * BALL_GAMEPLAY_RADIUS
        && n.porte(gi).nombre > 0
    {
        let signe = |point: f32| {
            if point < 0. {
                -1.
            } else if point > 0. {
                1.
            } else {
                0.
            }
        };
        let viser = |commande: &mut f32, point: f32, limite: f32| {
            if point.abs() >= limite && commande.abs() >= 1.0 && *commande * point > 0.0 {
                *commande = (point - signe(point) * (coverage * CATCH_NET_RATIO)) / limite;
            }
        };
        viser(&mut out.x, landing_world_x, paddle_lim_x);
        viser(&mut out.y, landing_world_y, paddle_lim_y);
    }

    out.x = out.x.clamp(-1.0_f32, 1.0_f32);
    out.y = out.y.clamp(-1.0_f32, 1.0_f32);

    out
}

use crate::portes::{self, Trou};

pub(crate) fn passage(h: Trou, temps: f32, demi: V) -> Passage {
    let h = portes::ouvrir(h, temps, demi);
    let centre = portes::centre(h);
    Passage {
        centre,
        largeur: h.largeur,
        hauteur: h.hauteur,
        admis: portes::admet(h, centre, BALL_GAMEPLAY_RADIUS + 2.),
    }
}

/// Niveau autonome. Chaque mur conserve ses ouvertures dans l'ordre du pack.
#[derive(Default)]
pub struct Parcours {
    pub longueur: f32,
    pub aimants: Vec<Aimant>,
    pub murs: Vec<Mur>,
}
pub struct Mur {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub ouvertures: Vec<Trou>,
}
impl Niveau for Parcours {
    fn longueur(&self) -> f32 {
        self.longueur
    }
    fn nb_aimants(&self) -> usize {
        self.aimants.len()
    }
    fn aimant(&self, i: usize) -> Aimant {
        self.aimants[i]
    }
    fn nb_portes(&self) -> usize {
        self.murs.len()
    }
    fn porte(&self, i: usize) -> Porte {
        let m = &self.murs[i];
        Porte {
            x: m.x,
            y: m.y,
            z: m.z,
            nombre: m.ouvertures.len(),
        }
    }
    fn passage(&self, i: usize, trou: usize, temps: f32, demi: V) -> Passage {
        passage(self.murs[i].ouvertures[trou], temps, demi)
    }
    fn slider(&self, i: usize, trou: usize) -> Option<Slider> {
        let trou = self.murs.get(i)?.ouvertures.get(trou)?;
        (trou.mode == 2).then_some(Slider {
            verticale: trou.axe == 2,
            trou: *trou,
        })
    }
}

/// Accès en lecture au niveau déjà chargé par l'hôte. Le contexte reste
/// opaque et les rappels ne sont employés que pendant ricochey_piloter.
use std::ffi::c_void;
type Contexte = *const c_void;
#[repr(C)]
pub struct Lecture {
    contexte: Contexte,
    longueur: f32,
    aimants: usize,
    portes: usize,
    aimant: extern "C" fn(Contexte, usize) -> Aimant,
    porte: extern "C" fn(Contexte, usize) -> Porte,
    trou: extern "C" fn(Contexte, usize, usize) -> Trou,
}
impl Niveau for Lecture {
    fn longueur(&self) -> f32 {
        self.longueur
    }
    fn nb_aimants(&self) -> usize {
        self.aimants
    }
    fn aimant(&self, i: usize) -> Aimant {
        (self.aimant)(self.contexte, i)
    }
    fn nb_portes(&self) -> usize {
        self.portes
    }
    fn porte(&self, i: usize) -> Porte {
        (self.porte)(self.contexte, i)
    }
    fn passage(&self, i: usize, trou: usize, temps: f32, demi: V) -> Passage {
        passage((self.trou)(self.contexte, i, trou), temps, demi)
    }
    fn slider(&self, i: usize, trou: usize) -> Option<Slider> {
        let trou = (self.trou)(self.contexte, i, trou);
        (trou.mode == 2).then_some(Slider {
            verticale: trou.axe == 2,
            trou,
        })
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn ricochey_piloter(e: Etat, n: Lecture, demi: V, raquette: V, dt: f32) -> Commande {
    piloter(&e, &n, demi, raquette, dt)
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn anti_blocage_alterne_sans_turbo() {
        let p = Parcours::default();
        for (tick, x) in [(0, 0.2), (7, 0.2), (8, -0.2), (16, 0.2)] {
            let e = Etat {
                tick,
                profondeur: 10.,
                vitesse_profondeur: -1200.,
                bonus: 1.,
                ..Default::default()
            };
            let c = piloter(&e, &p, V { x: 360., y: 480. }, V::default(), 0.);
            assert_eq!((c.x, c.y, c.avance, c.turbo), (x, 0., true, false));
        }
    }
    #[test]
    fn taille_selon_le_niveau() {
        let d = V { x: 360., y: 480. };
        assert_eq!(effective_paddle_half(0., 1., &d), 105.);
        assert_eq!(effective_paddle_half(20., 1., &d), 94.5);
        assert_eq!(effective_paddle_half(150., 0.75, &d), 45.);
    }
}
