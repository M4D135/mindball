//! Déplacement du joueur, décompte des bonus et durée des sections à 120 Hz.
//! Conserve les arrondis du jeu entre les entrées, la vitre et la distance.
use crate::physique::Vecteur;
use crate::vitesse::trip_duree_palier;

#[repr(C)]
#[derive(Copy, Clone, Default, PartialEq, Debug)]
pub struct Commande {
    pub limite: f64,
    pub x: f32,
    pub y: f32,
    pub profondeur: f32,
    pub vitesse_boule: f32,
    pub rythme: f32,
    pub croisiere: f32,
    pub acceleration: f32,
    pub difficulte: i32,
    pub palier: i32,
    pub absolue: bool,
    pub avance: bool,
    pub boost: bool,
    pub invincible: bool,
    pub actif: bool,
    pub rapide: bool,
    pub ferro: bool,
}

#[repr(C)]
#[derive(Copy, Clone, Default, PartialEq, Debug)]
pub struct Mouvement {
    pub vitre: Vecteur,
    pub geste: Vecteur,
    pub distance: f64,
    pub vitesse: f32,
    pub report: f32,
    pub points: i32,
    pub serie: i32,
    pub duree_serie: f32,
    pub multiplicateur: f32,
    pub brume: f32,
    pub colle: f32,
    pub perce: f32,
    pub rapide: f32,
    pub temps: f32,
    pub retards: i32,
    pub vies: i32,
    pub taille_bonus: f32,
    pub bouclier: bool,
    pub jumelle: bool,
    pub duree_jumelle: f32,
    pub vitre_jumelle: Vecteur,
}

// Bornes et extrema exactement comme les modèles FMath C++ : l'égalité
// renvoie le premier argument et un zéro signé non borné est conservé.
fn max_f32(x: f32, y: f32) -> f32 {
    if x >= y { x } else { y }
}

fn min_f32(x: f32, y: f32) -> f32 {
    if x <= y { x } else { y }
}

fn max_f64(x: f64, y: f64) -> f64 {
    if x >= y { x } else { y }
}

fn clamp_f32(x: f32, a: f32, b: f32) -> f32 {
    if x < a {
        a
    } else if x > b {
        b
    } else {
        x
    }
}

fn interp_constante(from: f32, to: f32, dt: f32, acceleration: f32) -> f32 {
    let d = to - from;
    // Le seuil de rattrapage porte sur le carré de la distance.
    if d * d < 1e-8f32 {
        to
    } else {
        from + clamp_f32(d, (-acceleration) * dt, acceleration * dt)
    }
}

/// Même durée initiale à l'entrée dans la section et après expiration.
#[unsafe(no_mangle)]
pub extern "C" fn trip_delai_palier(palier: i32, difficulte: i32) -> f32 {
    let facteur = match difficulte {
        0 => 1.18,
        2 => 0.88,
        _ => 1.,
    };
    trip_duree_palier(palier) * facteur
}

/// Remet la vitre au centre lors d'un départ arrêté. Le passage en vol
/// conserve au contraire la trajectoire et ne passe jamais ici.
#[unsafe(no_mangle)]
pub extern "C" fn trip_repartir(jeu: &mut Mouvement, conserver: bool) {
    if conserver {
        jeu.vitre = Vecteur::default();
        jeu.geste = Vecteur::default();
        jeu.distance = 0.;
        jeu.vitesse = 0.;
        jeu.serie = 0;
        jeu.duree_serie = 0.;
    } else {
        *jeu = Mouvement {
            vies: 5,
            taille_bonus: 1.,
            ..Mouvement::default()
        };
    }
}

/// Renvoie 0 en temps normal, 1 si le délai expire et 2 si une vie est due.
#[unsafe(no_mangle)]
pub extern "C" fn trip_commande(jeu: &mut Mouvement, entree: &Commande) -> i32 {
    // La distance garde le pas en double, le reste utilise un flottant simple.
    let pas: f64 = 1.0 / 120.0;
    let dt = pas as f32;
    let ancienne_vitre = jeu.vitre;
    if entree.absolue {
        jeu.vitre.x = entree.x.clamp(-1., 1.) as f64;
        jeu.vitre.y = entree.y.clamp(-1., 1.) as f64;
    } else {
        // La sensibilité peut doubler la course de la manette. Le facteur
        // est arrondi avant la multiplication en double du vecteur.
        let facteur = (1.65f32 * dt) as f64;
        jeu.vitre.x = (jeu.vitre.x + entree.x.clamp(-2., 2.) as f64 * facteur).clamp(-1., 1.);
        jeu.vitre.y = (jeu.vitre.y + entree.y.clamp(-2., 2.) as f64 * facteur).clamp(-1., 1.);
    }
    // Lissage en double : demi-ancien geste plus déplacement de la vitre.
    jeu.geste.x = jeu.geste.x * 0.5 + (jeu.vitre.x - ancienne_vitre.x);
    jeu.geste.y = jeu.geste.y * 0.5 + (jeu.vitre.y - ancienne_vitre.y);

    let vitesse_difficulte = match entree.difficulte {
        0 => 0.90,
        2 => 1.12,
        _ => 1.,
    };
    let croisiere_base = if entree.rapide { 525. } else { 500. };
    // Envol Trip : croisière et accélération fournies, sans difficulté.
    let vol_seul = entree.actif && entree.croisiere >= 0.0f32;
    let allure_boule = if entree.actif { entree.rythme } else { 1.0f32 };
    let (cible, acceleration) = if vol_seul {
        (entree.croisiere, entree.acceleration)
    } else {
        let base = if entree.boost {
            1400.0f32
        } else if entree.avance {
            croisiere_base
        } else {
            0.0f32
        };
        (
            base * vitesse_difficulte * allure_boule,
            (if entree.boost { 2100.0f32 } else { 1300.0f32 }) * vitesse_difficulte,
        )
    };
    jeu.vitesse = interp_constante(jeu.vitesse, cible, dt, acceleration);
    // Plafond anti-dépassement devant une boule sortante, hors Trip actif.
    if entree.profondeur > 0.0f32
        && entree.profondeur < 320.0f32
        && entree.vitesse_boule > 0.0f32
        && !entree.actif
    {
        jeu.vitesse = min_f32(jeu.vitesse, entree.vitesse_boule * allure_boule * 0.85f32);
    }
    if entree.limite >= 0.0 {
        // Distance libre en double, division par le pas en double, puis f32.
        let libre = max_f64(0.0, entree.limite - jeu.distance);
        jeu.vitesse = min_f32(jeu.vitesse, (libre / pas) as f32);
    }

    let ancienne_distance = jeu.distance;
    jeu.distance += jeu.vitesse as f64 * pas;
    let distance_cm = jeu.distance - ancienne_distance;
    // FERRO compte les mètres : division en double avant conversion en f32.
    let increment_report = if entree.ferro {
        (distance_cm / 100.0) as f32
    } else {
        distance_cm as f32
    };
    jeu.report += increment_report;
    if jeu.report >= 1.0f32 {
        let gagne = jeu.report.floor() as i32;
        jeu.report -= gagne as f32;
        jeu.points = jeu.points.saturating_add(gagne);
    }

    // Seule une série active a un compte à rebours.
    if jeu.serie > 0 {
        jeu.duree_serie -= dt;
        if jeu.duree_serie <= 0.0f32 {
            jeu.serie = 0;
            jeu.duree_serie = 0.0f32;
        }
    }
    jeu.multiplicateur = max_f32(0.0f32, jeu.multiplicateur - dt);
    jeu.brume = max_f32(0.0f32, jeu.brume - dt);
    jeu.colle = max_f32(0.0f32, jeu.colle - dt);
    jeu.perce = max_f32(0.0f32, jeu.perce - dt);
    jeu.rapide = max_f32(0.0f32, jeu.rapide - dt);

    // Trip gèle le chronomètre. Une expiration antérieure reste effective.
    if !entree.actif {
        jeu.temps -= dt;
    }
    if jeu.temps <= 0.0f32 {
        jeu.temps = trip_delai_palier(entree.palier, entree.difficulte);
        jeu.retards = jeu.retards.saturating_add(1);
        if (entree.palier >= 2 || jeu.retards > 2) && !entree.invincible {
            return 2;
        }
        return 1;
    }
    0
}

#[cfg(test)]
mod tests {
    use super::*;

    fn entree_par_defaut() -> Commande {
        Commande {
            limite: -1.0,
            x: 0.0,
            y: 0.0,
            profondeur: 0.0,
            vitesse_boule: 0.0,
            rythme: 1.0,
            croisiere: 500.0,
            acceleration: 1300.0,
            difficulte: 1,
            palier: 0,
            absolue: false,
            avance: false,
            boost: false,
            invincible: false,
            actif: false,
            rapide: false,
            ferro: false,
        }
    }

    fn mouvement_par_defaut() -> Mouvement {
        Mouvement {
            temps: 10.0,
            ..Mouvement::default()
        }
    }

    #[test]
    fn nouveau_depart_efface_les_bonus() {
        let mut j = Mouvement {
            points: 400,
            vies: 2,
            multiplicateur: 3.,
            taille_bonus: 2.4,
            jumelle: true,
            duree_jumelle: 12.,
            vitre_jumelle: Vecteur { x: 1., y: -1. },
            bouclier: true,
            colle: 1.,
            perce: 2.,
            retards: 4,
            report: 0.25,
            ..Mouvement::default()
        };
        trip_repartir(&mut j, false);
        assert_eq!(
            j,
            Mouvement {
                vies: 5,
                taille_bonus: 1.,
                ..Mouvement::default()
            }
        );
    }

    #[test]
    fn reprise_conserve_les_prises_et_le_report() {
        let mut j = Mouvement {
            points: 400,
            vies: 2,
            multiplicateur: 3.,
            taille_bonus: 2.4,
            jumelle: true,
            duree_jumelle: 12.,
            vitre_jumelle: Vecteur { x: 1., y: -1. },
            bouclier: true,
            colle: 1.,
            perce: 2.,
            retards: 4,
            report: 0.25,
            serie: 4,
            duree_serie: 1.,
            vitesse: 500.,
            distance: 4235.,
            vitre: Vecteur { x: 0.7, y: 0.2 },
            geste: Vecteur { x: 0.1, y: -0.1 },
            ..Mouvement::default()
        };
        let avant = j;
        trip_repartir(&mut j, true);
        assert_eq!(
            j,
            Mouvement {
                vitre: Vecteur::default(),
                geste: Vecteur::default(),
                distance: 0.,
                vitesse: 0.,
                serie: 0,
                duree_serie: 0.,
                ..avant
            }
        );
    }

    #[test]
    fn interfaces_natives() {
        use std::mem::{offset_of, size_of};
        assert_eq!(size_of::<Commande>(), 56);
        assert_eq!(offset_of!(Commande, absolue), 44);
        assert_eq!(size_of::<Mouvement>(), 120);
        assert_eq!(offset_of!(Mouvement, vies), 88);
        assert_eq!(offset_of!(Mouvement, bouclier), 96);
        assert_eq!(offset_of!(Mouvement, duree_jumelle), 100);
        assert_eq!(offset_of!(Mouvement, vitre_jumelle), 104);
        assert_eq!(offset_of!(Mouvement, retards), 84);
    }

    #[test]
    fn relative_produit_en_double() {
        let mut j = mouvement_par_defaut();
        let e = Commande {
            x: 0.7,
            y: -3.,
            ..entree_par_defaut()
        };
        trip_commande(&mut j, &e);
        let pas = (1.65f32 * (1. / 120.) as f32) as f64;
        assert_eq!(j.vitre.x, 0.7f32 as f64 * pas);
        assert_eq!(j.vitre.y, -2. * pas);
    }

    #[test]
    fn absolue_borne_a_un() {
        let mut e = entree_par_defaut();
        e.absolue = true;
        e.x = 2.5;
        e.y = -3.0;
        let mut j = mouvement_par_defaut();
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert_eq!(j.vitre.x, 1.0);
        assert_eq!(j.vitre.y, -1.0);
    }

    #[test]
    fn relative_borne_deux_et_vitre_borne() {
        let mut e = entree_par_defaut();
        e.x = 3.0;
        let mut j = mouvement_par_defaut();
        j.vitre.x = 0.99;
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert_eq!(j.vitre.x, 1.0);
    }

    #[test]
    fn geste_lissage_et_decroissance() {
        let mut e = entree_par_defaut();
        e.absolue = true;
        e.x = 0.5;
        e.y = -0.25;
        let mut j = mouvement_par_defaut();
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert_eq!(j.geste.x, 0.5);
        assert_eq!(j.geste.y, -0.25);
        j.geste.x = 1.0;
        j.vitre.x = 0.5;
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert_eq!(j.geste.x, 0.5);
    }

    #[test]
    fn interp_sous_seuil_atteint_cible() {
        let mut j = mouvement_par_defaut();
        j.vitesse = 0.00009;
        assert_eq!(trip_commande(&mut j, &entree_par_defaut()), 0);
        assert_eq!(j.vitesse, 0.0);
    }

    #[test]
    fn avance_acceleration_1300() {
        let mut e = entree_par_defaut();
        e.avance = true;
        let mut j = mouvement_par_defaut();
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert!(j.vitesse > 10.8 && j.vitesse < 10.9);
    }

    #[test]
    fn boost_acceleration_2100() {
        let mut e = entree_par_defaut();
        e.boost = true;
        let mut j = mouvement_par_defaut();
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert!(j.vitesse > 17.4 && j.vitesse < 17.6);
    }

    #[test]
    fn difficulte_0_et_2_acceleration() {
        let mut e = entree_par_defaut();
        e.avance = true;
        e.difficulte = 0;
        let mut j = mouvement_par_defaut();
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert!(j.vitesse > 9.7 && j.vitesse < 9.8);
        e.difficulte = 2;
        let mut j = mouvement_par_defaut();
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert!(j.vitesse > 12.1 && j.vitesse < 12.2);
    }

    #[test]
    fn plafond_boule_85_et_bornes() {
        let mut e = entree_par_defaut();
        e.profondeur = 100.0;
        e.vitesse_boule = 100.0;
        let mut j = mouvement_par_defaut();
        j.vitesse = 1000.0;
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert_eq!(j.vitesse, 85.0);
        e.profondeur = 320.0;
        let mut j = mouvement_par_defaut();
        j.vitesse = 1000.0;
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert!(j.vitesse > 900.0);
        e.actif = true;
        e.profondeur = 100.0;
        let mut j = mouvement_par_defaut();
        j.vitesse = 1000.0;
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert!(j.vitesse > 900.0);
    }

    #[test]
    fn limite_voyage() {
        let mut e = entree_par_defaut();
        e.limite = 11.0;
        let mut j = mouvement_par_defaut();
        j.distance = 10.0;
        j.vitesse = 1000.0;
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert_eq!(j.vitesse, 120.0);
        e.limite = -1.0;
        let mut j = mouvement_par_defaut();
        j.vitesse = 1000.0;
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert!(j.vitesse > 900.0);
        e.limite = 5.0;
        let mut j = mouvement_par_defaut();
        j.distance = 10.0;
        j.vitesse = 1000.0;
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert_eq!(j.vitesse, 0.0);
    }

    #[test]
    fn vol_seul_et_croisiere_negative() {
        let mut e = entree_par_defaut();
        e.actif = true;
        e.croisiere = 300.0;
        e.acceleration = 200.0;
        let mut j = mouvement_par_defaut();
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert!(j.vitesse > 1.6 && j.vitesse < 1.7);
        e.croisiere = -1.0;
        e.rythme = 2.0;
        e.avance = true;
        let mut j = mouvement_par_defaut();
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert!(j.vitesse > 10.8 && j.vitesse < 10.9);
    }

    #[test]
    fn rapide_525_et_rythme_inactif() {
        let mut e = entree_par_defaut();
        e.rapide = true;
        e.avance = true;
        let mut j = mouvement_par_defaut();
        j.vitesse = 525.0;
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert_eq!(j.vitesse, 525.0);
        e.rapide = false;
        e.rythme = 3.0;
        let mut j = mouvement_par_defaut();
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert!(j.vitesse > 10.8 && j.vitesse < 10.9);
    }

    #[test]
    fn distance_report_non_ferro() {
        let mut e = entree_par_defaut();
        e.avance = true;
        let mut j = mouvement_par_defaut();
        j.vitesse = 500.0;
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert_eq!(j.points, 4);
        assert!(j.report > 0.16 && j.report < 0.17);
        assert!(j.distance > 4.16 && j.distance < 4.17);
    }

    #[test]
    fn distance_report_ferro_divise_100() {
        let mut e = entree_par_defaut();
        e.avance = true;
        e.ferro = true;
        let mut j = mouvement_par_defaut();
        j.vitesse = 500.0;
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert_eq!(j.points, 0);
        assert!(j.report > 0.04 && j.report < 0.045);
    }

    #[test]
    fn combo_et_bonus_a_zero() {
        let mut j = mouvement_par_defaut();
        j.serie = 2;
        j.duree_serie = 0.005;
        assert_eq!(trip_commande(&mut j, &entree_par_defaut()), 0);
        assert_eq!(j.serie, 0);
        assert_eq!(j.duree_serie, 0.0);
        let mut j = mouvement_par_defaut();
        j.multiplicateur = 0.005;
        j.brume = 0.005;
        j.colle = 0.005;
        j.perce = 0.005;
        j.rapide = 0.005;
        assert_eq!(trip_commande(&mut j, &entree_par_defaut()), 0);
        assert_eq!(j.multiplicateur, 0.0);
        assert_eq!(j.brume, 0.0);
        assert_eq!(j.colle, 0.0);
        assert_eq!(j.perce, 0.0);
        assert_eq!(j.rapide, 0.0);
        let mut j = mouvement_par_defaut();
        j.duree_serie = 0.005;
        assert_eq!(trip_commande(&mut j, &entree_par_defaut()), 0);
        assert_eq!(j.duree_serie, 0.005);
    }

    #[test]
    fn timeout_grace_puis_troisieme() {
        let mut e = entree_par_defaut();
        e.palier = 1;
        let mut j = mouvement_par_defaut();
        j.temps = 0.0;
        assert_eq!(trip_commande(&mut j, &e), 1);
        assert_eq!(j.temps, 135.0);
        assert_eq!(j.retards, 1);
        e.palier = 0;
        let mut j = mouvement_par_defaut();
        j.temps = 0.0;
        j.retards = 2;
        assert_eq!(trip_commande(&mut j, &e), 2);
        assert_eq!(j.retards, 3);
        assert_eq!(j.temps, 140.0);
    }

    #[test]
    fn timeout_stage_invincible_actif_et_difficulte() {
        let mut e = entree_par_defaut();
        e.palier = 2;
        let mut j = mouvement_par_defaut();
        j.temps = 0.0;
        assert_eq!(trip_commande(&mut j, &e), 2);
        e.palier = 5;
        e.invincible = true;
        let mut j = mouvement_par_defaut();
        j.temps = 0.0;
        assert_eq!(trip_commande(&mut j, &e), 1);
        assert_eq!(j.temps, 130.0);
        e.actif = true;
        e.invincible = false;
        e.palier = 0;
        let mut j = mouvement_par_defaut();
        j.temps = 0.5;
        assert_eq!(trip_commande(&mut j, &e), 0);
        assert_eq!(j.temps, 0.5);
        let mut j = mouvement_par_defaut();
        j.temps = 0.0;
        assert_eq!(trip_commande(&mut j, &e), 1);
        assert_eq!(j.temps, 140.0);
        e.actif = false;
        e.difficulte = 0;
        let mut j = mouvement_par_defaut();
        j.temps = 0.0;
        assert_eq!(trip_commande(&mut j, &e), 1);
        assert!(j.temps > 165.19 && j.temps < 165.21);
    }
}

/// Un appui entre deux pas vaut un seul déplacement. Les touches encore
/// tenues priment sur leur axe. Deux directions opposées se neutralisent
/// sans rendre la main à une ancienne position de souris.
#[unsafe(no_mangle)]
pub extern "C" fn trip_fleches(tenues: u8, appuis: u8) -> u8 {
    const HORIZONTALE: u8 = 0b0011;
    const VERTICALE: u8 = 0b1100;
    let axe = |masque: u8| {
        if tenues & masque != 0 {
            tenues & masque
        } else {
            appuis & masque
        }
    };
    axe(HORIZONTALE) | axe(VERTICALE)
}

#[cfg(test)]
mod fleches {
    use super::trip_fleches;

    #[test]
    fn appui_bref_sans_maintien() {
        assert_eq!(trip_fleches(0, 1), 1);
        assert_eq!(trip_fleches(0, 0b1111), 0b1111);
        assert_eq!(trip_fleches(0, 0b1111_0000), 0);
    }

    #[test]
    fn maintien_prime_sur_son_axe_seulement() {
        assert_eq!(trip_fleches(2, 1), 2);
        assert_eq!(trip_fleches(1, 4), 1 | 4);
        assert_eq!(trip_fleches(3, 0), 3);
    }

    #[test]
    fn appuis_opposes_brefs_restent_presents() {
        assert_eq!(trip_fleches(0, 1 | 2), 1 | 2);
        assert_eq!(trip_fleches(0, 4 | 8), 4 | 8);
    }
}
