//! Bruitages de C1, traduits de RicocheyImpactAudio.cpp : recettes de la
//! version de référence, mixage des voix et écho du couloir.
//!
//! Les étapes en `f32` et le passage en `f64` des arrondis suivent l'original.
use std::f32::consts::PI;

pub const CADENCE: i32 = 22_050;
const HZ: f32 = CADENCE as f32;

/// Acoustique d'un lieu : retards en secondes, niveau d'écho et durée.
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Espace {
    pub proche: f32,
    pub lointain: f32,
    pub humide: f32,
    pub queue: f32,
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum Forme {
    Sinus,
    Carre,
    Triangle,
    Scie,
    Bruit,
}
use Forme::{Bruit, Carre, Scie, Sinus, Triangle};

#[derive(Clone, Copy)]
struct Voix {
    hz: f32,
    duree: f32,
    forme: Forme,
    volume: f32,
    /// Fréquence d'arrivée ; négative si la voix ne glisse pas.
    vers: f32,
    debut: f32,
    /// Écart de la voix jumelle, en centièmes de demi-ton.
    ecart: f32,
}
impl Voix {
    fn vers(self, vers: f32) -> Self {
        Self { vers, ..self }
    }
    fn a(self, debut: f32) -> Self {
        Self { debut, ..self }
    }
    fn ecart(self, ecart: f32) -> Self {
        Self { ecart, ..self }
    }
}
fn voix(hz: f32, duree: f32, forme: Forme, volume: f32) -> Voix {
    Voix {
        hz,
        duree,
        forme,
        volume,
        vers: -1.,
        debut: 0.,
        ecart: 0.,
    }
}

pub(crate) fn borner(x: f32, a: f32, b: f32) -> f32 {
    if x < a {
        a
    } else if x > b {
        b
    } else {
        x
    }
}
pub(crate) fn arrondi(x: f32) -> i32 {
    (f64::from(x) + 0.5).floor() as i32
}

/// Degré d'un accord.
#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Ton {
    Fondamentale,
    Tierce,
    Quinte,
    Neuvieme,
}
/// La mineur, fa, do et sol, en demi-tons depuis le la.
pub const ACCORDS: [[i32; 3]; 4] = [[0, 3, 7], [8, 0, 3], [3, 7, 10], [10, 2, 5]];

/// Accord joué pendant une mesure. La progression compte quatre mesures.
pub fn accord_mesure(mesure: i32) -> usize {
    mesure.rem_euclid(ACCORDS.len() as i32) as usize
}
/// Fréquence d'une note, en demi-tons depuis le la à 110 Hz.
pub fn note_hz(demi_tons: f32) -> f32 {
    110. * 2f32.powf(demi_tons / 12.)
}
/// Degré de l'accord, dans l'octave la plus proche de l'ancre.
pub fn ton(mesure: i32, ton: Ton, ancre: f32) -> f32 {
    let accord = ACCORDS[accord_mesure(mesure)];
    let base = note_hz(match ton {
        Ton::Fondamentale => accord[0],
        Ton::Tierce => accord[1],
        Ton::Quinte => accord[2],
        Ton::Neuvieme => (accord[0] + 2) % 12,
    } as f32);
    let ancre = if 1. >= ancre { 1. } else { ancre };
    base * 2f32.powf(((ancre / base).log2() + 0.5).floor())
}

/// Clic dur puis modes inharmoniques d'une plaque d'acier.
fn acier(hz: f32, volume: f32) -> Vec<Voix> {
    vec![
        voix(hz * 13., 0.0012, Sinus, volume * 0.50).vers(hz * 8.),
        voix(hz, 0.34, Sinus, volume).ecart(3.),
        voix(hz * 2.756, 0.20, Sinus, volume * 0.52),
        voix(hz * 5.404, 0.11, Sinus, volume * 0.28),
    ]
}
fn arpege(notes: &[f32], pas: f32, forme: Forme, volume: f32) -> Vec<Voix> {
    let une = |(i, &hz)| voix(hz, pas * 0.95, forme, volume).a(i as f32 * pas);
    notes.iter().enumerate().map(une).collect()
}

// 0,318 est la valeur de la recette d'origine, pas une approximation de 1/pi.
#[allow(clippy::approx_constant)]
fn recette(son: u8, force: f32, accord: i32) -> Vec<Voix> {
    use Ton::{Fondamentale, Neuvieme, Quinte, Tierce};
    let e = borner(force, 0.35, 1.);
    let hz = |degre, ancre| ton(accord, degre, ancre);
    match son {
        // Parois en largeur, en hauteur, puis fond.
        0 => acier(112., 0.32 * e),
        1 => acier(98., 0.32 * e),
        2 => vec![voix(165., 0.22, Triangle, 0.50 * e)],
        // La raquette garde son timbre, quel que soit l'impact.
        3 => vec![
            voix(4200., 0.0012, Sinus, 0.30).vers(2600.),
            voix(0., 0.006, Bruit, 0.40),
            voix(210., 1.30, Sinus, 0.54).ecart(3.),
            voix(579., 0.70, Sinus, 0.30).a(0.001).ecart(4.),
            voix(1135., 0.42, Sinus, 0.19).a(0.001).ecart(6.),
            voix(1876., 0.24, Sinus, 0.12).a(0.002).ecart(5.),
            voix(2801., 0.14, Sinus, 0.07).a(0.002).ecart(4.),
        ],
        // Porte et obstacle.
        4 => acier(84., 0.44 * e),
        5 => acier(124., 0.42 * e),
        // Casse.
        6 => vec![
            voix(0., 0.05, Bruit, 0.38 * e),
            voix(0., 0.16, Bruit, 0.50 * e),
            voix(90., 0.18, Triangle, 0.35 * e),
            voix(1135., 0.14, Sinus, 0.24 * e).a(0.01).ecart(5.),
            voix(1876., 0.10, Sinus, 0.18 * e).a(0.02).ecart(6.),
        ],
        // Décharge électrique.
        7 => vec![
            voix(0., 0.12, Bruit, 0.42 * e),
            voix(2400., 0.10, Scie, 0.16 * e).vers(300.),
            voix(96., 0.10, Carre, 0.20 * e),
        ],
        // Porte franchie.
        8 => vec![
            voix(0., 0.12, Bruit, 0.20 * e),
            voix(hz(Quinte, 620.), 0.16, Sinus, 0.16 * e),
            voix(hz(Quinte, 620.) * 2., 0.10, Sinus, 0.08 * e).a(0.02),
        ],
        // Lancer.
        9 => vec![
            voix(0., 0.05, Bruit, 0.22 * e),
            voix(140., 0.09, Triangle, 0.40 * e).vers(60.),
            voix(579., 0.16, Sinus, 0.30 * e).a(0.01).ecart(4.),
            voix(1135., 0.10, Sinus, 0.15 * e).a(0.015).ecart(5.),
        ],
        // Passage parfait, bonus, section suivante.
        10 => arpege(
            &[hz(Quinte, 784.), hz(Fondamentale, 1047.), hz(Tierce, 1319.)],
            0.06,
            Sinus,
            0.42 * e,
        ),
        11 => arpege(
            &[hz(Fondamentale, 523.), hz(Tierce, 659.), hz(Quinte, 784.)],
            0.07,
            Triangle,
            0.40 * e,
        ),
        12 => arpege(
            &[
                hz(Fondamentale, 523.),
                hz(Quinte, 784.),
                hz(Fondamentale, 1047.),
            ],
            0.08,
            Carre,
            0.40 * e,
        ),
        // Vie perdue.
        13 => {
            let grave = hz(Fondamentale, 220.);
            vec![
                voix(0., 0.10, Bruit, 0.26 * e),
                voix(grave, 0.30, Triangle, 0.50 * e).vers(grave * 0.318),
                voix(hz(Quinte, 330.), 0.22, Sinus, 0.26 * e)
                    .vers(hz(Fondamentale, 110.))
                    .a(0.03),
            ]
        }
        // Fin de partie, puis victoire.
        14 => arpege(
            &[
                hz(Quinte, 330.),
                hz(Neuvieme, 247.),
                hz(Quinte, 165.),
                hz(Fondamentale, 110.),
            ],
            0.18,
            Scie,
            0.42 * e,
        ),
        15 => arpege(
            &[
                hz(Quinte, 392.),
                hz(Fondamentale, 523.),
                hz(Tierce, 659.),
                hz(Quinte, 784.),
                hz(Fondamentale, 1047.),
            ],
            0.12,
            Carre,
            0.42 * e,
        ),
        // Vitre fendue : claquement sec, craquements puis harmoniques.
        16 => vec![
            voix(0., 0.008, Bruit, 0.62 * e),
            voix(0., 0.020, Bruit, 0.34 * e).a(0.030),
            voix(0., 0.014, Bruit, 0.24 * e).a(0.075),
            voix(0., 0.010, Bruit, 0.16 * e).a(0.130),
            voix(2870., 0.22, Sinus, 0.26 * e).ecart(7.),
            voix(4310., 0.15, Sinus, 0.20 * e).a(0.004).ecart(9.),
            voix(6180., 0.10, Sinus, 0.13 * e).a(0.008).ecart(11.),
        ],
        // Vitre brisée : impact, éboulement, puis une seconde de tintements.
        17 => vec![
            voix(0., 0.045, Bruit, 0.85 * e),
            voix(0., 0.260, Bruit, 0.55 * e).a(0.015),
            voix(70., 0.38, Triangle, 0.42 * e),
            voix(0., 0.420, Bruit, 0.30 * e).a(0.150),
            voix(1980., 0.16, Sinus, 0.22 * e).a(0.060).ecart(8.),
            voix(3120., 0.14, Sinus, 0.20 * e).a(0.130).ecart(12.),
            voix(2410., 0.13, Sinus, 0.17 * e).a(0.230).ecart(6.),
            voix(4530., 0.11, Sinus, 0.15 * e).a(0.320).ecart(10.),
            voix(3670., 0.10, Sinus, 0.13 * e).a(0.430).ecart(9.),
            voix(5820., 0.09, Sinus, 0.11 * e).a(0.560).ecart(13.),
            voix(2960., 0.09, Sinus, 0.09 * e).a(0.700).ecart(7.),
            voix(4210., 0.08, Sinus, 0.07 * e).a(0.860).ecart(11.),
        ],
        _ => Vec::new(),
    }
}

/// Bruit blanc à décalages, adouci par un passe-bas d'un pôle.
struct Souffle {
    etat: u32,
    grave: f32,
}
impl Souffle {
    fn suivant(&mut self) -> f32 {
        let s = &mut self.etat;
        *s = (*s).max(1);
        *s ^= *s << 13;
        *s ^= *s >> 17;
        *s ^= *s << 5;
        let blanc = (*s & 0x00ff_ffff) as f32 / 8_388_607.5 - 1.;
        self.grave += 0.25 * (blanc - self.grave);
        self.grave
    }
}
fn oscillateur(forme: Forme, phase: f32, souffle: &mut Souffle) -> f32 {
    match forme {
        Carre => {
            if phase < 0.5 {
                1.
            } else {
                -1.
            }
        }
        Triangle => 4. * (phase - 0.5).abs() - 1.,
        Scie => 2. * phase - 1.,
        Bruit => souffle.suivant(),
        Sinus => (2. * PI * phase).sin(),
    }
}

fn meler(mix: &mut [f32], v: &Voix, graine: u32) {
    let debut = arrondi(v.debut * HZ).max(0) as usize;
    let nombre = arrondi(v.duree * HZ).max(1);
    let attaque = arrondi(0.005 * HZ).max(1);
    let chute = (nombre - attaque).max(1) as f32;
    let rapport = 2f32.powf(v.ecart / 1200.);
    let jumelle = v.ecart > 0. && v.forme != Bruit;
    let mut souffle = Souffle {
        etat: graine,
        grave: 0.,
    };
    let (mut phase, mut seconde) = (0f32, 0f32);
    for (i, sortie) in (0..nombre).zip(mix.iter_mut().skip(debut)) {
        let forme = if i < attaque {
            i as f32 / attaque as f32
        } else {
            (-5. * (i - attaque) as f32 / chute).exp()
        };
        let enveloppe = forme * v.volume;
        let hz = if v.vers > 0. && v.hz > 0. {
            v.hz * (v.vers / v.hz).powf(i as f32 / nombre as f32)
        } else {
            v.hz
        };
        let mut s = oscillateur(v.forme, phase, &mut souffle);
        phase = (phase + hz / HZ) % 1.;
        if jumelle {
            s += oscillateur(v.forme, seconde, &mut souffle);
            seconde = (seconde + hz * rapport / HZ) % 1.;
        }
        *sortie += s * enveloppe;
    }
}

/// Acoustique d'un couloir : demi-dimensions et profondeur en centimètres.
pub fn espace(reflet: f32, demi: [f64; 2], profondeur: f32, ouverture: f32, haute: bool) -> Espace {
    const SON: f32 = 343.;
    let cote = if demi[0] <= demi[1] { demi[0] } else { demi[1] } * f64::from(0.01f32);
    let paroi = if f64::from(0.8f32) >= cote {
        0.8
    } else {
        cote as f32
    };
    let fond = borner(profondeur * 0.01, 2., 80.);
    let ferme = 1. - borner(ouverture, 0., 0.92);
    let reflet = borner(reflet, 0., 1.);
    let choix = |oui, non| if haute { oui } else { non };
    Espace {
        proche: borner(2. * paroi / SON, 0.008, 0.065),
        lointain: borner(2. * fond / SON, 0.035, choix(0.26, 0.17)),
        humide: borner(
            0.035 + reflet * ferme * choix(0.14, 0.09),
            0.025,
            choix(0.18, 0.12),
        ),
        queue: borner(
            0.12 + reflet * ferme * 0.34 + fond * 0.004,
            0.14,
            choix(0.68, 0.46),
        ),
    }
}

fn longueur(e: &Espace, voix: &[Voix]) -> usize {
    let plus_grand = |a: f32, b: f32| if a >= b { a } else { b };
    let sec = voix
        .iter()
        .fold(0.14, |d, v| plus_grand(d, v.debut + v.duree));
    let duree = borner(plus_grand(sec + e.lointain, e.queue), 0.14, 1.50);
    ((duree * HZ).ceil() as i32).max(64) as usize
}
/// Nombre d'échantillons d'un son. Il ne dépend ni de la force ni de l'accord.
pub fn taille(e: Espace, son: u8) -> usize {
    longueur(&e, &recette(son, 1., 0))
}

/// Son complet, avec ses trois échos et le volume choisi par le joueur.
pub fn onde(e: Espace, son: u8, graine: u32, force: f32, accord: i32, volume: f32) -> Vec<i16> {
    let voix = recette(son, force, accord);
    let mut sec = vec![0f32; longueur(&e, &voix)];
    for (i, v) in (1u32..).zip(&voix) {
        let melange = i
            .wrapping_add(0x9e37_79b9)
            .wrapping_add(graine << 6)
            .wrapping_add(graine >> 2);
        meler(&mut sec, v, graine ^ melange);
    }
    for s in &mut sec {
        *s = (*s * 1.10).tanh() * 0.85;
    }
    let fondu = (arrondi(0.004 * HZ).max(1) as usize).min(sec.len());
    let fin = sec.len() - fondu;
    for (i, s) in sec[fin..].iter_mut().enumerate() {
        *s *= 1. - i as f32 / fondu as f32;
    }
    let a = arrondi(e.proche * HZ).max(1);
    let b = arrondi(e.lointain * HZ).max(a + 1);
    let echos = [(a, 0.62f32), (b, 0.36), (a + b, 0.18)].map(|(r, part)| (r as usize, part));
    let volume = borner(volume, 0., 1.);
    let finir = |i: usize| {
        let mut s = sec[i];
        for (retard, part) in echos {
            if i >= retard {
                s += sec[i - retard] * e.humide * part;
            }
        }
        // Limiteur doux : rien ne change sous le seuil, puis la crête tend
        // vers 1 sans être coupée.
        const SEUIL: f32 = 0.72;
        const MARGE: f32 = 1. - SEUIL;
        let brut = s * 0.60 * volume;
        let haut = brut.abs();
        let maitre = if haut > SEUIL {
            let doux = SEUIL + MARGE * (1. - (-(haut - SEUIL) / MARGE).exp());
            if brut < 0. { -doux } else { doux }
        } else {
            brut
        };
        arrondi(borner(maitre, -1., 1.) * 32767.) as i16
    };
    (0..sec.len()).map(finir).collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    const LIEU: Espace = Espace {
        proche: 0.025,
        lointain: 0.085,
        humide: 0.1,
        queue: 0.45,
    };
    #[test]
    fn tailles_annoncees() {
        for son in 0..=18 {
            for force in [0., 0.7, 2.] {
                let n = onde(LIEU, son, 7, force, i32::from(son) - 9, 1.).len();
                assert_eq!(n, taille(LIEU, son));
            }
        }
    }
    #[test]
    fn volume_nul_et_graine_nulle() {
        assert!(onde(LIEU, 17, 0, 1., 0, 0.).iter().all(|&s| s == 0));
        assert!(onde(LIEU, 17, 0, 1., 0, 1.).iter().any(|&s| s != 0));
    }
    #[test]
    fn souffle_sans_graine() {
        let [mut nul, mut un] = [0, 1].map(|etat| Souffle { etat, grave: 0. });
        assert!((0..64).all(|_| nul.suivant() == un.suivant()));
    }
    #[test]
    fn accords_du_sequenceur() {
        assert_eq!([-5, -4, -1, 0, 3, 4].map(accord_mesure), [3, 0, 3, 0, 3, 0]);
        // La fondamentale de la mineur la plus proche du do est le la 440.
        assert_eq!(ton(0, Ton::Fondamentale, 523.), 440.);
    }
}
