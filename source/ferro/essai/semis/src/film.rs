//! Caméra et jeu de l'acteur, communs aux deux moteurs graphiques.
//! Repère de la scène Blender convertie : mètres, Y vers le bas, Z vers le fond.

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Cadre {
    projection: [[f32; 4]; 4],
    oeil: [f32; 4],
}

#[repr(C)]
#[derive(Default)]
pub struct Film {
    camera: Cadre,
    poses: [Cadre; 2],
    jeu: [f32; 4],
    mouvement: [f32; 4],
    expression: [f32; 4],
}

const _: () = assert!(size_of::<Film>() == 288);

fn rampe(debut: f32, fin: f32, x: f32) -> f32 {
    let t = ((x - debut) / (fin - debut)).clamp(0., 1.);
    t * t * (3. - 2. * t)
}

fn entre(a: f32, b: f32, t: f32) -> f32 {
    a + (b - a) * t
}

fn normaliser(v: [f32; 3]) -> [f32; 3] {
    let n = v.iter().map(|x| x * x).sum::<f32>().sqrt().max(1e-6);
    v.map(|x| x / n)
}

fn produit(a: [f32; 3], b: [f32; 3]) -> [f32; 3] {
    [
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    ]
}

fn cadrer(oeil: [f32; 3], cible: [f32; 3], focale: f32, format: f32, t: f32) -> Cadre {
    let avant = normaliser(std::array::from_fn(|i| cible[i] - oeil[i]));
    let droite = normaliser(produit([0., 1., 0.], avant));
    let haut = produit(droite, avant);
    let mut m = [[0.; 4]; 4];
    // Profondeur [0,1], matrice par colonnes. Garder le visage rond en portrait.
    let z = 160. / (160. - 0.025);
    for i in 0..3 {
        m[i] = [
            droite[i] * focale / format,
            haut[i] * focale,
            avant[i] * z,
            avant[i],
        ];
    }
    m[3] = std::array::from_fn(|j| -(0..3).map(|i| oeil[i] * m[i][j]).sum::<f32>());
    m[3][2] -= z * 0.025;
    Cadre {
        projection: m,
        oeil: [oeil[0], oeil[1], oeil[2], t],
    }
}

fn geste(matin: bool, calme: bool, q: f32, t: f32) -> ([f32; 4], f32) {
    let phase = if matin {
        t * 1.56
    } else {
        t * 4.61 + 0.39 * (t * 2.7).sin() + 0.13 * t * t
    };
    let souffle = 0.46 + (if matin || calme { 0.21 } else { 0.5 }) * phase.sin();
    let sursaut = if matin {
        0.
    } else if calme {
        0.12
    } else {
        // Le son conserve son repère q=0,30. Une première crispation précède le cri.
        let pic = rampe(0.293, 0.385, q) * (1. - rampe(0.419, 0.613, q));
        let inquiet = 0.32 * rampe(0.109, 0.137, q) * (1. - rampe(0.153, 0.228, q));
        inquiet + pic + (1. - pic) * (0.06 + 0.055 * (t * 16.2).sin())
    };
    let battement =
        |debut: f32| rampe(debut, debut + 0.041, t) * (1. - rampe(debut + 0.053, debut + 0.142, t));
    let yeux = if matin {
        0.1 + 0.52 * (1. - rampe(0.1, 0.38, q))
    } else {
        battement(1.27) + battement(2.87) + 0.58 * rampe(0.335, 0.414, q)
    };
    ([souffle, sursaut, f32::from(matin), f32::from(calme)], yeux)
}

/// Les deux matrices de référence servent à la projection des détails. L'œil
/// mobile décrit sa propre trajectoire, y compris entre ces points de vue.
#[unsafe(no_mangle)]
pub extern "C" fn trip_film_cadrer(
    film: &mut Film,
    scene: i32,
    matin: bool,
    calme: bool,
    progression: f32,
    temps: f32,
    format: f32,
    encre: f32,
) -> bool {
    if !(0..5).contains(&scene)
        || !(0.0..=1.).contains(&progression)
        || !temps.is_finite()
        || !(0.05..=32.).contains(&format)
        || !encre.is_finite()
    {
        return false;
    }
    let q = progression;
    let portrait = 1. - rampe(0.55, 1.55, format);
    let pres = if matin {
        0.55 * (1. - rampe(0.025, 0.69, q))
    } else if calme {
        0.06 * rampe(0.02, 0.28, q)
    } else {
        0.945 * rampe(0.099, 0.326, q) * (1. - rampe(0.372, 0.65, q))
    };
    let leve = if matin || calme {
        0.
    } else {
        rampe(0.347, 0.729, q)
    };
    let mut oeil: [f32; 3] =
        std::array::from_fn(|i| entre(film.poses[0].oeil[i], film.poses[1].oeil[i], pres));
    // Petit déplacement latéral (parallaxe), puis décollage de la caméra.
    oeil[0] -= 0.15 * (pres * std::f32::consts::PI).sin() + 0.51 * leve;
    oeil[1] -= 1.22 * leve;
    oeil[2] += 0.6 * leve;
    let cible = [
        entre(entre(0.092, 0.012, portrait), 0.012, pres),
        entre(-0.494, if matin { -0.67 } else { -0.658 }, pres) + 0.068 * leve,
        entre(-0.162, -0.29, pres),
    ];
    // Les premières secondes laissent voir les pieds, les affiches, la ville
    // et ses phares avant d'accompagner le mouvement des mains.
    let focale =
        entre(3.11, 5.78, pres) * (1. - 0.14 * portrait) * (1. + 0.2 * rampe(1.78, 2.75, format));
    film.camera = cadrer(oeil, cible, focale, format, temps);
    let (mouvement, yeux) = geste(matin, calme, q, temps);
    film.jeu = [0., scene as f32, f32::from(matin), q];
    film.mouvement = mouvement;
    film.expression = [yeux, encre.clamp(0., 1.), pres, leve];
    true
}

#[cfg(test)]
mod tests {
    use super::*;

    fn film() -> Film {
        let mut f = Film::default();
        f.poses[0].oeil = [0.987, -0.993, -2.865, 0.];
        f.poses[1].oeil = [0.376, -0.771, -1.621, 1.];
        f
    }

    #[test]
    fn projection_arrive_au_centre_sans_etirer_le_personnage() {
        for format in [0.45, 0.5625, 1., 1.6, 1.778, 2.33, 3.5] {
            let cible = [0.024, -0.63, -0.24, 1.0];
            let m = cadrer([0.31, -0.84, -1.63], [0.024, -0.63, -0.24], 4., format, 1.).projection;
            let clip = |j: usize| (0..4).map(|i| cible[i] * m[i][j]).sum::<f32>();
            assert!(clip(0).abs() < 1e-5 && clip(1).abs() < 1e-5);
            assert!(clip(3) > clip(2) && clip(2) > 0.);
            let taille = |j: usize| (0..3).map(|i| m[i][j] * m[i][j]).sum::<f32>().sqrt();
            assert!((taille(0) * format - taille(1)).abs() < 1e-5);
        }
    }

    #[test]
    fn les_dix_plans_et_le_confort_gardent_une_trajectoire_continue() {
        for scene in 0..5 {
            for matin in [false, true] {
                for calme in [false, true] {
                    let mut f = film();
                    let mut precedent = None;
                    for i in 0..=1680 {
                        let q = i as f32 / 1680.;
                        assert!(trip_film_cadrer(
                            &mut f,
                            scene,
                            matin,
                            calme,
                            q,
                            q * 14.,
                            1.6,
                            0.
                        ));
                        assert_eq!(f.mouvement[2], f32::from(matin));
                        assert!(f.camera.projection.iter().flatten().all(|x| x.is_finite()));
                        assert!((0.0..=1.).contains(&f.expression[0]));
                        if calme {
                            assert!(f.mouvement[1] <= 0.12 && f.expression[3] == 0.);
                        }
                        if let Some(p) = precedent {
                            let p: [f32; 4] = p;
                            for (a, b) in p.iter().zip(f.camera.oeil) {
                                assert!((a - b).abs() < 0.012);
                            }
                        }
                        precedent = Some(f.camera.oeil);
                    }
                }
            }
        }
    }

    #[test]
    fn la_pose_reste_dans_les_volumes_verifies_avec_le_jean() {
        // Même enveloppe que plateau/contacts.py, y compris l'avance rapide.
        for matin in [false, true] {
            for calme in [false, true] {
                for i in 0..=4200 {
                    let q = i as f32 / 4200.;
                    let t = if matin {
                        20. + 14. * q
                    } else if q < 0.3 {
                        12. * q
                    } else {
                        3.6 + (q - 0.3) * 5.
                    };
                    let ([souffle, sursaut, repos, _], yeux) = geste(matin, calme, q, t);
                    assert!((-0.05..=1.).contains(&souffle));
                    assert!((0.0..=1.).contains(&sursaut));
                    assert_eq!(repos, f32::from(matin));
                    assert!(!matin || sursaut == 0.);
                    assert!((0.0..=1.).contains(&yeux));
                }
            }
        }
    }

    #[test]
    fn refuse_les_plans_invalides() {
        for (scene, q, temps, format) in [
            (-1, 0., 0., 1.),
            (5, 0., 0., 1.),
            (0, f32::NAN, 0., 1.),
            (0, 0., f32::INFINITY, 1.),
            (0, 0., 0., 0.),
        ] {
            assert!(!trip_film_cadrer(
                &mut film(),
                scene,
                false,
                false,
                q,
                temps,
                format,
                1.
            ));
        }
    }
}
