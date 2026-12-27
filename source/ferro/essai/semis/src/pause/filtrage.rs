//! Intégration de la couverture du lettrage. Chaque case source est carrée.
//! La partie hors du masque reste transparente. On arrondit une seule fois,
//! après la somme pondérée de toutes les cases couvertes par le pixel.

pub(super) fn reduire(
    pixels: &[u8],
    largeur: usize,
    hauteur: usize,
    [ox, oy]: [f64; 2],
    k: f64,
    sortie: &mut [u8],
    pas: usize,
) -> bool {
    if !(1..=8192).contains(&pas)
        || !(1..=8192).contains(&largeur)
        || !(1..=8192).contains(&hauteur)
        || pixels.len() != largeur * hauteur
        || !sortie.len().is_multiple_of(pas)
        || !(1..=8192).contains(&(sortie.len() / pas))
        || !(1. / 64.0..=2.).contains(&k)
        || !ox.is_finite()
        || !oy.is_finite()
    {
        return false;
    }
    let debut = |n: usize, o: f64| (n as f64 - o) / k;
    let colonnes: Vec<_> = (0..pas).map(|x| (debut(x, ox), debut(x + 1, ox))).collect();
    for (y, l) in sortie.chunks_exact_mut(pas).enumerate() {
        let y0 = debut(y, oy);
        let y1 = debut(y + 1, oy);
        for (a, &(x0, x1)) in l.iter_mut().zip(&colonnes) {
            let mut r = 0.;
            for j in (y0 as usize)..(y1.ceil() as usize).min(hauteur) {
                let dy = y1.min(j as f64 + 1.) - y0.max(j as f64);
                for i in (x0 as usize)..(x1.ceil() as usize).min(largeur) {
                    let dx = x1.min(i as f64 + 1.) - x0.max(i as f64);
                    r += dy * dx * f64::from(pixels[j * largeur + i]);
                }
            }
            *a = (r * k * k).round() as u8;
        }
    }
    true
}

#[cfg(test)]
mod tests {
    use super::reduire;

    #[test]
    fn translation_et_decoupe() {
        let mut sortie = [99; 2];
        for (x, attendu) in [
            (-10., [0, 0]),
            (-1., [200, 0]),
            (-0.5, [150, 100]),
            (0., [100, 200]),
            (0.5, [50, 150]),
            (10., [0, 0]),
        ] {
            assert!(reduire(&[100, 200], 2, 1, [x, 0.], 1., &mut sortie, 2));
            assert_eq!(sortie, attendu);
        }
        let mut carre = [99; 4];
        assert!(reduire(&[255], 1, 1, [-0.5, -0.5], 1., &mut carre, 2));
        assert_eq!(carre, [64, 0, 0, 0]);
        assert!(reduire(&[255], 1, 1, [0.5, 0.5], 1., &mut carre, 2));
        assert_eq!(carre, [64, 64, 64, 64]);
    }

    #[test]
    fn limites_et_agrandissement_fractionnaire() {
        let mut sortie = [0; 4];
        assert!(reduire(&[100], 1, 1, [0.; 2], 1.5, &mut sortie, 2));
        assert_eq!(sortie, [100, 50, 50, 25]);
        assert!(reduire(&[255], 1, 1, [0.; 2], 2., &mut sortie, 2));
        assert_eq!(sortie, [255; 4]);
        assert!(reduire(
            &[255; 64],
            64,
            1,
            [0.; 2],
            1. / 64.,
            &mut sortie,
            2
        ));
        assert_eq!(sortie, [4, 0, 0, 0]);
    }

    #[test]
    fn cumul_avant_arrondi() {
        let mut sortie = [0; 2];
        assert!(reduire(&[1, 1], 2, 1, [0.; 2], 0.5, &mut sortie, 2));
        assert_eq!(sortie, [1, 0]);
        assert!(reduire(&[100, 200], 2, 1, [0.25, 0.], 0.5, &mut sortie, 2));
        assert_eq!(sortie, [50, 25]);
        assert!(reduire(
            &[0, 64, 128, 192],
            2,
            2,
            [0.; 2],
            0.5,
            &mut sortie,
            2
        ));
        assert_eq!(sortie, [96, 0]);
    }

    #[test]
    fn rejet_sans_ecriture() {
        let mut sortie = [77; 4];
        for k in [0., -1., 0.015, 2.01, f64::NAN, f64::INFINITY] {
            assert!(!reduire(&[42], 1, 1, [0.; 2], k, &mut sortie, 2));
        }
        for pas in [0, 3, 8193] {
            assert!(!reduire(&[42], 1, 1, [0.; 2], 1., &mut sortie, pas));
        }
        assert!(!reduire(&[42], 1, 1, [0., f64::NAN], 1., &mut sortie, 2));
        assert!(!reduire(&[42], 1, 2, [0.; 2], 1., &mut sortie, 2));
        assert_eq!(sortie, [77; 4]);
    }
}
