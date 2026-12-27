//! Sort de la boule manquée après le déplacement des boules supplémentaires.
use super::retour::Extra;
use crate::bareme::trip_perdre_vie;
use crate::commandes::Mouvement;
use crate::physique::Vecteur;
use crate::service::{Bille, trip_manque};

#[repr(u8)]
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Suite {
    /// Une boule supplémentaire devient la primaire.
    Relais = 0,
    Attente = 1,
    Service = 2,
    /// Bouclier consommé.
    Bouclier = 3,
}

/// Relais après le déplacement de toutes les boules supplémentaires.
///
/// L'hôte remet la première survivante, s'il y en a une, et gère
/// l'indice `origineTrip` ainsi que le retrait de son conteneur.
/// Le point du pas précédent devient le point de passage en cas d’attente.
#[unsafe(no_mangle)]
pub extern "C" fn trip_relais(
    b: &mut Bille,
    m: &mut Mouvement,
    survivante: Option<&Extra>,
    profondeur_absolue: f64,
    actif: bool,
    invincible: bool,
    point: &mut Vecteur,
) -> Suite {
    if let Some(promue) = survivante {
        b.position = promue.position;
        b.vitesse = promue.vitesse;
        b.profondeur = promue.profondeur;
        b.avance = promue.avance;
        b.effet = promue.effet;
        return Suite::Relais;
    }

    if !actif && !invincible {
        return if trip_perdre_vie(m) {
            Suite::Bouclier
        } else {
            Suite::Service
        };
    }
    m.serie = 0;
    m.duree_serie = 0.0;
    if actif {
        // La profondeur absolue est celle du pas précédent. Pour retrouver la
        // traversée de la vitre, rapporter les deux positions au plan actuel.
        *point = trip_manque(
            *point,
            b.position,
            profondeur_absolue - m.distance,
            b.profondeur,
        );
        Suite::Attente
    } else {
        Suite::Service
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn vecteur(x: f64, y: f64) -> Vecteur {
        Vecteur { x, y }
    }

    fn extra() -> Extra {
        Extra {
            position: vecteur(10.0, 20.0),
            vitesse: vecteur(30.0, 40.0),
            profondeur: 1.5,
            avance: 2.5,
            effet: vecteur(50.0, 60.0),
        }
    }

    #[test]
    fn promotion_copie_les_cinq_champs_de_vol() {
        let mut b = Bille {
            avance_tenue: true,
            duree: 0.2,
            ..Bille::default()
        };
        let mut m = Mouvement::default();
        let promue = extra();
        let mut point = vecteur(-1.0, -2.0);

        let suite = trip_relais(&mut b, &mut m, Some(&promue), 0.0, true, false, &mut point);

        assert_eq!(suite, Suite::Relais);
        assert_eq!(b.position, promue.position);
        assert_eq!(b.vitesse, promue.vitesse);
        assert_eq!(b.profondeur, promue.profondeur);
        assert_eq!(b.avance, promue.avance);
        assert_eq!(b.effet, promue.effet);
        assert_eq!(b.duree, 0.2);
        assert!(b.avance_tenue);
        assert_eq!(point, vecteur(-1.0, -2.0));
    }

    #[test]
    fn promotion_prend_le_dessus_sur_le_trip_actif() {
        let mut b = Bille::default();
        let mut m = Mouvement {
            serie: 7,
            duree_serie: 3.0,
            vies: 2,
            ..Mouvement::default()
        };
        let promue = extra();
        let mut point = vecteur(9.0, 9.0);

        let suite = trip_relais(&mut b, &mut m, Some(&promue), 4.0, true, false, &mut point);

        assert_eq!(suite, Suite::Relais);
        assert_eq!(m.serie, 7);
        assert_eq!(m.vies, 2);
        assert_eq!(point, vecteur(9.0, 9.0));
    }

    #[test]
    fn trip_actif_sans_survivante_calcule_le_point_et_remet_la_serie_a_zero() {
        let mut b = Bille {
            position: vecteur(10.0, 20.0),
            profondeur: -2.0,
            ..Bille::default()
        };
        let mut m = Mouvement {
            distance: 4096.25,
            serie: 5,
            duree_serie: 1.25,
            vies: 3,
            ..Mouvement::default()
        };
        let mut point = vecteur(0.0, 10.0);

        let suite = trip_relais(&mut b, &mut m, None, 4098.25, true, false, &mut point);

        assert_eq!(suite, Suite::Attente);
        assert_eq!(point, vecteur(5.0, 15.0));
        assert_eq!(m.serie, 0);
        assert_eq!(m.duree_serie, 0.0);
        assert_eq!(m.vies, 3);
    }

    #[test]
    fn bouclier_consomme_et_repond_bouclier() {
        let mut b = Bille::default();
        let mut m = Mouvement {
            serie: 4,
            duree_serie: 2.0,
            vies: 3,
            bouclier: true,
            ..Mouvement::default()
        };
        let mut point = vecteur(7.0, 8.0);

        let suite = trip_relais(&mut b, &mut m, None, 0.0, false, false, &mut point);

        assert_eq!(suite, Suite::Bouclier);
        assert!(!m.bouclier);
        assert_eq!(m.serie, 4);
        assert_eq!(m.duree_serie, 2.);
        assert_eq!(m.vies, 3);
        assert_eq!(point, vecteur(7.0, 8.0));
    }

    #[test]
    fn hors_trip_perte_de_vie_et_service() {
        let mut b = Bille::default();
        let mut m = Mouvement {
            serie: 6,
            duree_serie: 1.0,
            vies: 2,
            ..Mouvement::default()
        };
        let mut point = vecteur(7.0, 8.0);

        let suite = trip_relais(&mut b, &mut m, None, 0.0, false, false, &mut point);

        assert_eq!(suite, Suite::Service);
        assert_eq!(m.vies, 1);
        assert_eq!(m.serie, 0);
        assert_eq!(m.duree_serie, 0.0);
        assert_eq!(point, vecteur(7.0, 8.0));
    }

    #[test]
    fn hors_trip_invincible_service_sans_perte_de_vie() {
        let mut b = Bille::default();
        let mut m = Mouvement {
            serie: 9,
            duree_serie: 4.5,
            vies: 2,
            bouclier: true,
            ..Mouvement::default()
        };
        let mut point = vecteur(7.0, 8.0);

        let suite = trip_relais(&mut b, &mut m, None, 0.0, false, true, &mut point);

        assert_eq!(suite, Suite::Service);
        assert_eq!(m.vies, 2);
        assert!(m.bouclier);
        assert_eq!(m.serie, 0);
        assert_eq!(m.duree_serie, 0.0);
        assert_eq!(point, vecteur(7.0, 8.0));
    }

    #[test]
    fn point_exact_sur_le_plan_et_priorite_de_l_attente() {
        let mut m = Mouvement {
            distance: 4096.25,
            bouclier: true,
            ..Mouvement::default()
        };
        let mut b = Bille {
            position: vecteur(0.5, 1.),
            ..Bille::default()
        };
        let mut point = Vecteur::default();
        assert_eq!(
            trip_relais(&mut b, &mut m, None, 4098.25, true, true, &mut point),
            Suite::Attente
        );
        assert_eq!(point, b.position);
        assert!(m.bouclier);
    }
}
