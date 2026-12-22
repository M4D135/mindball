//! Séquenceur musical de C1, traduit de RicocheySynthMusic.cpp : mesures
//! techno-dubstep à 140 battements par minute et jingles accordés dessus.
//!
//! Chaque étape garde la précision `f32` ou `f64` de l'original, et chaque
//! voix s'ajoute aux pistes dans le même ordre.
use crate::bruitages::{ACCORDS, Ton, accord_mesure, arrondi, borner, note_hz, ton};
use std::{
    f32::consts::PI,
    sync::atomic::{AtomicI32, Ordering::Relaxed},
};

const BATTEMENTS_PAR_MINUTE: f32 = 140.;
const TEMPS: i32 = 4;
/// Mesures d'avance dans la file de lecture.
pub const AVANCE: i32 = 2;

/// Genres de jingles, dans l'ordre de l'original.
pub mod genre {
    pub const MANCHE_FINIE: u8 = 0;
    pub const FIN_DE_PARTIE: u8 = 1;
    pub const VIE_PERDUE: u8 = 2;
    pub const SERIE: u8 = 3;
    pub const CLIC: u8 = 4;
    pub const VALIDER: u8 = 5;
    pub const RETOUR: u8 = 6;
}

// Hauteurs en demi-tons depuis le la à 110 Hz, pour la mineur, fa, do et sol.
const BASSES: [i32; 4] = [-12, -16, -9, -14];
/// Les deux premières voix restent au centre, les deux autres s'écartent.
const NAPPES: [[i32; 4]; 4] = [
    [12, 15, 19, 24],
    [8, 12, 15, 20],
    [15, 19, 22, 27],
    [10, 14, 17, 22],
];
/// Descente de la quinte vers la fondamentale, sans quitter la gamme.
const CHUTES: [[i32; 4]; 4] = [[7, 5, 3, 0], [3, 0, -2, -4], [10, 8, 7, 3], [5, 3, 0, -2]];
/// Accord courant, puis accord une quarte au-dessus ramené dans la gamme.
const SERIES: [[[i32; 3]; 4]; 2] = [
    [[12, 15, 19], [8, 12, 15], [15, 19, 22], [10, 14, 17]],
    [[17, 20, 24], [12, 15, 19], [20, 24, 27], [15, 19, 22]],
];

/// Dernière mesure construite : elle donne l'accord des jingles sans mesure.
static DERNIERE: AtomicI32 = AtomicI32::new(0);

// Minimum et maximum de l'original : le second argument l'emporte sur un NaN.
fn min(a: f32, b: f32) -> f32 {
    if a <= b { a } else { b }
}
fn max(a: f32, b: f32) -> f32 {
    if a >= b { a } else { b }
}
fn frac(x: f32) -> f32 {
    x - x.trunc()
}
fn adoucir(x: f32) -> f32 {
    x / (1. + x.abs())
}
fn hauteur(demi_tons: i32) -> f32 {
    note_hz(demi_tons as f32)
}

struct Hasard(u32);
impl Hasard {
    fn new(graine: u32, sel: u32) -> Self {
        let mut h = Self(graine.wrapping_mul(0x9E37_79B9) ^ sel.wrapping_mul(0x85EB_CA6B) | 1);
        for _ in 0..3 {
            h.tirer();
        }
        h
    }
    /// Tirages d'une voix de la mesure, propres à l'accord joué.
    fn voix(graine: u32, sel: u32, accord: usize, pas: u32) -> Self {
        Self::new(graine, sel + accord as u32 * pas)
    }
    fn tirer(&mut self) -> u32 {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 17;
        self.0 ^= self.0 << 5;
        self.0
    }
    fn bipolaire(&mut self) -> f32 {
        (self.tirer() & 0x00ff_ffff) as f32 / 8_388_607.5 - 1.
    }
    fn desaccord(&mut self) -> f32 {
        1. + self.bipolaire() * 0.002
    }
}

/// Phase calée sur le temps absolu, pour enchaîner les mesures.
fn phase_initiale(hz: f32, debut: f64) -> f32 {
    let cycles = f64::from(hz) * debut;
    (cycles - cycles.floor()) as f32
}
/// Coefficient d'un filtre à un pôle.
fn pole(coupure: f32, hz: f32) -> f32 {
    1. - (-2. * PI * coupure / hz).exp()
}
/// Correction polyBLEP des sauts d'une scie ou d'un carré.
fn poly_blep(phase: f32, pas: f32) -> f32 {
    if phase < pas {
        let x = phase / pas;
        x + x - x * x - 1.
    } else if phase > 1. - pas {
        let x = (phase - 1.) / pas;
        x * x + x + x + 1.
    } else {
        0.
    }
}
/// Rampes d'entrée et de sortie d'une mesure, en secondes.
fn bords(trames: usize, hz: f32, entree: f32, sortie: f32) -> impl Fn(usize) -> f32 {
    let entree = 1. / max(1., entree * hz);
    let sortie = 1. / max(1., sortie * hz);
    move |i| min(1., i as f32 * entree) * min(1., (trames - 1 - i) as f32 * sortie)
}

/// Creux de la basse et du wobble à chaque grosse caisse : attaque de 2 ms,
/// plancher à 0,4 puis remontée douce en 90 ms.
fn creuser(creux: &mut [f32], debut: i32, hz: f32) {
    const PLANCHER: f32 = 0.40;
    let Ok(debut) = usize::try_from(debut) else {
        return;
    };
    let attaque = arrondi(0.002 * hz).max(1) as usize;
    let remontee = arrondi(0.090 * hz).max(1) as usize;
    let fenetre = creux.iter_mut().skip(debut).take(attaque + remontee);
    for (i, c) in fenetre.enumerate() {
        let cible = if i < attaque {
            1. + (PLANCHER - 1.) * (i as f32 / attaque as f32)
        } else {
            let t = (i - attaque) as f32 / remontee as f32;
            PLANCHER + (1. - PLANCHER) * (t * t * (3. - 2. * t))
        };
        *c = min(*c, cible);
    }
}

/// Phase de la basse au début d'une mesure : intégrale exacte de sa fréquence
/// depuis zéro, glissements compris. Aucun état ne passe d'une mesure à l'autre.
fn phase_basse(mesure: i32, duree: f64, glissement: f64) -> f64 {
    let hz = BASSES.map(|b| f64::from(hauteur(b)));
    let tour = hz.iter().fold(0., |somme, f| somme + f);
    let mesure = mesure.max(0);
    let reste = accord_mesure(mesure);
    let mut cycles = f64::from(mesure / BASSES.len() as i32) * duree * tour;
    for f in &hz[..reste] {
        cycles += duree * f;
    }
    cycles += glissement * (hz[3] - hz[accord_mesure(mesure - 1)]);
    cycles - cycles.floor()
}

/// Les deux pistes d'une mesure en construction.
struct Pistes {
    hz: f32,
    gauche: Vec<f32>,
    droite: Vec<f32>,
}
impl Pistes {
    fn trames(&self) -> usize {
        self.gauche.len()
    }
    fn centre(&mut self, i: usize, s: f32) {
        self.gauche[i] += s;
        self.droite[i] += s;
    }
    /// Frappe de `duree` secondes. `son` reçoit le rang et le temps, et rend
    /// un échantillon ; la piste gauche le reçoit multiplié par `gauche`.
    fn frapper(
        &mut self,
        debut: i32,
        duree: f32,
        gauche: f32,
        mut son: impl FnMut(usize, f32) -> f32,
    ) {
        let Ok(debut) = usize::try_from(debut) else {
            return;
        };
        let nombre = (duree * self.hz).ceil() as usize;
        let pistes = self.gauche.iter_mut().zip(&mut self.droite);
        for (i, (g, d)) in pistes.skip(debut).take(nombre).enumerate() {
            let s = son(i, i as f32 / self.hz);
            *g += s * gauche;
            *d += s;
        }
    }

    /// Quatre scies assombries. Elles se réarticulent à chaque accord.
    fn nappe(&mut self, accord: usize, niveau: usize, debut: f64) {
        const GAINS: [f32; 4] = [0.20, 0.12, 0.10, 0.08];
        let hz = self.hz;
        let bas = pole(if niveau == 0 { 420. } else { 330. }, hz);
        let haut = pole(150., hz);
        let bord = bords(self.trames(), hz, 0.020, 0.015);
        for (piste, ecarts) in [
            (&mut self.gauche, [1., 1., 1.0041f32, 0.9957]),
            (&mut self.droite, [1., 1., 0.9959, 1.0043]),
        ] {
            let mut voix = [0, 1, 2, 3].map(|v| {
                let f = hauteur(NAPPES[accord][v]) * ecarts[v];
                (phase_initiale(f, debut), f / hz)
            });
            let (mut filtre, mut grave) = (0f32, 0f32);
            for (i, s) in piste.iter_mut().enumerate() {
                let temps = i as f32 / hz;
                let enveloppe = bord(i) * (0.55 + 0.45 * min(1., temps / 0.30));
                let mut somme = 0f32;
                for (phase, pas) in &mut voix {
                    *phase = frac(*phase + *pas);
                    somme += *phase * 2. - 1.;
                }
                filtre += bas * (somme * 0.25 - filtre);
                grave += haut * (filtre - grave);
                *s += GAINS[niveau] * enveloppe * (filtre - grave);
            }
        }
    }

    /// Basse au centre : sinus et deuxième harmonique saturés doucement. Elle
    /// glisse en 5 ms depuis la note de la mesure précédente.
    fn basse(&mut self, mesure: i32, creux: &[f32], gain: f32) {
        const GLISSEMENT: f64 = 0.005;
        let hz = self.hz;
        let duree = self.trames() as f64 / f64::from(hz);
        let cible = hauteur(BASSES[accord_mesure(mesure)]);
        let avant = hauteur(BASSES[accord_mesure(mesure.wrapping_sub(1))]);
        let depart = phase_basse(mesure, duree, GLISSEMENT) as f32;
        let chute = (-1. / (GLISSEMENT * f64::from(hz)) as f32).exp();
        let portee = (avant - cible) * GLISSEMENT as f32;
        let mut glisse = 1f32;
        for (i, creux) in creux.iter().enumerate() {
            let temps = i as f32 / hz;
            glisse *= chute;
            let phase = frac(depart + (cible * temps + portee * (1. - glisse)));
            let timbre = (2. * PI * phase).sin() + 0.20 * (4. * PI * phase).sin();
            self.centre(i, gain * creux * adoucir(timbre * 1.4));
        }
    }

    /// Wobble une octave au-dessus de la basse : scie et carré désaccordés,
    /// filtre balayé de 120 à 1600 Hz selon une subdivision tirée à chaque
    /// temps. La largeur vient d'une copie sans graves, retardée à droite.
    fn wobble(&mut self, accord: usize, h: &mut Hasard, debut: f64, creux: &[f32], gain: f32) {
        const CYCLES: [f32; 4] = [4., 8., 16., 3.];
        const BALAYAGE: f32 = 2.5903; // ln(1600 / 120)
        let hz = self.hz;
        let trames = self.trames();
        let par_temps = trames as f32 / TEMPS as f32;
        let cycles = [(); TEMPS as usize].map(|()| CYCLES[(h.tirer() & 3) as usize]);
        let base = hauteur(BASSES[accord] + 12);
        let [(mut scie, pas_scie), (mut carre, pas_carre)] =
            [1.006, 0.994].map(|ecart| (phase_initiale(base * ecart, debut), base * ecart / hz));
        let bord = bords(trames, hz, 0.008, 0.010);
        let mut filtre = 0f32;
        let mut large = Vec::with_capacity(trames);
        for (i, creux) in creux.iter().enumerate() {
            let battement = (i * cycles.len() / trames).min(cycles.len() - 1);
            let position = max(0., (i as f32 - battement as f32 * par_temps) / par_temps);
            let lfo = 0.5 - 0.5 * (2. * PI * cycles[battement] * position).cos();
            let coefficient = pole(120. * (BALAYAGE * lfo).exp(), hz);
            scie = frac(scie + pas_scie);
            carre = frac(carre + pas_carre);
            let dents = scie * 2. - 1. - poly_blep(scie, pas_scie);
            let creneaux = if carre < 0.5 { 1. } else { -1. } + poly_blep(carre, pas_carre)
                - poly_blep(frac(carre + 0.5), pas_carre);
            let brut = adoucir((dents + 0.7 * creneaux) * 1.2);
            filtre += coefficient * (brut - filtre);
            let corps = gain * creux * filtre * bord(i);
            self.centre(i, corps);
            large.push(corps);
        }

        // Passe-haut de trois pôles : rien de stéréo ne reste dans le grave.
        let coefficient = pole(1000., hz);
        let mut poles = [0f32; 3];
        for s in &mut large {
            for p in &mut poles {
                *p += coefficient * (*s - *p);
                *s -= *p;
            }
        }
        let retard = (hz as usize / 400).max(1);
        for (g, l) in self.gauche.iter_mut().zip(&large) {
            *g += l * 0.4;
        }
        for (d, l) in self.droite.iter_mut().skip(retard).zip(&large) {
            *d += l * 0.4;
        }
    }

    /// Grosse caisse : sinus qui tombe de 150 à 45 Hz.
    fn caisse(&mut self, debut: i32, gain: f32) {
        const DUREE: f32 = 0.18;
        let hz = self.hz;
        let mut phase = 0f32;
        self.frapper(debut, DUREE, 1., |_, t| {
            phase = frac(phase + (45. + 105. * (-t * 30.).exp()) / hz);
            let enveloppe =
                min(1., t / 0.0015) * (-t / 0.055).exp() * borner((DUREE - t) / 0.012, 0., 1.);
            gain * enveloppe * (2. * PI * phase).sin()
        });
    }

    /// Charleston : bruit différencié, un peu plus fort à droite.
    fn charleston(&mut self, debut: i32, gain: f32, h: &mut Hasard) {
        let mut avant = 0f32;
        self.frapper(debut, 0.035, 0.8, |i, t| {
            let bruit = h.bipolaire();
            let clair = bruit - avant;
            avant = bruit;
            gain * ((-t / 0.009).exp() * min(1., i as f32 * 0.5)) * clair
        });
    }

    /// Caisse claire : bruit et note à 190 Hz.
    fn claire(&mut self, debut: i32, gain: f32, h: &mut Hasard) {
        const DUREE: f32 = 0.20;
        let mut avant = 0f32;
        self.frapper(debut, DUREE, 1., |_, t| {
            let bruit = h.bipolaire();
            let clair = bruit - avant * 0.5;
            avant = bruit;
            let fin = borner((DUREE - t) / 0.012, 0., 1.);
            let note = (2. * PI * 190. * t).sin() * 0.65 * (-t / 0.040).exp();
            gain * fin * (clair * 0.75 * (-t / 0.055).exp() + note)
        });
    }

    /// Accord grave et bref, sur les trois premières voix de la nappe.
    fn plaque(&mut self, debut: i32, accord: usize, gain: f32) {
        const DUREE: f32 = 0.16;
        let hz = self.hz;
        let [a, b, c, _] = NAPPES[accord].map(|n| hauteur(n) / hz);
        let mut voix = [(0.13f32, a), (0.47, b), (0.71, c)];
        let coefficient = pole(800., hz);
        let mut filtre = 0f32;
        self.frapper(debut, DUREE, 1., |_, t| {
            let mut somme = 0f32;
            for (phase, pas) in &mut voix {
                *phase = frac(*phase + *pas);
                somme += *phase * 2. - 1.;
            }
            let enveloppe =
                min(1., t / 0.003) * (-t / 0.050).exp() * borner((DUREE - t) / 0.010, 0., 1.);
            filtre += coefficient * (somme * 0.33 * enveloppe - filtre);
            gain * filtre
        });
    }
}

/// Mixage final. Seul le centre est saturé : le grave reste identique des deux
/// côtés. Les fondus servent au premier démarrage et aux jingles.
fn finir(gauche: &[f32], droite: &[f32], entree: bool, sortie: bool, volume: f32) -> Vec<i16> {
    const ECHELLE: f32 = 0.85 * 32767.;
    const CRETE: i32 = 27_851;
    let trames = gauche.len();
    let fondu = (trames / 8).clamp(1, 256);
    let volume = borner(volume, 0., 1.);
    let mut pcm = Vec::with_capacity(trames * 2);
    for (i, (g, d)) in gauche.iter().zip(droite).enumerate() {
        let mut bord = 1f32;
        if entree && i < fondu {
            bord = i as f32 / fondu as f32;
        }
        let reste = trames - 1 - i;
        if sortie && reste < fondu {
            bord = min(bord, reste as f32 / fondu as f32);
        }
        let centre = adoucir(0.5 * (g + d));
        let cote = 0.5 * (g - d);
        for s in [centre + cote, centre - cote] {
            pcm.push(arrondi(s * bord * volume * ECHELLE).clamp(-CRETE, CRETE) as i16);
        }
    }
    pcm
}

/// Échantillons par seconde.
pub fn cadence(haute: bool) -> i32 {
    if haute { 48_000 } else { 24_000 }
}

/// Accord entendu : celui de la dernière mesure construite, moins l'avance.
pub fn accord_courant() -> i32 {
    accord_mesure(DERNIERE.load(Relaxed).saturating_sub(AVANCE).max(0)) as i32
}

/// Mesure stéréo entrelacée. Intensité 0 pour le menu, 1 pour le jeu, 2 avec
/// caisse claire et doubles croches, 3 en demi-temps dubstep.
pub fn mesure(graine: u32, mesure: i32, intensite: i32, haute: bool, volume: f32) -> Vec<i16> {
    DERNIERE.store(mesure, Relaxed);
    let hz = cadence(haute) as f32;
    let trames = arrondi((cadence(haute) * TEMPS) as f32 * 60. / BATTEMENTS_PAR_MINUTE) as usize;
    let niveau = intensite.clamp(0, 3) as usize;
    let accord = accord_mesure(mesure);
    let debut = f64::from(mesure) * trames as f64 / f64::from(hz);
    let par_temps = trames as f32 / TEMPS as f32;
    let mut pistes = Pistes {
        hz,
        gauche: vec![0.; trames],
        droite: vec![0.; trames],
    };

    let caisses: Vec<i32> = match niveau {
        0 => Vec::new(),
        3 => vec![0, arrondi(1.5 * par_temps)],
        _ => (0..TEMPS).map(|t| arrondi(t as f32 * par_temps)).collect(),
    };
    let mut creux = vec![1f32; trames];
    for &c in &caisses {
        creuser(&mut creux, c, hz);
    }

    pistes.nappe(accord, niveau, debut);
    pistes.basse(mesure, &creux, [0.34, 0.62, 0.72, 0.76][niveau]);
    if niveau >= 1 {
        let mut h = Hasard::voix(graine, 0x30B1, accord, 613);
        let gain = [0., 0.22, 0.34, 0.42][niveau];
        pistes.wobble(accord, &mut h, debut, &creux, gain);
        for &c in &caisses {
            pistes.caisse(c, [0., 0.90, 1.00, 1.05][niveau]);
        }
    }

    let mut h = Hasard::voix(graine, 0xA7A7, accord, 977);
    let gain = [0.05, 0.08, 0.13, 0.16][niveau];
    if niveau <= 1 {
        // Contretemps, clairsemés dans le menu.
        for t in 0..TEMPS {
            if niveau == 1 || h.tirer() & 1 == 0 {
                pistes.charleston(arrondi((t as f32 + 0.5) * par_temps), gain, &mut h);
            }
        }
    } else {
        // Doubles croches aux accents tirés au sort.
        for n in 0..16 {
            let accent = if h.tirer() & 7 == 0 { 0.05 } else { 0. };
            let motif = [0.85, 0.65, 1.4, 0.65][n % 4];
            let debut = arrondi(n as f32 * par_temps * 0.25);
            pistes.charleston(debut, gain * motif + accent, &mut h);
        }
        let mut h = Hasard::voix(graine, 0x5A5A, accord, 419);
        let (claires, force): (&[f32], f32) = if niveau == 2 {
            (&[1., 3.], 0.50)
        } else {
            (&[2.], 0.58)
        };
        for t in claires {
            pistes.claire(arrondi(t * par_temps), force, &mut h);
        }
        // Plaques sur certaines croches impaires.
        let mut h = Hasard::voix(graine, 0x57AB, accord, 389);
        let gain = if niveau == 2 { 0.14 } else { 0.18 };
        for n in 0..8 {
            let tirage = h.tirer();
            if n % 2 == 1 && tirage & 7 < 3 {
                pistes.plaque(arrondi(n as f32 * 0.5 * par_temps), accord, gain);
            }
        }
    }
    finir(&pistes.gauche, &pistes.droite, mesure == 0, false, volume)
}

/// Note de jingle : chute, volume et part de scie.
struct Note {
    chute: f32,
    gain: f32,
    scie: f32,
}
struct Jingle {
    hz: f32,
    piste: Vec<f32>,
}
impl Jingle {
    fn a(&self, secondes: f32) -> usize {
        arrondi(secondes * self.hz).max(0) as usize
    }
    fn note(&mut self, debut: usize, hz: f32, n: &Note) {
        let nombre = (n.chute * 5. * self.hz).ceil() as usize;
        let pas = hz / self.hz;
        let mut phase = 0f32;
        for (i, s) in self.piste.iter_mut().skip(debut).take(nombre).enumerate() {
            let t = i as f32 / self.hz;
            phase = frac(phase + pas);
            let timbre = (2. * PI * phase).sin() * (1. - n.scie) + (phase * 2. - 1.) * n.scie;
            let enveloppe = min(1., t / 0.003) * (-t / n.chute).exp();
            *s += n.gain * enveloppe * timbre;
        }
    }
    /// Sinus de hauteur variable, jusqu'à la fin du jingle.
    fn glissade(
        &mut self,
        debut: usize,
        gain: f32,
        hz: impl Fn(f32) -> f32,
        enveloppe: impl Fn(f32) -> f32,
    ) {
        let mut phase = 0f32;
        for (i, s) in self.piste.iter_mut().skip(debut).enumerate() {
            let t = i as f32 / self.hz;
            phase = frac(phase + hz(t) / self.hz);
            *s += gain * enveloppe(t) * (2. * PI * phase).sin();
        }
    }
}

/// Note de la même classe, à six demi-tons au plus de l'ancre.
fn proche(mut note: i32, ancre: i32) -> i32 {
    while note < ancre - 6 {
        note += 12;
    }
    while note > ancre + 6 {
        note -= 12;
    }
    note
}
/// Triade montante : chaque note est la plus proche au-dessus de la précédente.
fn montee(accord: usize, racine: i32) -> [i32; 6] {
    let mut avant = racine - 1;
    [0, 1, 2, 0, 1, 2].map(|degre| {
        let mut note = ACCORDS[accord][degre] - 48;
        while note <= avant {
            note += 12;
        }
        avant = note;
        note
    })
}

/// Jingle stéréo entrelacé ; voir [`genre`]. Un genre inconnu reste muet.
/// Sans mesure, ou avec -1 comme dans l'original, il suit l'accord entendu.
pub fn ponctuation(
    genre: u8,
    graine: u32,
    haute: bool,
    mesure: Option<i32>,
    volume: f32,
) -> Vec<i16> {
    let accord = match mesure {
        None | Some(-1) => accord_courant() as usize,
        Some(m) => accord_mesure(m),
    };
    let hz = cadence(haute) as f32;
    let duree = match genre {
        genre::MANCHE_FINIE => 1.2,
        genre::FIN_DE_PARTIE => 2.,
        genre::VIE_PERDUE => 0.6,
        genre::CLIC => 0.07,
        genre::VALIDER => 0.15,
        genre::RETOUR => 0.12,
        _ => 0.4f32,
    };
    let trames = ((duree * hz).ceil() as usize).max(64);
    let mut j = Jingle {
        hz,
        piste: vec![0.; trames],
    };
    let mut h = Hasard::new(graine, 0xD1CE + u32::from(genre) * 269);
    let basse = hauteur(BASSES[accord]);
    let degre = |t, ancre| ton(accord as i32, t, ancre);

    match genre {
        genre::MANCHE_FINIE => {
            // Deux octaves d'arpège, puis accord majeur et coup de basse.
            let notes = montee(accord, proche(ACCORDS[accord][0], 0));
            for (n, demi_tons) in (0u8..).zip(notes) {
                let debut = j.a(f32::from(n) * 0.085);
                let note = Note {
                    chute: 0.16,
                    gain: 0.24,
                    scie: 0.30,
                };
                j.note(debut, hauteur(demi_tons) * h.desaccord(), &note);
            }
            let impact = j.a(0.55);
            let racine = proche(ACCORDS[accord][0], 12);
            for ecart in [0, 4, 7] {
                let note = Note {
                    chute: 0.30,
                    gain: 0.20,
                    scie: 0.35,
                };
                j.note(impact, hauteur(racine + ecart) * h.desaccord(), &note);
            }
            j.glissade(
                impact,
                0.50,
                |t| basse * (1. + 0.6364 * (-t * 18.).exp()),
                |t| min(1., t / 0.004) * (-t / 0.35).exp(),
            );
        }
        genre::FIN_DE_PARTIE => {
            for (n, demi_tons) in (0u8..).zip(CHUTES[accord]) {
                let debut = j.a(f32::from(n) * 0.42);
                let note = Note {
                    chute: 0.50,
                    gain: 0.26,
                    scie: 0.22,
                };
                j.note(debut, hauteur(demi_tons) * h.desaccord(), &note);
            }
            // La basse perd une octave en deux secondes.
            j.glissade(
                0,
                0.42,
                |t| basse * (-0.34657 * t).exp(),
                |t| min(1., t / 0.25) * (-max(0., t - 0.9) / 0.45).exp(),
            );
        }
        genre::VIE_PERDUE => {
            // Chute de deux scies à un demi-ton l'une de l'autre, et du bruit.
            let base = degre(Ton::Quinte, 340.);
            let (mut a, mut b, mut avant) = (0f32, 0f32, 0f32);
            for (i, s) in j.piste.iter_mut().enumerate() {
                let t = i as f32 / hz;
                let f = base * (-t * 3.2).exp();
                a = frac(a + f / hz);
                b = frac(b + f * 1.059 / hz);
                let timbre = adoucir(((a * 2. - 1.) + (b * 2. - 1.)) * 1.2);
                let bruit = h.bipolaire();
                let clair = bruit - avant;
                avant = bruit;
                let enveloppe = min(1., t / 0.002) * (-t * 5.5).exp();
                *s += enveloppe * (timbre * 0.5 + clair * 0.36 * (-t * 34.).exp());
            }
            j.glissade(
                0,
                0.45,
                |t| basse * (1. + 0.9 * (-t * 16.).exp()),
                |t| min(1., t / 0.003) * (-t / 0.16).exp(),
            );
        }
        genre::SERIE => {
            for (accords, debut, chute, gain) in
                [(SERIES[0], 0., 0.085, 0.22), (SERIES[1], 0.16, 0.10, 0.24)]
            {
                let debut = j.a(debut);
                let note = Note {
                    chute,
                    gain,
                    scie: 0.45,
                };
                for demi_tons in accords[accord] {
                    j.note(debut, hauteur(demi_tons) * h.desaccord(), &note);
                }
            }
        }
        genre::CLIC => {
            let note = Note {
                chute: 0.018,
                gain: 0.50,
                scie: 0.25,
            };
            j.note(0, degre(Ton::Fondamentale, 880.) * h.desaccord(), &note);
        }
        genre::VALIDER => {
            // Quinte, puis neuvième une quinte plus haut.
            for (t, ancre, debut, chute, gain) in [
                (Ton::Quinte, 660., 0., 0.030, 0.42),
                (Ton::Neuvieme, 990., 0.07, 0.035, 0.50),
            ] {
                let note = Note {
                    chute,
                    gain,
                    scie: 0.25,
                };
                j.note(j.a(debut), degre(t, ancre) * h.desaccord(), &note);
            }
        }
        genre::RETOUR => {
            let repos = degre(Ton::Fondamentale, 470.);
            let desaccord = h.desaccord();
            j.glissade(
                0,
                0.50,
                |t| repos * (1. + 0.64 * (-t * 14.).exp()) * desaccord,
                |t| min(1., t / 0.002) * (-t / 0.045).exp(),
            );
        }
        _ => {}
    }
    finir(&j.piste, &j.piste, true, true, volume)
}

// Contrôles de RicocheySynthMusicTests.cpp.
#[cfg(test)]
mod tests {
    use super::*;

    fn crete(pcm: &[i16]) -> i32 {
        pcm.iter().map(|&s| i32::from(s).abs()).max().unwrap_or(0)
    }
    /// Énergie de `canal` après `poles` passe-bas à 90 Hz, puis sans filtre.
    fn energies(pcm: &[i16], poles: usize, canal: impl Fn(f64, f64) -> f64) -> [f64; 2] {
        let signal: Vec<f64> = pcm
            .chunks_exact(2)
            .map(|s| canal(f64::from(s[0]), f64::from(s[1])))
            .collect();
        let alpha = 1. - (-2. * std::f64::consts::PI * 90. / 48_000.).exp();
        let mut filtre = vec![0f64; poles];
        let mut somme = [0f64; 2];
        for s in signal {
            let mut x = s;
            for f in &mut filtre {
                *f += alpha * (x - *f);
                x = *f;
            }
            somme[0] += x * x;
            somme[1] += s * s;
        }
        somme
    }

    #[test]
    fn longueur_et_crete_des_mesures() {
        for (haute, trames) in [(true, 82_286), (false, 41_143)] {
            for intensite in 0..=3 {
                let pcm = mesure(0x1234_5678, 1, intensite, haute, 1.);
                assert_eq!(pcm.len(), trames * 2);
                assert!((1500..=27_852).contains(&crete(&pcm)));
            }
        }
    }
    #[test]
    fn graine_et_progression() {
        let reference = mesure(0xDEAD_BEEF, 3, 2, true, 1.);
        assert!(reference == mesure(0xDEAD_BEEF, 3, 2, true, 1.));
        assert!(reference != mesure(0xDEAD_BEF0, 3, 2, true, 1.));
        let quatre = [0, 1, 2, 3].map(|m| mesure(0x0BAD_F00D, m, 1, false, 1.));
        for i in 0..4 {
            assert!(quatre[..i].iter().all(|autre| *autre != quatre[i]));
        }
    }
    #[test]
    fn grave_present_et_centre() {
        for (m, intensite, seuil) in [(0, 2, 0.30), (1, 2, 0.30), (3, 2, 0.30), (0, 0, 0.45)] {
            let pcm = mesure(0xF00D_BA55, m, intensite, true, 1.);
            let [bas, total] = energies(&pcm, 1, |g, d| 0.5 * (g + d));
            assert!((bas / total).sqrt() > seuil);
        }
        for intensite in 0..=3 {
            let pcm = mesure(0xD07E_BA55, 2, intensite, true, 1.);
            let [cote, _] = energies(&pcm, 2, |g, d| g - d);
            let [centre, _] = energies(&pcm, 2, |g, d| g + d);
            assert!((cote / centre).sqrt() <= 0.0316);
        }
    }
    #[test]
    fn jingles() {
        let trames = [57_600, 96_000, 28_800, 19_200, 3_360, 7_200, 5_760];
        for (genre, attendu) in (0u8..).zip(trames) {
            let pcm = ponctuation(genre, 0x7157_A11C, true, Some(0), 1.);
            assert!(pcm.len().abs_diff(attendu * 2) <= 2);
            assert!((1500..=27_852).contains(&crete(&pcm)));
            assert_eq!(crete(&ponctuation(genre, 7, false, Some(0), 0.)), 0);
        }
        assert_eq!(crete(&ponctuation(7, 1, true, Some(0), 1.)), 0);
    }
}
