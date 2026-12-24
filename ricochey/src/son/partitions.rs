//! Les trois partitions jouées par-dessus le fond (`PartitionArcade.hpp`) et
//! les caps de l'Infini. Basse, ligne haute, batterie et timbre diffèrent ; la
//! grille est commune, pour les fondus d'une partition à l'autre.
use crate::musique::{
    ricochey_lisse as lisse, ricochey_subdivision as subdivision, ricochey_tonalite as tonalite,
};

/// Caps de l'horloge musicale, dans l'ordre de l'original.
pub mod cap {
    pub const SILENCE: i32 = 0;
    pub const ESSAIM: i32 = 6;
    pub const INVERSION: i32 = 7;
    pub const ARRIVEE: i32 = 8;
    pub const OBSERVATOIRE: i32 = 9;
    pub const AZUR: i32 = 10;
    pub const REACTEUR: i32 = 12;
    pub const HORIZON: i32 = 13;
    pub const DUEL: i32 = 14;
    pub const DELIVRANCE: i32 = 15;
    pub const QUAI_NEON: i32 = 16;
    pub const DIODE: i32 = 17;
    pub const CANAL_CRT: i32 = 18;
    pub const SALLE_RELAIS: i32 = 19;
    pub const SILOS: i32 = 20;
    pub const HALO: i32 = 21;
    pub const RELAIS_TRANSMISSION: i32 = 22;
}

/// Cap de chaque atelier de l'Infini.
pub const ATELIERS_INFINI: [i32; 6] = [
    cap::QUAI_NEON,
    cap::DIODE,
    cap::CANAL_CRT,
    cap::SALLE_RELAIS,
    cap::SILOS,
    cap::HALO,
];
/// Cap d'un atelier, le silence hors de la table.
pub fn intention_infini(atelier: i32) -> i32 {
    let connu = usize::try_from(atelier)
        .ok()
        .and_then(|a| ATELIERS_INFINI.get(a));
    connu.copied().unwrap_or(cap::SILENCE)
}
/// Un bit par cap de l'Infini, comme les relevés d'atelier.
pub fn masque_infini() -> u32 {
    ATELIERS_INFINI.iter().fold(0, |m, c| m | 1 << c)
}

pub const PARTITIONS: usize = 3;

/// Le fond du menu, puis les trois morceaux originaux.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Morceau {
    Fond,
    Bande,
    Cathode,
    Orbite,
}
impl Morceau {
    pub const PARTITIONS: [Self; PARTITIONS] = [Self::Bande, Self::Cathode, Self::Orbite];
    /// Morceau joué sous un cap. Un cap inconnu joue la Bande.
    pub fn du_cap(c: i32) -> Self {
        use cap::*;
        match c {
            SILENCE => Self::Fond,
            CANAL_CRT | SILOS | ESSAIM | INVERSION | DUEL | REACTEUR | RELAIS_TRANSMISSION => {
                Self::Cathode
            }
            HALO | HORIZON | ARRIVEE | OBSERVATOIRE | DELIVRANCE | AZUR => Self::Orbite,
            _ => Self::Bande,
        }
    }
    /// Rang de sa partition, `None` pour le fond seul.
    pub fn piste(self) -> Option<usize> {
        (self as usize).checked_sub(1)
    }
    pub fn bit(self) -> u32 {
        1 << self as u32
    }
}

/// Bruit blanc reproductible, de -1 à 1.
pub fn grain(echantillon: u32) -> f32 {
    const M: u32 = 0x045d_9f3b;
    let n = echantillon.wrapping_add(1).wrapping_mul(M);
    let n = (n ^ (n >> 16)).wrapping_mul(M);
    (((n ^ (n >> 16)) & 65535) as i32 - 32768) as f32 * (1. / 32768.)
}
/// Attaque en un dixième de case, puis relâchement.
pub fn enveloppe(p: f32, relache: f32) -> f32 {
    lisse(p * 0.16 * 60.) * lisse((1. - p) * relache)
}

const BASSES: [[i8; 16]; PARTITIONS] = [
    [0, -1, 0, 2, 0, -1, 3, -1, 0, 2, -1, 0, 0, -1, 1, -1],
    [0, 0, -1, 2, -1, 0, 1, -1, 0, -1, 0, 3, 0, 0, -1, 2],
    [0, -1, -1, -1, 2, -1, -1, -1, 0, -1, -1, -1, 3, -1, -1, -1],
];
/// Deux phrases par morceau, alternées toutes les deux mesures.
const THEMES: [[[i8; 16]; 2]; PARTITIONS] = [
    [
        [-1, -1, 0, -1, 2, -1, -1, 3, -1, -1, 2, -1, 1, -1, 0, -1],
        [-1, 3, -1, -1, 2, -1, 1, -1, -1, 3, -1, -1, 1, -1, -1, 0],
    ],
    [
        [0, 2, 3, -1, 2, 1, -1, 3, 0, -1, 1, 2, -1, 3, 2, -1],
        [3, -1, 2, 0, -1, 1, 2, -1, 3, 2, -1, 3, 0, -1, 1, 2],
    ],
    [
        [-1, 2, -1, -1, -1, -1, 3, -1, -1, -1, 1, -1, -1, -1, 0, -1],
        [-1, -1, 3, -1, -1, -1, 2, -1, -1, 0, -1, -1, -1, -1, 1, -1],
    ],
];
const GROSSES_CAISSES: [u32; PARTITIONS] = [0x1111, 0x2141, 0x0101];
const CAISSES_CLAIRES: [u32; PARTITIONS] = [0x1010, 0x1080, 0x1000];
const CHARLESTONS: [u32; PARTITIONS] = [0x5555, 0xaaaa, 0x0444];

/// Un échantillon stéréo d'une partition, de -1 à 1 environ. Silence pour le
/// fond, hors de la mesure et sous seize échantillons.
pub fn synthese(
    m: Morceau,
    mesure: i32,
    echantillon: i32,
    duree: i32,
    frequence: i32,
    accord: &[f32; 4],
) -> [f32; 2] {
    let Some(style) = m.piste() else {
        return [0.; 2];
    };
    if duree < 16 || frequence <= 0 {
        return [0.; 2];
    }
    let g = subdivision(echantillon, duree);
    if g.longueur == 0 {
        return [0.; 2];
    }
    let p = g.local as f32 / (g.longueur - 1) as f32;
    let t = g.local as f32 / frequence as f32;
    let case = g.index as usize & 15;
    let bit = 1u32 << case;
    let degre = |n: i8| usize::try_from(n).ok();
    let basse = degre(BASSES[style][case]).map_or(0., |b| {
        let (relache, forme) = if style == 1 { (3.8, 0.33) } else { (2.5, 0.15) };
        0.20 * enveloppe(p, relache) * tonalite(t * accord[b] * 0.25, forme)
    });
    let phrase = (mesure >> 1) as usize & 1;
    let note = degre(THEMES[style][phrase][case]).map_or(0., |n| {
        let (octave, forme) = match style {
            1 => (2., 0.75),
            2 => (1., 0.04),
            _ => (1., 0.25),
        };
        enveloppe(p, 2.1) * 0.12 * tonalite(t * (accord[n] * octave), forme)
    });
    let halo = if style == 2 {
        0.105
            * lisse(p * 3.)
            * lisse((1. - p) * 2.1)
            * (0.6 * tonalite(t * accord[0] * 0.5, 0.03)
                + 0.4 * tonalite(t * accord[2] * 0.5, 0.03))
    } else {
        0.
    };
    let mut percussions = 0.;
    if GROSSES_CAISSES[style] & bit != 0 {
        let chute = 1. - p;
        percussions +=
            0.23 * lisse(p * 42.) * chute * chute * tonalite(t * (51. + 43. * chute), 0.06);
    }
    let hasard = (echantillon as u32).wrapping_add((mesure as u32).wrapping_mul(6211));
    if CAISSES_CLAIRES[style] & bit != 0 {
        percussions += 0.116 * enveloppe(p, 4.) * (1. - p) * (1. - p) * grain(hasard);
    }
    if CHARLESTONS[style] & bit != 0 {
        percussions += 0.031
            * enveloppe(p, 4.)
            * (1. - p)
            * (grain(hasard) - grain(hasard.wrapping_add(1)))
            * 0.5;
    }
    let base = basse + percussions + halo;
    let (gauche, droite) = if case & 1 != 0 {
        (0.88, 0.63)
    } else {
        (0.63, 0.88)
    };
    [base + note * gauche, base + note * droite]
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn morceaux_des_caps() {
        let orbites = (0..23).filter(|c| Morceau::du_cap(*c) == Morceau::Orbite);
        assert_eq!(orbites.collect::<Vec<_>>(), [8, 9, 10, 13, 15, 21]);
        assert_eq!(Morceau::du_cap(0).piste(), None);
        assert_eq!(Morceau::du_cap(-4), Morceau::Bande);
        assert_eq!(Morceau::du_cap(22).piste(), Some(1));
        assert_eq!(Morceau::Orbite.bit(), 8);
    }
    #[test]
    fn ateliers_de_l_infini() {
        assert_eq!([-1, 0, 3, 5, 6].map(intention_infini), [0, 16, 19, 21, 0]);
        assert_eq!(masque_infini(), 0b11_1111 << 16);
    }
    #[test]
    fn silences_et_bornes() {
        let accord = [220., 261.63, 329.63, 246.94];
        for (m, echantillon, duree, hz) in [
            (Morceau::Fond, 5, 1000, 48000),
            (Morceau::Bande, 5, 15, 48000),
            (Morceau::Bande, 1000, 1000, 48000),
            (Morceau::Bande, -1, 1000, 48000),
            (Morceau::Orbite, 5, 1000, 0),
        ] {
            assert_eq!(synthese(m, 0, echantillon, duree, hz, &accord), [0.; 2]);
        }
        for m in Morceau::PARTITIONS {
            for i in 0..82286 {
                let [g, d] = synthese(m, 3, i, 82286, 48000, &accord);
                assert!(g.abs() < 0.8 && d.abs() < 0.8, "{m:?} {i} : {g} {d}");
            }
        }
        assert!((0..9999).all(|n| grain(n).abs() <= 1.));
    }
}
