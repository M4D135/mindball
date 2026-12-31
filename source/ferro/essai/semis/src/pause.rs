//! Libellés de Mindball. Les masques et les textes restent dans le jeu.
use ferro_arcade::lettrage::Catalogue;
pub use ferro_arcade::lettrage::Libelle;
use std::sync::OnceLock;

const LIBELLES: &[u8] = include_bytes!("pause/libelles.bin");
const AVENTURE: &[u8] = include_bytes!("pause/aventure.bin");
fn catalogue(pause: bool) -> Option<&'static Catalogue<'static>> {
    static PAUSE: OnceLock<Option<Catalogue>> = OnceLock::new();
    static JEU: OnceLock<Option<Catalogue>> = OnceLock::new();
    let (index, donnees) = if pause {
        (&PAUSE, LIBELLES)
    } else {
        (&JEU, AVENTURE)
    };
    index.get_or_init(|| Catalogue::lire(donnees)).as_ref()
}

/// Renvoie faux sans toucher à la toile si la police système doit prendre le relais.
///
/// # Safety
/// Le texte (n octets en lecture), les pixels (taille octets en écriture
/// exclusive) et les paramètres sont valides et disjoints pendant l'appel.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_libelle_pause(
    p: &Libelle,
    texte: *const u8,
    n: usize,
    gras: bool,
    centre: bool,
    pixels: *mut u8,
    taille: usize,
) -> bool {
    unsafe { trip_libelle(p, texte, n, gras, centre, pixels, taille, true) }
}

/// # Safety
/// Mêmes exigences que pour [trip_libelle_pause].
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_libelle(
    p: &Libelle,
    texte: *const u8,
    n: usize,
    gras: bool,
    centre: bool,
    pixels: *mut u8,
    taille: usize,
    pause: bool,
) -> bool {
    if texte.is_null()
        || !(1..=255).contains(&n)
        || pixels.is_null()
        || taille > isize::MAX as usize
        || u64::from(p.largeur) * u64::from(p.hauteur) != (taille / 4) as u64
        || !taille.is_multiple_of(4)
    {
        return false;
    }

    let Ok(s) = str::from_utf8(unsafe { std::slice::from_raw_parts(texte, n) }) else {
        return false;
    };
    let Some(c) = catalogue(pause) else {
        return false;
    };
    let pixels = unsafe { std::slice::from_raw_parts_mut(pixels, taille) };
    if c.dessiner(p, s, gras, centre, pixels) {
        return true;
    }
    if pause || !gras {
        return false;
    }
    let Some(fragments) = compteur(s) else {
        return false;
    };
    c.composer(p, &fragments, gras, centre, pixels)
}

// Les compteurs changent pendant la partie. Le dictionnaire des mots
// appartient au jeu. Ferro calcule les avances et applique les masques.
fn compteur(mut texte: &str) -> Option<Vec<&str>> {
    let mut morceaux = Vec::new();
    if !texte.as_bytes().first()?.is_ascii_digit() {
        let debut = ["Carnet  ", "Notebook  ", "Cuaderno  "]
            .into_iter()
            .find(|&m| texte.starts_with(m))?;
        morceaux.push(debut);
        texte = &texte[debut.len()..];
    }
    while !texte.is_empty() {
        let n = if texte.starts_with("  (+") {
            4
        } else if matches!(texte.as_bytes()[0], b'0'..=b'9' | b'/' | b')') {
            1
        } else {
            return None;
        };
        morceaux.push(&texte[..n]);
        texte = &texte[n..];
    }
    Some(morceaux)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::BTreeSet;

    #[test]
    fn toutes_les_lignes_sont_uniques_et_ont_une_marge() {
        let c = catalogue(true).unwrap();
        let textes: BTreeSet<_> = c.textes().collect();
        for &(texte, gras) in &textes {
            assert!(c.masque_valide(texte, gras), "{texte}");
        }
        assert_eq!(textes.len(), 42);
        for n in 1..=8 {
            assert!(textes.contains(&(format!("{n}/8").as_str(), true)));
        }
        for t in [
            "REANUDAR",
            "REPRENDRE",
            "RESUME",
            "CONFORT: SÍ",
            "COMFORT: OFF",
        ] {
            assert!(textes.contains(&(t, true)));
        }
    }

    fn exemple() -> Libelle {
        Libelle {
            cadre: [0., 0., 160., 80.],
            corps: 24.,
            couleur: [1., 0.25, 0., 0.5],
            largeur: 160,
            hauteur: 80,
        }
    }

    fn rendre(p: &Libelle, texte: &str, pixels: &mut [u8]) -> bool {
        unsafe {
            trip_libelle_pause(
                p,
                texte.as_ptr(),
                texte.len(),
                true,
                true,
                pixels.as_mut_ptr(),
                pixels.len(),
            )
        }
    }

    #[test]
    fn centrage_et_composition_premultipliee() {
        let mut image = vec![0; 160 * 80 * 4];
        let p = exemple();
        assert!(rendre(&p, "REPRENDRE", &mut image));
        let mut points = vec![];
        for (i, c) in image.chunks_exact(4).enumerate() {
            if c[3] != 0 {
                assert!(c[0] == 0 && c[1] <= 32 && c[2] == c[3] && c[3] <= 128);
                points.push((i % 160, i / 160));
            }
        }
        assert!(points.len() > 300);
        let xmin = points.iter().map(|p| p.0).min().unwrap();
        let xmax = points.iter().map(|p| p.0).max().unwrap();
        assert!((156..=163).contains(&(xmin + xmax)));
        assert!(points.iter().all(|p| p.1 > 22 && p.1 < 58));
        image.fill(255);
        assert!(rendre(&p, "REPRENDRE", &mut image));
        assert!(
            image
                .chunks_exact(4)
                .all(|c| c[2] == 255 && c[3] == 255 && c[0] >= 127)
        );
    }

    #[test]
    fn clipping_et_repli_sans_alterer_le_fond() {
        let mut p = exemple();
        let mut image = vec![37; 160 * 80 * 4];
        assert!(!rendre(&p, "NOUVELLE TRADUCTION", &mut image));
        assert!(!rendre(&p, "PAUSE", &mut image[1..]));
        for invalide in [0., -1., f64::NAN, f64::INFINITY] {
            p.corps = invalide;
            assert!(!rendre(&p, "PAUSE", &mut image));
        }
        p.corps = 24.;
        p.cadre[0] = 300.;
        assert!(rendre(&p, "PAUSE", &mut image));
        assert!(image.iter().all(|&x| x == 37));
        p.cadre[0] = -80.;
        assert!(rendre(&p, "PAUSE", &mut image));
        assert!(image.iter().any(|&x| x != 37));
        assert!(
            image
                .chunks_exact(160 * 4)
                .all(|l| l[80 * 4..].iter().all(|&x| x == 37))
        );
    }

    #[test]
    fn compteurs_variables_et_chiffres() {
        let c = catalogue(false).unwrap();
        let mut image = vec![0; 160 * 80 * 4];
        let p = exemple();
        for texte in [
            "127",
            "4821",
            "Carnet  19/64  (+3)",
            "Notebook  4/64  (+1)",
            "Cuaderno  8/64  (+2)",
        ] {
            image.fill(0);
            let mots = compteur(texte).unwrap();
            assert!(c.composer(&p, &mots, true, false, &mut image));
            assert!(image.iter().any(|&v| v != 0));
        }
        assert!(compteur("ÉTAPE 1").is_none());
        let avant = image.clone();
        assert!(!c.composer(&p, &["1", "inconnu"], true, false, &mut image));
        assert_eq!(image, avant);
    }

    #[test]
    fn libelles_aventure_trois_langues() {
        let c = catalogue(false).unwrap();
        let textes: BTreeSet<_> = c.textes().collect();
        assert_eq!(textes.len(), 336);
        for &(texte, gras) in &textes {
            assert!(c.masque_valide(texte, gras), "{texte}");
        }
        for mot in [
            "CHOISIS UN CHARME",
            "CHOOSE A CHARM",
            "ELIGE UN AMULETO",
            "Victoire",
            "Victory",
            "Victoria",
            "AIMANT",
            "GÉANTE",
            "BRAISES",
            "EMBERS",
            "BRASAS",
            "SILLAGE",
            "WAKE",
            "ESTELA",
            "ÉTAPE 1/8",
            "STAGE 4/8",
            "ETAPA 8/8",
            "MALUS   Bille et avance   4 s",
            "BOOST   Glass and ball   4 s",
            "PENALIZACIÓN   Cinco efectos   4 s",
        ] {
            assert!(textes.contains(&(mot, true)), "{mot}");
            let mut image = vec![0; 160 * 80 * 4];
            let p = exemple();
            assert!(unsafe {
                trip_libelle(
                    &p,
                    mot.as_ptr(),
                    mot.len(),
                    true,
                    true,
                    image.as_mut_ptr(),
                    image.len(),
                    false,
                )
            });
            assert!(image.chunks_exact(4).any(|p| p[3] != 0));
        }
    }

    #[test]
    fn traduction_inconnue_et_corps_hors_plage_restant_au_systeme() {
        let c = catalogue(false).unwrap();
        let mut p = exemple();
        let mut image = vec![21; 160 * 80 * 4];
        assert!(!c.dessiner(&p, "À DÉFINIR", true, true, &mut image));
        assert!(!c.dessiner(&p, "Victoire", false, true, &mut image));
        p.corps = 4.;
        assert!(!c.dessiner(&p, "Victoire", true, true, &mut image));
        assert!(image.iter().all(|&x| x == 21));
    }
}
