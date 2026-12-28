//! Débris, boule fantôme, fondu des vitres et champ de vision de Trip.
//! Distances en cm, vitesses en cm/s, durées en secondes.

mod suivi;

const K_RUEE: f32 = 2400.0; // cm/s : champ de vision pendant la ruée
const K_VIE_ECLAT: f32 = 1.05; // s : vie des morceaux d'un obstacle cassé
const K_PASSAGE_MONTE: f32 = 0.12; // s : ouverture d'un mur
const K_PASSAGE_TOMBE: f32 = 0.55; // s : extinction de son éclairage
const K_FONDU_JUMELLE: f32 = 0.12; // s : fondu court d'une vitre jumelle
const K_VITRE_LENTE: f32 = 150.0; // cm/s : seuil de pâlissement d'une vitre
const K_VITRE_VIVE: f32 = 650.0; // cm/s : vitesse de pâlissement maximal
const K_PALIT_EN: f32 = 0.03; // s : constante de temps en pâlissement
const K_REVIENT_EN: f32 = 0.12; // s : constante de temps au retour
const K_ALLURE_LENTE: f32 = 300.0; // cm/s : seuil de l'allure
const K_ALLURE_VIVE: f32 = 900.0; // cm/s : allure maximale

#[repr(C)]
#[derive(Default, Debug, Clone, Copy, PartialEq)]
pub struct Eclat {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub vx: f32,
    pub vy: f32,
    pub vz: f32,
    pub taille: f32,
    pub tour: f32,
    pub reste: f32,
    pub forme: i32,
}

#[repr(C)]
#[derive(Default, Debug, Clone, Copy, PartialEq)]
pub struct Casse {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub large: f32,
    pub haut: f32,
    pub profond: f32,
}

#[repr(C)]
#[derive(Default, Debug, Clone, Copy, PartialEq)]
pub struct Fantome {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub vx: f32,
    pub vy: f32,
    pub vz: f32,
    pub reste: f32,
}

#[repr(C)]
#[derive(Default, Debug, Clone, Copy, PartialEq)]
pub struct Ecran {
    pub ruee: f32,
    pub passage: f32,
    pub largeur: f32,
    pub vive: f32,
    pub vitre_x: f32,
    pub vitre_y: f32,
    pub allure: f32,
}

// Amortissement exponentiel vers `but` avec la constante de temps `tau` en secondes.
fn amortir(actuel: f32, but: f32, dt: f32, tau: f32) -> f32 {
    actuel + (but - actuel) * (1.0 - (-dt / tau).exp())
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_eclater(eclats: &mut [Eclat; 42], prochain: &mut i32, tick: i64, c: Casse) {
    // Garder les deux troncatures distinctes et l’ordre des tirages de la partie.
    let graine_pos = ((c.x * 7.0) as i32).wrapping_add(((c.y * 13.0) as i32).wrapping_mul(977));
    let mut g = (tick as u32).wrapping_mul(2_654_435_761) ^ (graine_pos as u32);
    let mut hasard = || {
        g ^= g << 13;
        g ^= g >> 17;
        g ^= g << 5;
        (g & 65_535) as f32 / 65_535.0
    };
    for i in 0..14 {
        let indice = prochain.rem_euclid(42) as usize;
        *prochain = prochain.wrapping_add(1);
        let a = std::f32::consts::TAU * (i as f32 + 0.7 * hasard()) / 14.0;
        let r = 0.25 + 0.75 * hasard().sqrt();
        let cx = a.cos() * r;
        let cy = a.sin() * r;
        let fort = 150.0 + 260.0 * hasard();
        let x = c.x + 0.42 * c.large * cx;
        let y = c.y + 0.42 * c.haut * cy;
        let z = c.z + c.profond * (0.2 + 0.6 * hasard());
        let vx = cx * fort;
        let vy = cy * fort - 60.0;
        let vz = -120.0 + 330.0 * hasard();
        let taille = (0.21 + 0.22 * hasard()) * c.large.min(c.haut);
        let tour = 200.0 + 420.0 * hasard();
        let reste = K_VIE_ECLAT * (0.75 + 0.25 * hasard());
        let forme = (3.0 * hasard()) as i32 % 3;
        let mut eclat = Eclat {
            x,
            y,
            z,
            vx,
            vy,
            vz,
            taille,
            tour,
            reste,
            forme,
        };
        if hasard() > 0.5 {
            eclat.tour = -eclat.tour;
        }
        eclats[indice] = eclat;
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_avancer_eclats(eclats: &mut [Eclat; 42], dt: f32) -> bool {
    let mut actifs = false;
    for m in eclats.iter_mut() {
        if m.reste > 0.0 {
            m.x += m.vx * dt;
            m.y += m.vy * dt;
            m.z += m.vz * dt;
            m.vy += 260.0 * dt;
            m.reste -= dt;
            actifs |= m.reste > 0.0;
        }
    }
    actifs
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_recaler_eclats(eclats: &mut [Eclat; 42], span: f32) {
    for m in eclats.iter_mut() {
        m.z -= span;
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_fantome(f: &mut Fantome, dt: f32) {
    if f.reste > 0.0 {
        f.x += f.vx * dt;
        f.y += f.vy * dt;
        f.z += f.vz * dt;
        f.reste -= dt;
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_fondu_jumelles(jumelles: &mut [f32; 3], vitres: i32, dt: f32) {
    // Le nombre total de vitres comprend la vitre principale.
    let pas = dt / K_FONDU_JUMELLE;
    for (i, presence) in jumelles.iter_mut().enumerate() {
        let cible = if i as i32 + 1 < vitres { 1.0 } else { 0.0 };
        *presence += (cible - *presence).clamp(-pas, pas);
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_ecran(t: &mut Ecran, vitesse: f32, hors_jeu: bool, vx: f32, vy: f32) {
    // Correspond à FixedDeltaSeconds. Les quatre coefficients du lissage
    // peuvent ainsi être calculés à la compilation pour la partie à 120 Hz.
    animer_ecran(t, vitesse, hors_jeu, vx, vy, 1.0 / 120.0);
}

#[inline]
fn animer_ecran(t: &mut Ecran, vitesse: f32, hors_jeu: bool, vx: f32, vy: f32, dt: f32) {
    if t.ruee > 0.0 {
        t.ruee = 0.0f32.max(t.ruee - dt);
    }
    if t.passage >= 0.0 {
        t.passage += dt;
        if t.passage >= K_PASSAGE_MONTE + K_PASSAGE_TOMBE {
            t.passage = -1.0;
        }
    }
    let but_largeur = if hors_jeu {
        0.0
    } else {
        ((vitesse - 600.0) / (K_RUEE - 600.0)).clamp(0.0, 1.0)
    };
    t.largeur = if but_largeur > t.largeur {
        amortir(t.largeur, but_largeur, dt, 0.25)
    } else {
        amortir(t.largeur, but_largeur, dt, 0.6)
    };
    let but_vive = (((vx - t.vitre_x).hypot(vy - t.vitre_y) / dt - K_VITRE_LENTE)
        / (K_VITRE_VIVE - K_VITRE_LENTE))
        .clamp(0.0, 1.0);
    t.vive = if but_vive > t.vive {
        amortir(t.vive, but_vive, dt, K_PALIT_EN)
    } else {
        amortir(t.vive, but_vive, dt, K_REVIENT_EN)
    };
    t.vitre_x = vx;
    t.vitre_y = vy;
    let avance = ((vitesse - K_ALLURE_LENTE) / (K_ALLURE_VIVE - K_ALLURE_LENTE)).clamp(0.0, 1.0);
    t.allure = amortir(t.allure, avance, dt, 0.25);
}

/// Grand axe du fragment, plafonné en angle apparent, même à l'arrêt.
/// Seul le dessin change. La simulation garde sa taille et sa durée de vie.
#[unsafe(no_mangle)]
pub extern "C" fn trip_taille_eclat(m: &Eclat, distance: f32, allure: f32, confort: bool) -> f32 {
    if ![
        m.x, m.y, m.z, m.vx, m.vy, m.vz, m.taille, m.tour, m.reste, distance,
    ]
    .into_iter()
    .all(f32::is_finite)
        || m.taille <= 0.0
        || m.reste <= 0.0
        || distance <= 30.0
        || !(0.0..=1.0).contains(&allure)
        || !(0..=2).contains(&m.forme)
    {
        return 0.0;
    }
    let (part, pente) = if confort {
        (0.40, 0.0095)
    } else {
        (0.60, 0.015)
    };
    let loin = ((distance - 200.0) / 700.0).clamp(0.0, 1.0);
    let taille = (part * m.taille * (1.0 - 0.85 * allure * (1.0 - loin))).min(pente * distance);
    let entree = ((distance - 30.0) / 60.0).min(1.0);
    let u = (m.reste / (0.55 * K_VIE_ECLAT)).min(1.0);
    taille * entree * (u * (2.0 - u)).min(1.0)
}

#[cfg(test)]
mod taille_eclat {
    use super::*;
    #[test]
    fn perspective_et_disparition() {
        for d in [30.0, 30.01, 90.0, 200.0, 400.0, 900.0, 1300.0, f32::MAX] {
            for taille in [0.2, 12.0, 65.0, f32::MAX] {
                let mut m = Eclat {
                    taille,
                    ..Eclat::default()
                };
                let mut precedent = 0.0;
                for i in 0..=100 {
                    m.reste = K_VIE_ECLAT * (i as f32 / 100.0);
                    let normal = trip_taille_eclat(&m, d, 0.0, false);
                    assert!(
                        normal.is_finite()
                            && normal >= precedent
                            && normal <= (taille * 0.60).min(d * 0.015)
                    );
                    precedent = normal;
                    let mut avant = normal;
                    for allure in [0.0, 0.5, 1.0] {
                        let n = trip_taille_eclat(&m, d, allure, false);
                        let c = trip_taille_eclat(&m, d, allure, true);
                        assert!(
                            n <= avant
                                && c <= n
                                && c >= 0.0
                                && c <= (0.40 * taille).min(d * 0.0095)
                        );
                        avant = n;
                    }
                }
                if d > 30.0 {
                    assert!(precedent > 0.0);
                } else {
                    assert_eq!(precedent, 0.0);
                }
            }
        }
    }
    #[test]
    fn bords_et_entrees_invalides() {
        let m = Eclat {
            taille: 20.0,
            reste: 1.0,
            ..Eclat::default()
        };
        for x in [f32::NAN, f32::INFINITY, f32::NEG_INFINITY, -1.0] {
            assert_eq!(trip_taille_eclat(&m, x, 0.0, false), 0.0);
            assert_eq!(trip_taille_eclat(&m, 400.0, x, false), 0.0);
            for e in [Eclat { taille: x, ..m }, Eclat { reste: x, ..m }] {
                assert_eq!(trip_taille_eclat(&e, 400.0, 1.0, true), 0.0);
            }
        }
        assert_eq!(trip_taille_eclat(&m, 400.0, 1.1, false), 0.0);
        assert!(trip_taille_eclat(&m, 30.01, 0.0, false) < 0.001);
        assert!(trip_taille_eclat(&m, 400.0, 1.0, true) > 2.0);
        assert!(trip_taille_eclat(&m, 1300.0, 1.0, false) > 10.0);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn tailles_des_structures_partagees() {
        assert_eq!(size_of::<Eclat>(), 40);
        assert_eq!(size_of::<Casse>(), 24);
        assert_eq!(size_of::<Fantome>(), 28);
        assert_eq!(size_of::<Ecran>(), 28);
    }

    #[test]
    fn eclater_produit_14_eclats_actifs() {
        let mut eclats = [Eclat::default(); 42];
        let mut prochain = 0;
        let c = Casse {
            x: 10.0,
            y: 20.0,
            z: 30.0,
            large: 2.0,
            haut: 3.0,
            profond: 4.0,
        };
        trip_eclater(&mut eclats, &mut prochain, 1, c);
        assert_eq!(prochain, 14);
        for m in &eclats[..14] {
            assert!(m.reste > 0.78 && m.reste <= 1.06);
            assert!((0..=2).contains(&m.forme));
            assert!(m.taille >= 0.41 && m.taille <= 0.87);
            assert!(m.x >= 9.15 && m.x <= 10.85);
            assert!(m.y >= 18.73 && m.y <= 21.27);
            assert!(m.z >= 30.79 && m.z <= 33.21);
        }
        assert_eq!(eclats[14].reste, 0.0);
    }

    #[test]
    fn eclater_indice_modulo_42_sans_modulo_du_compteur() {
        let mut eclats = [Eclat::default(); 42];
        let mut prochain = 40;
        let c = Casse {
            large: 1.0,
            haut: 1.0,
            profond: 1.0,
            ..Default::default()
        };
        trip_eclater(&mut eclats, &mut prochain, 7, c);
        assert_eq!(prochain, 54);
        for (i, m) in eclats.iter().enumerate() {
            assert_eq!(m.reste > 0.0, !(12..40).contains(&i));
        }
    }

    #[test]
    fn eclater_depassement_du_compteur_sans_panique() {
        let mut eclats = [Eclat::default(); 42];
        let mut prochain = i32::MAX;
        let c = Casse {
            large: 1.0,
            haut: 1.0,
            profond: 1.0,
            ..Default::default()
        };
        trip_eclater(&mut eclats, &mut prochain, 1, c);
        assert_eq!(prochain, i32::MAX.wrapping_add(14));
        assert!(eclats.iter().any(|m| m.reste > 0.0));
    }

    #[test]
    fn eclater_est_deterministe_par_graine() {
        let c = Casse {
            x: 1.0,
            y: 2.0,
            z: 3.0,
            large: 2.0,
            haut: 2.0,
            profond: 1.0,
        };
        let mut a = [Eclat::default(); 42];
        let mut pa = 0;
        trip_eclater(&mut a, &mut pa, 42, c);
        let mut b = [Eclat::default(); 42];
        let mut pb = 0;
        trip_eclater(&mut b, &mut pb, 42, c);
        assert_eq!(a, b);
        let mut d = [Eclat::default(); 42];
        let mut pd = 0;
        trip_eclater(&mut d, &mut pd, 43, c);
        assert_ne!(a, d);
    }

    #[test]
    fn eclater_borne_vitesses_et_tour() {
        let mut eclats = [Eclat::default(); 42];
        let mut prochain = 0;
        let c = Casse {
            large: 1.0,
            haut: 1.0,
            profond: 1.0,
            ..Default::default()
        };
        trip_eclater(&mut eclats, &mut prochain, 3, c);
        for m in &eclats[..14] {
            assert!(m.vx.abs() <= 411.0);
            assert!(m.vy >= -471.0 && m.vy <= 351.0);
            assert!(m.vz >= -121.0 && m.vz <= 211.0);
            assert!(m.tour.abs() >= 199.0 && m.tour.abs() <= 621.0);
        }
    }

    #[test]
    fn avancer_eclats_actif_applique_gravite() {
        let mut eclats = [Eclat::default(); 42];
        eclats[3] = Eclat {
            x: 1.0,
            y: 2.0,
            z: 3.0,
            vx: 10.0,
            vy: 20.0,
            vz: -5.0,
            taille: 1.0,
            tour: 1.0,
            reste: 0.5,
            forme: 1,
        };
        trip_avancer_eclats(&mut eclats, 0.1);
        let m = eclats[3];
        assert!((m.x - 2.0).abs() < 1e-6);
        assert!((m.y - 4.0).abs() < 1e-6);
        assert!((m.z - 2.5).abs() < 1e-6);
        assert!((m.vy - 46.0).abs() < 1e-6);
        assert!((m.reste - 0.4).abs() < 1e-6);
    }

    #[test]
    fn avancer_eclats_inactif_inaltere() {
        let mut eclats = [Eclat::default(); 42];
        let avant = Eclat {
            x: 1.0,
            y: 2.0,
            z: 3.0,
            vx: 10.0,
            vy: 20.0,
            vz: -5.0,
            taille: 1.0,
            tour: 1.0,
            forme: 2,
            ..Default::default()
        };
        eclats[0] = avant;
        trip_avancer_eclats(&mut eclats, 0.1);
        assert_eq!(eclats[0], avant);
    }

    #[test]
    fn recaler_eclats_soustrait_span_de_tous_les_z() {
        let mut eclats = [Eclat::default(); 42];
        eclats[0].z = 10.0;
        eclats[1].z = 2.0;
        eclats[1].reste = 0.5;
        trip_recaler_eclats(&mut eclats, 2.5);
        assert_eq!(eclats[0].z, 7.5);
        assert_eq!(eclats[1].z, -0.5);
    }

    #[test]
    fn fantome_actif_suit_sa_vitesse() {
        let mut f = Fantome {
            x: 1.0,
            y: 2.0,
            z: 3.0,
            vx: 10.0,
            vy: 20.0,
            vz: -5.0,
            reste: 0.5,
        };
        trip_fantome(&mut f, 0.1);
        assert!((f.x - 2.0).abs() < 1e-6);
        assert!((f.y - 4.0).abs() < 1e-6);
        assert!((f.z - 2.5).abs() < 1e-6);
        assert!((f.reste - 0.4).abs() < 1e-6);
    }

    #[test]
    fn fantome_inactif_inaltere() {
        let mut f = Fantome {
            x: 1.0,
            y: 2.0,
            z: 3.0,
            vx: 10.0,
            vy: 20.0,
            vz: -5.0,
            ..Default::default()
        };
        let avant = f;
        trip_fantome(&mut f, 0.1);
        assert_eq!(f, avant);
    }

    #[test]
    fn deux_vitres_donnent_une_jumelle() {
        let mut jumelles = [0.0; 3];
        trip_fondu_jumelles(&mut jumelles, 2, 0.12);
        assert_eq!(jumelles, [1.0, 0.0, 0.0]);
    }

    #[test]
    fn fondu_jumelles_plafonne_a_un_pas() {
        let mut jumelles = [1.0; 3];
        trip_fondu_jumelles(&mut jumelles, 1, 0.06);
        assert_eq!(jumelles, [0.5; 3]);
    }

    #[test]
    fn fondu_jumelles_sans_vitre_revient_a_zero() {
        let mut jumelles = [0.7; 3];
        trip_fondu_jumelles(&mut jumelles, 0, 0.12);
        assert_eq!(jumelles, [0.0; 3]);
    }

    #[test]
    fn ecran_ruee_et_passage() {
        let mut t = Ecran {
            ruee: 0.1,
            passage: 0.5,
            ..Default::default()
        };
        animer_ecran(&mut t, 0.0, false, 0.0, 0.0, 0.1);
        assert_eq!(t.ruee, 0.0);
        assert!((t.passage - 0.6).abs() < 1e-6);
        let mut u = Ecran {
            passage: 0.6,
            ..Default::default()
        };
        animer_ecran(&mut u, 0.0, false, 0.0, 0.0, 0.1);
        assert_eq!(u.passage, -1.0);
    }

    #[test]
    fn ecran_hors_jeu_largeur_diminue() {
        let mut t = Ecran {
            passage: -1.0,
            largeur: 1.0,
            ..Default::default()
        };
        trip_ecran(&mut t, 2400.0, true, 0.0, 0.0);
        assert!(t.largeur < 1.0 && t.largeur > 0.0);
    }

    #[test]
    fn ecran_vitre_vive_et_allure_avancent() {
        let mut t = Ecran {
            passage: -1.0,
            ..Default::default()
        };
        animer_ecran(&mut t, 900.0, false, 100.0, 0.0, 0.01);
        assert!(t.vive > 0.0 && t.vive < 1.0);
        assert!(t.allure > 0.0 && t.allure < 1.0);
        assert!(t.largeur > 0.0 && t.largeur < 1.0);
        assert_eq!(t.vitre_x, 100.0);
        assert_eq!(t.vitre_y, 0.0);
    }

    #[test]
    fn ecran_vitesse_faible_tout_recule() {
        let mut t = Ecran {
            passage: -1.0,
            largeur: 1.0,
            vive: 1.0,
            vitre_x: 10.0,
            vitre_y: 20.0,
            allure: 1.0,
            ..Default::default()
        };
        animer_ecran(&mut t, 0.0, false, 10.0, 20.0, 0.01);
        assert!(t.largeur > 0.0 && t.largeur < 1.0);
        assert!(t.vive > 0.0 && t.vive < 1.0);
        assert!(t.allure > 0.0 && t.allure < 1.0);
        assert_eq!(t.vitre_x, 10.0);
        assert_eq!(t.vitre_y, 20.0);
    }

    #[test]
    fn eclats_au_dernier_pas_et_sans_avancer() {
        let mut e = [Eclat::default(); 42];
        assert!(!trip_avancer_eclats(&mut e, 0.0));
        e[0].reste = 0.5;
        e[41].reste = 0.25;
        let avant = e;
        assert!(trip_avancer_eclats(&mut e, 0.0));
        assert_eq!(e, avant);
        assert!(trip_avancer_eclats(&mut e, 0.25));
        assert_eq!(e[41].reste, 0.0);
        assert!(!trip_avancer_eclats(&mut e, 0.25));
        assert_eq!(e[0].reste, 0.0);
    }

    #[test]
    fn eclats_reveilles_apres_extinction_et_remplacement() {
        let mut e = [Eclat::default(); 42];
        let mut temoin = e;
        let mut prochain = 0;
        let mut actifs = false;
        for pas in 0..4096 {
            if matches!(pas % 512, 5 | 12 | 40 | 60) {
                let c = Casse {
                    x: 21.,
                    y: -3.,
                    z: 90.,
                    large: 72.,
                    haut: 45.,
                    profond: 54.,
                };
                let mut indice = prochain;
                trip_eclater(&mut e, &mut prochain, pas, c);
                trip_eclater(&mut temoin, &mut indice, pas, c);
                actifs = true;
            }
            if pas % 101 == 0 {
                trip_recaler_eclats(&mut e, 111.);
                trip_recaler_eclats(&mut temoin, 111.);
            }
            let dt = if pas % 17 == 0 { 0. } else { 1. / 120. };
            if actifs {
                actifs = trip_avancer_eclats(&mut e, dt);
            }
            trip_avancer_eclats(&mut temoin, dt);
            assert_eq!(actifs, temoin.iter().any(|m| m.reste > 0.));
            assert_eq!(e, temoin, "pas {pas}");
        }
        assert!(!actifs);
    }
}
