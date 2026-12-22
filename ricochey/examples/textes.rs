//! Flux de comparaison des textes et des modes, voir controles/textes-c1.cpp.
//! Paramètres : `atelier` ou `publique`, puis `livres` ou `simules`.
use ricochey::modes::{self, Definition, Edition, Mode};
use ricochey::textes::{self, Texte};
use std::io::Write;

fn chaine(f: &mut Vec<u8>, s: &str) {
    f.extend((s.len() as u32).to_ne_bytes());
    f.extend(s.as_bytes());
}

fn definition(f: &mut Vec<u8>, d: &Definition) {
    f.push(d.mode.0);
    for s in [d.nom, d.genre, d.detail] {
        chaine(f, s);
    }
    for v in d.accent {
        f.extend(v.to_ne_bytes());
    }
    f.extend(d.taille.to_ne_bytes());
    f.extend([u8::from(d.disponible), u8::from(d.procedural)]);
}

/// Xorshift 64, la même suite que dans controles/textes-c1.cpp.
fn tirage(g: &mut u64) -> u64 {
    *g ^= *g << 13;
    *g ^= *g >> 7;
    *g ^= *g << 17;
    *g
}

fn main() {
    let options: Vec<String> = std::env::args().skip(1).collect();
    let (edition, simules) = match options.iter().map(String::as_str).collect::<Vec<_>>()[..] {
        ["atelier", packs] => (Edition::Atelier, packs == "simules"),
        ["publique", packs] => (Edition::Publique, packs == "simules"),
        _ => panic!("paramètres : atelier|publique livres|simules"),
    };
    let mut f = Vec::new();
    f.extend(textes::LANGUES.to_ne_bytes());
    f.extend((Texte::TOUS.len() as i32).to_ne_bytes());
    for langue in [i32::MIN, -1000, -1, 0, 1, 2, 3, 4, 1000, i32::MAX] {
        for i in 0..=255 {
            let t = textes::texte(Texte::depuis_numero(i), langue);
            // Langue explicite puis langue active : une seule fonction en Rust.
            chaine(&mut f, t);
            chaine(&mut f, t);
            chaine(&mut f, textes::nom_mode(Mode(i), langue));
            chaine(&mut f, textes::genre_mode(Mode(i), langue));
        }
    }
    f.extend(modes::TAILLE_EPISODE.to_ne_bytes());
    f.extend((modes::PRINCIPAUX.len() as i32).to_ne_bytes());
    for d in &modes::PRINCIPAUX {
        definition(&mut f, d);
    }
    for i in 0..=255 {
        definition(&mut f, modes::definition(Mode(i)));
        let ecarts = (-300..=300).chain((0..4).map(|d| i32::MIN + d));
        for d in ecarts.chain((255..=258).rev().map(|d| i32::MAX - d)) {
            f.push(modes::voisin(Mode(i), d).0);
        }
    }
    for etat in 0..8 {
        // Les trois packs sont livrés avec le jeu.
        let packs = if simules { etat } else { 7 };
        let present = |n: i32| (1..=3).contains(&n) && packs >> (n - 1) & 1 != 0;
        f.extend((-1..6).map(|n| u8::from(present(n))));
        for i in 0..=255 {
            // L'argument omis vaut vrai dans l'original.
            for complet in [true, false, true] {
                f.push(u8::from(modes::peut_demarrer(
                    Mode(i),
                    complet,
                    edition,
                    present,
                )));
            }
        }
    }
    for t in Texte::TOUS {
        chaine(&mut f, &format!("{t:?}"));
        f.push(*t as u8);
    }
    f.extend(
        [
            Mode::EPISODE_1,
            Mode::EPISODE_2,
            Mode::EPISODE_3,
            Mode::INFINI,
            Mode::DEFI,
        ]
        .map(|m| m.0),
    );
    for mut graine in [1, 20261222, 0x9e37_79b9_7f4a_7c15] {
        for _ in 0..20000 {
            let (a, b) = (tirage(&mut graine), tirage(&mut graine));
            let (langue, proche) = ((a >> 32) as i32, (b % 9) as i32 - 3);
            let ecart = ((b >> 32) as i32).min(i32::MAX - 255);
            let (cle, large, serre) = (
                Texte::depuis_numero(a as u8),
                Mode(b as u8),
                Mode((a >> 8 & 7) as u8),
            );
            chaine(&mut f, textes::texte(cle, langue));
            chaine(&mut f, textes::texte(cle, proche));
            chaine(&mut f, textes::nom_mode(large, proche));
            chaine(&mut f, textes::genre_mode(serre, proche));
            f.push(modes::voisin(large, ecart).0);
            f.push(modes::voisin(serre, ecart).0);
        }
    }
    std::io::stdout().write_all(&f).expect("flux");
}
