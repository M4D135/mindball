//! Horloge musicale de Voyage C1. Les changements de morceau sont calés
//! sur la mesure jouée. Les gestes sont consommés à la double croche.
use super::mirage::{Stereo, interpoler};

#[repr(C)]
#[derive(Default, Copy, Clone, Debug, PartialEq)]
pub struct Plan {
    pub depart: i32,
    pub arrivee: i32,
    pub pont: bool,
}
#[repr(C)]
#[derive(Default)]
pub struct Transport {
    courant: i32,
    cible: i32,
    pont: bool,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_mesure(t: &mut Transport, demande: i32) -> Plan {
    if t.pont {
        t.courant = t.cible;
    }
    t.pont = demande != t.courant;
    if t.pont {
        t.cible = demande;
    }
    Plan {
        depart: t.courant,
        arrivee: demande,
        pont: t.pont,
    }
}
#[repr(C)]
#[derive(Default, Copy, Clone)]
pub struct Capteurs {
    pub vitesse: f32,
    pub actif: bool,
    pub initial: bool,
    pub poussee: bool,
    pub rebond: bool,
    pub impact: bool,
    pub capsule: bool,
    pub franchi: bool,
    pub ouvert: bool,
    pub boss: bool,
    pub noyaux: i32,
}
#[repr(C)]
#[derive(Default)]
pub struct Ecoute {
    roulant: bool,
    pub poussee: bool,
    ouvert: bool,
    boss: bool,
    noyaux: i32,
    cool: i32,
}
#[repr(C)]
#[derive(Default)]
pub struct Lecture {
    pub gestes: u32,
    pub elan: f32,
    pub surcouche: i32,
}

#[unsafe(no_mangle)]
pub extern "C" fn ricochey_ecoute(e: &mut Ecoute, c: Capteurs) -> Lecture {
    if !c.actif || c.initial {
        *e = Ecoute::default();
    }
    if !c.actif {
        return Lecture::default();
    }
    let roule = c.vitesse > if e.roulant { 200. } else { 290. };
    let rapide = c.poussee && c.vitesse > if e.poussee { 480. } else { 610. };
    let mut gestes = 0;
    if roule && !e.roulant || rapide && !e.poussee {
        gestes |= 1 << 2;
    }
    if e.cool > 0 {
        e.cool -= 1;
    }
    if e.cool == 0 && (c.rebond || c.impact) {
        gestes |= if c.impact { 1 << 3 } else { 1 << 1 };
        e.cool = if c.impact { 10 } else { 17 };
    }
    for (flag, action) in [
        (c.capsule, 4),
        (c.franchi, 5),
        (c.boss && !e.boss, 6),
        (c.boss && c.noyaux > e.noyaux, 7),
        (c.ouvert && !e.ouvert, 8),
    ] {
        if flag {
            gestes |= 1 << action;
        }
    }
    e.roulant = roule;
    e.poussee = rapide;
    e.ouvert = c.ouvert;
    e.boss = c.boss;
    e.noyaux = if c.boss { c.noyaux } else { 0 };
    Lecture {
        gestes,
        elan: ((c.vitesse - 160.) / 1080.).clamp(0., 1.),
        surcouche: if !c.boss {
            0
        } else if c.ouvert {
            15
        } else {
            14
        },
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_choisir(masque: u32) -> i32 {
    (1..=8).rev().find(|k| masque & (1 << k) != 0).unwrap_or(0)
}

#[repr(C)]
#[derive(Default, Debug, PartialEq, Clone, Copy)]
pub struct Grille {
    pub index: i32,
    pub local: i32,
    pub longueur: i32,
}
fn case_rythmique(index: i32, total: i32, divisions: i64) -> Grille {
    let (i, t) = (i64::from(index), i64::from(total));
    if t < divisions || i < 0 || i >= t {
        return Grille::default();
    }
    let slot = divisions * i / t;
    let debut = |n: i64| (n * t + divisions - 1) / divisions;
    Grille {
        index: slot as i32,
        local: (i - debut(slot)) as i32,
        longueur: (debut(slot + 1) - debut(slot)) as i32,
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_subdivision(index: i32, total: i32) -> Grille {
    case_rythmique(index, total, 16)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_intention(
    cibles: i32,
    etape: i32,
    arrivee: bool,
    inverse: bool,
    polarite: i32,
) -> i32 {
    if arrivee {
        return 8;
    }
    if cibles < 0 {
        return 0;
    }
    match etape {
        6.. => 13,
        5 => 12,
        3..=4 => {
            if polarite < 0 {
                10
            } else if polarite > 0 {
                11
            } else {
                9
            }
        }
        2 => {
            if inverse {
                7
            } else {
                6
            }
        }
        1 => 5,
        _ => match cibles {
            6.. => 4,
            4.. => 3,
            2.. => 2,
            _ => 1,
        },
    }
}
#[repr(C)]
#[derive(Default)]
pub struct Transmission {
    jouee: bool,
    fin: i64,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_relais(
    t: &mut Transmission,
    actif: bool,
    atelier: i32,
    entre: bool,
    evt: bool,
    tick: i64,
) -> i32 {
    if !actif || atelier != 3 || entre {
        *t = Transmission::default();
    }
    if !actif || atelier != 3 {
        return 0;
    }
    if evt && !t.jouee {
        t.jouee = true;
        t.fin = tick.saturating_add(570);
    }
    if t.jouee && tick < t.fin { 22 } else { 0 }
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_lisse(a: f32) -> f32 {
    let a = a.clamp(0., 1.);
    a * a * (3. - 2. * a)
}
use ricochey_lisse as lisse;
#[repr(C)]
#[derive(Default)]
pub struct Basses {
    grave: f32,
    sub: f32,
    enveloppe: f32,
    fond: f32,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_basses(e: &mut Basses, m: f32) -> f32 {
    e.grave += (m - e.grave) * 0.016;
    e.sub += (e.grave - e.sub) * 0.016;
    let a = e.sub.abs();
    e.enveloppe += (a - e.enveloppe) * if a > e.enveloppe { 0.0028 } else { 0.00019 };
    e.fond += (e.enveloppe - e.fond) * 0.000025;
    lisse((e.enveloppe - e.fond * 0.70 - 0.004) * 6.)
}

const PARTITIONS: [(f32, [i8; 8]); 23] = [
    (0., [-1; 8]),                           // Silence
    (0.036, [0, -1, -1, 2, -1, -1, 1, -1]),  // Approche
    (0.064, [0, -1, 2, 1, 0, 2, -1, 3]),     // Travail
    (0.084, [0, 2, 1, 3, 2, 0, 3, 1]),       // Pression
    (0.09, [0, 1, 2, 1, 2, 3, 2, 3]),        // Passage
    (0.061, [3, -1, 2, -1, 1, 2, -1, 0]),    // Resonance
    (0.055, [0, 0, -1, 2, 0, -1, 1, 0]),     // Essaim
    (0.091, [3, 2, 1, 0, 3, 3, 1, 2]),       // Inversion
    (0.080, [0, 1, 2, 3, 2, -1, 0, -1]),     // Arrivee
    (0.029, [0, -1, -1, -1, 2, -1, -1, -1]), // Observatoire
    (0.040, [0, -1, 3, -1, 2, -1, 1, -1]),   // Azur
    (0.060, [0, 1, -1, 2, 0, 3, -1, 2]),     // Ambre
    (0.082, [0, 2, 0, 3, 1, 3, 2, 3]),       // Reacteur
    (0.047, [0, -1, 1, -1, 2, -1, 3, -1]),   // Horizon
    (0.079, [0, 0, 2, 1, 0, 0, 3, 2]),       // Duel
    (0.063, [0, -1, 1, 2, -1, 3, 2, -1]),    // Delivrance
    (0.054, [0, -1, 2, -1, 1, 3, -1, 2]),    // QuaiNeon
    (0.056, [2, 1, -1, 3, 2, -1, 1, -1]),    // Diode
    (0.045, [3, -1, -1, 2, -1, 0, -1, 3]),   // CanalCRT
    (0.062, [0, 0, 2, -1, 0, 1, 2, -1]),     // SalleRelais
    (0.062, [1, 2, 3, -1, 2, 3, 0, -1]),     // Silos
    (0.044, [0, -1, -1, 1, 2, -1, 3, -1]),   // Halo
    (0.091, [0, -1, 3, 2, -1, 1, 3, 0]),     // RelaisTransmission
];
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_gain(c: i32) -> f32 {
    PARTITIONS.get(c as usize).map_or(0., |p| p.0)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_degre(c: i32, i: i32) -> i32 {
    PARTITIONS
        .get(c as usize)
        .map_or(-1, |p| p.1[i.clamp(0, 7) as usize] as i32)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_tonalite(phase: f32, forme: f32) -> f32 {
    let p = phase - phase.floor();
    let triangle = 1. - 4. * (p - 0.5).abs();
    triangle * (1. - forme) + if p < 0.43 { forme } else { -forme }
}
use ricochey_tonalite as ton;
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_note(c: i32, i: i32, ds: f32, duree: f32, hz: &[f32; 4]) -> f32 {
    let n = ricochey_degre(c, i);
    if n < 0 || duree <= 0. {
        return 0.;
    }
    let forme = match c {
        21 => 0.08,
        18 => 0.36,
        5 => 0.12,
        3 => 0.31,
        22 => 0.57,
        _ => 0.22,
    };
    let octave = match c {
        19 => 0.5,
        4 | 20 if i >= 4 => 2.,
        _ => 1.,
    };
    ricochey_gain(c)
        * lisse(ds / 0.012)
        * lisse((duree - ds) / 0.088)
        * ton(ds * hz[n as usize] * octave, forme)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_musique(
    p: Plan,
    index: i32,
    frames: i32,
    rate: i32,
    hz: &[f32; 4],
    elan: f32,
) -> f32 {
    let g = case_rythmique(index, frames, 8);
    if g.longueur == 0 || rate < 1 {
        return 0.;
    }
    let ds = g.local as f32 / rate as f32;
    let duree = (g.longueur - 1) as f32 / rate as f32;
    let m = if p.pont {
        lisse(index as f32 / (frames - 1) as f32)
    } else {
        0.
    };
    let note = |c| ricochey_note(c, g.index, ds, duree, hz);
    let mut voix = note(p.depart) * (1. - m) + note(p.arrivee) * m;
    if elan > 0.0001 {
        voix += 0.025
            * lisse(elan)
            * lisse(ds / 0.014)
            * lisse((duree - ds) / 0.086)
            * ton(ds * hz[if g.index & 1 != 0 { 2 } else { 0 }] * 0.5, 0.31);
    }
    voix
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_accent(a: i32, g: Grille, rate: i32, hz: &[f32; 4]) -> f32 {
    if a == 0 || g.local <= 0 || g.longueur <= 1 || g.local >= g.longueur - 1 || rate < 1 {
        return 0.;
    }
    let t = g.local as f32 / rate as f32;
    let restant = (g.longueur - 1 - g.local) as f32 / rate as f32;
    let tau = g.local as f32 / (g.longueur - 1) as f32;
    let f = |i: usize, r: f32| ton(t * hz[i] * r, 0.10);
    let (timbre, amplitude) = match a {
        1 => (f(0, 0.5), 0.022),
        2 => (0.56 * f(0, 0.5) + 0.44 * f(2, 1.), 0.043),
        3 => (0.78 * f(0, 0.5) + 0.22 * f(2, 0.5), 0.039),
        4 => (interpoler(f(1, 1.), f(3, 2.), lisse(tau)), 0.054),
        5 => (0.51 * f(0, 1.) + 0.49 * f(2, 1.), 0.038),
        6 => (0.70 * f(0, 0.5) + 0.30 * f(3, 1.), 0.057),
        7 => (interpoler(f(0, 0.5), f(1, 2.), lisse(tau)), 0.060),
        8 => (0.36 * f(0, 1.) + 0.32 * f(2, 1.) + 0.32 * f(3, 2.), 0.061),
        _ => return 0.,
    };
    timbre * amplitude * lisse(t / 0.012) * lisse(restant / 0.033)
}

#[repr(C)]
pub struct Dub {
    pub ancien: i32,
    pub relais: bool,
    pub gain: f32,
}
impl Default for Dub {
    fn default() -> Self {
        Self {
            ancien: -1,
            relais: false,
            gain: 0.,
        }
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_dub(
    d: &mut Dub,
    index: i32,
    total: i32,
    hz: i32,
    accord: &[f32; 4],
    demande: bool,
    confort: bool,
) -> Stereo {
    if confort || total < 16 || hz < 1 {
        *d = Dub::default();
        return Stereo::default();
    }
    let q = i64::from(index) * 4;
    let temps = (q / i64::from(total)) as i32;
    if temps != d.ancien {
        d.ancien = temps;
        d.relais = demande;
    }
    if !d.relais && d.gain <= 0. {
        return Stereo::default();
    }
    let tempo = total as f32 / (4. * hz as f32);
    let phase = (q % i64::from(total)) as f32 / total as f32;
    let delta = 4. / (total as f32 * if d.relais { 0.33 } else { 0.74 });
    d.gain = (d.gain + if d.relais { delta } else { -delta }).clamp(0., 1.);
    let amorti = |t: f32, a: f32, f: f32| lisse(t / a) * (1. - lisse(t / f));
    let frappe = |t: f32, e: f32| {
        if !(0.0..=0.145).contains(&t) {
            return 0.;
        }
        amorti(t, 0.006, 0.145)
            * e
            * (0.48 * ton(t * accord[1] * 0.50, 0.47)
                + 0.33 * ton(t * accord[2] * 0.50, 0.39)
                + 0.19 * ton(t * accord[3] * 0.50, 0.29))
    };
    let t0 = phase * tempo;
    let attaque = frappe((phase - 0.50) * tempo, 0.23);
    let rebond = frappe((phase - 0.76) * tempo, 0.075);
    let fantome = frappe((phase - 0.94) * tempo, 0.033);
    let (debut, fin, n) = if temps & 1 != 0 {
        (0.61, 0.18, 2)
    } else {
        (0.03, 0.34, 0)
    };
    let tb = (phase - debut) * tempo;
    let basse = if tb < 0. || tb > fin {
        0.
    } else {
        0.30 * amorti(tb, 0.015, fin) * ton(tb * accord[n] * 0.125, 0.13)
    };
    let (a, h) = if temps == 2 {
        (0.09, 69.)
    } else {
        (0.028, 101.)
    };
    let soufflet = a * amorti(t0, 0.005, 0.068) * ton(t0 * h, 0.13);
    let env = lisse(d.gain);
    Stereo::new(
        basse + soufflet + 0.92 * attaque + rebond,
        basse + soufflet + 0.85 * attaque + fantome,
    ) * env
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn ponts_sur_deux_mesures_consecutives() {
        let mut t = Transport::default();
        for (depart, arrivee) in [(0, 2), (2, 8), (8, 8), (8, 1)] {
            assert_eq!(
                ricochey_mesure(&mut t, arrivee),
                Plan {
                    depart,
                    arrivee,
                    pont: depart != arrivee
                }
            );
        }
    }
    #[test]
    fn mesure_non_divisible_par_seize() {
        let mut debut = 0;
        for i in 0..16 {
            let g = ricochey_subdivision(debut, 49529);
            assert_eq!((g.index, g.local), (i, 0));
            debut += g.longueur;
            assert_eq!(ricochey_subdivision(debut - 1, 49529).local, g.longueur - 1);
        }
        assert_eq!(debut, 49529);
    }
}
