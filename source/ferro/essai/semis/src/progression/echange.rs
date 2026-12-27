use super::{Etat, PENOMBRE, SOBRE, hors_jeu, trip_elancer, trip_rate};

const K_OUVRE_PRES: f32 = 380.0;

#[unsafe(no_mangle)]
pub extern "C" fn trip_percee(
    e: &mut Etat,
    percees: &mut u32,
    profondeur: f32,
    vitesse: f32,
    abri: bool,
    occupe: bool,
    ouvrir: bool,
) -> bool {
    if profondeur > K_OUVRE_PRES && vitesse > 0.0 && !abri && !occupe && !ouvrir && !hors_jeu(e) {
        // La première ouverture aide moins que les suivantes sur un même tir.
        *percees = percees.wrapping_add(1);
        trip_elancer(e, if *percees == 1 { 0.065 } else { 0.12 });
        percees.is_multiple_of(3)
    } else {
        false
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_rate_nuit(
    e: &mut Etat,
    nuit: &mut i32,
    bonus: &mut i32,
    x: f32,
    y: f32,
    z: f32,
) -> bool {
    if e.phase == PENOMBRE && (*nuit > 0 || *bonus > 0) {
        // Un souffle gagné sur ce même pas est déjà disponible.
        if *nuit > 0 {
            *nuit -= 1;
        } else {
            *bonus -= 1;
        }
        e.rates += 1;
        e.phase = SOBRE;
        true
    } else {
        trip_rate(e, x, y, z);
        false
    }
}

#[cfg(test)]
mod tests {
    use super::super::{FIN_DE_NUIT, MONTEE};
    use super::*;

    fn etat(phase: i32) -> Etat {
        Etat {
            phase,
            ..Etat::default()
        }
    }

    fn traverser(e: &mut Etat, serie: &mut u32) -> bool {
        trip_percee(e, serie, 500.0, 1.0, false, false, false)
    }

    #[test]
    fn ouverture_au_dela_de_la_limite() {
        let mut e = etat(MONTEE);
        let mut n = 0;
        for z in [380.0, f32::NAN] {
            assert!(!trip_percee(&mut e, &mut n, z, 1., false, false, false));
            assert_eq!((n, e.elan), (0, 0.));
        }
        let z = 380.0_f32.next_up();
        assert!(!trip_percee(&mut e, &mut n, z, 1., false, false, false));
        assert_eq!((n, e.elan), (1, 0.065));
    }

    #[test]
    fn seule_une_boule_qui_avance_compte() {
        let mut e = etat(MONTEE);
        let mut n = 2;
        for v in [0., -1., f32::NAN] {
            assert!(!trip_percee(&mut e, &mut n, 500., v, false, false, false));
            assert_eq!((n, e.elan), (2, 0.));
        }
        assert!(trip_percee(
            &mut e, &mut n, 500., 0.001, false, false, false
        ));
        assert_eq!((n, e.elan), (3, 0.12));
    }

    #[test]
    fn chaque_blocage_preserve_la_serie() {
        let mut e = etat(MONTEE);
        let mut n = 2;
        for i in 0..3 {
            assert!(!trip_percee(
                &mut e,
                &mut n,
                500.,
                1.,
                i == 0,
                i == 1,
                i == 2
            ));
            assert_eq!((n, e.elan), (2, 0.));
        }
    }

    #[test]
    fn ouverture_et_fin_exclues() {
        for (phase, sortie, accepte) in [
            (MONTEE, 0.999, false),
            (MONTEE, 1., true),
            (MONTEE, f32::NAN, true),
            (FIN_DE_NUIT, 2., false),
        ] {
            let mut e = Etat {
                sortie,
                ..etat(phase)
            };
            let mut n = 2;
            assert_eq!(traverser(&mut e, &mut n), accepte);
            assert_eq!(n, if accepte { 3 } else { 2 });
            assert_eq!(e.elan, if accepte { 0.12 } else { 0. });
        }
    }

    #[test]
    fn trouvaille_tous_les_trois_passages_et_elan_plafonne() {
        let mut e = etat(MONTEE);
        let mut n = 0;
        let mut attendu = 0.0_f32;
        for i in 1..=12 {
            assert_eq!(traverser(&mut e, &mut n), i % 3 == 0);
            attendu = (attendu + if i == 1 { 0.065 } else { 0.12 }).min(1.0);
            assert_eq!((n, e.elan), (i, attendu));
        }
    }

    #[test]
    fn tir_deja_engage() {
        for (mut n, donner) in [(1, false), (2, true)] {
            let mut e = etat(MONTEE);
            let avant = n;
            assert_eq!(traverser(&mut e, &mut n), donner);
            assert_eq!((n, e.elan), (avant + 1, 0.12));
        }
    }

    #[test]
    fn hors_montee_la_trouvaille_reste_possible_sans_elan() {
        let mut e = Etat {
            elan: 0.4,
            ..etat(SOBRE)
        };
        let mut n = 2;
        assert!(traverser(&mut e, &mut n));
        assert_eq!((n, e.elan), (3, 0.4));
    }

    #[test]
    fn retour_a_zero_du_compteur_non_signe() {
        let mut e = etat(MONTEE);
        let mut n = u32::MAX - 2;
        for (i, donne) in [(u32::MAX - 1, false), (u32::MAX, true), (0, true)] {
            assert_eq!(traverser(&mut e, &mut n), donne);
            assert_eq!(n, i);
        }
        assert_eq!(e.elan, 0.12_f32 + 0.12 + 0.12);
    }

    #[test]
    fn la_nuit_passe_avant_le_bonus() {
        let mut e = Etat {
            rates: 41,
            fin: 3.,
            elan: 0.5,
            ratesDeSuite: 2,
            palier: 3.,
            ..etat(PENOMBRE)
        };
        let (mut nuit, mut bonus) = (1, 1);
        assert!(trip_rate_nuit(&mut e, &mut nuit, &mut bonus, 10., 20., 30.));
        assert_eq!((nuit, bonus, e.rates, e.phase), (0, 1, 42, SOBRE));
        assert_eq!((e.fin, e.elan, e.ratesDeSuite, e.palier), (3., 0.5, 2, 3.));
    }

    #[test]
    fn le_bonus_du_pas_courant_est_disponible() {
        let mut e = Etat {
            rates: 7,
            ..etat(PENOMBRE)
        };
        let (mut nuit, mut bonus) = (0, 1);
        assert!(trip_rate_nuit(&mut e, &mut nuit, &mut bonus, 0., 0., 0.));
        assert_eq!((nuit, bonus, e.rates, e.phase), (0, 0, 8, SOBRE));
    }

    #[test]
    fn deux_releves_puis_la_fin() {
        let mut e = etat(PENOMBRE);
        let (mut nuit, mut bonus) = (1, 1);
        for (rates, phase, stock) in [
            (1, SOBRE, 1),
            (2, PENOMBRE, 1),
            (3, SOBRE, 0),
            (4, PENOMBRE, 0),
            (5, FIN_DE_NUIT, 0),
        ] {
            assert_eq!(
                trip_rate_nuit(&mut e, &mut nuit, &mut bonus, 0., 0., 0.),
                phase == SOBRE
            );
            assert_eq!((e.rates, e.phase, nuit + bonus), (rates, phase, stock));
        }
    }

    #[test]
    fn sans_souffle_un_seul_rate() {
        let mut e = Etat {
            rates: 5,
            fin: 2.,
            ..etat(PENOMBRE)
        };
        assert!(!trip_rate_nuit(&mut e, &mut 0, &mut 0, 1., 2., 3.));
        assert_eq!((e.rates, e.phase, e.fin), (6, FIN_DE_NUIT, 0.));
    }

    #[test]
    fn la_premiere_chute_garde_les_souffles() {
        let mut e = Etat {
            rates: 3,
            ..etat(SOBRE)
        };
        let (mut nuit, mut bonus) = (1, 2);
        assert!(!trip_rate_nuit(&mut e, &mut nuit, &mut bonus, 0., 0., 0.));
        assert_eq!((nuit, bonus, e.rates, e.phase), (1, 2, 4, PENOMBRE));
    }

    #[test]
    fn en_montee_un_rate_entame_l_elan() {
        let mut e = Etat {
            elan: 0.5,
            ..etat(MONTEE)
        };
        let (mut nuit, mut bonus) = (1, 1);
        assert!(!trip_rate_nuit(&mut e, &mut nuit, &mut bonus, 0., 0., 0.));
        assert_eq!((nuit, bonus, e.rates, e.ratesDeSuite), (1, 1, 1, 1));
        assert_eq!((e.phase, e.elan), (MONTEE, 0.35));
    }

    #[test]
    fn la_fin_ne_recommence_pas() {
        let mut e = Etat {
            rates: 9,
            fin: 2.5,
            ..etat(FIN_DE_NUIT)
        };
        let (mut nuit, mut bonus) = (1, 1);
        assert!(!trip_rate_nuit(&mut e, &mut nuit, &mut bonus, 0., 0., 0.));
        assert_eq!(
            (nuit, bonus, e.rates, e.phase, e.fin),
            (1, 1, 10, FIN_DE_NUIT, 2.5)
        );
    }
}
