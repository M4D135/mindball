//! Onde de choc sur les parois (`ReliefParoi.hpp`) : grille, tranche touchée
//! et copie de la partie scalaire du nuanceur.
//!
//! Le relief diffère entre les deux clients. `crate::paroi` découpe les
//! blocs ; il refait `face` et `zone` à sa façon pour deux ondes.
use super::{Plateforme, Sommet};
use crate::nombres::{borner, max_std, min_std, sinus_cosinus};
use ferro_rendu::V4;

pub const VITESSE: f32 = 2030.;
/// Grille de la peau des capsules, commune aux deux clients.
pub const PEAU: (u16, u16) = (14, 72);

/// Mesures propres à chaque client.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Reglage {
    /// Mailles en travers et en long.
    pub grille: (u16, u16),
    pub profondeur_max: f32,
    pub train: f32,
}
/// Montée du front, Windows seulement.
pub const ENTREE: f32 = 58.;
impl Reglage {
    pub const fn de(plateforme: Plateforme) -> Self {
        match plateforme {
            Plateforme::Mac => Self {
                grille: (24, 104),
                profondeur_max: 26.,
                train: 368.,
            },
            Plateforme::Windows => Self {
                grille: (16, 144),
                profondeur_max: 68.,
                train: 295.,
            },
        }
    }
}

pub fn rayon(age: f32) -> f32 {
    VITESSE * borner(age, 0., 1.)
}
/// Rayon et marge du joint, qui n'avance jamais la crête.
pub fn portee(phase: f32) -> f32 {
    rayon(phase - 0.001) + 52.
}
/// Grille en coordonnées [-0,5 ; 0,5], relevée par le nuanceur.
pub fn maillage(nt: u16, nz: u16) -> Vec<Sommet> {
    let mut m = Vec::with_capacity(usize::from(nt) * usize::from(nz) * 6);
    let point = |i: u16, j: u16| Sommet {
        p: V4([
            i as f32 / f32::from(nt) - 0.5,
            j as f32 / f32::from(nz) - 0.5,
            0.,
            0.,
        ]),
        n: V4([0., 0., 1., 0.]),
    };
    for j in 0..nz {
        for i in 0..nt {
            for (di, dj) in [(0, 0), (1, 0), (1, 1), (0, 0), (1, 1), (0, 1)] {
                m.push(point(i + di, j + dj));
            }
        }
    }
    m
}

/// Tranche en Z ; vide quand `fin` ne dépasse pas `debut`.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Intervalle {
    pub debut: f32,
    pub fin: f32,
}
/// Tranche d'une paroi que l'onde peut soulever. `face` vaut ±1 sur les côtés,
/// ±2 au plafond et au sol ; `onde.w` est l'âge.
pub fn zone(centre: V4, taille: V4, face: i32, onde: V4) -> Intervalle {
    let [cx, cy, cz, _] = centre.0;
    let [tx, ty, tz, _] = taille.0;
    let [ox, oy, oz, age] = onde.0;
    let cote = face.abs() == 1;
    let signe = if face < 0 { -1. } else { 1. };
    let plan = if cote {
        cx - signe * 0.5 * tx
    } else {
        cy - signe * 0.5 * ty
    };
    let normal = plan - if cote { ox } else { oy };
    let largeur = if cote { ty } else { tx } * 0.5;
    let ecart = if cote { oy - cy } else { ox - cx };
    let travers = max_std(0., ecart.abs() - largeur);
    let r = portee(age);
    let z2 = r * r - normal * normal - travers * travers;
    if z2 <= 0. {
        return Intervalle::default();
    }
    let dz = z2.sqrt();
    Intervalle {
        debut: max_std(cz - tz * 0.5, oz - dz),
        fin: min_std(cz + tz * 0.5, oz + dz),
    }
}
/// Face touchée, ou 0. Les vitrages de serre et leur fond restent rigides.
pub fn face(centre: V4, taille: V4, demi: V4, onde: V4) -> i32 {
    if onde.0[3] <= 0. || taille.0[2] <= 180. {
        return 0;
    }
    let touche = |i: usize| taille.0[i] <= 5. && (centre.0[i].abs() - demi.0[i]).abs() <= 4.;
    let cote = |i: usize| if centre.0[i] < 0. { -1 } else { 1 };
    let f = if touche(0) {
        cote(0)
    } else if touche(1) {
        2 * cote(1)
    } else {
        return 0;
    };
    let portion = zone(centre, taille, f, onde);
    if portion.fin > portion.debut { f } else { 0 }
}

/// Amplitude et pentes du relief en un point.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Profil {
    pub profondeur: f32,
    pub radiale: f32,
    pub transversale: f32,
    pub longitudinale: f32,
}
pub fn doux(t: f32) -> f32 {
    let t = borner(t, 0., 1.);
    t * t * (3. - 2. * t)
}
pub fn pente(t: f32) -> f32 {
    if t <= 0. || t >= 1. {
        0.
    } else {
        6. * t * (1. - t)
    }
}
/// Copie de la partie scalaire du nuanceur, à `distance` de l'impact et aux
/// distances `bord` et `joint` des arêtes.
pub fn profil(plateforme: Plateforme, distance: f32, age: f32, bord: f32, joint: f32) -> Profil {
    if age <= 0. || age >= 1. || bord <= 0. || joint <= 0. {
        return Profil::default();
    }
    let reglage = Reglage::de(plateforme);
    // Front causal : rien ne bouge hors du rayon.
    let retard = rayon(age) - distance;
    if retard <= 0. || retard >= reglage.train {
        return Profil::default();
    }
    let (b, j) = (bord / 46., joint / 52.);
    let (w, u) = (doux(b), doux(j));
    match plateforme {
        Plateforme::Mac => {
            let (mut crete, mut radiale) = (0., 0.);
            for (centre, demi, poids) in [(56., 50., 1.), (184., 52., 0.72), (312., 54., 0.48)] {
                let u = (retard - centre) / demi;
                let noyau = max_std(0., 1. - u * u);
                crete += poids * noyau * noyau;
                radiale += poids * 4. * u * noyau / demi;
            }
            let temps = doux(age / 0.038) * (1. - doux((age - 0.67) / 0.33));
            let a = reglage.profondeur_max * temps;
            Profil {
                profondeur: a * w * u * crete,
                radiale: a * w * u * radiale,
                transversale: a * pente(b) / 46. * u * crete,
                longitudinale: a * w * pente(j) / 52. * crete,
            }
        }
        Plateforme::Windows => {
            let (avance, sortie) = (retard / ENTREE, (retard - 88.) / (reglage.train - 88.));
            let (debut, fin) = (doux(avance), 1. - doux(sortie));
            let temps = doux(age / 0.035) * (1. - doux((age - 0.62) / 0.38));
            let (sin, cos) = sinus_cosinus((retard - 58.) * 0.021);
            let (bosse, enveloppe) = (0.55 + 0.45 * cos, debut * fin);
            let a = reglage.profondeur_max * temps;
            let radiale = -(pente(avance) / ENTREE * fin
                - debut * pente(sortie) / (reglage.train - 88.))
                * bosse
                + enveloppe * 0.45 * 0.021 * sin;
            Profil {
                profondeur: a * w * u * enveloppe * bosse,
                radiale: a * w * u * radiale,
                transversale: a * pente(b) / 46. * u * enveloppe * bosse,
                longitudinale: a * w * pente(j) / 52. * enveloppe * bosse,
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn faces_touchees() {
        let v = |x, y, z, w| V4([x, y, z, w]);
        let (monde, onde) = (v(402., 260., 0., 0.), v(100., 0., 2130., 0.34));
        let (cote, sol) = (v(4., 520., 10000., 0.), v(804., 4., 10000., 0.));
        assert_eq!(face(v(404., 0., 5000., 0.), cote, monde, onde), 1);
        assert_eq!(face(v(-404., 0., 5000., 0.), cote, monde, onde), -1);
        assert_eq!(face(v(0., -262., 5000., 0.), sol, monde, onde), -2);
        assert_eq!(face(v(0., 262., 5000., 0.), sol, monde, onde), 2);
        assert_eq!(face(v(705., 0., 5000., 0.), cote, monde, onde), 0);
        assert_eq!(face(v(404., 0., 21000., 0.), cote, monde, onde), 0);
    }
    #[test]
    fn front_causal() {
        for p in [Plateforme::Mac, Plateforme::Windows] {
            for i in 1..100u8 {
                let age = f32::from(i) / 100.;
                assert_eq!(profil(p, rayon(age) + 0.01, age, 125., 640.).profondeur, 0.);
            }
        }
        let train = |retard: f32| {
            profil(Plateforme::Mac, rayon(0.28) - retard, 0.28, 125., 640.).profondeur
        };
        assert!(train(56.) > 25. && train(184.) > 18. && train(312.) > 12.);
        assert_eq!((train(120.), train(248.)), (0., 0.));
    }
}
