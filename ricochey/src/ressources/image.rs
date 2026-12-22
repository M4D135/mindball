//! Lecture des PNG de surface et réduction par moyenne, d’après `moteur/Masques.cpp`.
//!
//! Le canal A des masques ORME contient l’émission : il ne prémultiplie jamais
//! les autres canaux. Comme dans l’original, les CRC des blocs sont ignorés.
use zlib_rs::{InflateConfig, ReturnCode, decompress_slice};

const SIGNATURE: [u8; 8] = [137, 80, 78, 71, 13, 10, 26, 10];

fn lire(p: &[u8], i: usize) -> u32 {
    p[i..i + 4]
        .iter()
        .fold(0, |n, &octet| n << 8 | u32::from(octet))
}

pub(super) struct Entete {
    pub largeur: u32,
    pub hauteur: u32,
    /// Profondeur, couleur, compression, filtrage et entrelacement.
    pub format: [u8; 5],
}
impl Entete {
    pub fn lire(png: &[u8]) -> Result<Self, String> {
        if png.len() < 45 || png[..8] != SIGNATURE || lire(png, 8) != 13 || png[12..16] != *b"IHDR"
        {
            return Err("En-tête PNG invalide".into());
        }
        Ok(Self {
            largeur: lire(png, 16),
            hauteur: lire(png, 20),
            format: [png[24], png[25], png[26], png[27], png[28]],
        })
    }
}

/// Pixels sur 8 bits par canal. Chaque ligne garde son octet de filtre.
pub(super) struct Image {
    pub largeur: usize,
    pub hauteur: usize,
    pub canaux: usize,
    donnees: Vec<u8>,
}
impl Image {
    /// L’appelant a déjà validé les dimensions et le format de l’en-tête.
    pub fn decoder(png: &[u8], entete: &Entete, canaux: usize) -> Result<Self, String> {
        let (largeur, hauteur) = (entete.largeur as usize, entete.hauteur as usize);
        let compresse = blocs_idat(png)?;
        let rang = largeur * canaux + 1;
        let mut donnees = vec![0; rang * hauteur];
        let attendu = donnees.len();
        let (lus, retour) = decompress_slice(&mut donnees, &compresse, InflateConfig::default());
        if retour != ReturnCode::Ok || lus.len() != attendu {
            return Err("Pixels PNG incomplets".into());
        }
        let mut precedent: Option<&[u8]> = None;
        for ligne in donnees.chunks_exact_mut(rang) {
            let (filtre, ligne) = ligne.split_at_mut(1);
            defiltrer(filtre[0], ligne, precedent, canaux)?;
            precedent = Some(ligne);
        }
        Ok(Self {
            largeur,
            hauteur,
            canaux,
            donnees,
        })
    }
    pub fn ligne(&self, y: usize) -> &[u8] {
        let rang = self.largeur * self.canaux + 1;
        &self.donnees[y * rang + 1..(y + 1) * rang]
    }
    /// Moyenne de carrés de `facteur` pixels de côté, arrondie au plus proche.
    pub fn reduire(&self, facteur: usize) -> Vec<u8> {
        let (largeur, hauteur) = (self.largeur / facteur, self.hauteur / facteur);
        let nombre = (facteur * facteur) as u32;
        let mut sortie = Vec::with_capacity(largeur * hauteur * self.canaux);
        let mut sommes = vec![0u32; largeur * self.canaux];
        for y in 0..hauteur {
            sommes.fill(0);
            for j in 0..facteur {
                let ligne = self.ligne(y * facteur + j);
                for (somme, carre) in sommes
                    .chunks_exact_mut(self.canaux)
                    .zip(ligne.chunks_exact(facteur * self.canaux))
                {
                    for pixel in carre.chunks_exact(self.canaux) {
                        for (s, &p) in somme.iter_mut().zip(pixel) {
                            *s += u32::from(p);
                        }
                    }
                }
            }
            sortie.extend(sommes.iter().map(|s| ((s + nombre / 2) / nombre) as u8));
        }
        sortie
    }
}

fn blocs_idat(png: &[u8]) -> Result<Vec<u8>, String> {
    let mut donnees = Vec::new();
    let mut i = 8;
    while i + 12 <= png.len() {
        let taille = lire(png, i) as usize;
        if taille > png.len() - i - 12 {
            return Err("Bloc PNG tronqué".into());
        }
        match &png[i + 4..i + 8] {
            b"IDAT" => donnees.extend_from_slice(&png[i + 8..i + 8 + taille]),
            b"IEND" => break,
            _ => {}
        }
        i += 12 + taille;
    }
    Ok(donnees)
}

fn paeth(a: u8, b: u8, c: u8) -> u8 {
    let [ia, ib, ic] = [a, b, c].map(i32::from);
    let p = ia + ib - ic;
    let (pa, pb, pc) = ((p - ia).abs(), (p - ib).abs(), (p - ic).abs());
    if pa <= pb && pa <= pc {
        a
    } else if pb <= pc {
        b
    } else {
        c
    }
}

fn defiltrer(
    filtre: u8,
    ligne: &mut [u8],
    precedent: Option<&[u8]>,
    canaux: usize,
) -> Result<(), String> {
    if filtre > 4 {
        return Err("Filtre PNG inconnu".into());
    }
    if filtre == 0 {
        return Ok(());
    }
    for x in 0..ligne.len() {
        let gauche = x.checked_sub(canaux);
        let a = gauche.map_or(0, |i| ligne[i]);
        let b = precedent.map_or(0, |p| p[x]);
        let c = precedent.zip(gauche).map_or(0, |(p, i)| p[i]);
        let prediction = match filtre {
            1 => a,
            2 => b,
            3 => ((u16::from(a) + u16::from(b)) / 2) as u8,
            _ => paeth(a, b, c),
        };
        ligne[x] = ligne[x].wrapping_add(prediction);
    }
    Ok(())
}

/// Masque ORME : PNG carré RGBA8 ramené à `cible` pixels de côté.
pub fn masque(png: &[u8], cible: u32) -> Result<Vec<u8>, String> {
    let e = Entete::lire(png)?;
    if e.largeur != e.hauteur
        || e.largeur > 8192
        || e.largeur < cible
        || !e.largeur.is_multiple_of(cible)
        || e.format != [8, 6, 0, 0, 0]
    {
        return Err("Le PNG ORME doit être carré, RGBA8 non entrelacé".into());
    }
    let facteur = (e.largeur / cible) as usize;
    Ok(Image::decoder(png, &e, 4)?.reduire(facteur))
}
