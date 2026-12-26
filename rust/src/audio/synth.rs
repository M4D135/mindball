//! Instruments de Trip : lame de verre, bois, cloche fendue, basse, batterie,
//! nappes et écho croisé. Les sons et les événements de la partition sont
//! calculés à la volée, sans échantillons enregistrés.
use super::{Frame, LOST, PLAY, WON};
use std::f32::consts::TAU;

#[derive(Default, Copy, Clone)]
pub(super) struct Cue {
    pub world: usize,
    pub drive: f32,
    pub serve: bool,
    pub end: bool,
    pub boss: bool,
}

// Une mesure de seize pas. Le bit de poids faible tombe sur le premier temps.
// Les quatre premières salles sont électroniques, les quatre suivantes en
// contretemps, les trois dernières laissent plus d'espace au bourdon.
struct Room {
    bpm: f32,
    key: i32,
    kick: u16,
    bass: u16,
    motif: u16,
    send: f32,
    swing: f32,
}
const fn room(bpm: f32, key: i32, kick: u16, bass: u16, motif: u16, send: f32, swing: f32) -> Room {
    Room {
        bpm,
        key,
        kick,
        bass,
        motif,
        send,
        swing,
    }
}
const ROOMS: [Room; 11] = [
    room(138., 0, 0x1111, 0x4444, 0x2493, 0.27, 0.00), // cristal
    room(132., -2, 0x1511, 0x4c46, 0x4989, 0.46, 0.04), // récif
    room(136., 3, 0x1111, 0x6446, 0x9295, 0.32, 0.08), // forêt
    room(144., -4, 0x5111, 0x6666, 0xa54a, 0.23, 0.01), // néon
    room(144., 0, 0x0101, 0x4449, 0x4040, 0.51, 0.12), // Negril
    room(130., -3, 0x0100, 0x4109, 0x2442, 0.57, 0.18), // montagnes
    room(152., 2, 0x4101, 0x4949, 0x4444, 0.40, 0.09), // Kingston
    room(134., -5, 0x0141, 0x1481, 0x1414, 0.63, 0.15), // cabane
    room(118., -3, 0x4949, 0x1481, 0x8108, 0.30, 0.05), // chair
    room(102., -5, 0x0141, 0x0101, 0x1001, 0.54, 0.00), // messe
    room(148., -1, 0x1911, 0x4644, 0x8528, 0.43, 0.03), // asile
];
fn hz(semi: i32) -> f32 {
    55. * 2f32.powf(semi as f32 / 12.)
}
fn root(world: usize, bar: usize) -> i32 {
    ROOMS[world].key
        + if world >= 8 {
            [0, -1, 0, 3][bar % 4]
        } else {
            [0, -4, 3, -2][bar % 4]
        }
}
fn decay(rate: f32, seconds: f32) -> f32 {
    (-1. / (rate * seconds)).exp()
}
fn soft(x: f32) -> f32 {
    x / (1. + x.abs())
}

// Résonateur amorti. La rotation en quadrature évite les erreurs de justesse
// de la récurrence scalaire pour les basses aux fréquences d'échantillonnage élevées.
#[derive(Clone, Copy, Default)]
struct Tone {
    s: f32,
    c: f32,
    a: f32,
    b: f32,
    attack: f32,
    slope: f32,
    pan: Frame,
    wait: u32,
    left: u32,
    echo: f32,
}
impl Tone {
    fn next(&mut self, dry: &mut Frame, send: &mut Frame) {
        if self.left == 0 {
            return;
        }
        if self.wait != 0 {
            self.wait -= 1;
            return;
        }
        self.left -= 1;
        let v = self.s * self.attack;
        self.attack = (self.attack + self.slope).min(1.);
        (self.s, self.c) = (
            self.s * self.a + self.c * self.b,
            self.c * self.a - self.s * self.b,
        );
        for i in 0..2 {
            let sample = v * self.pan[i];
            dry[i] += sample;
            send[i] += sample * self.echo;
        }
    }
}

pub(super) struct Mix {
    rate: f32,
    cue: Cue,
    voices: [Tone; 72],
    next: usize,
    grid: u64,
    frame: u64,
    glass_next: [u64; 4],
    glass_load: f32,
    glass_decay: f32,
    clock: f64,
    beat: f32,
    seed: u32,
    level: f32,
    kick: f32,
    pitch: f32,
    kphase: f32,
    kdec: f32,
    pdec: f32,
    bass: f32,
    bphase: f32,
    base: f32,
    bdec: f32,
    bstart: f32,
    slide: f32,
    duck: f32,
    snare: f32,
    sdec: f32,
    hat: f32,
    hdec: f32,
    noise: f32,
    tape: Vec<Frame>,
    head: usize,
    lag: f32,
    low: Frame,
    rumble: Frame,
    cut: f32,
}
impl Mix {
    pub fn new(rate: f32) -> Self {
        Self {
            rate,
            cue: Cue::default(),
            voices: [Tone::default(); 72],
            next: 0,
            grid: 0,
            frame: 0,
            glass_next: [0; 4],
            glass_load: 0.,
            glass_decay: decay(rate, 0.125),
            clock: 0.,
            beat: 60. / ROOMS[0].bpm,
            seed: 0xa5bed277,
            level: 0.,
            kick: 0.,
            pitch: 0.,
            kphase: 0.,
            kdec: decay(rate, 0.088),
            pdec: decay(rate, 0.018),
            bass: 0.,
            bphase: 0.,
            base: 55.,
            bdec: 0.,
            bstart: 0.,
            slide: 55.,
            duck: 0.,
            snare: 0.,
            sdec: decay(rate, 0.068),
            hat: 0.,
            hdec: 0.,
            noise: 0.,
            tape: vec![[0.; 2]; rate as usize],
            head: 0,
            lag: rate * 0.75 * 60. / ROOMS[0].bpm,
            low: [0.; 2],
            rumble: [0.; 2],
            cut: 1. - decay(rate, 1. / (TAU * 3300.)),
        }
    }
    pub fn update(&mut self, cue: Cue) {
        if cue.world != self.cue.world {
            self.grid = 0;
            self.glass_next = [0; 4];
            self.glass_load = 0.;
            self.clock = 0.;
            self.beat = 60. / ROOMS[cue.world].bpm;
        }
        self.cue = cue;
    }
    #[allow(clippy::too_many_arguments)] // un partiel : hauteur, niveau, panoramique et enveloppe
    fn tone(&mut self, f: f32, gain: f32, pan: f32, len: f32, attack: f32, wait: f32, echo: f32) {
        if f > 0.42 * self.rate {
            return;
        }
        let d = decay(self.rate, len / 6.91);
        let (s, c) = (TAU * f / self.rate).sin_cos();
        let pan = pan.clamp(-1., 1.);
        // En cas de rafale on remplace la résonance la moins audible.
        if self.voices[self.next].left > 0 {
            let mut quiet = f32::MAX;
            for (i, v) in self.voices.iter().enumerate() {
                if v.left == 0 {
                    self.next = i;
                    break;
                }
                let power = v.s * v.s + v.c * v.c;
                if power < quiet {
                    quiet = power;
                    self.next = i;
                }
            }
        }
        self.voices[self.next] = Tone {
            s: 0.,
            c: gain,
            a: d * c,
            b: d * s,
            attack: 0.,
            slope: 1. / (attack * self.rate),
            pan: [(0.5 - 0.5 * pan).sqrt(), (0.5 + 0.5 * pan).sqrt()],
            wait: (wait * self.rate) as u32,
            left: (len * self.rate) as u32,
            echo,
        };
        self.next = (self.next + 1) % self.voices.len();
    }
    fn chime(&mut self, f: f32, gain: f32, pan: f32, len: f32, wait: f32) {
        let ratios = match self.cue.world {
            0..=3 => [1., 2., 2.756, 5.404],
            4..=7 => [1., 2., 3., 4.2],
            _ => [1., 1.197, 1.533, 2.77],
        };
        for (i, k) in ratios.into_iter().enumerate() {
            let g = [1., 0.38, 0.21, 0.095][i];
            self.tone(
                f * k,
                gain * g,
                pan,
                len * [1., 0.62, 0.42, 0.2][i],
                0.0015,
                wait,
                0.58,
            );
        }
    }
    fn glass(&mut self, kind: u8, pan: f32, gain: f32) {
        // Les éclats simultanés d’un amas n’émettent qu’une seule réponse par
        // couleur. Une pousse et un bris restent audibles sur le même temps.
        let slot = usize::from(kind - 5);
        if self.frame < self.glass_next[slot] {
            return;
        }
        self.glass_next[slot] = self.frame + (self.rate * self.beat * 0.18) as u64;
        let g = gain / (1. + self.glass_load).sqrt();
        self.glass_load += gain * gain;

        // Le séquenceur pointe sur le pas suivant. On reprend l'accord joué et
        // la dernière note de basse, y compris ses déplacements en contretemps.
        let bar = self.grid.saturating_sub(1) as usize / 16;
        let key = root(self.cue.world, bar);
        let bass = if self.grid == 0 || self.bass < 0.015 {
            hz(key)
        } else {
            self.base
        };
        let cyan = kind == 5 || kind == 7;
        let pitch = hz(key + if cyan { 7 } else { 3 });
        let beat = self.beat;
        if kind <= 6 {
            // Le noyau grave prend de l'ampleur puis deux harmoniques s'ouvrent.
            self.tone(
                bass * 2.,
                0.22 * g,
                pan * 0.55,
                beat * 0.98,
                0.008,
                0.,
                0.15,
            );
            self.tone(pitch * 4., 0.18 * g, pan, beat * 1.35, 0.024, 0., 0.38);
            self.tone(
                pitch * 6.,
                0.14 * g,
                pan * 0.65,
                beat * 0.95,
                0.016,
                beat / 12.,
                0.48,
            );
            self.tone(
                pitch * 8.,
                0.115 * g,
                pan * 0.4,
                beat * 0.92,
                0.012,
                beat / 6.,
                0.46,
            );
        } else {
            // Attaque brève sur la basse, puis quatre éclats désaccordés qui
            // s'écartent du point d'impact en descendant dans l'aigu.
            self.tone(
                bass * 3.,
                0.235 * g,
                pan * 0.65,
                beat * 0.44,
                0.001,
                0.,
                0.1,
            );
            self.tone(pitch * 8., 0.18 * g, pan, beat * 1.5, 0.001, 0., 0.38);
            for (i, ratio) in [32.13, 23.93, 16.08, 11.98].into_iter().enumerate() {
                let x = pan * 0.70 + [0.19, -0.23, 0.45, -0.51][i];
                self.tone(
                    pitch * ratio,
                    g * (0.092 - i as f32 * 0.009),
                    x,
                    beat * (0.27 + i as f32 * 0.17),
                    0.0008,
                    beat * [0., 0.015, 0.064, 0.139][i],
                    0.54,
                );
            }
        }
    }

    pub fn impact(&mut self, kind: u8, height: i32, pan: f32, gain: f32) {
        let key = ROOMS[self.cue.world].key;
        let f = hz(key + [0, 3, 5, 7, 10][height as usize % 5]);
        match kind {
            0 => self.chime(f * 4., 0.085 * gain, pan, 0.14, 0.),
            1 => self.chime(f * 3., 0.22 * gain, pan, 0.24, 0.),
            2 => {
                self.chime(f * 6., 0.235 * gain, pan, 0.33, 0.);
                self.tone(f * 2., 0.20 * gain, pan, 0.18, 0.001, 0., 0.12);
            }
            3 => {
                self.chime(f * 1.5, 0.27 * gain, pan, 0.48, 0.);
                self.snare = 0.16;
            }
            5..=8 => self.glass(kind, pan, gain),
            4 | WON => {
                for (i, n) in [0, 7, 12, 15, 19]
                    .into_iter()
                    .take(if kind == 4 { 3 } else { 5 })
                    .enumerate()
                {
                    self.chime(hz(key + n) * 6., 0.16, pan * 0.7, 0.7, i as f32 * 0.067);
                }
            }
            9 | LOST => {
                for i in 0..3 {
                    self.chime(hz(key + 12 - i * 5), 0.255, pan, 0.85, i as f32 * 0.10);
                }
            }
            PLAY => self.chime(f * 5., 0.20, pan, 0.30, 0.),
            _ => {}
        }
    }
    fn tick(&mut self) {
        let w = self.cue.world;
        let r = &ROOMS[w];
        let s = (self.grid % 16) as usize;
        let bar = (self.grid / 16) as usize;
        let bit = 1 << s;
        let dub = (4..8).contains(&w);
        let dark = w >= 8;
        let drive = self.cue.drive;
        let root = root(w, bar);
        let pan = if (s + bar).is_multiple_of(2) {
            0.77
        } else {
            -0.77
        };
        let beat = self.beat;
        self.clock += f64::from(
            self.rate
                * beat
                * 0.25
                * if s.is_multiple_of(2) {
                    1. + r.swing
                } else {
                    1. - r.swing
                },
        );
        self.grid += 1;
        if s == 0 {
            for (i, n) in [0, 7, 14].into_iter().enumerate() {
                let p = [-0.76, 0.68, 0.19][i];
                let f = hz(root + n) * if dark { 1.5 } else { 3. };
                self.tone(f, 0.062, p, beat * 8., 0.34, 0., 0.45);
                self.tone(f * 1.004, 0.049, -p, beat * 7., 0.22, 0., 0.34);
            }
        }
        if self.cue.end {
            return;
        }
        if bit & r.kick != 0 || self.cue.boss && s == 14 {
            self.kick = 0.64;
            self.pitch = 138.;
            self.kphase = 0.;
        }
        if bit & r.bass != 0 {
            let n = if s >= 12 && bar % 2 == 1 {
                7
            } else if (6..10).contains(&s) && dub {
                5
            } else {
                0
            };
            self.base = hz(root + n);
            self.bass = if dub { 0.48 } else { 0.41 };
            self.bdec = decay(self.rate, beat * if dub { 0.85 } else { 0.44 });
        }
        if self.cue.serve {
            return;
        }
        if (dub || dark) && s == 8 || !dub && !dark && (s == 4 || s == 12) {
            self.snare = if dub { 0.125 } else { 0.19 };
            self.tone(
                if dub { 382. } else { 183. },
                0.22,
                0.12,
                0.21,
                0.001,
                0.,
                0.44,
            );
            self.tone(628., 0.082, -0.26, 0.13, 0.002, 0.013, 0.58);
        }
        if s.is_multiple_of(2) || drive > 0.43 && s % 4 == 3 {
            let open = s % 4 == 2;
            self.hat = if open { 0.09 } else { 0.039 };
            self.hdec = decay(self.rate, if open { 0.036 } else { 0.011 });
        }
        // Une réponse supplémentaire par lieu, qui revient sur un cycle
        // décalé des accords. La huitième mesure laisse les échos s'éteindre.
        if bar % 8 != 7 {
            let f = hz(root);
            match (w, s) {
                (0, 10) if bar % 2 == 1 => self.chime(f * 12., 0.07, -pan, 1.05, 0.),
                (1, 6 | 14) => self.tone(f * 6.01, 0.09, pan, 1.34, 0.073, 0., 0.85),
                (2, 3 | 9 | 13) => self.tone(f * 3., 0.14, pan, 0.18, 0.002, 0., 0.37),
                (3, 7 | 15) => {
                    for k in 0..3 {
                        self.tone(f * 8., 0.1, -pan, 0.076, 0.002, k as f32 * beat / 12., 0.17);
                    }
                }
                (4, 12) => self.tone(f * 6., 0.115, -0.5, 0.81, 0.056, 0., 0.66),
                (5, 2) => self.chime(f * 5., 0.105, pan, 1.98, beat * 0.25),
                (6, 3 | 11 | 13) => self.tone(795., 0.094, -pan, 0.073, 0.001, 0., 0.83),
                (7, 11) => self.tone(f * 7.98, 0.12, pan, 1.8, 0.101, 0., 0.93),
                (8, 1 | 7) => self.tone(f * 1.05, 0.23, 0., 0.53, 0.013, 0., 0.27),
                (9, 0) => self.chime(f, 0.19, pan, 4.6, 0.),
                (10, 6 | 11) => self.tone(f * 6.44, 0.108, -pan, 0.96, 0.024, 0., 0.69),
                _ => {}
            }
        }
        if bit & r.motif != 0 && bar % 8 != 7 {
            let note = [0, 7, 12, 5, 10, 3, 14, 7][(s * 3 + bar * 5 + w) % 8];
            let f = hz(root + note) * if dark { 2. } else { 4. };
            if dub {
                for n in [0, 3, 7] {
                    let a = hz(root + n) * 4.;
                    self.tone(a, 0.114, pan, 0.34, 0.002, 0., 0.87);
                    self.tone(a * 2., 0.052, -pan, 0.21, 0.003, 0.006, 0.75);
                }
            } else {
                self.chime(
                    f,
                    0.115 + 0.05 * drive,
                    pan,
                    if dark { 1.2 } else { 0.58 },
                    0.,
                );
            }
            if drive > 0.48 {
                self.chime(2. * f, 0.046, -pan, 0.39, beat * 0.25);
            }
        }
    }
    pub fn sample(&mut self) -> Frame {
        if self.clock <= 0. {
            self.tick();
        }
        self.clock -= 1.;
        self.frame += 1;
        if self.glass_load > 0.0001 {
            self.glass_load *= self.glass_decay;
        }
        let r = &ROOMS[self.cue.world];
        // Chute rapide de la hauteur du pied, puis dégagement progressif de
        // la basse. Sa deuxième harmonique reste audible sur petit haut-parleur.
        self.kphase += (49. + self.pitch) * TAU / self.rate;
        self.pitch *= self.pdec;
        self.kick *= self.kdec;
        // Changement de note continu : la phase ne repart jamais à zéro.
        self.slide += (self.base - self.slide) * 160. / self.rate;
        self.bphase += self.slide * TAU / self.rate;
        if self.bphase >= TAU {
            self.bphase -= TAU;
        }
        self.duck += (self.kick - self.duck) * 560. / self.rate;
        self.bass *= self.bdec;
        self.bstart += (self.bass - self.bstart) * 470. / self.rate;
        let bass = self.bstart
            * (1. - self.duck * 1.35)
            * (self.bphase.sin()
                + 0.24 * (self.bphase * 2.).sin()
                + 0.11 * (self.bphase * 3.).sin());
        let low = self.kick * self.kphase.sin() + bass;
        self.seed ^= self.seed << 13;
        self.seed ^= self.seed >> 17;
        self.seed ^= self.seed << 5;
        let noise = (self.seed as i32) as f32 / 2147483648.;
        self.noise += 0.41 * (noise - self.noise);
        let top = (noise - self.noise) * self.hat;
        let crack = self.snare * self.noise;
        self.hat *= self.hdec;
        self.snare *= self.sdec;
        let mut dry = [low + top + crack, low + 0.66 * top + crack];
        let mut send = [0.35 * crack + 0.20 * top, 0.14 * crack + 0.07 * top];
        for v in &mut self.voices {
            v.next(&mut dry, &mut send);
        }
        let target = if self.cue.end {
            0.63
        } else if self.cue.serve {
            0.70
        } else {
            1.0
        };
        self.level += (target - self.level) * 24. / self.rate;
        self.lag += (self.rate * self.beat * 0.75 - self.lag) * 6. / self.rate;
        let size = self.tape.len();
        let pos = (self.head + size - self.lag as usize) % size;
        let frac = self.lag.fract();
        // Deux réflexions latérales courtes, distinctes du retour à la croche pointée.
        let early = self.tape[(self.head + size - (self.rate * 0.023) as usize) % size][1]
            - self.tape[(self.head + size - (self.rate * 0.037) as usize) % size][0];
        let width = (dry[0] - dry[1]) * 0.33 + early * 0.34;
        dry[0] += width;
        dry[1] -= width;
        for i in 0..2 {
            let echo = self.tape[pos][1 - i] * (1. - frac)
                + self.tape[(pos + size - 1) % size][1 - i] * frac;
            self.low[i] += self.cut * (echo - self.low[i]);
            self.rumble[i] += (self.low[i] - self.rumble[i]) * (TAU * 95. / self.rate);
            let band = self.low[i] - self.rumble[i];
            self.tape[self.head][i] = send[i] + soft(band * r.send);
            dry[i] = soft((dry[i] + 0.72 * band) * self.level * 1.35) * 0.97;
        }
        self.head = (self.head + 1) % size;
        dry
    }
}
