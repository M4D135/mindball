//! Objets bonus : silhouettes et encombrements (`ObjetsBonus.hpp`).
use super::{Sommet, pt, sommet};
use crate::nombres::{max_std, sinus_cosinus};
use crate::types::GenreBonus;
use std::f32::consts::PI;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Silhouette {
    Gelule,
    Cachet,
    Pastille,
    Fiole,
    Cristal,
}
use Silhouette::*;
impl Silhouette {
    pub const TOUTES: [Self; 5] = [Gelule, Cachet, Pastille, Fiole, Cristal];
}

/// Silhouette et encombrement affiché, sans effet sur les prises.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Dessin {
    pub forme: Silhouette,
    pub taille: [f32; 3],
}
/// Tailles de la version 37. `temoin` rend l'ancien couple gélule et cachet.
pub fn dessin_v37(genre: GenreBonus, capsule: bool, temoin: bool) -> Dessin {
    use GenreBonus as G;
    let dessin = |forme, x, y, z| Dessin {
        forme,
        taille: [x, y, z],
    };
    if temoin {
        return if capsule {
            dessin(Gelule, 130., 113., 130.)
        } else {
            dessin(Cachet, 96., 96., 96.)
        };
    }
    let forme = match genre {
        G::Ganja => return dessin(Gelule, 75., 74., 75.),
        G::RealiteRouge => return dessin(Pastille, 80., 80., 80.),
        G::RealiteBleue => return dessin(Gelule, 87., 80., 80.),
        G::Vie | G::Double | G::Lent => Cachet,
        G::Petite | G::Colle => Pastille,
        G::Brouillard | G::Jumelle => Fiole,
        G::Bouclier | G::Perce | G::Multi => Cristal,
        G::Grande | G::Rapide | G::Autre => Gelule,
    };
    let d = if capsule { 89. } else { 74. };
    match forme {
        Gelule if capsule => dessin(forme, 104., 89., 104.),
        Gelule => dessin(forme, 94., 74., 94.),
        Fiole | Cristal => dessin(forme, d, d * 1.03, d),
        Cachet | Pastille => dessin(forme, d, d, d),
    }
}
/// Réduction appliquée par le jeu, et celle du témoin V43 des contrôles.
pub const FACTEUR: f32 = 0.59;
pub const FACTEUR_V43: f32 = 0.82;
/// Encombrement affiché ; `ancien` garde les tailles pleines.
pub fn dessin(genre: GenreBonus, capsule: bool, ancien: bool, facteur: f32) -> Dessin {
    let mut d = dessin_v37(genre, capsule, ancien);
    if !ancien {
        d.taille = d.taille.map(|x| x * facteur);
    }
    d
}

/// Solide de révolution. Les canaux `w` servent au marquage de la surface.
pub fn maillage(forme: Silhouette) -> Vec<Sommet> {
    // Position sur l'axe, rayon, puis les deux composantes de la normale.
    let profil: Vec<[f32; 4]> = match forme {
        Gelule => [-1., 1.]
            .into_iter()
            .flat_map(|demi: f32| {
                (0..=6u8).map(move |r| {
                    let depart = if demi < 0. { -1. } else { 0. };
                    let (t, u) = sinus_cosinus(PI * 0.5 * (f32::from(r) / 6. + depart));
                    [demi * 0.255 + 0.245 * t, 0.245 * max_std(0., u), t, u]
                })
            })
            .collect(),
        Cachet | Pastille => vec![
            [-0.171, 0., -1., 0.],
            [-0.171, 0.376, -1., 0.],
            [-0.128, 0.48, -0.63, 0.7766],
            [0.128, 0.48, 0.63, 0.7766],
            [0.171, 0.376, 1., 0.],
            [0.171, 0., 1., 0.],
        ],
        Fiole => vec![
            [-0.49, 0., -1., 0.],
            [-0.49, 0.24, -1., 0.],
            [-0.42, 0.31, -0.7, 0.714],
            [0.11, 0.31, 0., 1.],
            [0.20, 0.24, 0.68, 0.733],
            [0.25, 0.15, 0.7, 0.714],
            [0.33, 0.15, 0., 1.],
            [0.34, 0.23, -0.7, 0.714],
            [0.46, 0.23, 0., 1.],
            [0.49, 0.189, 0.6, 0.8],
            [0.49, 0., 1., 0.],
        ],
        Cristal => vec![
            [-0.49, 0., -1., 0.],
            [-0.29, 0.19, -0.65, 0.760],
            [-0.08, 0.36, -0.35, 0.937],
            [0.08, 0.36, 0.25, 0.968],
            [0.31, 0.20, 0.65, 0.760],
            [0.49, 0., 1., 0.],
        ],
    };
    let faces: u8 = match forme {
        Pastille => 6,
        Cristal => 5,
        _ => 28,
    };
    let couche = matches!(forme, Cachet | Pastille);
    let pas = 2. * PI / f32::from(faces);
    let point = |[axe, rayon, axial, radial]: [f32; 4], i: u8, biais: f32| {
        let (s, c) = sinus_cosinus(f32::from(i) * pas);
        let (sn, cn) = sinus_cosinus((f32::from(i) + biais) * pas);
        let (x, z) = (rayon * c, rayon * s);
        let (nx, nz) = (radial * cn, radial * sn);
        if couche {
            sommet(pt(x, z, axe), x, pt(nx, nz, axial), z)
        } else {
            sommet(pt(x, axe, z), axe, pt(nx, axial, nz), x)
        }
    };
    // Une normale par facette pour les solides taillés.
    let biais = if matches!(forme, Pastille | Cristal) {
        0.5
    } else {
        0.
    };
    let mut m = Vec::with_capacity((profil.len() - 1) * usize::from(faces) * 6);
    for r in profil.windows(2) {
        for i in 0..faces {
            let (a, b) = (point(r[0], i, biais), point(r[0], i + 1, -biais));
            let (c, d) = (point(r[1], i + 1, -biais), point(r[1], i, biais));
            m.extend([a, b, c, a, c, d]);
        }
    }
    m
}
/// Ancien maillage de `Maillages.hpp` (Windows), que le client C1 n'appelle
/// plus : les mêmes sommets que la gélule et le cachet.
pub fn pilule(capsule: bool) -> Vec<Sommet> {
    maillage(if capsule { Gelule } else { Cachet })
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn tailles() {
        let d = dessin(GenreBonus::Brouillard, true, false, FACTEUR);
        assert_eq!((d.forme, d.taille[0]), (Fiole, 89. * 0.59));
        let d = dessin(GenreBonus::Brouillard, true, true, FACTEUR);
        assert_eq!((d.forme, d.taille), (Gelule, [130., 113., 130.]));
    }
}
