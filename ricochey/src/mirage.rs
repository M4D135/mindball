//! Reflets sonores de Voyage C1. Un état par sortie, sans allocation dans le rappel.
#[repr(C)]
#[derive(Clone, Copy, Default, PartialEq, Debug)]
pub struct Stereo {
    pub gauche: f32,
    pub droite: f32,
}
impl Stereo {
    pub fn new(gauche: f32, droite: f32) -> Self {
        Self { gauche, droite }
    }
    fn inverse(self) -> Self {
        Self::new(self.droite, self.gauche)
    }
    fn map(self, f: impl Fn(f32) -> f32) -> Self {
        Self::new(f(self.gauche), f(self.droite))
    }
    fn vers(self, b: Self, t: f32) -> Self {
        Self::new(
            interpoler(self.gauche, b.gauche, t),
            interpoler(self.droite, b.droite, t),
        )
    }
    fn suivre(&mut self, cible: Self, t: f32) -> Self {
        *self = *self + (cible - *self) * t;
        *self
    }
}
impl std::ops::Add for Stereo {
    type Output = Self;
    fn add(self, b: Self) -> Self {
        Self::new(self.gauche + b.gauche, self.droite + b.droite)
    }
}
impl std::ops::Sub for Stereo {
    type Output = Self;
    fn sub(self, b: Self) -> Self {
        Self::new(self.gauche - b.gauche, self.droite - b.droite)
    }
}
impl std::ops::Mul<f32> for Stereo {
    type Output = Self;
    fn mul(self, v: f32) -> Self {
        self.map(|x| x * v)
    }
}

/// Même changement de formule que std::lerp en traversant zéro.
pub(super) fn interpoler(a: f32, b: f32, t: f32) -> f32 {
    if (a <= 0. && b >= 0.) || (a >= 0. && b <= 0.) {
        t * b + (1. - t) * a
    } else if t == 1. {
        b
    } else {
        let r = a + t * (b - a);
        if b > a { r.min(b) } else { r.max(b) }
    }
}
fn liquide(x: f32) -> f32 {
    let x = x - x.floor();
    let t = 1. - 2. * (x - 0.5).abs();
    t * t * (3. - 2. * t)
}

const TAILLE: usize = 65536;
const MASQUE: usize = TAILLE - 1;
// Mouvement, retard, excursion, écho, croisement, cloche et radio, dans
// l'ordre du sélecteur Spectre d'origine.
const PROFILS: [[f32; 7]; 12] = [
    [0.84, 0.021, 0.020, 0.50, 0.53, 0.44, 0.14],
    [0.44, 0.072, 0.051, 0.75, 0.36, 0.25, 0.03],
    [2.35, 0.012, 0.026, 0.25, 0.38, 0.76, 0.64],
    [0.30, 0.094, 0.036, 1.0, 0.26, 0.13, 0.06],
    [1.46, 0.017, 0.012, 0.375, 0.44, 0.91, 0.31],
    [1.16, 0.034, 0.028, 0.625, 0.68, 0.40, 0.17],
    [2.86, 0.008, 0.018, 0.25, 0.31, 0.88, 0.72],
    [0.26, 0.061, 0.047, 0.875, 0.88, 0.19, 0.01],
    [0.84, 0.021, 0.020, 0.50, 0.53, 0.44, 0.14],
    [0.58, 0.012, 0.026, 0.375, 0.38, 0.71, 0.03],
    [1.38, 0.019, 0.027, 0.33, 0.71, 0.45, 0.13],
    [0.28, 0.055, 0.066, 0.75, 0.63, 0.17, 0.],
];

#[repr(C)]
#[derive(Default)]
pub struct Filtre {
    index: u32,
    decompte: u32,
    fondu: f32,
    phase: f32,
    secours: f32,
    transitoire: f32,
    courant: [f32; 7],
    radio: Stereo,
    sombre: Stereo,
    moyen: Stereo,
    brouillard: Stereo,
    voile: Stereo,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Parametres {
    pub sec: Stereo,
    pub jeu: Stereo,
    pub intention: f32,
    pub hz: i32,
    pub texture: u32,
    pub tempo: f32,
    pub periode: f32,
    pub renforce: u32,
}

#[unsafe(no_mangle)]
pub extern "C" fn ricochey_mirage(
    f: &mut Filtre,
    historique: &mut [Stereo; TAILLE],
    p: Parametres,
) -> Stereo {
    let i = f.index as usize & MASQUE;
    historique[i] = p.sec;
    f.index = ((i + 1) & MASQUE) as u32;
    let cible = PROFILS[p.texture as usize % PROFILS.len()];
    if p.intention <= 0. || p.hz < 1 {
        *f = Filtre {
            index: f.index,
            courant: cible,
            ..Filtre::default()
        };
        return p.sec;
    }
    if f.courant[0] == 0. {
        f.courant = PROFILS[0];
    }
    f.fondu += (p.intention.clamp(0., 0.45) - f.fondu) * 0.0028;
    for (actuel, v) in f.courant.iter_mut().zip(cible) {
        *actuel += (v - *actuel) * 0.00125;
    }
    let [mouvement, retard, excursion, echo, croise, cloche, radio] = f.courant;
    let hz = p.hz as f32;
    f.phase += mouvement / hz;
    if f.phase >= 1. {
        f.phase -= 1.;
    }
    let phase = f.phase;
    let batt = p.periode.clamp(0.28, 0.76);
    f.secours += 1. / (hz * batt);
    if f.secours >= 1. {
        f.secours -= 1.;
    }
    let temps = if p.tempo >= 0. { p.tempo } else { f.secours };
    let pulsation = liquide(temps + 0.46);
    let tap = |secondes: f32| {
        let r = (secondes * hz).clamp(1., (TAILLE - 2) as f32);
        let entier = r as usize;
        let n = i.wrapping_sub(entier);
        historique[n & MASQUE].vers(historique[n.wrapping_sub(1) & MASQUE], r - entier as f32)
    };
    let l = tap(retard + excursion * liquide(phase));
    let r = tap(retard * 1.16 + excursion * liquide(phase + 0.39));
    let premier = tap(batt * echo);
    let second = tap(batt * 1.38_f32.min(echo * 1.5 + 0.125));
    let prise = Stereo::new(l.gauche, r.droite);
    let choeur = prise.vers(prise.inverse(), croise);
    let bas = f.sombre.suivre(choeur, 0.014);
    let centre = f.moyen.suivre(choeur, 0.142);
    let couleur = choeur.vers(centre * 0.52 + (centre - bas) * 0.72, cloche * 0.63);
    if f.decompte == 0 {
        let crans = 47. - 31. * radio;
        f.radio = couleur.map(|x| (x * crans).round() / crans);
        f.decompte = 2 + (radio * (13. + pulsation * 20.)) as u32;
    }
    f.decompte -= 1;
    let echo = 0.26 + 0.17 * pulsation;
    let grains = 0.16 * radio;
    let matiere = 1. - echo - grains;
    let humide =
        couleur * matiere + (premier.inverse() * 0.68 + second * 0.32) * echo + f.radio * grains;
    let humide = match p.texture {
        8 if p.renforce != 0 => {
            let a = tap(0.042 + 0.036 * liquide(phase + 0.13));
            let b = tap(0.084 + 0.064 * liquide(phase + 0.64));
            let c = tap(batt * 0.625);
            let d = tap(batt * 0.875);
            let voies = Stereo::new(a.droite, b.gauche);
            let air = voies * 0.72 - voies.inverse() * 0.28;
            let dif = (f.brouillard.suivre(air, 0.24) - f.voile.suivre(air, 0.038)) * 1.5;
            let halo =
                Stereo::new(a.gauche, b.droite) * 0.31 + c.inverse() * 0.40 + d * 0.19 + dif * 0.32;
            humide.vers(halo, 0.77)
        }
        1 if p.renforce != 0 => {
            let leste = tap(0.060 + 0.160 * liquide(phase));
            let train = tap(0.060 + 0.160 * liquide(phase + 0.50));
            let long = tap(batt * (1.06 + 0.30 * pulsation));
            let drape = tap(batt * (0.40 + 0.16 * liquide(phase + 0.21)));
            let voies = Stereo::new(leste.droite, train.gauche);
            humide.vers(
                voies * 0.44 + long * 0.30 + drape.inverse() * 0.17 + voies.inverse() * 0.09,
                0.85,
            )
        }
        9 => {
            let train = liquide(phase + 0.15);
            let a = tap(0.027 - 0.019 * train);
            let b = tap(0.051 - 0.028 * train);
            let voies = Stereo::new(a.gauche, b.droite);
            let sec = voies * 0.78 + voies.inverse() * 0.22;
            let aigu = sec - f.voile.suivre(sec, 0.048);
            humide * 0.36 + voies * 0.39 + voies.inverse() * 0.20 + aigu * 0.29
        }
        10 => {
            let a = tap(batt * 0.25);
            let b = tap(batt * 0.5);
            let c = tap(batt * 0.75);
            let centre = (c.gauche + c.droite) * 0.5;
            humide * 0.24
                + Stereo::new(0.41, 0.11) * a.droite
                + Stereo::new(0.11, 0.41) * b.gauche
                + Stereo::new(centre, centre) * 0.24
        }
        11 => {
            let largeur = 0.075 + 0.075 * liquide(phase);
            let voies = Stereo::new(tap(largeur).droite, tap(largeur + 0.065).gauche);
            let c = tap(batt * 0.85);
            humide * 0.12
                + f.voile.suivre(
                    voies * 0.48 + voies.inverse() * 0.27 + c.inverse() * 0.13,
                    0.089,
                )
        }
        _ => humide,
    };
    f.transitoire = p
        .jeu
        .gauche
        .abs()
        .max(p.jeu.droite.abs())
        .max(f.transitoire * 0.99965);
    let garde = 1. - 0.52 * ((f.transitoire - 0.08) * 2.65).clamp(0., 1.);
    let mix = 0.73_f32.min(f.fondu * (1.85 + 0.22 * pulsation)) * garde;
    let retrait = if matches!(p.texture, 9..=11) {
        0.44
    } else {
        0.81
    };
    p.sec + (humide - (p.sec - p.jeu) * retrait) * mix
}

#[unsafe(no_mangle)]
pub extern "C" fn ricochey_limiteur(x: f32) -> f32 {
    if x.abs() <= 0.8 {
        x
    } else {
        (1. - 0.2 * ((0.8 - x.abs()) * 5.).exp()).copysign(x)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn boucle_sans_effet_conserve_le_signal_et_le_retard() {
        let mut f = Filtre {
            index: MASQUE as u32,
            fondu: 0.2,
            ..Filtre::default()
        };
        let mut memoire = vec![Stereo::default(); TAILLE];
        let signal = Stereo::new(-0.2, 0.3);
        let p = Parametres {
            sec: signal,
            jeu: Stereo::default(),
            intention: 0.,
            hz: 48000,
            texture: 4,
            tempo: 120.,
            periode: 0.5,
            renforce: 0,
        };
        assert_eq!(
            ricochey_mirage(&mut f, memoire.as_mut_slice().try_into().unwrap(), p),
            signal
        );
        assert_eq!(memoire[MASQUE], signal);
        assert_eq!((f.index, f.fondu), (0, 0.));
        assert_eq!(f.courant, PROFILS[4]);
    }
}
