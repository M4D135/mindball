//! Synthèse de Trip. Le jeu transmet uniquement des valeurs et les impacts
//! nouveaux. Le fil de production rend la musique à la fréquence du périphérique.
//! Le rappel de sortie ne fait ni synthèse, ni allocation, ni attente.
#[path = "audio/synth.rs"]
mod synth;
use crate::model::{Phase, View, X, Y};
use cpal::{
    FromSample, SampleFormat, SizedSample, StreamConfig,
    traits::{DeviceTrait, HostTrait, StreamTrait},
};
use std::{
    cell::Cell,
    sync::{
        Arc,
        atomic::{AtomicBool, AtomicU32, AtomicU64, AtomicUsize, Ordering::*},
    },
    thread,
    time::Duration,
};
use synth::{Cue, Mix};

type Frame = [f32; 2];

// Files à un producteur et un lecteur. Le producteur publie chaque paire en
// une écriture et ne revient pas sur les données qui restent à lire.
struct Queue {
    data: Box<[AtomicU64]>,
    head: AtomicUsize,
    tail: AtomicUsize,
}
impl Queue {
    fn new(n: usize) -> Self {
        Self {
            data: (0..n).map(|_| AtomicU64::new(0)).collect(),
            head: 0.into(),
            tail: 0.into(),
        }
    }
    fn len(&self) -> usize {
        self.head
            .load(Acquire)
            .wrapping_sub(self.tail.load(Acquire))
    }
    fn push(&self, a: u32, b: u32) {
        let w = self.head.load(Relaxed);
        if w.wrapping_sub(self.tail.load(Acquire)) >= self.data.len() {
            return;
        }
        self.data[w % self.data.len()].store((u64::from(a) << 32) | u64::from(b), Relaxed);
        self.head.store(w.wrapping_add(1), Release);
    }
    fn pop(&self) -> Option<(u32, u32)> {
        let r = self.tail.load(Relaxed);
        if r == self.head.load(Acquire) {
            return None;
        }
        let v = self.data[r % self.data.len()].load(Relaxed);
        self.tail.store(r.wrapping_add(1), Release);
        Some(((v >> 32) as u32, v as u32))
    }
}
// Réserver le haut de l’octet aux changements de phase. Les codes 0 à 9
// viennent directement de la simulation, y compris les quatre effets de verre.
const PLAY: u8 = 0xf0;
const WON: u8 = 0xf1;
const LOST: u8 = 0xf2;
const SERVE: u8 = 0xf3;
const PAUSE: u32 = 1 << 16;
const MUTE: u32 = 1 << 17;
struct Bus {
    control: AtomicU32,
    bass: AtomicU32,
    done: AtomicBool,
    hits: Queue,
}
impl Bus {
    fn new() -> Self {
        Self {
            control: PAUSE.into(),
            bass: 0.into(),
            done: false.into(),
            hits: Queue::new(64),
        }
    }
}
pub struct Audio {
    bus: Arc<Bus>,
    last: Cell<Option<(f32, Phase)>>,
}
impl Audio {
    pub fn open() -> Self {
        let bus = Arc::new(Bus::new());
        let job = bus.clone();
        // L'ouverture peut dépendre d'un pilote indisponible. Elle ne bloque
        // donc ni la création ni la fermeture de la fenêtre.
        if thread::Builder::new()
            .name("Trip audio".into())
            .spawn(move || {
                let _ = run(&job);
                job.done.store(true, Release);
                job.bass.store(0, Relaxed);
            })
            .is_err()
        {
            bus.done.store(true, Release);
        }
        Self {
            bus,
            last: Cell::new(None),
        }
    }
    pub fn listen(&self, world: u8, muted: bool) {
        let flags = u32::from(world.min(10)) | (84 << 4) | if muted { MUTE } else { 0 };
        self.bus.control.store(flags, Release);
        self.last.set(None);
    }
    pub fn sync(&self, v: &View, pause: bool, mute: bool) -> f32 {
        let prev = self.last.replace(Some((v.t, v.phase)));
        if self.bus.done.load(Acquire) {
            return 0.;
        }
        let boss = v.boss_hp > 0 && v.blocks.iter().any(|b| b.kind == 3 && b.z < 18.);
        let energy = (v.chain.min(18) * 6
            + u32::from(v.stage) * 6
            + u32::from(boss) * 84
            + u32::from(v.fire > 0.) * 20)
            .min(255);
        let control = u32::from(v.world.min(10))
            | (energy << 4)
            | (u32::from(v.phase == Phase::Serve) << 12)
            | (u32::from(v.phase == Phase::Won || v.phase == Phase::Lost) << 13)
            | (u32::from(boss) << 14)
            | if pause { PAUSE } else { 0 }
            | if mute { MUTE } else { 0 };
        self.bus.control.store(control, Release);
        if pause || mute {
            return 0.;
        }
        if let Some((time, phase)) = prev {
            // Les impacts restent visibles plusieurs images. Leur âge et le
            // temps de simulation avancent ensemble, même à fréquence variable.
            // À 120 Hz, une marge d’un demi-pas absorbe les arrondis de
            // l’horloge f32 après plusieurs milliers de secondes.
            let dt = v.t - time - 0.5 / 120.;
            if dt > 0. {
                for h in v
                    .hits
                    .iter()
                    .rev()
                    .filter(|h| h.age >= 0. && h.age < dt.min(0.15) && h.x.is_finite())
                    .take(8)
                {
                    let y = ((h.y / Y + 1.) * 7.).clamp(0., 14.) as u32;
                    let level = (255. / (1. + 0.035 * h.z.max(0.))) as u32;
                    self.bus.hits.push(
                        u32::from(h.kind) | (y << 8) | (level << 16),
                        (h.x / X).clamp(-1., 1.).to_bits(),
                    );
                }
            }
            if phase != v.phase {
                let kind = match v.phase {
                    Phase::Play => PLAY,
                    Phase::Won => WON,
                    Phase::Lost => LOST,
                    Phase::Serve => SERVE,
                };
                self.bus
                    .hits
                    .push(u32::from(kind) | (7 << 8) | (255 << 16), 0);
            }
        }
        f32::from_bits(self.bus.bass.load(Relaxed))
    }
}
impl Drop for Audio {
    fn drop(&mut self) {
        self.bus.done.store(true, Release);
    }
}

struct Output {
    bus: Arc<Bus>,
    pcm: Queue,
    quantum: AtomicUsize,
}
struct DeviceMix {
    level: f32,
    low: f32,
    peak: f32,
    step: f32,
    cut: f32,
    decay: f32,
}
impl DeviceMix {
    fn new(rate: f32) -> Self {
        Self {
            level: 0.,
            low: 0.,
            peak: 0.,
            step: 1. / (rate * 0.008),
            cut: 1. - (-std::f32::consts::TAU * 143. / rate).exp(),
            decay: (-1. / (rate * 0.097)).exp(),
        }
    }
    fn copy<T: SizedSample + FromSample<f32>>(
        &mut self,
        dst: &mut [T],
        channels: usize,
        out: &Output,
    ) {
        let flags = out.bus.control.load(Acquire);
        let pause = flags & PAUSE != 0;
        let silent = pause || flags & MUTE != 0;
        out.quantum.store(dst.len() / channels, Relaxed);
        for frame in dst.chunks_exact_mut(channels) {
            self.level = (self.level + if silent { -self.step } else { self.step }).clamp(0., 1.);
            let [l, r] = if pause && self.level == 0. {
                [0.; 2]
            } else {
                out.pcm.pop().map_or([0.; 2], |(a, b)| {
                    [
                        f32::from_bits(a) * self.level,
                        f32::from_bits(b) * self.level,
                    ]
                })
            };
            let mid = (l + r) * 0.5;
            self.low += self.cut * (mid - self.low);
            self.peak = (self.peak * self.decay).max(self.low.abs());
            if channels == 1 {
                frame[0] = T::from_sample(mid);
            } else {
                frame[0] = T::from_sample(l);
                frame[1] = T::from_sample(r);
                frame[2..].fill(T::from_sample(0.));
            }
        }
        let bass = if silent {
            0.
        } else {
            (self.peak * 1.7).min(1.)
        };
        out.bus.bass.store(bass.to_bits(), Relaxed);
    }
}

fn play<T: SizedSample + FromSample<f32>>(
    dev: &cpal::Device,
    config: &StreamConfig,
    out: &Arc<Output>,
) -> Option<cpal::Stream> {
    let channels = usize::from(config.channels);
    let mut device = DeviceMix::new(config.sample_rate.0 as f32);
    let pcm = out.clone();
    let bus = out.bus.clone();
    let stream = dev
        .build_output_stream(
            config,
            move |dst: &mut [T], _| device.copy(dst, channels, &pcm),
            move |_| bus.done.store(true, Release),
            None,
        )
        .ok()?;
    stream.play().ok()?;
    Some(stream)
}
fn run(bus: &Arc<Bus>) -> Option<()> {
    let dev = cpal::default_host().default_output_device()?;
    let format = dev.default_output_config().ok()?;
    let config = format.config();
    let rate = config.sample_rate.0;
    if config.channels == 0 || !(8000..=384000).contains(&rate) {
        return None;
    }
    let out = Arc::new(Output {
        bus: bus.clone(),
        pcm: Queue::new(32768),
        quantum: 0.into(),
    });
    let mut mix = Mix::new(rate as f32);
    if bus.done.load(Acquire) {
        return None;
    }
    let _stream = match format.sample_format() {
        SampleFormat::F32 => play::<f32>,
        SampleFormat::F64 => play::<f64>,
        SampleFormat::I16 => play::<i16>,
        SampleFormat::U16 => play::<u16>,
        SampleFormat::I32 => play::<i32>,
        SampleFormat::U32 => play::<u32>,
        SampleFormat::I24 => play::<cpal::I24>,
        _ => return None,
    }(&dev, &config, &out)?;
    while !bus.done.load(Acquire) {
        let ctl = bus.control.load(Acquire);
        // Marge d'un bloc de sortie et d'un réveil tardif du fil, notamment
        // sur les PC dont la granularité de sommeil avoisine 16 ms.
        let margin = rate as usize / if cfg!(windows) { 48 } else { 100 };
        let target = (out.quantum.load(Relaxed) + margin).min(out.pcm.data.len());
        let count = target.saturating_sub(out.pcm.len()).min(512);
        if count == 0 || ctl & PAUSE != 0 {
            thread::sleep(Duration::from_millis(2));
            continue;
        }
        mix.update(Cue {
            world: (ctl & 15) as usize,
            drive: ((ctl >> 4) & 255) as f32 / 255.,
            serve: ctl & (1 << 12) != 0,
            end: ctl & (1 << 13) != 0,
            boss: ctl & (1 << 14) != 0,
        });
        while let Some((a, b)) = bus.hits.pop() {
            mix.impact(
                a as u8,
                ((a >> 8) & 255) as i32,
                f32::from_bits(b),
                (a >> 16) as f32 / 255.,
            );
        }
        for _ in 0..count {
            let [l, r] = mix.sample();
            out.pcm.push(l.to_bits(), r.to_bits());
        }
    }
    Some(())
}

#[cfg(test)]
#[path = "audio/tests.rs"]
mod tests;
