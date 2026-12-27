//! Service et renvoi sur la vitre principale. Le mouvement et les seuils
//! gardent la précision du jeu original, y compris au bord de la vitre.
mod relais;
mod retour;

use crate::physique::Vecteur;

#[repr(C)]
#[derive(Copy, Clone, Default, PartialEq, Debug)]
pub struct Frappe {
    pub monde: Vecteur,
    pub decalage: Vecteur,
    pub mouvement: Vecteur,
    pub demi: f32,
    pub vitesse: f32,
    pub plafond: f32,
    pub lancement: f32,
    pub angle: f32,
    pub renvois: i32,
}

#[repr(C)]
#[derive(Copy, Clone, Default, PartialEq, Debug)]
pub struct Reponse {
    pub vitesse: Vecteur,
    pub effet: Vecteur,
    pub profondeur: f32,
    pub force: f32,
    pub qualite: i32,
}

const _: () = {
    assert!(std::mem::size_of::<Frappe>() == 72);
    assert!(std::mem::offset_of!(Frappe, renvois) == 68);
    assert!(std::mem::size_of::<Reponse>() == 48);
    assert!(std::mem::offset_of!(Reponse, qualite) == 40);
};

fn echelle(monde: f64) -> f64 {
    (monde - 40.).max(40.)
}

fn axe_frappe(
    decalage: f64,
    mouvement: f64,
    demi: f32,
    monde: f64,
    vitesse_abs: f32,
    couverture: f32,
) -> (f32, f32, f32) {
    let echelle = echelle(monde) as f32;
    let delta_cadre = mouvement as f32 * (monde as f32 - demi).max(0.);
    let mut vitesse_monde = (decalage as f32 * 10. + delta_cadre * 1.6).clamp(-1300., 1300.);
    let bord = decalage as f32 / couverture;
    if bord.abs() > 0.72 {
        // Au bord, le biseau convertit une part de la vitesse de retour en mouvement latéral.
        let t = ((bord.abs() - 0.72) / (1. - 0.72)).min(1.);
        let biseau = t * t * (3. - 2. * t);
        let borne = vitesse_abs.max(1300.);
        vitesse_monde = (vitesse_monde + bord.signum() * vitesse_abs * biseau).clamp(-borne, borne);
    }
    (vitesse_monde, delta_cadre, echelle)
}

fn axe_service(position: f64, monde: f64, limite: f32) -> f64 {
    (position / echelle(monde)).clamp(-f64::from(limite), f64::from(limite))
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_frappe(f: &Frappe, r: &mut Reponse) {
    let couverture = (f.demi + 40.).max(1.);
    let vitesse_abs = f.vitesse.abs();
    let (mut vx, delta_x, echelle_x) = axe_frappe(
        f.decalage.x,
        f.mouvement.x,
        f.demi,
        f.monde.x,
        vitesse_abs,
        couverture,
    );
    let (vy, delta_y, echelle_y) = axe_frappe(
        f.decalage.y,
        f.mouvement.y,
        f.demi,
        f.monde.y,
        vitesse_abs,
        couverture,
    );
    let profondeur = vitesse_abs.max(f.lancement).min(f.plafond);
    // Éviter les échanges sans fin à pleine vitesse au centre.
    if profondeur >= f.plafond * 0.985 && vx.abs() < 140.0 && vy.abs() < 140.0 {
        vx += if f.renvois % 2 == 0 { 320.0 } else { -320.0 };
    }
    let angle = f.angle as f64;
    r.vitesse = Vecteur {
        x: (vx / echelle_x) as f64 * angle,
        y: (vy / echelle_y) as f64 * angle,
    };
    r.effet = Vecteur {
        x: (delta_x * 4.2 / echelle_x) as f64 * angle,
        y: (delta_y * 4.2 / echelle_y) as f64 * angle,
    };
    r.profondeur = profondeur;
    r.force = (0.55 + profondeur.abs() / 5200.).clamp(0.55, 1.);
    let magnitude = f.decalage.x.abs().max(f.decalage.y.abs());
    r.qualite = if magnitude > (couverture * 0.78) as f64 {
        2
    } else if magnitude <= (couverture * 0.20) as f64 {
        1
    } else {
        0
    };
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_position_service(vitre_monde: Vecteur, monde: Vecteur) -> Vecteur {
    Vecteur {
        x: axe_service(vitre_monde.x, monde.x, 0.92),
        y: axe_service(vitre_monde.y, monde.y, 0.78),
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_taille_vitre(
    monde: Vecteur,
    largeur: f32,
    palier: i32,
    difficulte: i32,
    bonus: f32,
    base: f32,
) -> f32 {
    let max = monde.x.min(monde.y).max(45.) as f32;
    if largeur > 0. {
        return (largeur * 0.5).clamp(45., max);
    }
    let facteur = match difficulte {
        0 => 2.,
        2 => 0.5,
        _ => 1.,
    };
    let taille = (1. - 0.01 * (palier as f32 / 2.).floor()).max(0.45);
    (base * facteur * taille * bonus).clamp(45., max)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_depart(vitre_x: f64, biais: f32, numero: u32) -> Vecteur {
    let tour = 2.3999632 * (numero as f32) + 0.7;
    // Au centre, alterner le côté. Près du mur, viser l’espace libre.
    // Le premier départ profite du mur plein à droite.
    let droite = (numero == 0 && vitre_x < 0.5)
        || vitre_x < -0.08
        || (vitre_x <= 0.08 && numero.is_multiple_of(2));
    let sens = if droite { 1. } else { -1. };
    Vecteur {
        x: (sens * (biais + 0.05 * tour.sin())) as f64,
        y: (0.24 * (tour * 1.7 + 1.0).sin()) as f64,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn frappe() -> Frappe {
        Frappe {
            monde: Vecteur { x: 500.0, y: 400.0 },
            decalage: Vecteur { x: 0.0, y: 0.0 },
            mouvement: Vecteur { x: 0.0, y: 0.0 },
            demi: 50.0,
            vitesse: 1000.0,
            plafond: 5000.0,
            lancement: 800.0,
            angle: 1.0,
            renvois: 0,
        }
    }

    fn proche(obtenu: f64, attendu: f64, epsilon: f64) {
        assert!((obtenu - attendu).abs() <= epsilon, "{obtenu} != {attendu}");
    }

    #[test]
    fn centre_immobile() {
        let f = frappe();
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        assert_eq!(r.vitesse, Vecteur { x: 0.0, y: 0.0 });
        assert_eq!(r.effet, Vecteur { x: 0.0, y: 0.0 });
        assert_eq!(r.profondeur, 1000.0);
        assert_eq!(r.qualite, 1);
        proche(f64::from(r.force), 0.7423077, 1e-6);
    }

    #[test]
    fn mouvement_modifie_vitesse_et_effet() {
        let mut f = frappe();
        f.mouvement = Vecteur { x: 0.1, y: -0.2 };
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        proche(r.vitesse.x, 72.0 / 460.0, 1e-6);
        proche(r.vitesse.y, -112.0 / 360.0, 1e-6);
        proche(r.effet.x, 189.0 / 460.0, 1e-6);
        proche(r.effet.y, -294.0 / 360.0, 1e-6);
    }

    #[test]
    fn decalage_ordinaire() {
        let mut f = frappe();
        f.decalage = Vecteur { x: 10.0, y: -20.0 };
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        proche(r.vitesse.x, 100.0 / 460.0, 1e-6);
        proche(r.vitesse.y, -200.0 / 360.0, 1e-6);
        assert_eq!(r.qualite, 0);
        assert_eq!(r.profondeur, 1000.0);
    }

    #[test]
    fn bord_x_egalite_072_sans_bonus() {
        let mut f = frappe();
        f.demi = 60.0;
        f.decalage.x = 72.0;
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        proche(r.vitesse.x, 720.0 / 460.0, 1e-6);
        assert_eq!(r.qualite, 0);
    }

    #[test]
    fn bord_x_au_dessus_072_avec_bonus() {
        let mut f = frappe();
        f.demi = 60.0;
        f.decalage.x = 73.0;
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        assert!(r.vitesse.x > 730.0 / 460.0 && r.vitesse.x < 740.0 / 460.0);
    }

    #[test]
    fn bord_y_et_in_extremis() {
        let mut f = frappe();
        f.decalage.y = 80.0;
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        assert_eq!(r.vitesse.y, (1300.0f32 / 360.0f32) as f64);
        assert_eq!(r.vitesse.x, 0.0);
        assert_eq!(r.qualite, 2);
    }

    #[test]
    fn bord_x_negatif_clamp() {
        let mut f = frappe();
        f.decalage.x = -80.0;
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        assert_eq!(r.vitesse.x, (-1300.0f32 / 460.0f32) as f64);
        assert_eq!(r.qualite, 2);
    }

    #[test]
    fn centre_rapide_anti_blocage_alterne() {
        let mut f = frappe();
        f.vitesse = 5000.0;
        f.plafond = 5000.0;
        f.lancement = 4000.0;
        f.renvois = 0;
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        proche(r.vitesse.x, 320.0 / 460.0, 1e-6);
        assert_eq!(r.profondeur, 5000.0);
        assert_eq!(r.qualite, 1);

        f.renvois = 1;
        trip_frappe(&f, &mut r);
        proche(r.vitesse.x, -320.0 / 460.0, 1e-6);
    }

    #[test]
    fn centre_rapide_mouvement_fort_pas_anti_blocage() {
        let mut f = frappe();
        f.vitesse = 5000.0;
        f.plafond = 5000.0;
        f.lancement = 4000.0;
        f.mouvement.x = 0.3;
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        proche(r.vitesse.x, 216.0 / 460.0, 1e-6);
        assert_eq!(r.qualite, 1);
    }

    #[test]
    fn profondeur_bornee_par_lancement_et_plafond() {
        let mut f = frappe();
        f.lancement = 1000.0;
        f.vitesse = 6000.0;
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        assert_eq!(r.profondeur, 5000.0);
        f.vitesse = 200.0;
        trip_frappe(&f, &mut r);
        assert_eq!(r.profondeur, 1000.0);
    }

    #[test]
    fn angle_actif_divise_inactif_conserve() {
        let mut f = frappe();
        f.decalage.x = 10.0;
        f.mouvement.x = 0.1;
        let mut r_inactif = Reponse::default();
        trip_frappe(&f, &mut r_inactif);
        f.angle = 0.5;
        let mut r_actif = Reponse::default();
        trip_frappe(&f, &mut r_actif);
        assert_eq!(r_actif.vitesse.x, r_inactif.vitesse.x * 0.5);
        assert_eq!(r_actif.vitesse.y, r_inactif.vitesse.y * 0.5);
        assert_eq!(r_actif.effet.x, r_inactif.effet.x * 0.5);
        assert_eq!(r_actif.effet.y, r_inactif.effet.y * 0.5);
        assert_eq!(r_actif.profondeur, r_inactif.profondeur);
        assert_eq!(r_actif.force, r_inactif.force);
        assert_eq!(r_actif.qualite, r_inactif.qualite);
    }

    #[test]
    fn qualite_centre_egalite_020() {
        let mut f = frappe();
        f.demi = 60.0;
        f.decalage.x = 20.0;
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        assert_eq!(r.qualite, 1);
        f.decalage.x = 20.1;
        trip_frappe(&f, &mut r);
        assert_eq!(r.qualite, 0);
    }

    #[test]
    fn qualite_clutch_egalite_078() {
        let mut f = frappe();
        f.demi = 60.0;
        f.decalage.x = 78.0;
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        assert_eq!(r.qualite, 0);
        f.decalage.x = 78.1;
        trip_frappe(&f, &mut r);
        assert_eq!(r.qualite, 2);
    }

    #[test]
    fn bord_plein_smooth_step_un() {
        let mut f = frappe();
        f.demi = 60.0;
        f.decalage.x = 100.0;
        f.vitesse = 500.0;
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        assert_eq!(r.vitesse.x, (1300.0f32 / 460.0f32) as f64);
        assert_eq!(r.qualite, 2);
    }

    #[test]
    fn position_service_bornes_et_interieur() {
        let monde = Vecteur { x: 500.0, y: 400.0 };
        assert_eq!(
            trip_position_service(Vecteur { x: 0.0, y: 0.0 }, monde),
            Vecteur { x: 0.0, y: 0.0 }
        );
        assert_eq!(
            trip_position_service(Vecteur { x: 230.0, y: 180.0 }, monde),
            Vecteur { x: 0.5, y: 0.5 }
        );
        assert_eq!(
            trip_position_service(
                Vecteur {
                    x: 1000.0,
                    y: 1000.0
                },
                monde
            ),
            Vecteur {
                x: 0.92f32 as f64,
                y: 0.78f32 as f64
            }
        );
        assert_eq!(
            trip_position_service(
                Vecteur {
                    x: -1000.0,
                    y: -1000.0
                },
                monde
            ),
            Vecteur {
                x: -0.92f32 as f64,
                y: -0.78f32 as f64
            }
        );
        assert_eq!(
            trip_position_service(Vecteur { x: 20.0, y: 10.0 }, Vecteur { x: 10.0, y: 10.0 }),
            Vecteur { x: 0.5, y: 0.25 }
        );
    }

    #[test]
    fn taille_vitre_mode_actif() {
        let monde = Vecteur { x: 500.0, y: 400.0 };
        assert_eq!(trip_taille_vitre(monde, 100.0, 99, 0, 10.0, 50.0), 50.0);
        assert_eq!(trip_taille_vitre(monde, 200.0, 99, 0, 10.0, 50.0), 100.0);
        assert_eq!(trip_taille_vitre(monde, 1000.0, 99, 0, 10.0, 50.0), 400.0);
        assert_eq!(trip_taille_vitre(monde, 10.0, 99, 0, 10.0, 50.0), 45.0);
        assert_eq!(trip_taille_vitre(monde, -10.0, 0, 1, 1.0, 50.0), 50.0);
    }

    #[test]
    fn taille_vitre_mode_inactif_difficulte_et_palier() {
        let monde = Vecteur { x: 500.0, y: 400.0 };
        assert_eq!(trip_taille_vitre(monde, 0.0, 0, 0, 1.0, 50.0), 100.0);
        assert_eq!(trip_taille_vitre(monde, 0.0, 0, 2, 1.0, 50.0), 45.0);
        assert_eq!(trip_taille_vitre(monde, 0.0, 0, 1, 2.0, 50.0), 100.0);
        proche(
            trip_taille_vitre(monde, 0.0, 10, 1, 1.0, 50.0) as f64,
            47.5,
            1e-6,
        );
        assert_eq!(trip_taille_vitre(monde, 0.0, 200, 1, 1.0, 50.0), 45.0);
        assert_eq!(
            trip_taille_vitre(Vecteur { x: 30.0, y: 20.0 }, 0.0, 0, 0, 1.0, 200.0),
            45.0
        );
    }

    #[test]
    fn depart_alterne() {
        assert!(trip_depart(0.0, 0.1, 0).x > 0.0);
        assert!(trip_depart(0.0, 0.1, 1).x < 0.0);
        assert!(trip_depart(0.0, 0.1, 2).x > 0.0);
        assert!(trip_depart(0.0, 0.1, 3).x < 0.0);
        assert!(trip_depart(0.0, 0.1, 0).y > 0.0);
    }

    #[test]
    fn depart_premier_et_contre_mur() {
        assert!(trip_depart(0.4, 0.1, 0).x > 0.0);
        assert!(trip_depart(0.4, 0.1, 1).x < 0.0);
        assert!(trip_depart(0.9, 0.1, 0).x < 0.0);
        assert!(trip_depart(-0.9, 0.1, 0).x > 0.0);
        assert!(trip_depart(0.5, 0.1, 0).x < 0.0);
        assert!(trip_depart(0.08, 0.1, 1).x < 0.0);
        assert!(trip_depart(-0.08, 0.1, 1).x < 0.0);
        assert!(trip_depart(-0.09, 0.1, 1).x > 0.0);
    }

    #[test]
    fn depart_premier_valeurs() {
        let d = trip_depart(-0.4, 0.1, 0);
        proche(d.x, (0.1f32 + 0.05f32 * 0.7f32.sin()) as f64, 1e-12);
        proche(
            d.y,
            (0.24f32 * (0.7f32 * 1.7f32 + 1.0f32).sin()) as f64,
            1e-12,
        );
    }

    #[test]
    fn monde_petit_echelle_et_facteur_nuls() {
        let mut f = frappe();
        f.monde = Vecteur { x: 10.0, y: 10.0 };
        f.decalage = Vecteur { x: 10.0, y: 10.0 };
        f.mouvement = Vecteur { x: 1.0, y: 1.0 };
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        assert_eq!(r.vitesse, Vecteur { x: 2.5, y: 2.5 });
        assert_eq!(r.effet, Vecteur { x: 0.0, y: 0.0 });
    }

    #[test]
    fn zero_signe_conserve() {
        let mut f = frappe();
        f.decalage = Vecteur { x: -0.0, y: -0.0 };
        f.mouvement = Vecteur { x: -0.0, y: -0.0 };
        let mut r = Reponse::default();
        trip_frappe(&f, &mut r);
        assert_eq!(r.vitesse.x, 0.0);
        assert!(r.vitesse.x.is_sign_negative());
        assert_eq!(r.vitesse.y, 0.0);
        assert!(r.vitesse.y.is_sign_negative());
        assert!(r.effet.x.is_sign_negative());
        assert!(r.effet.y.is_sign_negative());
    }
}
