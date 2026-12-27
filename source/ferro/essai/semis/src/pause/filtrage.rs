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
    // Seules la première et la dernière case ont une largeur partielle.
    // Les cases intérieures gardent leur ordre de sommation, y compris
    // quand le dernier arrondi hésite entre deux niveaux de couverture.
    let colonne = |x: usize| {
        let a = (x as f64 - ox) / k;
        let b = ((x + 1) as f64 - ox) / k;
        let i = (a as usize).min(largeur);
        let fin = (b.ceil() as usize).min(largeur);
        let j = fin.saturating_sub(1);
        let dx = b.min(i as f64 + 1.) - a.max(i as f64);
        let dernier = b.min(j as f64 + 1.) - a.max(j as f64);
        (i, fin, dx, dernier)
    };
    let colonnes: Vec<_> = (0..pas).map(colonne).collect();
    for (y, l) in sortie.chunks_exact_mut(pas).enumerate() {
        let y0 = (y as f64 - oy) / k;
        let y1 = ((y + 1) as f64 - oy) / k;
        let lignes = y0 as usize..(y1.ceil() as usize).min(hauteur);
        for (a, &(i, fin, gauche, droite)) in l.iter_mut().zip(&colonnes) {
            let mut r = 0.;
            if i < fin {
                for j in lignes.clone() {
                    let dy = y1.min(j as f64 + 1.) - y0.max(j as f64);
                    let lig = &pixels[j * largeur + i..j * largeur + fin];
                    r += dy * gauche * f64::from(lig[0]);
                    if let Some((&dernier, milieu)) = lig[1..].split_last() {
                        for &v in milieu {
                            r += dy * f64::from(v);
                        }
                        r += dy * droite * f64::from(dernier);
                    }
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

    fn reference(
        pixels: &[u8],
        largeur: usize,
        hauteur: usize,
        [ox, oy]: [f64; 2],
        k: f64,
        pas: usize,
        lignes: usize,
    ) -> Vec<u8> {
        let mut sortie = vec![0u8; pas * lignes];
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
        sortie
    }

    #[test]
    fn comparaison_independante_echelles_fractionnaires() {
        let largeur = 97;
        let hauteur = 53;
        let mut pixels = Vec::with_capacity(largeur * hauteur);
        let mut etat: u64 = 0x2545_F491_4F6C_DD1D;
        for j in 0..hauteur {
            for i in 0..largeur {
                etat = etat
                    .wrapping_mul(6364136223846793005)
                    .wrapping_add(1442695040888963407);
                let bloc = ((j / 6) * 17 + i / 8) % 5;
                let valeur = match bloc {
                    0 => 0,
                    1 => 255,
                    _ => ((etat >> 33) % 256) as u8,
                };
                pixels.push(valeur);
            }
        }
        let cas = [
            (0.07, 0.37, -0.63, 7, 4),
            (0.13, -1.21, 0.43, 13, 7),
            (0.37, 2.57, -3.11, 36, 20),
            (0.71, -0.19, 1.73, 69, 38),
            (0.91, 0.83, -0.29, 89, 49),
            (1.13, -2.47, -1.31, 110, 60),
            (1.37, 1.11, 2.23, 133, 73),
            (1.6, -0.73, 0.97, 155, 85),
        ];
        for (k, ox, oy, pas, lignes) in cas {
            let attendu = reference(&pixels, largeur, hauteur, [ox, oy], k, pas, lignes);
            let mut sortie = vec![99u8; pas * lignes];
            assert!(reduire(
                &pixels,
                largeur,
                hauteur,
                [ox, oy],
                k,
                &mut sortie,
                pas
            ));
            assert_eq!(sortie, attendu);
        }
    }

    #[test]
    fn demi_teinte_sur_fond_uniforme() {
        let motif = [255; 97 * 53];
        let origine = [0.4375, -0.2];
        let k = 5. / 80.;
        let mut obtenu = [0; 54];
        assert!(reduire(&motif, 97, 53, origine, k, &mut obtenu, 9));
        assert_eq!(
            obtenu.as_slice(),
            reference(&motif, 97, 53, origine, k, 9, 6)
        );
    }
}
