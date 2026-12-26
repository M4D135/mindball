// Trip, simulation en mètres. L'hôte fournit une commande pour chaque 120e de seconde.
use crate::model::{Ball, Block, Impact, Input, Item, Phase, R, View, X, Y};
#[path = "game/contact.rs"]
mod contact;
#[path = "game/matter.rs"]
mod matter;
use contact::V;

const DT: f32 = 1. / 120.;
const GLASS: f32 = 1.25;
pub(crate) const ROUTE: [u8; 11] = [0, 4, 1, 8, 2, 5, 9, 3, 6, 10, 7];
const FIRST: f32 = 9.;
const EXIT: f32 = 17.5;

pub struct Game {
    pub view: View,
    pub seed: u64,
    pub checkpoint: u32,
    mercy: u8,
    tick: u64,
    route: usize,
    cruise: f32,
    serve_wait: u16,
    pending_launch: bool,
    speeds: Vec<V>,
}

fn spot(b: Ball) -> V {
    [b.x, b.y, b.z]
}
fn coord(value: f32, limit: f32) -> f32 {
    if value.is_finite() {
        value.clamp(-limit, limit)
    } else {
        0.
    }
}
fn pace(stage: u8) -> f32 {
    // Valeurs de la courbe de vitesse fixées une fois pour les deux cibles.
    const V: [f32; 8] = [
        11.5, 11.959999, 12.438399, 12.935934, 13.453371, 13.991506, 14.551166, 14.95,
    ];
    V[usize::from(stage - 1)]
}
fn fold(x: f32, h: f32) -> f32 {
    h - ((x + h).rem_euclid(4. * h) - 2. * h).abs()
}
fn add(view: &mut View, p: V, kind: u8) {
    view.hits.push(Impact {
        x: p[0],
        y: p[1],
        z: p[2],
        age: 0.,
        kind,
    });
}
fn wall(v: &mut View, p: V, h: V, kind: u8, hp: u8) {
    v.blocks.push(Block {
        x: p[0],
        y: p[1],
        z: p[2],
        hx: h[0],
        hy: h[1],
        hz: h[2],
        kind,
        hp,
    });
}
// Quatre panneaux séparés. Aucun volume de collision dans le passage central.
fn gate(v: &mut View, z: f32, x: f32, y: f32, w: f32, h: f32) {
    let (a, b, c, d) = (x - w * 0.5, x + w * 0.5, y - h * 0.5, y + h * 0.5);
    for (lo, hi, down, up) in [(-X, a, -Y, Y), (b, X, -Y, Y), (a, b, -Y, c), (a, b, d, Y)] {
        if hi - lo > 0.08 && up - down > 0.08 {
            wall(
                v,
                [(lo + hi) * 0.5, (up + down) * 0.5, z],
                [(hi - lo) * 0.5, (up - down) * 0.5, 0.42],
                0,
                1,
            );
        }
    }
}

impl Game {
    pub fn new(seed: u64) -> Self {
        let mut game = Self {
            view: View {
                t: 0.,
                travel: 0.,
                stage: 1,
                world: 0,
                phase: Phase::Serve,
                score: 0,
                lives: 3,
                chain: 0,
                boss_hp: 0,
                tint: 0,
                px: 0.,
                py: 0.,
                pw: GLASS,
                ph: GLASS,
                balls: Vec::with_capacity(3),
                blocks: Vec::with_capacity(32),
                items: Vec::with_capacity(12),
                hits: Vec::with_capacity(32),
                fire: 0.,
                wide: 0.,
                comfort: false,
                bass: 0.,
            },
            seed,
            checkpoint: 0,
            mercy: 0,
            tick: 0,
            route: (seed % 11) as usize,
            cruise: 0.,
            serve_wait: 0,
            pending_launch: false,
            speeds: Vec::with_capacity(32),
        };
        game.stage();
        game.view.balls.push(Ball {
            z: R,
            ..Ball::default()
        });
        game
    }
    pub fn resume(seed: u64, stage: u8, score: u32) -> Self {
        let mut g = Self::new(seed);
        g.view.stage = stage.clamp(1, 8);
        g.checkpoint = score;
        g.view.score = score;
        g.view.items.clear();
        g.stage();
        g
    }
    pub fn select(&mut self, world: u8) {
        if let Some(i) = ROUTE.iter().position(|&w| w == world) {
            self.route = (i + 12 - self.view.stage as usize) % 11;
            self.view.world = world;
        }
    }
    fn stage(&mut self) {
        let v = &mut self.view;
        let s = v.stage;
        v.world = ROUTE[(self.route + usize::from(s) - 1) % 11];
        v.blocks.clear();
        v.tint = 0;
        // La première ouverture, sur la gauche, donne sur les deux premières cibles.
        let side = if s == 1
            || (self
                .seed
                .wrapping_mul(0x9e3779b97f4a7c15)
                .rotate_left(u32::from(s))
                & 1)
                == 0
        {
            1.
        } else {
            -1.
        };
        let gap = 4. - 0.105 * f32::from(s - 1);
        let y = if s.is_multiple_of(2) { 0.35 } else { -0.14 };
        // En cas de tir lointain, ne jamais créer la suite de la galerie
        // autour d'une boule encore en vol.
        let far = v.balls.iter().map(|b| b.z).fold(0., f32::max);
        let offset = if s == 1 { 0. } else { (far - 4.).max(5.) };
        gate(v, FIRST + offset, -1.85 * side, y, gap, 3.98);
        if matches!(s, 2 | 5 | 7) {
            matter::corridor(v, offset);
        } else {
            for (x, y, z, kind) in [
                (3.2, 1.12, 6.85, 1),
                (3.2, -1.08, 7.55, 1),
                (-2.70, -0.4, 16.2, 4),
                (2.15, 0.60, 16.9, 1),
            ] {
                wall(v, [x * side, y, z + offset], [0.61, 0.63, 0.46], kind, 1);
            }
            gate(v, 23. + offset, 1.46 * side, -y, gap + 0.4, 3.80);
            wall(
                v,
                [0.95 * side, 1.34, 28.2 + offset],
                [1.06, 0.94, 0.52],
                1,
                1,
            );
            wall(
                v,
                [-0.95 * side, -1.34, 29.2 + offset],
                [1.04, 0.94, 0.53],
                1,
                1,
            );
            if s > 1 {
                for i in 0..3 {
                    for j in 0..3 {
                        if !(s + i + j).is_multiple_of(3) {
                            wall(
                                v,
                                [
                                    2.1 * (f32::from(j) - 1.),
                                    1.48 * (f32::from(i) - 1.),
                                    34. + 0.33 * f32::from(i) + offset,
                                ],
                                [0.83, 0.57, 0.32],
                                if i == j { 4 } else { 1 },
                                1,
                            );
                        }
                    }
                }
            } else {
                for x in [-2.6, 2.6] {
                    for y in [-1., 1.] {
                        wall(v, [x, y, 33. + x * 0.25], [0.6, 0.64, 0.46], 1, 1);
                    }
                }
            }
            gate(v, 40.2 + offset, -side * 1.35, 0., gap + 0.65, 4.1);
        }
        for y in [-1.12, 1.12] {
            let kind = if s >= 3 { 2 } else { 4 };
            wall(
                v,
                [side * y * 1.8, y, 47. + y + offset],
                [0.80, 0.66, 0.43],
                kind,
                1,
            );
        }
        if s >= 3 {
            gate(v, 53.8 + offset, side * 1.6, y, gap, 3.5);
            wall(v, [0., -y, 60. + offset], [0.82, 0.85, 0.48], 2, 1);
        }
        let boss_z = if s >= 3 { 74. } else { 65. } + offset;
        v.boss_hp = 2 + (s - 1) / 3;
        wall(v, [0., 0., boss_z], [1.42, 1.02, 0.72], 3, v.boss_hp);
        for o in &mut v.blocks {
            (o.x, o.y) = position(o, v.t, s);
        }
        v.items.push(Item {
            x: -1.55 * side,
            y: 0.22,
            z: 14.,
            kind: (s - 1) % 5,
        });
    }

    pub fn step(&mut self, input: Input) {
        if matches!(self.view.phase, Phase::Won | Phase::Lost) {
            if input.action {
                let (comfort, bass) = (self.view.comfort, self.view.bass);
                *self = if self.view.phase == Phase::Lost {
                    let mut g = Self::resume(self.seed, self.view.stage, self.checkpoint);
                    g.view.wide = 8.;
                    // Une nouvelle tentative garde une fissure par échec.
                    // Il faut toujours atteindre le gardien pour le vaincre.
                    g.mercy = self.mercy.saturating_add(1).min(3);
                    g.view.boss_hp = g.view.boss_hp.saturating_sub(g.mercy).max(1);
                    for block in &mut g.view.blocks {
                        if block.kind == 3 {
                            block.hp = g.view.boss_hp;
                        }
                    }
                    g
                } else {
                    Self::new(self.seed.wrapping_add(1))
                };
                self.view.comfort = comfort;
                self.view.bass = bass;
            }
            return;
        }
        self.tick += 1;
        let v = &mut self.view;
        v.t = self.tick as f32 * DT;
        if v.phase == Phase::Play {
            v.wide = (v.wide - DT).max(0.);
            v.fire = (v.fire - DT).max(0.);
        }
        v.pw = if v.wide > 0. { 1.87 } else { GLASS };
        v.ph = GLASS;
        v.px = coord(input.x, X - v.pw);
        v.py = coord(input.y, Y - v.ph);
        for h in &mut v.hits {
            h.age += DT;
        }
        v.hits.retain(|h| h.age < 0.7);
        matter::light(v);
        let speed = pace(if v.lives == 1 { 1 } else { v.stage });
        if v.phase == Phase::Serve {
            for o in &mut v.blocks {
                (o.x, o.y) = position(o, v.t, v.stage);
            }
            if self.serve_wait > 0 {
                self.pending_launch |= input.action;
                self.serve_wait -= 1;
                return;
            }
            let mut b = Ball {
                x: v.px,
                y: v.py,
                z: R,
                ..Ball::default()
            };
            let launch = std::mem::take(&mut self.pending_launch) || input.action || input.held;
            if !launch {
                if v.balls.is_empty() {
                    v.balls.push(b)
                } else {
                    v.balls[0] = b;
                }
                return;
            }
            b.vz = speed;
            // La première balle part légèrement à droite, sur la partie
            // pleine de la cloison. L'ouverture reste accessible à gauche.
            b.vx = v.px * 0.7
                + if v.stage == 1 && v.travel == 0. {
                    0.92
                } else {
                    0.
                };
            b.vy = v.py * 0.7;
            v.balls.clear();
            v.balls.push(b);
            v.phase = Phase::Play;
        }
        let depth = v
            .balls
            .iter()
            .filter(|b| b.vz > 0.)
            .map(|b| b.z)
            .fold(0., f32::max);
        let follow = ((depth - 11.) / 9.6).clamp(0., 1.);
        let target = if input.held {
            9.5
        } else {
            3.8 + 5.7 * follow * follow * (3. - 2. * follow)
        };
        self.cruise += (target - self.cruise).clamp(-22. * DT, 22. * DT);
        let boss = v
            .blocks
            .iter()
            .find(|o| o.kind == 3)
            .map_or(f32::INFINITY, |o| o.z);
        let advance = (self.cruise * DT).min((boss - 9.).max(0.));
        v.travel += advance;
        for h in &mut v.hits {
            h.z -= advance;
        }
        self.speeds.clear();
        for o in &v.blocks {
            let (x, y) = position(o, v.t, v.stage);
            self.speeds
                .push([(x - o.x) / DT, (y - o.y) / DT, -advance / DT]);
        }
        let first = v.hits.len();
        let mut n = 0;
        while n < v.balls.len() {
            let mut ball = v.balls[n];
            if fly(v, &mut ball, &self.speeds, speed) {
                v.balls[n] = ball;
                n += 1;
            } else {
                v.balls.swap_remove(n);
                add(v, spot(ball), 9);
            }
        }
        for (o, m) in v.blocks.iter_mut().zip(&self.speeds) {
            o.x += m[0] * DT;
            o.y += m[1] * DT;
            o.z += m[2] * DT;
            // Une cloison proche se rétracte vers sa paroi. Le même bloc
            // sert au dessin et au prochain test de contact.
            let d = o.z - o.hz - 2.92;
            if d > 0. && d < 1.7 && advance > 0. {
                let fraction = d / (d + advance).min(1.7);
                if o.kind == 0 {
                    if o.hy > 2.5 {
                        o.x += o.x.signum() * o.hx * (1. - fraction);
                        o.hx *= fraction;
                    } else {
                        o.y += o.y.signum() * o.hy * (1. - fraction);
                        o.hy *= fraction;
                    }
                } else {
                    o.hx *= fraction;
                    o.hy *= fraction;
                }
            }
        }
        v.blocks.retain(|o| o.hp > 0 && o.z - o.hz > 2.92);
        matter::advance(v, first);
        pickups(v);
        if v.balls.is_empty() {
            v.chain = 0;
            v.lives = v.lives.saturating_sub(1);
            v.phase = if v.lives == 0 {
                Phase::Lost
            } else {
                Phase::Serve
            };
            if v.lives == 1 {
                v.wide = v.wide.max(8.);
            }
            self.serve_wait = 66;
            self.cruise = 0.;
        }
        if boss.is_finite() && v.boss_hp == 0 && v.phase != Phase::Lost {
            v.score += 500 * u32::from(v.stage);
            if v.stage == 8 {
                v.phase = Phase::Won;
            } else {
                // Le palier gagné rend un souffle. Le plafond de cinq est
                // commun avec les cœurs ramassés durant la traversée.
                v.lives = (v.lives + 1).min(5);
                v.stage += 1;
                self.checkpoint = v.score;
                self.mercy = 0;
                self.stage();
            }
        }
    }

    pub fn auto(&self) -> Input {
        let v = &self.view;
        let mut cmd = Input {
            action: v.phase == Phase::Serve,
            ..Input::default()
        };
        let speed = pace(if v.lives == 1 { 1 } else { v.stage });
        let z = v.blocks.iter().find(|o| o.kind == 3).map_or(9., |o| o.z);
        if v.phase == Phase::Serve && z < 19. {
            let flight = ((z - 1.38) / (speed + 3.8)).max(7.62 / speed);
            let (x, y) = guardian(v.t + flight, v.stage);
            cmd.x = x / (1. + 0.7 * flight);
            cmd.y = y / (1. + 0.7 * flight);
        }
        if v.phase != Phase::Play {
            return cmd;
        }
        if let Some(b) = v
            .balls
            .iter()
            .filter(|b| b.vz < 0.)
            .min_by(|a, b| (a.z / -a.vz).total_cmp(&(b.z / -b.vz)))
        {
            let t = ((b.z - R) / -b.vz).max(0.);
            let x = fold(b.x + t * b.vx, X - R);
            let y = fold(b.y + t * b.vy, Y - R);
            let flight = ((z - 1.38 - t * self.cruise) / (speed + 3.8)).clamp(7.62 / speed, 1.25);
            let (tx, ty) = guardian(v.t + t + flight, v.stage);
            cmd.x = x - ((tx - x) * v.pw / (flight * 7.)).clamp(-v.pw, v.pw);
            cmd.y = y - ((ty - y) * v.ph / (flight * 7.)).clamp(-v.ph, v.ph);
        } else if let Some(i) = v.items.iter().min_by(|a, b| a.z.total_cmp(&b.z)) {
            cmd.x = i.x;
            cmd.y = i.y;
        }
        cmd
    }
}

fn position(o: &Block, t: f32, stage: u8) -> (f32, f32) {
    match o.kind {
        2 => (libm::cosf(t * 1.72 + o.y) * 1.84, o.y),
        3 => guardian(t, stage),
        _ => (o.x, o.y),
    }
}
fn guardian(t: f32, stage: u8) -> (f32, f32) {
    let phase = t * (0.76 + 0.10 * f32::from(stage));
    let radius = 0.62 + 0.14 * f32::from(stage);
    match stage {
        2 | 6 => (radius * libm::sinf(phase), 0.74 * libm::cosf(phase)),
        3 | 7 => (radius * libm::cosf(phase), 0.8 * libm::sinf(phase * 2.)),
        4 | 8 => (radius * libm::sinf(phase), 0.86 * libm::sinf(phase * 0.5)),
        _ => (radius * libm::sinf(phase), 0.72 * libm::sinf(phase * 1.61)),
    }
}

fn pickups(v: &mut View) {
    let mut i = 0;
    while i < v.items.len() {
        v.items[i].z -= 5.6 * DT;
        let item = v.items[i];
        if item.z > 0. {
            i += 1;
            continue;
        }
        v.items.swap_remove(i);
        if (item.x - v.px).abs() > v.pw + 0.22 || (item.y - v.py).abs() > v.ph + 0.22 {
            continue;
        }
        v.score += 50;
        match item.kind {
            0 => v.wide = 10.,
            1 => {
                if let Some(&b) = v.balls.first().filter(|b| b.vz != 0.) {
                    for dx in [-3.1, 3.1] {
                        if v.balls.len() < 3 {
                            v.balls.push(Ball {
                                vx: b.vx + dx,
                                vy: b.vy - dx * 0.37,
                                ..b
                            });
                        }
                    }
                }
            }
            2 => v.fire = 8.,
            3 => v.lives = (v.lives + 1).min(5),
            _ => v.score += 150,
        }
        add(v, [item.x, item.y, 0.], 4);
    }
}

enum Collision {
    Side(usize),
    Glass,
    Miss,
    Solid(usize, V),
    None,
}

// Les rebonds sont ordonnés par instant du contact, y compris si plusieurs
// faces sont touchées dans le même pas. La profondeur n'a pas de fond.
fn fly(v: &mut View, b: &mut Ball, motion: &[V], speed: f32) -> bool {
    let mut time = 0.;
    for _ in 0..10 {
        let mut dt = DT - time;
        // Pas libre de Trip. La caméra suit les longues trajectoires, sans
        // modifier le signe de la vitesse ou créer une surface de renvoi.
        let mut path = *b;
        if path.vz > 0. {
            let k = ((path.z - 11.) / 9.6).clamp(0., 1.);
            path.vz *= (1. - k * k).max(0.06);
        }
        if dt < 1e-8 {
            break;
        }
        let mut event = Collision::None;
        for (i, (p, vel, max)) in [(b.x, b.vx, X - R), (b.y, b.vy, Y - R)]
            .into_iter()
            .enumerate()
        {
            if vel.abs() > 1e-6 {
                let t = (max.copysign(vel) - p) / vel;
                if t <= dt {
                    event = Collision::Side(i);
                    dt = t.max(0.);
                }
            }
        }
        if b.vz < 0. {
            // Le coin de la vitre n'attrape une balle décentrée que si
            // la sphère touche réellement sa surface avant de la dépasser.
            let glass = Block {
                x: v.px,
                y: v.py,
                z: 0.,
                hx: v.pw,
                hy: v.ph,
                hz: 0.,
                kind: 0,
                hp: 1,
            };
            if let Some((t, _)) = contact::impact(*b, glass, [0.; 3], time, dt) {
                event = Collision::Glass;
                dt = t;
            } else if b.z + b.vz * dt <= 0. {
                event = Collision::Miss;
                dt = (-b.z / b.vz).max(0.);
            }
        }
        for (i, &o) in v.blocks.iter().enumerate() {
            if o.hp == 0 {
                continue;
            }
            if let Some((t, n)) = contact::impact(path, o, motion[i], time, dt) {
                dt = t;
                event = Collision::Solid(i, n);
            }
        }
        b.x += b.vx * dt;
        b.y += b.vy * dt;
        b.z += path.vz * dt;
        time += dt;
        match event {
            Collision::None => break,
            Collision::Side(axis) => {
                if axis == 0 {
                    b.vx = -b.vx;
                } else {
                    b.vy = -b.vy;
                }
                add(v, spot(*b), 0);
            }
            Collision::Miss => return false,
            Collision::Glass => {
                let x = b.x - v.px;
                let y = b.y - v.py;
                b.z = b.z.max(0.);
                b.vz = speed;
                b.vx = (x / v.pw).clamp(-1., 1.) * 7.;
                b.vy = (y / v.ph).clamp(-1., 1.) * 7.;
                if v.tint != 0 {
                    v.tint = matter::aim(v.px);
                }
                v.chain += 1;
                v.score += 25;
                if v.chain.is_multiple_of(3) {
                    v.score += 150;
                    v.items.push(Item {
                        x: v.px,
                        y: v.py,
                        z: 7.,
                        kind: ((v.chain / 3 - 1) % 5) as u8,
                    });
                }
                add(v, spot(*b), 2);
            }
            Collision::Solid(i, n) => {
                let o = v.blocks[i];
                if o.kind >= 5 {
                    matter::strike(v, i, b, n, motion[i], speed);
                    continue;
                }
                let boss = o.kind == 3;
                let damage = if v.fire > 0. { 2 } else { 1 };
                let hp = o.hp.saturating_sub(damage);
                v.blocks[i].hp = hp;
                if boss {
                    v.boss_hp = hp;
                }
                v.score += match o.kind {
                    3 => 350,
                    4 => 180,
                    0 => 25,
                    _ => 75,
                };
                if o.kind == 4 || (o.kind == 1 && v.score.is_multiple_of(3)) {
                    let kind = ((v.score / 25 + u32::from(v.stage)) % 5) as u8;
                    v.items.push(Item {
                        x: o.x,
                        y: o.y,
                        z: o.z,
                        kind,
                    });
                }
                add(v, spot(*b), if boss { 3 } else { 1 });
                if boss || v.fire <= 0. {
                    contact::reflect(b, n, motion[i], speed);
                }
            }
        }
    }
    // Une boule qui a dépassé le dernier gardien sort du jeu. Jamais de
    // demi-tour sur une distance, ni de retour pendant une traversée libre.
    !v.blocks
        .iter()
        .any(|o| o.kind == 3 && o.hp > 0 && b.vz > 0. && b.z > EXIT.max(o.z + o.hz + 4.))
}

#[cfg(test)]
#[path = "game/tests.rs"]
mod tests;
