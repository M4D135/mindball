//! Service de la boule principale, du retour sur la vitre au prochain départ.
//! L’hôte contrôle les obstacles entre la demande de départ et sa validation.
mod elan;

use crate::frappe::trip_depart;
use crate::physique::Vecteur;

#[derive(Default, Debug, Clone, Copy, PartialEq)]
#[repr(C)]
pub struct Bille {
    pub position: Vecteur,
    pub vitesse: Vecteur,
    pub effet: Vecteur,
    pub profondeur: f32,
    pub avance: f32,
    pub duree: f32,
    pub collee: bool,
    pub differee: bool,
    pub avance_tenue: bool,
}

/// Enchaîner la projection de la vitre et le placement de la boule sans
/// renvoyer les coordonnées intermédiaires au moteur.
#[unsafe(no_mangle)]
pub extern "C" fn trip_point_service(vitre: Vecteur, monde: Vecteur, demi: f32) -> Vecteur {
    let point = crate::multiples::trip_position_vitre(vitre, monde, demi);
    crate::frappe::trip_position_service(point, monde)
}

fn poser(b: &mut Bille, point: Vecteur) {
    b.position = point;
    b.profondeur = 1.0;
    b.avance = 0.0;
    b.vitesse = Vecteur::default();
    b.effet = Vecteur::default();
}

fn vitesse_parite(vies: i32) -> Vecteur {
    Vecteur {
        x: if vies % 2 == 0 {
            -0.48_f32 as f64
        } else {
            0.48_f32 as f64
        },
        y: 0.36_f32 as f64,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_poser(b: &mut Bille, point: Vecteur, tenir: bool) {
    poser(b, point);
    if tenir {
        b.differee = false;
        b.collee = true;
        b.duree = 0.0;
    } else {
        b.differee = true;
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_attendre(
    b: &mut Bille,
    point: Vecteur,
    attente: &mut f32,
    dt: f32,
    avance: bool,
) -> bool {
    *attente -= dt;
    poser(b, point);
    b.avance_tenue = avance;
    *attente <= 0.0
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_preparer_service(
    b: &mut Bille,
    point: Vecteur,
    dt: f32,
    tenue: f32,
    lance: bool,
    avance: bool,
) -> bool {
    poser(b, point);
    b.duree += dt;
    // Conserver l’état de la touche jusqu’au contrôle du trajet par l’hôte.
    lance || (avance && !b.avance_tenue) || b.duree >= tenue
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_servir(
    b: &mut Bille,
    valeur: f32,
    vies: i32,
    actif: bool,
    vitre_x: f64,
    biais: f32,
    numero: u32,
) {
    b.collee = false;
    b.duree = 0.0;
    b.vitesse = if actif {
        trip_depart(vitre_x, biais, numero)
    } else {
        vitesse_parite(vies)
    };
    b.avance = valeur;
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_replacer(b: &mut Bille, point: Vecteur, vies: i32, valeur: f32) {
    b.differee = false;
    b.position = point;
    b.vitesse = vitesse_parite(vies);
    b.profondeur = 1.0;
    b.avance = valeur;
    b.effet = Vecteur::default();
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_manque(avant: Vecteur, apres: Vecteur, depuis: f64, vers: f32) -> Vecteur {
    let vers_f64 = vers as f64;
    let alpha = if depuis > vers_f64 {
        (depuis / (depuis - vers_f64)).clamp(0.0, 1.0)
    } else {
        1.0
    };
    // L’interpolation du moteur arrondit le rapport avant les deux produits.
    let alpha = (alpha as f32) as f64;
    Vecteur {
        x: avant.x + (apres.x - avant.x) * alpha,
        y: avant.y + (apres.y - avant.y) * alpha,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn point_sur_la_vitre_puis_dans_le_couloir() {
        let monde = vecteur(420., 300.);
        for vitre in [vecteur(-1., 1.), vecteur(0., 0.), vecteur(0.7, -0.65)] {
            for demi in [45., 110., 300.] {
                let position = vecteur(
                    vitre.x * (420. - demi as f64),
                    vitre.y * (300. - demi as f64),
                );
                let reference = crate::frappe::trip_position_service(position, monde);
                assert_eq!(trip_point_service(vitre, monde, demi), reference);
            }
        }
    }

    fn vecteur(x: f64, y: f64) -> Vecteur {
        Vecteur { x, y }
    }

    #[test]
    fn taille_et_decalage_des_champs() {
        assert_eq!(core::mem::size_of::<Bille>(), 64);
        assert_eq!(core::mem::offset_of!(Bille, position), 0);
        assert_eq!(core::mem::offset_of!(Bille, vitesse), 16);
        assert_eq!(core::mem::offset_of!(Bille, effet), 32);
        assert_eq!(core::mem::offset_of!(Bille, profondeur), 48);
        assert_eq!(core::mem::offset_of!(Bille, avance), 52);
        assert_eq!(core::mem::offset_of!(Bille, duree), 56);
        assert_eq!(core::mem::offset_of!(Bille, collee), 60);
        assert_eq!(core::mem::offset_of!(Bille, differee), 61);
        assert_eq!(core::mem::offset_of!(Bille, avance_tenue), 62);
    }

    #[test]
    fn poser_avec_tenir_efface_differee_et_colle() {
        let mut b = Bille {
            position: vecteur(9.0, -9.0),
            vitesse: vecteur(1.0, 2.0),
            effet: vecteur(3.0, 4.0),
            profondeur: 0.25,
            avance: 7.0,
            duree: 3.5,
            collee: false,
            differee: true,
            avance_tenue: true,
        };
        trip_poser(&mut b, vecteur(-1.5, 2.5), true);
        assert_eq!(b.position, vecteur(-1.5, 2.5));
        assert_eq!(b.profondeur, 1.0);
        assert_eq!(b.avance, 0.0);
        assert_eq!(b.vitesse, Vecteur::default());
        assert_eq!(b.effet, Vecteur::default());
        assert!(!b.differee);
        assert!(b.collee);
        assert_eq!(b.duree, 0.0);
        assert!(b.avance_tenue);
    }

    #[test]
    fn poser_sans_tenir_conserve_collee_duree_et_avance_tenue() {
        let mut b = Bille {
            duree: 2.25,
            collee: true,
            differee: false,
            avance_tenue: false,
            ..Default::default()
        };
        trip_poser(&mut b, vecteur(1.0, 1.0), false);
        assert!(b.differee);
        assert!(b.collee);
        assert_eq!(b.duree, 2.25);
        assert!(!b.avance_tenue);
        assert_eq!(b.position, vecteur(1.0, 1.0));
        assert_eq!(b.profondeur, 1.0);
        assert_eq!(b.avance, 0.0);
        assert_eq!(b.vitesse, Vecteur::default());
        assert_eq!(b.effet, Vecteur::default());

        let mut autre = Bille::default();
        trip_poser(&mut autre, vecteur(2.0, 2.0), false);
        assert!(autre.differee);
        assert!(!autre.collee);
    }

    #[test]
    fn attendre_soustrait_et_pose_en_conservant_l_etat() {
        let mut b = Bille {
            position: vecteur(9.0, 9.0),
            vitesse: vecteur(1.0, 1.0),
            effet: vecteur(2.0, 2.0),
            profondeur: 0.5,
            avance: 3.0,
            duree: 1.5,
            collee: false,
            differee: true,
            avance_tenue: false,
        };
        let mut attente = 0.5_f32;
        let ecoule = trip_attendre(&mut b, vecteur(-2.0, 3.0), &mut attente, 0.25, true);
        assert!(!ecoule);
        assert_eq!(attente, 0.25);
        assert_eq!(b.position, vecteur(-2.0, 3.0));
        assert_eq!(b.profondeur, 1.0);
        assert_eq!(b.avance, 0.0);
        assert_eq!(b.vitesse, Vecteur::default());
        assert_eq!(b.effet, Vecteur::default());
        assert!(b.differee);
        assert!(!b.collee);
        assert_eq!(b.duree, 1.5);
        assert!(b.avance_tenue);
    }

    #[test]
    fn attendre_ecoule_ou_negatif_retourne_vrai() {
        let mut b = Bille {
            differee: true,
            ..Default::default()
        };
        let mut attente = 0.25_f32;
        assert!(trip_attendre(
            &mut b,
            vecteur(1.0, 1.0),
            &mut attente,
            0.25,
            false
        ));
        assert_eq!(attente, 0.0);
        assert!(!b.avance_tenue);

        attente = 0.125_f32;
        assert!(trip_attendre(
            &mut b,
            vecteur(1.0, 1.0),
            &mut attente,
            0.25,
            true
        ));
        assert_eq!(attente, -0.125);
        assert!(b.avance_tenue);
    }

    #[test]
    fn preparer_sans_declencheur_incremente_duree() {
        let mut b = Bille {
            position: vecteur(9.0, 9.0),
            vitesse: vecteur(1.0, 1.0),
            effet: vecteur(1.0, 1.0),
            profondeur: 0.5,
            avance: 2.0,
            duree: 0.5,
            collee: true,
            differee: false,
            avance_tenue: false,
        };
        let demande = trip_preparer_service(&mut b, vecteur(0.5, -0.5), 0.25, 2.0, false, false);
        assert!(!demande);
        assert_eq!(b.duree, 0.75);
        assert_eq!(b.position, vecteur(0.5, -0.5));
        assert_eq!(b.profondeur, 1.0);
        assert_eq!(b.avance, 0.0);
        assert_eq!(b.vitesse, Vecteur::default());
        assert_eq!(b.effet, Vecteur::default());
        assert!(b.collee);
        assert!(!b.differee);
        assert!(!b.avance_tenue);
    }

    #[test]
    fn preparer_front_montant_d_avance_declenche_sans_maj_avance_tenue() {
        let mut b = Bille {
            avance_tenue: false,
            ..Default::default()
        };
        let demande = trip_preparer_service(&mut b, vecteur(0.0, 0.0), 0.25, 2.0, false, true);
        assert!(demande);
        assert!(!b.avance_tenue);
        assert_eq!(b.duree, 0.25);
    }

    #[test]
    fn preparer_appui_tenu_ne_declenche_pas() {
        let mut b = Bille {
            avance_tenue: true,
            ..Default::default()
        };
        let demande = trip_preparer_service(&mut b, vecteur(0.0, 0.0), 0.25, 2.0, false, true);
        assert!(!demande);
        assert!(b.avance_tenue);
    }

    #[test]
    fn preparer_lance_declenche() {
        let mut b = Bille::default();
        assert!(trip_preparer_service(
            &mut b,
            vecteur(0.0, 0.0),
            0.25,
            2.0,
            true,
            false
        ));
    }

    #[test]
    fn preparer_temps_ecoule_declenche() {
        let mut b = Bille {
            duree: 1.75,
            ..Default::default()
        };
        assert!(trip_preparer_service(
            &mut b,
            vecteur(0.0, 0.0),
            0.25,
            2.0,
            false,
            false
        ));
        assert_eq!(b.duree, 2.0);

        let mut autre = Bille {
            duree: 1.5,
            ..Default::default()
        };
        assert!(!trip_preparer_service(
            &mut autre,
            vecteur(0.0, 0.0),
            0.25,
            2.0,
            false,
            false
        ));
        assert_eq!(autre.duree, 1.75);
    }

    #[test]
    fn servir_actif_delegue_a_trip_depart() {
        let mut b = Bille {
            position: vecteur(1.0, 2.0),
            vitesse: vecteur(8.0, 8.0),
            effet: vecteur(3.0, 4.0),
            profondeur: 0.75,
            avance: 9.0,
            duree: 3.0,
            collee: true,
            differee: true,
            avance_tenue: true,
        };
        trip_servir(&mut b, 0.42, 3, true, 0.0, 0.1, 0);
        assert!(!b.collee);
        assert_eq!(b.duree, 0.0);
        assert_eq!(b.avance, 0.42);
        assert_eq!(b.vitesse, crate::frappe::trip_depart(0.0, 0.1, 0));
        assert_eq!(b.position, vecteur(1.0, 2.0));
        assert_eq!(b.effet, vecteur(3.0, 4.0));
        assert_eq!(b.profondeur, 0.75);
        assert!(b.differee);
        assert!(b.avance_tenue);
    }

    #[test]
    fn servir_inactif_vies_paires() {
        let mut b = Bille {
            collee: true,
            duree: 1.0,
            ..Default::default()
        };
        trip_servir(&mut b, 0.5, 2, false, 9.9, 9.9, 99);
        assert_eq!(
            b.vitesse,
            Vecteur {
                x: -0.48_f32 as f64,
                y: 0.36_f32 as f64,
            }
        );
        assert_eq!(b.avance, 0.5);
        assert!(!b.collee);
        assert_eq!(b.duree, 0.0);

        let mut autre = Bille::default();
        trip_servir(&mut autre, 0.5, 0, false, 0.0, 0.0, 0);
        assert_eq!(autre.vitesse, b.vitesse);
    }

    #[test]
    fn servir_inactif_vies_impaires_et_negatives() {
        let mut b = Bille::default();
        trip_servir(&mut b, 0.5, 3, false, 0.0, 0.0, 0);
        assert_eq!(
            b.vitesse,
            Vecteur {
                x: 0.48_f32 as f64,
                y: 0.36_f32 as f64,
            }
        );

        let mut autre = Bille::default();
        trip_servir(&mut autre, 0.5, -1, false, 0.0, 0.0, 0);
        assert_eq!(autre.vitesse, b.vitesse);
    }

    #[test]
    fn servir_actif_sens_et_biais() {
        let mut a = Bille::default();
        trip_servir(&mut a, 0.3, 0, true, 0.0, 0.1, 0);
        assert!(a.vitesse.x > 0.0);

        let mut b = Bille::default();
        trip_servir(&mut b, 0.3, 0, true, 0.0, 0.1, 1);
        assert!(b.vitesse.x < 0.0);

        let mut c = Bille::default();
        trip_servir(&mut c, 0.3, 0, true, 0.0, 0.2, 0);
        assert!((c.vitesse.x - a.vitesse.x - 0.1).abs() < 1e-6);
        assert_eq!(c.vitesse.y, a.vitesse.y);

        let mut mur = Bille::default();
        trip_servir(&mut mur, 0.3, 0, true, -1.0, 0.1, 1);
        assert!(mur.vitesse.x > 0.0);
    }

    #[test]
    fn replacer_conserve_collee_duree_et_avance_tenue() {
        let mut b = Bille {
            position: vecteur(9.0, 9.0),
            vitesse: vecteur(1.0, 1.0),
            effet: vecteur(5.0, 6.0),
            profondeur: 0.25,
            avance: 9.0,
            duree: 4.5,
            collee: true,
            differee: true,
            avance_tenue: true,
        };
        trip_replacer(&mut b, vecteur(-0.75, 1.25), 2, 0.77);
        assert!(!b.differee);
        assert_eq!(b.position, vecteur(-0.75, 1.25));
        assert_eq!(
            b.vitesse,
            Vecteur {
                x: -0.48_f32 as f64,
                y: 0.36_f32 as f64,
            }
        );
        assert_eq!(b.profondeur, 1.0);
        assert_eq!(b.avance, 0.77);
        assert_eq!(b.effet, Vecteur::default());
        assert!(b.collee);
        assert_eq!(b.duree, 4.5);
        assert!(b.avance_tenue);

        let mut autre = Bille::default();
        trip_replacer(&mut autre, vecteur(0.0, 0.0), 5, 0.11);
        assert_eq!(autre.vitesse.x, 0.48_f32 as f64);
        assert!(!autre.collee);
        assert_eq!(autre.duree, 0.0);
        assert!(!autre.avance_tenue);
    }

    #[test]
    fn manque_borne_et_depuis_inferieur_a_vers() {
        assert_eq!(
            trip_manque(vecteur(0.0, 0.0), vecteur(10.0, 20.0), 0.8, 0.4_f32),
            vecteur(10.0, 20.0)
        );
        assert_eq!(
            trip_manque(vecteur(1.0, 2.0), vecteur(10.0, 20.0), 0.2, 0.4_f32),
            vecteur(10.0, 20.0)
        );
        assert_eq!(
            trip_manque(vecteur(1.0, 2.0), vecteur(10.0, 20.0), 0.4, 0.4_f32),
            vecteur(10.0, 20.0)
        );
    }

    #[test]
    fn manque_interpolation_arrondie_en_f32() {
        let alpha = (1.0_f64 / (1.0_f64 - (-0.5_f32 as f64))).clamp(0.0, 1.0);
        // L’interpolation du moteur arrondit le rapport avant les deux produits.
        let alpha = (alpha as f32) as f64;
        let attendu = vecteur(0.0 + (3.0 - 0.0) * alpha, 1.0 + (4.0 - 1.0) * alpha);
        let obtenu = trip_manque(vecteur(0.0, 1.0), vecteur(3.0, 4.0), 1.0, -0.5_f32);
        assert_eq!(obtenu, attendu);
        assert_ne!(obtenu.x, 2.0);
    }

    #[test]
    fn manque_zero_signe() {
        let obtenu = trip_manque(
            Vecteur { x: -0.0, y: -0.0 },
            Vecteur { x: -1.0, y: -2.0 },
            0.0,
            -1.0_f32,
        );
        assert_eq!(obtenu.x, 0.0);
        assert!(obtenu.x.is_sign_negative());
        assert!(obtenu.y.is_sign_negative());

        let mut b = Bille::default();
        trip_poser(&mut b, vecteur(-0.0, -0.0), true);
        assert!(b.vitesse.x.is_sign_positive());
        assert!(b.vitesse.y.is_sign_positive());
        assert!(b.effet.x.is_sign_positive());
    }
}
