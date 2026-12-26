use super::*;
use crate::model::Impact;

#[test]
fn chambres_stereo_et_cretes() {
    let mut fingerprints = Vec::new();
    for world in 0..11 {
        let rate = if world % 2 == 0 { 48000 } else { 44100 };
        let mut engine = Mix::new(rate as f32);
        engine.update(Cue {
            world,
            drive: 0.72,
            ..Cue::default()
        });
        let mut peak = 0f32;
        let mut square = 0f64;
        let mut side = 0f64;
        let mut hash = 0u32;
        let mut prev = 0f32;
        let mut jump = 0f32;
        for _ in 0..rate * 4 {
            let [l, r] = engine.sample();
            assert!(l.is_finite() && r.is_finite());
            peak = peak.max(l.abs()).max(r.abs());
            jump = jump.max((l - prev).abs());
            prev = l;
            square += f64::from(l * l + r * r);
            side += f64::from((l - r) * (l - r));
            hash = hash.rotate_left(5) ^ l.to_bits();
        }
        let rms = (square / (rate * 8) as f64).sqrt();
        let stereo = (side / square).sqrt();
        println!(
            "{} à {} Hz : crête {:.3}, RMS {:.3}, stéréo {:.3}, saut {:.3}",
            world, rate, peak, rms, stereo, jump
        );
        assert!(peak < 0.98 && peak > 0.22);
        assert!((0.05..0.40).contains(&rms));
        assert!(stereo > 0.03);
        assert!(!fingerprints.contains(&hash));
        fingerprints.push(hash);
    }
}
#[test]
fn effets_localises_et_changement_de_piece() {
    let mut engine = Mix::new(48000.);
    engine.update(Cue {
        world: 4,
        ..Cue::default()
    });
    // Le même impact atteint plus fortement l'oreille qui lui fait face.
    let mut opposite = Mix::new(48000.);
    opposite.update(Cue {
        world: 4,
        ..Cue::default()
    });
    engine.impact(2, 7, -0.95, 1.);
    opposite.impact(2, 7, 0.95, 1.);
    let mut pan = 0.;
    for _ in 0..12000 {
        let [l, r] = engine.sample();
        let [l2, r2] = opposite.sample();
        pan += l * l + r2 * r2 - r * r - l2 * l2;
    }
    assert!(pan > 2.);
    for world in 0..11 {
        engine.update(Cue {
            world,
            drive: 1.,
            boss: true,
            ..Cue::default()
        });
        for kind in (0..=9).chain([PLAY, WON, LOST, SERVE]) {
            engine.impact(kind, 11, 0.5, 1.);
        }
        for _ in 0..32000 {
            let frame = engine.sample();
            assert!(frame.into_iter().all(|s| s.is_finite() && s.abs() <= 0.97));
        }
    }
}
#[test]
fn silence_conversion_et_basse() {
    let bus = Arc::new(Bus::new());
    let out = Output {
        bus: bus.clone(),
        pcm: Queue::new(4096),
        quantum: 0.into(),
    };
    let mut output = DeviceMix::new(48000.);
    let mut dst = [1f32; 1024];
    output.copy(&mut dst, 2, &out);
    assert!(dst.iter().all(|&s| s == 0.));
    bus.control.store(0, Release);
    for _ in 0..4096 {
        out.pcm.push(0.65f32.to_bits(), 0.55f32.to_bits());
    }
    output.copy(&mut dst, 2, &out);
    assert!((0.7..=1.).contains(&f32::from_bits(bus.bass.load(Acquire))));
    assert!(dst[1023] < dst[1022]);
    bus.control.store(PAUSE, Release);
    output.copy(&mut dst, 2, &out);
    assert_eq!(dst[1023], 0.);
    let n = out.pcm.len();
    let mut samples = [0u16; 512];
    output.copy(&mut samples, 1, &out);
    assert_eq!(n, out.pcm.len());
    assert!(samples.iter().all(|&v| v == 32768));
    bus.control.store(MUTE, Release);
    output.copy(&mut samples, 4, &out);
    assert_eq!(n - 128, out.pcm.len());
    assert!(samples.iter().all(|&v| v == 32768));
    assert_eq!(bus.bass.load(Acquire), 0);
}
#[test]
fn un_son_par_impact_et_pas_de_retard_a_la_reprise() {
    let mut view = View {
        t: 0.,
        travel: 0.,
        stage: 1,
        world: 0,
        phase: Phase::Play,
        score: 0,
        lives: 3,
        chain: 0,
        boss_hp: 2,
        tint: 0,
        px: 0.,
        py: 0.,
        pw: 1.,
        ph: 1.,
        balls: vec![],
        blocks: vec![],
        items: vec![],
        hits: vec![],
        fire: 0.,
        wide: 0.,
        comfort: false,
        bass: 0.,
    };
    let audio = Audio {
        bus: Arc::new(Bus::new()),
        last: Cell::new(None),
    };
    let bus = &audio.bus;
    for start in [0., 512., 4096.] {
        view.t = start;
        view.hits.clear();
        audio.sync(&view, false, false);
        view.t += 1. / 120.;
        view.hits.push(Impact {
            x: 1.,
            y: 0.,
            z: 2.,
            age: 0.,
            kind: 2,
        });
        audio.sync(&view, false, false);
        assert!(bus.hits.pop().is_some());
        view.t += 1. / 120.;
        view.hits[0].age += 1. / 120.;
        audio.sync(&view, false, false);
        assert_eq!(bus.hits.pop(), None);
        view.t += 1. / 120.;
        view.hits[0].age = 0.;
        audio.sync(&view, true, false);
        audio.sync(&view, false, false);
        assert_eq!(bus.hits.pop(), None);
    }
}
#[test]
fn debit_irregulier_et_rebouclage() {
    let queue = Queue::new(4);
    for lap in 0..1024 {
        for i in 0..6 {
            queue.push(lap, i);
        }
        assert_eq!(queue.len(), 4);
        for i in 0..4 {
            assert_eq!(queue.pop(), Some((lap, i)));
        }
        assert!(queue.pop().is_none());
    }
}

#[test]
fn silence_si_la_sortie_devient_indisponible() {
    let out = Output {
        bus: Arc::new(Bus::new()),
        pcm: Queue::new(128),
        quantum: 0.into(),
    };
    let mut device = DeviceMix::new(48000.);
    out.bus.control.store(0, Release);
    let mut buffer = [i16::MAX; 4096];
    device.copy(&mut buffer, 2, &out);
    assert!(buffer.iter().all(|&s| s == 0));
    assert_eq!(out.bus.bass.load(Acquire), 0);
}

#[test]
fn quatre_reponses_de_verre_et_un_seul_depart_par_amas() {
    let mut signatures = Vec::new();
    for kind in 5..=9 {
        let mut single = Mix::new(48000.);
        let mut cluster = Mix::new(48000.);
        let mut reference = Mix::new(48000.);
        let mut energy = 0.;
        let mut hash = 0u32;
        for i in 0..18000 {
            if i == 5000 {
                single.impact(kind, 7, -0.6, 1.);
                let n = if kind == 9 { 1 } else { 64 };
                for _ in 0..n {
                    cluster.impact(kind, 7, -0.6, 1.);
                }
            }
            let frame = single.sample();
            assert_eq!(frame, cluster.sample());
            let clean = reference.sample();
            let diff = frame[0] - clean[0];
            energy += diff * diff;
            hash = hash.rotate_left(5) ^ diff.to_bits();
        }
        assert!(energy > 2., "effet {kind} trop faible");
        assert!(!signatures.contains(&hash));
        signatures.push(hash);
    }
}

#[test]
fn rafales_de_verre_sans_ecretage() {
    let mut mix = Mix::new(48000.);
    let mut peak = 0f32;
    let mut power = 0f64;
    let mut count = 0;
    for world in 0..11 {
        mix.update(Cue {
            world,
            drive: 1.,
            boss: true,
            ..Cue::default()
        });
        for frame in 0..48000 {
            if frame % 400 == 0 {
                for kind in 5..=8 {
                    mix.impact(kind, 9, 0.9, 1.);
                }
            }
            for sample in mix.sample() {
                assert!(sample.is_finite());
                peak = peak.max(sample.abs());
                power += f64::from(sample * sample);
                count += 1;
            }
        }
    }
    let rms = (power / f64::from(count)).sqrt();
    println!("Rafales de matière, crête {peak:.3}, RMS {rms:.3}");
    assert!(peak < 0.86);
    assert!((0.05..0.35).contains(&rms));
}
