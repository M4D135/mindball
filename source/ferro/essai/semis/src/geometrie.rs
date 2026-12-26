//! Maillage commun de Trip pour Metal et Direct3D. Consommé uniquement au chargement.
use std::sync::OnceLock;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Sommet {
    position: [f32; 3],
    normale: [f32; 3],
}

const RAYON: f32 = 0.068;
const PLAT: f32 = 0.5 - RAYON;
const GRILLE: [f32; 6] = [-0.5, -PLAT - 0.027, -PLAT, PLAT, PLAT + 0.027, 0.5];
const TAILLE: usize = 6 * 5 * 5 * 6;

fn maillage() -> Box<[Sommet]> {
    let mut sommets = Vec::with_capacity(TAILLE);
    for axe in 0..3 {
        for signe in [-1.0_f32, 1.0] {
            let point = |a: usize, b: usize| {
                let mut v = [0.0; 3];
                v[axe] = 0.5 * signe;
                v[(axe + 1) % 3] = GRILLE[a];
                v[(axe + 2) % 3] = GRILLE[b];
                let mut position = v.map(|x| x.clamp(-PLAT, PLAT));
                let mut normale = [0.0; 3];
                let mut norme = 0.0;
                for i in 0..3 {
                    normale[i] = v[i] - position[i];
                    norme += normale[i] * normale[i];
                }
                let norme = norme.sqrt();
                for i in 0..3 {
                    normale[i] /= norme;
                    position[i] += RAYON * normale[i];
                }
                Sommet { position, normale }
            };
            for i in 0..5 {
                for j in 0..5 {
                    let a = point(i, j);
                    let b = point(i + 1, j);
                    let c = point(i + 1, j + 1);
                    let d = point(i, j + 1);
                    sommets.extend(if signe > 0.0 {
                        [a, b, c, a, c, d]
                    } else {
                        [a, c, b, a, d, c]
                    });
                }
            }
        }
    }
    assert_eq!(sommets.len(), TAILLE);
    sommets.into_boxed_slice()
}

/// Les 900 sommets sont immuables et restent valides jusqu'à la fin du processus.
#[unsafe(no_mangle)]
pub extern "C" fn trip_bloc_biseaute() -> *const Sommet {
    static BLOC: OnceLock<Box<[Sommet]>> = OnceLock::new();
    BLOC.get_or_init(maillage).as_ptr()
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn bloc_identique_au_modele_ferro() {
        let m = maillage();
        assert_eq!(m.len(), 900);
        assert_eq!(std::mem::size_of::<Sommet>(), 24);
        // FNV-1a des 5 400 flottants de référence, en ordre de dessin, avant le portage.
        let mut signature = 2166136261_u32;
        for v in m.iter() {
            for x in v.position.into_iter().chain(v.normale) {
                for octet in x.to_le_bytes() {
                    signature = (signature ^ u32::from(octet)).wrapping_mul(16777619);
                }
            }
        }
        assert_eq!(signature, 0x85849a8d);
        assert_eq!(trip_bloc_biseaute(), trip_bloc_biseaute());
    }
}
