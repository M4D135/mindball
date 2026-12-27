//! Les libellés complets du panneau de pause sont préparés sur le Mac avec
//! le texte du jeu. Le dessin reste indépendant de la taille de la fenêtre,
//! des couleurs, de la position des boutons et des zones de sélection.
mod filtrage;

const LIBELLES: &[u8] = include_bytes!("pause/libelles.bin");

struct Ligne<'a> {
    texte: &'a [u8],
    gras: bool,
    corps: f64,
    largeur: usize,
    hauteur: usize,
    avance: f64,
    haut: f64,
    bas: f64,
    ancrages: &'a [u8],
    plages: &'a [u8],
}

fn prendre<'a>(lecture: &mut &'a [u8], n: usize) -> Option<&'a [u8]> {
    let (a, b) = lecture.split_at_checked(n)?;
    *lecture = b;
    Some(a)
}

impl<'a> Ligne<'a> {
    // Même disposition que windows/interface/Imprimer.cpp. Les mesures
    // typographiques sont indépendantes de la marge transparente du masque.
    fn lire(lecture: &mut &'a [u8]) -> Option<Self> {
        let e = prendre(lecture, 24)?;
        let entier = |i| u16::from_le_bytes([e[i], e[i + 1]]);
        let reel = |i| f64::from(f32::from_le_bytes([e[i], e[i + 1], e[i + 2], e[i + 3]]));
        let n = u32::from_le_bytes(e[20..].try_into().ok()?) as usize;
        let texte = prendre(lecture, e[0] as usize)?;
        // À partir du corps 5, un couple de déplacements au 1/64 de pixel.
        let nombre = prendre(lecture, 1)?[0] as usize;
        Some(Self {
            texte,
            ancrages: prendre(lecture, nombre * 2)?,
            gras: e[1] != 0,
            corps: f64::from(entier(2)),
            largeur: entier(4) as usize,
            hauteur: entier(6) as usize,
            avance: reel(8),
            haut: reel(12),
            bas: reel(16),
            plages: prendre(lecture, n)?,
        })
    }

    fn chercher(texte: &[u8], gras: bool) -> Option<Self> {
        let mut lecture = LIBELLES.strip_prefix(b"RTP2")?;
        while !lecture.is_empty() {
            let l = Self::lire(&mut lecture)?;
            if l.texte == texte && l.gras == gras {
                return Some(l);
            }
        }
        None
    }

    fn ancrage(&self, corps: f64) -> [f64; 2] {
        // Les corps fractionnaires ou hors de la plage de mesure conservent
        // le filtre continu. Pas de saut vers la taille entière voisine.
        if corps.fract() == 0. && (5.0..=256.0).contains(&corps) {
            let i = (corps as usize - 5) * 2;
            if let Some(pair) = self.ancrages.get(i..i + 2) {
                return [pair[0], pair[1]].map(|v| f64::from(v as i8) / 64.);
            }
        }
        [-0.125, -0.16]
    }

    fn masque(&self) -> Option<Vec<u8>> {
        let taille = self.largeur * self.hauteur;
        if !(1..=1_048_576).contains(&taille) {
            return None;
        }
        let mut pixels = Vec::with_capacity(taille);
        let mut reste = self.plages;
        while let Some((&code, suite)) = reste.split_first() {
            reste = suite;
            let n = usize::from(code & 127) + 1;
            if n > taille - pixels.len() {
                return None;
            }
            if code < 128 {
                pixels.extend_from_slice(prendre(&mut reste, n)?);
            } else {
                pixels.resize(pixels.len() + n, prendre(&mut reste, 1)?[0]);
            }
        }
        (pixels.len() == taille).then_some(pixels)
    }
}

/// Les dimensions sont en pixels physiques, y compris sur un écran haute densité.
#[repr(C)]
pub struct Libelle {
    cadre: [f64; 4],
    corps: f64,
    couleur: [f32; 4],
    largeur: u32,
    hauteur: u32,
}

impl Libelle {
    fn dessiner(&self, image: &mut [u8], l: &Ligne, centre: bool) -> Option<()> {
        let [x, y, w, h] = self.cadre;
        if !self.cadre.iter().all(|v| v.is_finite())
            || !(5.0..=512.0).contains(&self.corps)
            || !self.couleur.iter().all(|v| (0.0..=1.0).contains(v))
        {
            return None;
        }
        let mut k = self.corps / l.corps;
        if centre {
            k = k.min(w / l.avance).min(h / (l.haut + l.bas));
        }
        if !(1. / 64.0..=2.0).contains(&k) {
            return None;
        }
        let gauche = if centre {
            x + (w - l.avance * k) * 0.5
        } else {
            x
        };
        let base = if centre {
            y + (h + (l.haut - l.bas) * k) * 0.5
        } else {
            y + l.haut * k
        };
        let marge = (l.largeur as f64 - l.avance.ceil()) * 0.5;
        let [dx, dy] = l.ancrage(k * l.corps);
        let ox = gauche + dx - marge * k;
        let oy = base.ceil() + dy - (l.haut.ceil() + marge) * k;
        let x0 = ox.floor() as usize;
        let y0 = oy.floor() as usize;
        let x1 = self.largeur.min((ox + k * l.largeur as f64).ceil() as u32) as usize;
        let y1 = self.hauteur.min((oy + k * l.hauteur as f64).ceil() as u32) as usize;
        if x1 <= x0 || y1 <= y0 {
            return Some(());
        }
        let pas = x1 - x0;
        let mut couverture = vec![0; pas * (y1 - y0)];
        if !filtrage::reduire(
            &l.masque()?,
            l.largeur,
            l.hauteur,
            [ox - x0 as f64, oy - y0 as f64],
            k,
            &mut couverture,
            pas,
        ) {
            return None;
        }
        // Les très petits caractères et les masques peu réduits sont
        // naturellement plus denses. Alléger la seconde couche d’encre.
        let renfort =
            (1. - (k as f32 - 0.30).max(0.) * 0.90 - (15. - self.corps as f32).max(0.) * 0.027)
                .max(0.);
        let [r, g, b, alpha] = self.couleur;
        for (j, ligne) in couverture.chunks_exact(pas).enumerate() {
            let debut = ((y0 + j) * self.largeur as usize + x0) * 4;
            for (&gris, pixel) in ligne.iter().zip(image[debut..].chunks_exact_mut(4)) {
                let q = f32::from(gris) / 255.;
                let a = ((q * (1. + renfort * (1. - q))) * 255.0 * alpha + 0.5) as u32;
                if a == 0 {
                    continue;
                }
                // Source sur destination en BGRA prémultiplié, comme Image::deposer.
                for (d, c) in pixel.iter_mut().zip([b, g, r, 1.]) {
                    let source = (c * a as f32 + 0.5) as u32;
                    *d = (source + (u32::from(*d) * (255 - a) + 127) / 255) as u8;
                }
            }
        }
        Some(())
    }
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
    if texte.is_null()
        || pixels.is_null()
        || !(1..=255).contains(&n)
        || !(1..=32768).contains(&p.largeur)
        || !(1..=32768).contains(&p.hauteur)
        || u64::from(p.largeur) * u64::from(p.hauteur) * 4 != taille as u64
        || taille > isize::MAX as usize
    {
        return false;
    }
    let texte = unsafe { std::slice::from_raw_parts(texte, n) };
    let Some(l) = Ligne::chercher(texte, gras) else {
        return false;
    };
    let image = unsafe { std::slice::from_raw_parts_mut(pixels, taille) };
    p.dessiner(image, &l, centre).is_some()
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::BTreeSet;

    #[test]
    fn toutes_les_lignes_sont_uniques_et_ont_une_marge() {
        let mut lecture = LIBELLES.strip_prefix(b"RTP2").unwrap();
        let mut textes = BTreeSet::new();
        while !lecture.is_empty() {
            let l = Ligne::lire(&mut lecture).unwrap();
            let texte = str::from_utf8(l.texte).unwrap();
            assert!(textes.insert((texte, l.gras)));
            assert!(!texte.is_empty());
            assert_eq!(l.ancrages.len(), if l.corps >= 100. { 136 } else { 64 });
            assert!(l.ancrages.iter().all(|v| (-32..=32).contains(&(*v as i8))));
            let pixels = l.masque().unwrap();
            assert!(pixels.contains(&255));
            for (i, &v) in pixels.iter().enumerate() {
                if v != 0 {
                    assert!(
                        i / l.largeur != 0 && i / l.largeur < l.hauteur - 1,
                        "{texte}"
                    );
                    assert!(
                        i % l.largeur != 0 && i % l.largeur < l.largeur - 1,
                        "{texte}"
                    );
                }
            }
        }
        assert_eq!(textes.len(), 42);
        for n in 1..=8 {
            assert!(Ligne::chercher(format!("{n}/8").as_bytes(), true).is_some());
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

    #[test]
    fn corps_et_decalages_signes() {
        let mut l = Ligne::chercher(b"REPRENDRE", true).unwrap();
        l.ancrages = &[224, 16, 24, 248];
        assert_eq!(l.ancrage(5.), [-0.5, 0.25]);
        assert_eq!(l.ancrage(6.), [0.375, -0.125]);
        for hors in [4., 5.5, 7., 512., f64::NAN] {
            assert_eq!(l.ancrage(hors), [-0.125, -0.16]);
        }
    }

    #[test]
    fn ligne_incomplete_refusee() {
        let mut ligne = &LIBELLES[4..];
        let avant = ligne.len();
        Ligne::lire(&mut ligne).unwrap();
        let n = avant - ligne.len();
        for coupe in [0, 1, 23, 24, 25, 32, n - 1] {
            assert!(Ligne::lire(&mut &LIBELLES[4..4 + coupe]).is_none());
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
    fn plages_incompletes_et_debordantes_refusees() {
        let mut vide = &[0u8; 23][..];
        assert!(Ligne::lire(&mut vide).is_none());
        let mut l = Ligne::chercher(b"PAUSE", true).unwrap();
        l.largeur = 2;
        l.hauteur = 1;
        for p in [
            &[129][..],
            &[0, 255],
            &[130, 0],
            &[1, 42],
            &[129, 1, 128, 0],
        ] {
            l.plages = p;
            assert!(l.masque().is_none());
        }
    }
}
