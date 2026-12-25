//! Quatre couches du Voyage, en contrepoint des partitions (`CouchesVoyage.hpp`).
//!
//! Toutes suivent l'accord et la grille de la mesure consommée, sans horloge
//! supplémentaire. Le silence aux deux extrémités de chaque croche permet de
//! changer de combinaison en cours de mesure sans couper une note.
use super::producteur::FREQUENCE;
use crate::mirage::Stereo;
use crate::musique::{Grille, ricochey_lisse as lisse, ricochey_tonalite as tonalite};

pub const CALME: u32 = 1;
pub const POUSSEE: u32 = 2;
pub const CAPSULE: u32 = 4;
pub const OBJECTIF: u32 = 8;

/// Un échantillon stéréo des couches demandées par `masque`.
pub fn jouer(
    masque: u32,
    mesure: i32,
    index: i32,
    longueur: i32,
    g: Grille,
    accord: &[f32; 4],
) -> Stereo {
    if !(0..16).contains(&g.index) {
        return Stereo::default();
    }
    let croche = g.index / 2;
    let debut = (croche * longueur + 7) / 8;
    let fin = ((croche + 1) * longueur + 7) / 8;
    let t = (index - debut) as f32 / FREQUENCE as f32;
    let reste = (fin - 1 - index) as f32 / FREQUENCE as f32;
    let s = g.local as f32 / FREQUENCE as f32;
    let queue = (g.longueur - 1 - g.local) as f32 / FREQUENCE as f32;
    let mut voix = Stereo::default();
    if masque & CALME != 0 {
        // Deux voicings alternés, notes longues derrière la ligne de tête.
        const RENVERSEMENTS: [[i32; 8]; 2] =
            [[0, 2, 1, -1, 3, 2, -1, 1], [2, -1, 3, 1, 2, -1, 1, 0]];
        let n = RENVERSEMENTS[(mesure & 1) as usize][croche as usize];
        if n >= 0 {
            let souffle = 0.061 * lisse(t / 0.052) * lisse(reste / 0.096);
            let a = tonalite(t * accord[n as usize] * 0.25, 0.);
            let b = tonalite(t * accord[(n + 2) as usize % 4] * 0.50, 0.);
            voix.gauche += souffle * (0.74 * a + 0.26 * b);
            voix.droite += souffle * (0.45 * a + 0.55 * b);
        }
    }
    if masque & POUSSEE != 0 {
        // Basse en doubles croches, décalée de deux cases à la réponse.
        const MARCHE: [i32; 16] = [0, 2, -1, 0, 3, 0, 1, -1, 0, -1, 2, 1, 0, 3, -1, 2];
        let n = MARCHE[((g.index + 2 * (mesure & 1)) % 16) as usize];
        if n >= 0 {
            let pulse = 0.112 * lisse(s / 0.007) * lisse(queue / 0.078);
            let grave = tonalite(s * accord[n as usize] * 0.125, 0.06);
            let timbre = tonalite(s * accord[n as usize] * 0.5, 0.28) * lisse(queue / 0.10);
            voix.gauche += pulse * (0.80 * grave + 0.20 * timbre);
            voix.droite += pulse * (0.80 * grave + 0.14 * timbre);
        }
    }
    if masque & CAPSULE != 0 {
        // Réponse claire en éventail sur les deux canaux.
        const ARP: [i32; 8] = [0, 2, 3, 1, 2, 1, 3, 0];
        let h = s
            * accord[ARP[(g.index % 8) as usize] as usize]
            * if g.index & 1 != 0 { 1. } else { 2. };
        let cloche = 0.083
            * lisse(s / 0.008)
            * lisse(queue / 0.10)
            * (0.75 * tonalite(h, 0.) + 0.25 * tonalite(2. * h, 0.13));
        voix.gauche += cloche * if g.index & 1 != 0 { 0.42 } else { 1. };
        voix.droite += cloche * if g.index & 1 != 0 { 1. } else { 0.42 };
    }
    if masque & OBJECTIF != 0 {
        // Ostinato en 3+3+2, soutenu par un coup grave aux points d'appui.
        const APPEL: [i32; 8] = [0, -1, 3, 2, -1, 3, 1, -1];
        let n = APPEL[croche as usize];
        if n >= 0 {
            let impact = if croche == 0 || croche == 3 || croche == 6 {
                0.086
                    * lisse(t / 0.005)
                    * lisse(reste / 0.18)
                    * tonalite(t * (54. + 32. * reste), 0.03)
            } else {
                0.
            };
            let reponse = 0.058
                * lisse(t / 0.018)
                * lisse(reste / 0.16)
                * tonalite(t * accord[n as usize] * 0.5, 0.14);
            voix.gauche += impact + 0.70 * reponse;
            voix.droite += impact + reponse;
        }
    }
    voix
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn silence_sans_couche_et_sans_note() {
        let accord = [220., 261.63, 329.63, 246.94];
        let g = Grille {
            index: 0,
            local: 0,
            longueur: 100,
        };
        assert_eq!(jouer(0, 0, 0, 100, g, &accord), Stereo::default());
        // Croche 3, mesure paire : ni renversement ni appel.
        let g = Grille {
            index: 6,
            local: 0,
            longueur: 100,
        };
        assert_eq!(
            jouer(CALME | OBJECTIF, 0, 0, 100, g, &accord),
            Stereo::default()
        );
        // Grille hors domaine : silence, pas de panique.
        for index in [-1, 16, 100] {
            let g = Grille {
                index,
                local: 0,
                longueur: 100,
            };
            assert_eq!(jouer(15, 0, 0, 100, g, &accord), Stereo::default());
        }
    }
}
