//! Calcul de l'intervalle libre et des grandeurs de placement de la Chose.

const PORTEE: f32 = 5300.0;
const MARGE: f32 = 36.0;
const DEBUT_MIN: f32 = 50.0;
const LARGEUR_MIN: f32 = 430.0;
const DEMI_LARGEUR: f32 = 215.0;
const MARGE_ARRIERE_LIMITE: f32 = 125.0;
const FONDU: f32 = 115.0;
const CIBLE_LOIN: f32 = 2820.0;
const CIBLE_PRES: f32 = 570.0;
const PIVOT_LOIN: f32 = 2900.0;
const PIVOT_PRES: f32 = 480.0;
const SEUIL_APPARITION: f32 = 0.004;

// Partition exacte de (DEBUT_MIN, PORTEE) en cases de largeur 256 < LARGEUR_MIN.
// Deux intervalles débutant dans la même case ne peuvent jamais ménager un vide
// d'au moins 430 cm : conserver (min_a, max_b) par case donne le même résultat
// qu'un tri complet, en temps O(n) et mémoire O(1).
const PAS_CASE: f32 = 256.0;
const NB_CASES: usize = ((PORTEE - DEBUT_MIN) as usize).div_ceil(PAS_CASE as usize);

const MAX_OBJETS_FFI: usize = isize::MAX as usize / size_of::<ObjetLoge>();
const _: () = assert!(size_of::<ObjetLoge>() == 32 && size_of::<ResultatLoge>() == 20);
const _: () = assert!(PAS_CASE < LARGEUR_MIN);

/// Solide extrait de la scène C++ pour le placement de la Chose.
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct ObjetLoge {
    /// Position Z du repère local du solide dans la scène (en cm).
    pub centre_z: f32,
    /// Dimensions locales `(x, y, z)` : taille pour un obstacle,
    /// `(largeur, hauteur, epaisseur)` pour une cloison ou porte.
    pub taille: [f32; 3],
    /// Angles Euler `(x, y, z)` en degrés, appliqués dans l'ordre X, puis Y,
    /// puis Z comme dans `Jeu.metal`.
    pub angles: [f32; 3],
    /// `0` pour un obstacle centré en Z (`[-taille.z/2, +taille.z/2]`),
    /// non nul pour une cloison ancrée sur sa face avant (`[0, taille.z]`).
    pub cloison: u32,
}

/// Résultat du placement de la Chose et grandeurs associées pour le rendu du relief.
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct ResultatLoge {
    /// Début de l'intervalle libre en cm depuis la vitre.
    pub avant: f32,
    /// Fin de l'intervalle libre en cm depuis la vitre.
    pub arriere: f32,
    /// Visibilité bornée dans `[0, 1]` avec fondu aux changements de case.
    pub visible: f32,
    /// Profondeur de pivot en cm depuis la vitre.
    pub pivot: f32,
    /// `1` si `envie` dépasse le seuil d'apparition (`0.004`), `0` sinon.
    pub actif: u32,
}

#[derive(Clone, Copy)]
struct Case {
    min_a: f32,
    max_b: f32,
}

impl Case {
    const VIDE: Self = Self {
        min_a: f32::INFINITY,
        max_b: f32::NEG_INFINITY,
    };
}

/// Référence indépendante pour le contrôle des huit sommets dans les tests.
#[cfg(test)]
fn tourner_trigo(point: [f32; 3], cos: [f32; 3], sin: [f32; 3]) -> [f32; 3] {
    let apres_x = [
        point[0],
        cos[0] * point[1] - sin[0] * point[2],
        sin[0] * point[1] + cos[0] * point[2],
    ];
    let apres_y = [
        cos[1] * apres_x[0] + sin[1] * apres_x[2],
        apres_x[1],
        -sin[1] * apres_x[0] + cos[1] * apres_x[2],
    ];
    [
        cos[2] * apres_y[0] - sin[2] * apres_y[1],
        sin[2] * apres_y[0] + cos[2] * apres_y[1],
        apres_y[2],
    ]
}

fn borner_unitaire(valeur: f32) -> f32 {
    if valeur.is_nan() {
        0.0
    } else {
        valeur.clamp(0.0, 1.0)
    }
}

fn melanger(depart: f32, arrivee: f32, t: f32) -> f32 {
    depart + t * (arrivee - depart)
}

fn intervalle_relatif(objet: ObjetLoge, vitre: f32) -> Option<(f32, f32)> {
    if !objet.centre_z.is_finite()
        || !objet.taille.into_iter().all(f32::is_finite)
        || !objet.angles.into_iter().all(f32::is_finite)
    {
        return None;
    }

    let deg_vers_rad = std::f32::consts::PI / 180.0;
    let (sin_x, cos_x) = (objet.angles[0] * deg_vers_rad).sin_cos();
    let (sin_y, cos_y) = (objet.angles[1] * deg_vers_rad).sin_cos();
    // Dernière ligne de Rz · Ry · Rx (Jeu.metal). La rotation autour
    // de Z intervient en dernier et conserve la profondeur.
    let z_par_x = -sin_y;
    let z_par_y = sin_x * cos_y;
    let z_par_z = cos_x * cos_y;

    let (decal_min, decal_max) = if objet.cloison != 0 {
        let demi_xy =
            0.5 * (objet.taille[0].abs() * z_par_x.abs() + objet.taille[1].abs() * z_par_y.abs());
        let epaisseur_z = objet.taille[2] * z_par_z;
        (
            epaisseur_z.min(0.0) - demi_xy,
            epaisseur_z.max(0.0) + demi_xy,
        )
    } else {
        let rayon = 0.5
            * (objet.taille[2].abs() * z_par_z.abs()
                + objet.taille[0].abs() * z_par_x.abs()
                + objet.taille[1].abs() * z_par_y.abs());
        (-rayon, rayon)
    };

    let rel_centre = objet.centre_z - vitre;
    let a_brut = rel_centre + decal_min;
    let b_brut = rel_centre + decal_max;
    if !a_brut.is_finite() || !b_brut.is_finite() {
        return None;
    }
    if b_brut <= 0.0 || a_brut >= PORTEE {
        return None;
    }

    Some((a_brut - MARGE, b_brut + MARGE))
}

fn construire_resultat(
    avant: f32,
    arriere: f32,
    visible: f32,
    envie_bornee: f32,
    actif: u32,
) -> ResultatLoge {
    let pivot_cible = melanger(PIVOT_LOIN, PIVOT_PRES, envie_bornee);
    let pivot = pivot_cible.clamp(avant, avant.max(arriere));
    ResultatLoge {
        avant,
        arriere,
        visible: visible.clamp(0.0, 1.0),
        pivot,
        actif,
    }
}

/// Calcule la loge libre, la visibilité, le pivot et l'état d'apparition
/// à partir d'une tranche de solides déjà convertis depuis la scène.
#[must_use]
pub fn calculer_loge(objets: &[ObjetLoge], vitre: f32, envie: f32) -> ResultatLoge {
    let actif = u32::from(envie.is_finite() && envie > SEUIL_APPARITION);
    let envie_bornee = borner_unitaire(envie);
    if !vitre.is_finite() {
        return construire_resultat(DEBUT_MIN, PORTEE, 0.0, envie_bornee, 0);
    }

    let mut debut = DEBUT_MIN;
    let mut cases = [Case::VIDE; NB_CASES];

    for &objet in objets {
        let Some((a, b)) = intervalle_relatif(objet, vitre) else {
            continue;
        };
        if b <= DEBUT_MIN {
            continue;
        }
        if a <= DEBUT_MIN {
            debut = debut.max(b);
            continue;
        }
        let case = &mut cases[((a - DEBUT_MIN) / PAS_CASE) as usize];
        case.min_a = case.min_a.min(a);
        case.max_b = case.max_b.max(b);
    }

    let cible = melanger(CIBLE_LOIN, CIBLE_PRES, envie_bornee);
    let mut poids = 1.0_f32;
    for case in cases {
        if case.max_b <= debut {
            continue;
        }
        if case.min_a - debut >= LARGEUR_MIN {
            let limite = (debut + DEMI_LARGEUR).max(case.min_a - MARGE_ARRIERE_LIMITE);
            if cible < limite {
                let visible = poids.min((limite - cible) / FONDU);
                return construire_resultat(debut, case.min_a, visible, envie_bornee, actif);
            }
            poids = poids.min((cible - limite) / FONDU);
        }
        debut = debut.max(case.max_b);
    }

    let visible = if debut + LARGEUR_MIN <= PORTEE {
        poids
    } else {
        0.0
    };
    construire_resultat(debut.min(PORTEE), PORTEE, visible, envie_bornee, actif)
}

/// Point d'entrée FFI C pour le calcul de la loge de la Chose.
///
/// # Safety
///
/// - Si `compte == 0`, `objets` peut être nul ou non aligné et n'est jamais déréférencé.
/// - Pour une tranche de taille valide, si `objets` est non nul et aligné,
///   il doit pointer vers un tableau contigu valide, aligné pour
///   `ObjetLoge`, contenant au moins `compte` éléments initialisés lisibles pendant toute
///   la durée de l'appel, et tel que `compte * size_of::<ObjetLoge>() <= isize::MAX`.
/// - Par défense contre un appelant invalide, un pointeur nul, mal aligné ou un `compte`
///   dépassant la borne maximale d'une tranche suspend l'affichage.
#[unsafe(no_mangle)]
#[must_use]
pub unsafe extern "C" fn trip_loge(
    objets: *const ObjetLoge,
    compte: usize,
    vitre: f32,
    envie: f32,
) -> ResultatLoge {
    let tranche = if compte == 0 {
        &[]
    } else if objets.is_null() || !objets.is_aligned() || compte > MAX_OBJETS_FFI {
        return construire_resultat(DEBUT_MIN, PORTEE, 0., 0., 0);
    } else {
        // SAFETY: `objets` est non nul et aligné, la taille totale en octets est
        // bornée par `isize::MAX`, et le contrat FFI garantit la validité en lecture
        // des `compte` éléments initialisés.
        unsafe { std::slice::from_raw_parts(objets, compte) }
    };
    calculer_loge(tranche, vitre, envie)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn proche(a: f32, b: f32, tol: f32) -> bool {
        (a - b).abs() <= tol
    }

    fn obstacle(centre_z: f32, taille: [f32; 3], angles: [f32; 3]) -> ObjetLoge {
        ObjetLoge {
            centre_z,
            taille,
            angles,
            cloison: 0,
        }
    }

    fn cloison(centre_z: f32, taille: [f32; 3], angles: [f32; 3]) -> ObjetLoge {
        ObjetLoge {
            centre_z,
            taille,
            angles,
            cloison: 1,
        }
    }

    fn tourner_jeu_metal(point: [f32; 3], angles_deg: [f32; 3]) -> [f32; 3] {
        let k = std::f32::consts::PI / 180.0;
        let (sx, cx) = (angles_deg[0] * k).sin_cos();
        let (sy, cy) = (angles_deg[1] * k).sin_cos();
        let (sz, cz) = (angles_deg[2] * k).sin_cos();
        tourner_trigo(point, [cx, cy, cz], [sx, sy, sz])
    }

    fn bornes_z_huit_sommets(objet: ObjetLoge) -> (f32, f32) {
        let xs = [-0.5 * objet.taille[0], 0.5 * objet.taille[0]];
        let ys = [-0.5 * objet.taille[1], 0.5 * objet.taille[1]];
        let zs = if objet.cloison != 0 {
            [0.0, objet.taille[2]]
        } else {
            [-0.5 * objet.taille[2], 0.5 * objet.taille[2]]
        };
        let mut z_min = f32::INFINITY;
        let mut z_max = f32::NEG_INFINITY;
        for x in xs {
            for y in ys {
                for z in zs {
                    let qz = objet.centre_z + tourner_jeu_metal([x, y, z], objet.angles)[2];
                    z_min = z_min.min(qz);
                    z_max = z_max.max(qz);
                }
            }
        }
        (z_min, z_max)
    }

    /// Oracle par tri complet pour vérifier l'équivalence exacte du partitionnement O(1).
    fn oracle_tri(objets: &[ObjetLoge], vitre: f32, envie: f32) -> ResultatLoge {
        let actif = u32::from(envie.is_finite() && envie > SEUIL_APPARITION);
        let envie_bornee = borner_unitaire(envie);
        if !vitre.is_finite() {
            return construire_resultat(DEBUT_MIN, PORTEE, 0.0, envie_bornee, 0);
        }
        let mut pleins: Vec<(f32, f32)> = objets
            .iter()
            .filter_map(|&o| intervalle_relatif(o, vitre))
            .collect();
        pleins.sort_by(|lhs, rhs| {
            lhs.0
                .total_cmp(&rhs.0)
                .then_with(|| lhs.1.total_cmp(&rhs.1))
        });

        let cible = melanger(CIBLE_LOIN, CIBLE_PRES, envie_bornee);
        let mut debut = DEBUT_MIN;
        let mut poids = 1.0_f32;
        for (a, b) in pleins {
            if b <= debut {
                continue;
            }
            if a - debut >= LARGEUR_MIN {
                let limite = (debut + DEMI_LARGEUR).max(a - MARGE_ARRIERE_LIMITE);
                if cible < limite {
                    return construire_resultat(
                        debut,
                        a,
                        poids.min((limite - cible) / FONDU),
                        envie_bornee,
                        actif,
                    );
                }
                poids = poids.min((cible - limite) / FONDU);
            }
            debut = debut.max(b);
        }
        let visible = if debut + LARGEUR_MIN <= PORTEE {
            poids
        } else {
            0.0
        };
        construire_resultat(debut.min(PORTEE), PORTEE, visible, envie_bornee, actif)
    }

    #[test]
    fn ffi_zero_objet_et_pointeurs_defensifs() {
        // SAFETY: `compte == 0` autorise un pointeur nul ou factice sans déréférencement.
        let r_nul = unsafe { trip_loge(std::ptr::null(), 0, 120.0, 0.5) };
        assert!(proche(r_nul.avant, 50.0, 1e-5));
        assert!(proche(r_nul.arriere, 5300.0, 1e-5));
        assert!(proche(r_nul.visible, 1.0, 1e-5));
        assert!(proche(r_nul.pivot, 1690.0, 1e-4));
        assert_eq!(r_nul.actif, 1);

        // SAFETY: `compte == 0` ne déréférence pas le pointeur factice.
        let r_factice = unsafe { trip_loge(std::ptr::dangling(), 0, 120.0, 0.5) };
        assert_eq!(r_nul, r_factice);

        // SAFETY: pointeur nul géré défensivement même avec `compte > 0`.
        let r_def = unsafe { trip_loge(std::ptr::null(), 128, 120.0, 0.5) };
        assert_eq!((r_def.actif, r_def.visible), (0, 0.));
        // SAFETY: taille rejetée avant toute lecture.
        assert_eq!(
            unsafe { trip_loge(std::ptr::dangling(), usize::MAX, 120., 0.5) },
            r_def
        );
    }

    #[test]
    fn seuil_apparition_et_bornes_flottantes() {
        for envie in [
            -2.0,
            0.0,
            0.003_99,
            0.004,
            f32::NAN,
            f32::NEG_INFINITY,
            f32::INFINITY,
        ] {
            let r = calculer_loge(&[], 0.0, envie);
            assert_eq!(r.actif, 0, "envie={envie} ne doit pas activer la Chose");
            assert!(r.avant.is_finite() && r.arriere.is_finite());
            assert!(r.visible.is_finite() && (0.0..=1.0).contains(&r.visible));
            assert!(r.pivot.is_finite());
        }
        for envie in [0.004_01, 0.005, 0.25, 1.0, 2.5] {
            let r = calculer_loge(&[], 0.0, envie);
            assert_eq!(r.actif, 1, "envie={envie} doit activer la Chose");
            assert!(r.pivot >= 480.0 && r.pivot <= 2900.0);
        }

        let r_vitre_nan = calculer_loge(&[], f32::NAN, 0.5);
        assert_eq!(r_vitre_nan.actif, 0);
        assert!(proche(r_vitre_nan.visible, 0.0, 1e-6));
        assert!(r_vitre_nan.pivot.is_finite());
    }

    #[test]
    fn rotations_jeu_metal_ordre_xyz_obstacles_et_cloisons() {
        // Vérification directe de l'ordre X puis Y (non commutatif) :
        // tige selon Y de longueur 200, tournée de (45°, 45°, 0°).
        // X puis Y => demi-étendue Z = 100 * sin(45°) * cos(45°) = 50.
        // (Y puis X donnerait 70.71.)
        let tige = obstacle(1000.0, [0.0, 200.0, 0.0], [45.0, 45.0, 0.0]);
        let r_pres = calculer_loge(&[tige], 0.0, 1.0);
        let r_loin = calculer_loge(&[tige], 0.0, 0.0);
        assert!(proche(r_pres.arriere, 1000.0 - 50.0 - MARGE, 1e-3));
        assert!(proche(r_loin.avant, 1000.0 + 50.0 + MARGE, 1e-3));

        // Comparaison aux 8 sommets tournés pour de multiples combinaisons X/Y/Z.
        let cas = [
            obstacle(1800.0, [180.0, 160.0, 160.0], [0.0, 0.0, 25.0]),
            obstacle(1800.0, [240.0, 140.0, 80.0], [30.0, 45.0, 60.0]),
            obstacle(1800.0, [120.0, 300.0, 90.0], [-35.0, 70.0, 125.0]),
            cloison(2000.0, [462.0, 260.0, 110.0], [0.0, 0.0, 0.0]),
            cloison(2000.0, [462.0, 260.0, 110.0], [0.0, 0.0, 35.0]),
            cloison(2000.0, [462.0, 260.0, 110.0], [0.0, 30.0, 15.0]),
            cloison(2000.0, [462.0, 260.0, 110.0], [25.0, -40.0, 80.0]),
            cloison(2000.0, [462.0, 260.0, 110.0], [180.0, 0.0, 0.0]),
        ];

        for sol in cas {
            let (z_min, z_max) = bornes_z_huit_sommets(sol);
            let (a, b) = intervalle_relatif(sol, 0.0).expect("solide visible dans la portée");
            assert!(proche(a, z_min - MARGE, 1e-3));
            assert!(proche(b, z_max + MARGE, 1e-3));

            // Aucune pénétration quelle que soit l'envie.
            for n in 0_u16..=100 {
                let envie = f32::from(n) * 0.01;
                let r = calculer_loge(&[sol], 0.0, envie);
                if r.visible > 0.0 {
                    assert!(
                        r.arriere <= z_min + 1e-3 || r.avant >= z_max - 1e-3,
                        "pénétration sur {sol:?}: [{}, {}] vs [{z_min}, {z_max}]",
                        r.avant,
                        r.arriere
                    );
                }
            }
        }
    }

    #[test]
    fn banc_quinze_blocs_et_cloison_a_lenvers() {
        let mut objets = Vec::with_capacity(16);
        for i in (0_u16..15).rev() {
            objets.push(obstacle(
                800.0 + f32::from(i) * 820.0,
                [180.0, 160.0, 160.0],
                [0.0, 0.0, 25.0],
            ));
        }
        objets.push(cloison(2080.0, [462.0, 260.0, 110.0], [0.0, 0.0, 0.0]));

        let mut poses = 0_usize;
        for z_pas in 0_u16..=480 {
            let z = f32::from(z_pas) * 10.0;
            for n in 1_u16..=100 {
                let envie = f32::from(n) * 0.01;
                // SAFETY: `objets` est un `Vec` valide pendant l'appel.
                let r = unsafe { trip_loge(objets.as_ptr(), objets.len(), z, envie) };
                assert_eq!(r.actif, 1);
                assert!(r.visible >= 0.0 && r.visible <= 1.0);
                if r.visible <= 0.0 {
                    continue;
                }
                poses += 1;
                assert!(r.avant >= 50.0 && r.arriere - r.avant >= 430.0);
                assert!(r.pivot >= r.avant && r.pivot <= r.arriere);
                for i in 0_u16..15 {
                    let milieu = 800.0 + f32::from(i) * 820.0 - z;
                    assert!(r.arriere <= milieu - 80.0 || r.avant >= milieu + 80.0);
                }
                assert!(r.arriere <= 2080.0 - z || r.avant >= 2190.0 - z);
            }
        }
        assert!(
            poses > 45_000,
            "poses insuffisantes près des cloisons: {poses}"
        );
    }

    #[test]
    fn grand_nombre_solides_a_lenvers_et_fin_de_tampon() {
        // 2 000 solides en ordre inverse : beaucoup tombent dans les mêmes cases
        // et des cloisons critiques n'arrivent qu'en toute fin de tampon.
        let mut objets = Vec::with_capacity(2_004);
        for i in (0_u16..2_000).rev() {
            let z = 600.0 + f32::from(i) * 18.0;
            // Saute des tranches pour ménager plusieurs loges franches.
            if (1_200.0..2_100.0).contains(&z) || (3_100.0..4_200.0).contains(&z) {
                continue;
            }
            objets.push(obstacle(z, [60.0, 60.0, 40.0], [10.0, 15.0, 20.0]));
        }
        // Cloison décisive placée en tout dernier élément du tampon.
        let mur_final = cloison(1_650.0, [462.0, 260.0, 110.0], [0.0, 20.0, 0.0]);
        objets.push(mur_final);
        let (mur_min, mur_max) = bornes_z_huit_sommets(mur_final);

        for z_pas in 0_u16..=30 {
            let vitre = f32::from(z_pas) * 100.0;
            for n in 0_u16..=20 {
                let envie = f32::from(n) * 0.05;
                let res = calculer_loge(&objets, vitre, envie);
                let ref_res = oracle_tri(&objets, vitre, envie);
                assert!(proche(res.avant, ref_res.avant, 1e-4));
                assert!(proche(res.arriere, ref_res.arriere, 1e-4));
                assert!(proche(res.visible, ref_res.visible, 1e-5));
                assert!(proche(res.pivot, ref_res.pivot, 1e-4));
                assert_eq!(res.actif, ref_res.actif);

                if res.visible > 0.0 {
                    assert!(
                        res.arriere <= mur_min - vitre + 1e-3
                            || res.avant >= mur_max - vitre - 1e-3,
                        "le mur en fin de tampon a été traversé"
                    );
                }
            }
        }
    }

    #[test]
    fn continuite_envie_et_transition_de_case() {
        let mur = cloison(1_700.0, [462.0, 260.0, 110.0], [0.0, 0.0, 0.0]);
        let objets = [mur];

        let mut prec = calculer_loge(&objets, 0.0, 0.0);
        let mut passage_zero = false;
        let mut changement_case = false;
        let pas = 1.0_f32 / 1_000.0;
        let pente_max = (CIBLE_LOIN - CIBLE_PRES) / FONDU * pas + 1e-4;

        for k in 1_u16..=1_000 {
            let envie = f32::from(k) * pas;
            let cur = calculer_loge(&objets, 0.0, envie);
            assert!(
                (cur.visible - prec.visible).abs() <= pente_max,
                "discontinuité de visible à envie={envie}: {} -> {}",
                prec.visible,
                cur.visible
            );
            if !proche(cur.avant, prec.avant, 1e-3) {
                changement_case = true;
                assert!(
                    prec.visible <= pente_max && cur.visible <= pente_max,
                    "changement de case sans extinction: {} -> {}",
                    prec.visible,
                    cur.visible
                );
            }
            if cur.visible <= pente_max {
                passage_zero = true;
            }
            prec = cur;
        }
        assert!(
            changement_case,
            "la Chose doit changer de case entre 0 et 1"
        );
        assert!(
            passage_zero,
            "la visibilité doit s'éteindre au franchissement"
        );
    }

    #[test]
    fn cas_limites_et_defavorables() {
        // Couloir totalement bouché.
        let bloques: Vec<ObjetLoge> = (0_u16..20)
            .map(|i| obstacle(f32::from(i) * 300.0, [100.0, 100.0, 100.0], [0.0, 0.0, 0.0]))
            .collect();
        let r_bloque = calculer_loge(&bloques, 0.0, 0.5);
        assert!(proche(r_bloque.visible, 0.0, 1e-6));
        assert!(r_bloque.pivot.is_finite());

        // Un solide dépassant la portée ne doit pas inverser l'intervalle.
        let geant = [obstacle(2_500.0, [100.0, 100.0, 9_000.0], [0.0, 0.0, 0.0])];
        let r_geant = calculer_loge(&geant, 0.0, 0.5);
        assert!(proche(r_geant.visible, 0.0, 1e-6));
        assert_eq!(r_geant.avant, r_geant.arriere);
        assert!(proche(r_geant.pivot, r_geant.avant, 1e-4));

        // La cible la plus proche est à 570 cm. La placer entre deux faces
        // réservant exactement 430 cm une fois les deux marges déduites.
        let debut = cloison(364., [924., 520., 100.], [0.; 3]);
        let juste_bon = [debut, obstacle(966., [0.; 3], [0.; 3])];
        let juste_court = [debut, obstacle(965.9, [0.; 3], [0.; 3])];
        let r_bon = calculer_loge(&juste_bon, 0.0, 1.0);
        let r_court = calculer_loge(&juste_court, 0.0, 1.0);
        assert_eq!((r_bon.avant, r_bon.arriere), (500., 930.));
        assert!(r_court.avant >= 1001.0);

        // Solides corrompus (NaN/Inf) et dimensions négatives mélangés à une cloison valide.
        let mix = [
            obstacle(f32::NAN, [100.0, 100.0, 100.0], [0.0, 0.0, 0.0]),
            obstacle(1_000.0, [f32::INFINITY, 10.0, 10.0], [0.0, 0.0, 0.0]),
            obstacle(1_000.0, [10.0, 10.0, 10.0], [f32::NAN, 0.0, 0.0]),
            obstacle(1_500.0, [-100.0, -80.0, -60.0], [20.0, 10.0, 5.0]),
            cloison(2_400.0, [462.0, 260.0, -110.0], [0.0, 0.0, 0.0]),
        ];
        let r_mix = calculer_loge(&mix, 0.0, 0.8);
        let r_ref = oracle_tri(&mix, 0.0, 0.8);
        assert!(proche(r_mix.avant, r_ref.avant, 1e-4));
        assert!(proche(r_mix.arriere, r_ref.arriere, 1e-4));
        assert!(proche(r_mix.visible, r_ref.visible, 1e-5));
        assert!(r_mix.pivot.is_finite());
    }
}
