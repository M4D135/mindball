//! Avatar de m4d135 repris de l'écran titre de BITUME (signature-avatar).
//! Texture sRGB 96 × 96, sans métadonnées ni chargement réseau.
//! Le même disque est tracé sur les toiles BGRA de Metal et Direct3D.
use crate::toile::{Encre, Toile};

const N: usize = 96;
const RGB: &[u8; N * N * 3] = include_bytes!("m4d135.rgb");

fn echantillon(u: f64, v: f64) -> [f32; 4] {
    // Laisser le damier du JPEG d'origine hors du bord circulaire.
    let coord = |t: f64| {
        let q = (t * 0.484 + 0.5) * N as f64 - 0.5;
        (q as usize, (q - q.floor()) as f32)
    };
    let (x, tx) = coord(u);
    let (y, ty) = coord(v);
    let ligne = |j: usize, c: usize| {
        let p = (j * N + x) * 3 + c;
        (1. - tx) * RGB[p] as f32 + tx * RGB[p + 3] as f32
    };
    let canal = |c| ((1. - ty) * ligne(y, c) + ty * ligne(y + 1, c)) / 255.;
    [canal(0), canal(1), canal(2), 1.]
}

/// # Safety
/// Le tampon BGRA prémultiplié, sans bourrage, est exclusivement accessible
/// pendant cet appel. Les coordonnées sont en pixels physiques depuis le haut.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_avatar(
    p: *mut u8,
    n: usize,
    w: u32,
    h: u32,
    x: f64,
    y: f64,
    diametre: f64,
) -> bool {
    if !x.is_finite() || !y.is_finite() || !(1.0..=1024.).contains(&diametre) {
        return false;
    }
    let Some(mut toile) = (unsafe { Toile::ouvrir(p, n, w, h) }) else {
        return false;
    };
    let r = diametre * 0.5;
    toile.lignes([x, y, diametre, diametre], 0.5, |i, j, ligne| {
        let dy = j as f64 + 0.5 - y - r;
        for (k, pixel) in ligne.chunks_exact_mut(4).enumerate() {
            let dx = (i + k) as f64 + 0.5 - x - r;
            let couverture = r + 0.5 - (dx * dx + dy * dy).sqrt();
            if couverture > 0. {
                let rgb = echantillon((dx / r).clamp(-1., 1.), (dy / r).clamp(-1., 1.));
                Encre::nouvelle(rgb, couverture).poser(pixel);
            }
        }
    });
    true
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn fond_transparent_et_bord_antialias() {
        let mut p = vec![0; 4 * 48 * 48];
        assert!(unsafe { trip_avatar(p.as_mut_ptr(), p.len(), 48, 48, 3., 5., 36.) });
        assert_eq!(&p[..4], &[0; 4]);
        assert_eq!(p[(23 * 48 + 21) * 4 + 3], 255);
        assert!(p.chunks_exact(4).any(|a| a[3] > 0 && a[3] < 255));
        assert!(p.chunks_exact(4).all(|a| a[..3].iter().all(|c| *c <= a[3])));
    }
    #[test]
    fn limites_du_cadre() {
        let mut p = [0u8; 4 * 8 * 8];
        assert!(!unsafe { trip_avatar(p.as_mut_ptr(), p.len() - 1, 8, 8, 0., 0., 8.) });
        assert!(!unsafe { trip_avatar(p.as_mut_ptr(), p.len(), 8, 8, 0., 0., 0.) });
        assert_eq!(p, [0; 4 * 8 * 8]);
        assert!(unsafe { trip_avatar(p.as_mut_ptr(), p.len(), 8, 8, -3., -4., 8.) });
        assert!(p[3] > 0);
        assert_eq!(p[p.len() - 1], 0);
    }
}
