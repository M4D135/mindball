//! Flux de contrôle du séquenceur, lu par controles/comparer-sequenceur.sh.
//! Même suite d'appels que controles/sequenceur-c1.cpp, et que
//! controles/sequenceur-son-c1.cpp pour la partie 10. Paramètre : partie 0 à 11.
use ricochey::{
    bruitages::{Ton, accord_mesure, ton},
    sequenceur::{accord_courant, cadence, genre, mesure, ponctuation},
};
use std::io::{BufWriter, Result, StdoutLock, Write, stdout};

struct Hasard(u32);
impl Hasard {
    fn tirer(&mut self) -> u32 {
        self.0 = self.0.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);
        self.0 >> 8
    }
    fn graine(&mut self) -> u32 {
        self.tirer().wrapping_mul(257)
    }
    fn h(&mut self) -> f32 {
        self.tirer() as f32 / 16_777_216.
    }
}

struct Flux {
    sortie: BufWriter<StdoutLock<'static>>,
    octets: usize,
}
impl Flux {
    fn ecrire(&mut self, x: &[u8]) -> Result<()> {
        self.octets += x.len();
        self.sortie.write_all(x)
    }
    fn son(&mut self, haute: bool, pcm: &[i16]) -> Result<()> {
        for x in [cadence(haute), 2, pcm.len() as i32, accord_courant()] {
            self.ecrire(&x.to_le_bytes())?;
        }
        self.pcm(pcm)
    }
    fn pcm(&mut self, pcm: &[i16]) -> Result<()> {
        let octets: Vec<u8> = pcm.iter().flat_map(|s| s.to_le_bytes()).collect();
        self.ecrire(&octets)
    }
    fn mesure(&mut self, graine: u32, m: i32, niveau: i32, haute: bool, volume: f32) -> Result<()> {
        self.son(haute, &mesure(graine, m, niveau, haute, volume))
    }
    fn jingle(
        &mut self,
        genre: u8,
        graine: u32,
        haute: bool,
        m: Option<i32>,
        volume: f32,
    ) -> Result<()> {
        self.son(haute, &ponctuation(genre, graine, haute, m, volume))
    }
}

fn main() -> Result<()> {
    let partie: i32 = std::env::args()
        .nth(1)
        .and_then(|p| p.parse().ok())
        .expect("partie 0 à 11");
    let mut f = Flux {
        sortie: BufWriter::new(stdout().lock()),
        octets: 0,
    };
    let mut g = Hasard(77);
    let volumes = [1., 0., 0.72, -0.5, 3., f32::INFINITY];
    match partie {
        0..8 => {
            for m in 0..512 {
                let graine = 0x52C0_7E1F + (m >> 3) as u32;
                f.mesure(graine, m, partie & 3, partie < 4, 1.)?;
            }
        }
        8 => {
            const FIN: i32 = i32::MAX;
            let bornes = [
                0,
                1,
                2,
                3,
                -1,
                -2,
                -3,
                -4,
                -5,
                FIN,
                FIN - 1,
                -FIN,
                i32::MIN,
                100_000,
                99_999,
            ];
            let mut k = 0;
            for m in bornes {
                for q in 0..4 {
                    f.mesure(g.graine(), m, q, k % 2 != 0, 1.)?;
                    k += 1;
                }
            }
            for graine in [0, 1, 0xffff_ffff, 0x8000_0000] {
                for q in -1..5 {
                    k += 1;
                    f.mesure(graine, k - 1, q, k % 3 == 0, volumes[k as usize % 6])?;
                }
            }
            for i in 0..500 {
                let graine = g.graine();
                let m = (g.tirer() >> (i % 22)) as i32 - 40;
                let q = (g.tirer() % 8) as i32 - 2;
                let volume = if i % 3 != 0 { g.h() * 1.3 - 0.1 } else { 1. };
                f.mesure(graine, m, q, i % 2 != 0, volume)?;
            }
        }
        10 => {
            // Le fil de synthèse du client : fond du jeu et jingles des menus.
            for m in 0..512 {
                let mut sons = vec![mesure(0x52C0_7E1F + (m >> 3) as u32, m, 1, true, 1.)];
                let graine = 0x0BAD_B0B1 ^ (m * 205 + m % 7) as u32;
                for jingle in [genre::CLIC, genre::VALIDER, genre::RETOUR] {
                    sons.push(ponctuation(jingle, graine, true, Some(m), 1.));
                }
                for pcm in sons {
                    f.ecrire(&(pcm.len() as i32).to_le_bytes())?;
                    f.pcm(&pcm)?;
                }
            }
        }
        11 => {
            // Longue partie, puis bornes : mesures lointaines, volumes minuscules,
            // genres inconnus et accord entendu après une mesure extrême.
            for m in 512..1024 {
                f.mesure(0x52C0_7E1F + (m >> 3) as u32, m, 1, true, 1.)?;
            }
            const PETIT: i32 = i32::MIN;
            const GRAND: i32 = i32::MAX;
            g = Hasard(20_261_222);
            for k in 10..31 {
                for d in -1..3 {
                    f.mesure(g.graine(), (1 << k) + d, (k + d) & 3, k % 2 != 0, 1.)?;
                }
            }
            let volumes = [1., 1e-40, -0., 0.999_999_94, 0.5, 1e-5];
            let mut i = 0usize;
            for m in [
                PETIT,
                PETIT + 1,
                PETIT + 2,
                GRAND,
                GRAND - 1,
                GRAND - 2,
                -2,
                -3,
                -4,
                -5,
                0,
                1,
                2,
                3,
            ] {
                f.mesure(g.graine(), m, i as i32 & 3, false, volumes[i % 6])?;
                for genre in [0, 1, 2, 3, 4, 5, 6, 7, 128, 255] {
                    for haute in [false, true] {
                        f.jingle(genre, g.graine(), haute, Some(m), volumes[i % 6])?;
                        f.jingle(genre, g.graine(), !haute, None, 1.)?;
                        i += 1;
                    }
                }
            }
        }
        _ => {
            for m in -3..12i32 {
                f.mesure(m as u32, m, 0, false, 1.)?;
                for genre in 0..9 {
                    let graine = (m * 31 + i32::from(genre)) as u32;
                    f.jingle(genre, graine, genre % 2 != 0, None, 1.)?;
                }
            }
            for i in 0..9000i32 {
                let graine = if i % 50 != 0 {
                    g.graine()
                } else {
                    (i / 50) as u32
                };
                let m = if i / 18 % 7 != 0 {
                    i / 18 % 23 - 9
                } else {
                    g.tirer() as i32 - 8_000_000
                };
                let volume = if i % 5 != 0 {
                    1.
                } else if i % 2 != 0 {
                    volumes[(i / 5 % 6) as usize]
                } else {
                    g.h()
                };
                f.jingle((i % 9) as u8, graine, i / 9 % 2 != 0, Some(m), volume)?;
            }
            let tons = [Ton::Fondamentale, Ton::Tierce, Ton::Quinte, Ton::Neuvieme];
            for i in 0..200_000 {
                let m = if i % 2 != 0 {
                    i - 100_000
                } else {
                    g.graine() as i32
                };
                let ancres = [
                    540.,
                    g.h() * 2000.,
                    g.h() * 4. - 2.,
                    (g.h() * 30. - 4.).exp2(),
                ];
                for (k, t) in tons.into_iter().enumerate() {
                    let hz = ton(m, t, ancres[(i as usize + k) % 4]);
                    f.ecrire(&hz.to_le_bytes())?;
                }
                f.ecrire(&(accord_mesure(m) as i32).to_le_bytes())?;
            }
        }
    }
    f.sortie.flush()?;
    eprintln!("{}", f.octets);
    Ok(())
}
