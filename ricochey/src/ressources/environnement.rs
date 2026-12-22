//! Panorama de luminaires de RICOCHEY, d’après `moteur/environnement.py`.
//!
//! Radiance linéaire calculée en double précision, puis écrite en
//! demi-flottants RGBA. Aucune image en entrée.
use super::demi::demi;
use std::f64::consts::PI;

pub const LARGEUR: u32 = 1024;
pub const HAUTEUR: u32 = 512;

/// Position, demi-douceurs horizontale et verticale, radiance linéaire.
type Balise = (f64, f64, f64, f64, [f64; 3]);
const BALISES: [Balise; 8] = [
    (0.063, 0.485, 0.021, 0.036, [0.54, 2.25, 2.84]),
    (0.183, 0.513, 0.039, 0.043, [0.48, 1.57, 2.71]),
    (0.286, 0.459, 0.014, 0.051, [1.32, 2.06, 3.13]),
    (0.399, 0.505, 0.031, 0.039, [0.77, 1.42, 2.18]),
    (0.539, 0.546, 0.025, 0.049, [2.27, 0.61, 2.40]),
    (0.653, 0.483, 0.032, 0.044, [2.95, 1.05, 2.52]),
    (0.784, 0.511, 0.041, 0.030, [1.82, 0.58, 2.82]),
    (0.903, 0.466, 0.021, 0.051, [2.34, 1.35, 3.04]),
];

fn douce(distance: f64, rayon: f64) -> f64 {
    (-0.72 * (distance / rayon).powf(4.)).exp()
}

fn circulaire(u: f64, centre: f64) -> f64 {
    ((u - centre + 0.5).rem_euclid(1.) - 0.5).abs()
}

struct Colonne {
    chaud: f64,
    frange: f64,
    barres: [f64; 8],
}

/// Livre les pixels ligne par ligne et renvoie la radiance maximale.
pub fn calculer(largeur: u32, hauteur: u32, mut pixel: impl FnMut([f64; 4])) -> f64 {
    let colonnes: Vec<_> = (0..largeur)
        .map(|x| {
            let u = (f64::from(x) + 0.5) / f64::from(largeur);
            let a = 2. * PI * u;
            Colonne {
                chaud: 0.5 + 0.5 * (a - 4.49).cos(),
                frange: 0.96 + 0.042 * (5. * a + 0.77).cos() + 0.032 * (9. * a - 0.14).sin(),
                barres: BALISES.map(|(bu, _, ru, _, _)| douce(circulaire(u, bu), ru)),
            }
        })
        .collect();
    let mut sommet = 0f64;
    for y in 0..hauteur {
        let v = (f64::from(y) + 0.5) / f64::from(hauteur);
        let ciel = 0.33 + 0.67 * (1. - v);
        let liseres = (-((v - 0.5) / 0.109).powf(4.)).exp();
        let plaques = BALISES.map(|(_, bv, _, rv, _)| douce(v - bv, rv));
        for c in &colonnes {
            let mut rvb = [
                0.106 * ciel + liseres * (0.058 + 0.43 * c.chaud) * c.frange,
                0.055 * ciel + liseres * (0.117 + 0.27 * (1. - c.chaud)) * c.frange,
                0.226 * ciel + liseres * (0.63 + 0.14 * (1. - c.chaud)) * c.frange,
            ];
            for ((largeur, hauteur), balise) in c.barres.iter().zip(&plaques).zip(&BALISES) {
                let lampe = largeur * hauteur;
                for (canal, radiance) in rvb.iter_mut().zip(balise.4) {
                    *canal += lampe * radiance;
                }
            }
            let [r, v, b] = rvb;
            sommet = sommet.max(r).max(v).max(b);
            pixel([r, v, b, 1.]);
        }
    }
    sommet
}

/// Contenu de `Neons.rgba16f` et radiance maximale.
pub fn panorama() -> Result<(Vec<u8>, f64), String> {
    let mut sortie = Vec::with_capacity(8 + LARGEUR as usize * HAUTEUR as usize * 8);
    sortie.extend(LARGEUR.to_le_bytes());
    sortie.extend(HAUTEUR.to_le_bytes());
    let mut deborde = false;
    let sommet = calculer(LARGEUR, HAUTEUR, |pixel| {
        for canal in pixel {
            let code = demi(canal);
            deborde |= code.is_none();
            sortie.extend(code.unwrap_or_default().to_le_bytes());
        }
    });
    if deborde {
        return Err("Radiance hors du format demi-flottant".into());
    }
    Ok((sortie, sommet))
}
