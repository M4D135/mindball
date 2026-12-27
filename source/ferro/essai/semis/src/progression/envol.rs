//! À chaque pas, les prises ont déjà modifié Etat. Avant conserve les repères
//! précédant ces événements. L’hôte applique les effets dans l’ordre du jeu.

use super::{ENVOL, Etat, FIN_DE_NUIT, MONTEE, RETOUR_AU_COULOIR, avancer};

const PAUSE_SERVICE: f32 = 0.18;
const CHOC: f32 = 0.86;
const DEVANT_MUR: f32 = 215.0;

#[derive(Default)]
struct Avant {
    pub phase: i32,
    pub voyages: i32,
    pub palier: f32,
    pub fin: f32,
    pub pose: f32,
    pub relative: f32,
    pub collee: bool,
    pub differee: bool,
    pub abri: bool,
}

#[repr(C)]
#[derive(Default)]
pub struct Suite {
    pub pose: f32,
    pub preparer_fin: bool,
    pub choc: bool,
    pub voyage: bool,
    pub onde: bool,
    pub envol: bool,
    pub atterrir: bool,
    pub proteger: bool,
    pub servir: bool,
}

#[repr(C)]
pub struct Reprise {
    pub seuil_mur: f64,
    pub seuil_obstacle: f64,
    pub position: f32,
    pub cote: f32,
    pub suivante: bool,
    pub flancs: bool,
}

const _: () = {
    use std::mem::{offset_of, size_of};
    assert!(size_of::<Suite>() == 12);
    assert!(offset_of!(Suite, servir) == 11);
    assert!(size_of::<Reprise>() == 32);
    assert!(offset_of!(Reprise, suivante) == 24);
};

#[unsafe(no_mangle)]
pub extern "C" fn trip_pas_couloir(
    e: &mut Etat,
    c: &super::objets::Course,
    phase: i32,
    voyages: i32,
    palier: f32,
    fin: f32,
) -> Suite {
    let entree = Avant {
        phase,
        voyages,
        palier,
        fin,
        pose: c.pose,
        relative: c.relative,
        collee: c.bloque,
        differee: c.service,
        abri: c.abri,
    };
    pas(e, &entree, c.dt)
}

#[inline(always)]
fn pas(e: &mut Etat, entree: &Avant, dt: f32) -> Suite {
    // Tant que la boule part vers le fond, elle tient la Chose en respect.
    e.eclairee = !entree.collee && !entree.differee && !entree.abri && entree.relative > 0.0;
    e.boule = !entree.differee;
    // Le couloir tourne à 120 Hz. Garder la règle générale pour les pas variables.
    const PAS: f32 = 1.0 / 120.0;
    if dt == PAS {
        avancer(e, PAS);
    } else {
        super::trip_pas(e, dt);
    }

    // Le plus souvent, la balle reste en jeu sans changer de phase ni de palier.
    if !entree.abri
        && e.phase == entree.phase
        && e.phase != FIN_DE_NUIT
        && e.voyages == entree.voyages
        && e.palier == entree.palier
    {
        return Suite {
            pose: entree.pose,
            ..Suite::default()
        };
    }

    let preparer_fin = e.phase == FIN_DE_NUIT && entree.phase != FIN_DE_NUIT;
    let choc = e.phase == FIN_DE_NUIT && !e.matin && entree.fin < CHOC && e.fin >= CHOC;
    let voyage = e.voyages > entree.voyages;
    let onde = e.phase == MONTEE && entree.phase != ENVOL && e.palier != entree.palier;

    let envol = e.phase == ENVOL && entree.phase != ENVOL;
    let atterrir = entree.phase == ENVOL && matches!(e.phase, MONTEE | RETOUR_AU_COULOIR);
    let mut pose = if envol {
        -1.0
    } else if atterrir {
        0.0
    } else {
        entree.pose
    };
    // Au pas du service, vider encore les billes avant de tenir la nouvelle.
    let proteger = entree.abri || envol;
    let mut servir = false;
    if proteger && !matches!(e.phase, ENVOL | RETOUR_AU_COULOIR | FIN_DE_NUIT) && pose >= 0.0 {
        pose += dt;
        if pose >= PAUSE_SERVICE {
            servir = true;
            pose = -1.0;
        }
    }

    Suite {
        pose,
        preparer_fin,
        choc,
        voyage,
        onde,
        envol,
        atterrir,
        proteger,
        servir,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_reprise_murs(pose: f64, span: f64, voyages: i32) -> Reprise {
    // Seuils absolus : l'hôte compare base + Z, sans soustraire la base.
    let mur = pose + 1700.0;
    let seuil_mur = pose + 2600.0;
    let seuil_obstacle = mur + 330.0;
    // L'égalité appartient à la section suivante.
    let suivante = mur >= span - 260.0;
    let base = if suivante { span } else { 0.0 };
    let position = (mur - base).max(60.0) as f32;
    let cote = if voyages % 2 != 0 { -1.0 } else { 1.0 };
    let flancs = position > DEVANT_MUR + 60.0;
    Reprise {
        seuil_mur,
        seuil_obstacle,
        position,
        cote,
        suivante,
        flancs,
    }
}

#[cfg(test)]
mod tests {
    use super::super::{PRISME, SOBRE, objets::Course};
    use super::*;

    const DT: f32 = 1.0 / 120.0;

    fn entree() -> Avant {
        Avant {
            phase: SOBRE,
            pose: -1.0,
            ..Avant::default()
        }
    }

    #[test]
    fn mise_a_l_abri_des_le_depart() {
        let mut e = Etat {
            phase: ENVOL,
            genre: PRISME,
            ..Etat::default()
        };
        let c = Course {
            dt: DT,
            relative: 1.0,
            pose: 0.2,
            ..Course::default()
        };
        let r = trip_pas_couloir(&mut e, &c, SOBRE, 0, 0., 0.);
        assert!(r.envol && r.proteger && !r.servir && r.pose == -1.0);
        assert_eq!(e.horloge, DT);
        assert!(e.eclairee && e.boule);
    }

    #[test]
    fn la_boule_doit_partir_vers_le_fond() {
        for (relative, collee, differee, abri) in [
            (0., false, false, false),
            (-1., false, false, false),
            (1., true, false, false),
            (1., false, true, false),
            (1., false, false, true),
        ] {
            let c = Course {
                dt: DT,
                relative,
                bloque: collee,
                service: differee,
                abri,
                ..Course::default()
            };
            let mut e = Etat::default();
            trip_pas_couloir(&mut e, &c, SOBRE, 0, 0., 0.);
            assert!(!e.eclairee);
            assert_eq!(e.boule, !differee);
        }
    }

    #[test]
    fn le_pas_courant_conserve_la_pose_et_la_duree_de_la_course() {
        for dt in [0., DT, 1. / 60.] {
            let c = Course {
                dt,
                pose: -1.,
                ..Course::default()
            };
            let mut e = Etat::default();
            let r = trip_pas_couloir(&mut e, &c, SOBRE, 0, 0., 0.);
            assert_eq!(e.horloge, dt);
            assert_eq!(r.pose, c.pose);
            assert!(!r.preparer_fin && !r.choc && !r.voyage && !r.onde);
            assert!(!r.envol && !r.atterrir && !r.proteger && !r.servir);
        }
    }

    #[test]
    fn en_montee_le_premier_pas_de_pose_compte() {
        let mut e = Etat {
            phase: MONTEE,
            genre: PRISME,
            palier: 2.,
            ..Etat::default()
        };
        let mut a = Avant {
            phase: ENVOL,
            abri: true,
            ..entree()
        };
        for i in 1..=22 {
            let r = pas(&mut e, &a, DT);
            assert_eq!(r.atterrir, i == 1);
            assert!(r.proteger && !r.onde);
            assert_eq!(r.servir, i == 22);
            if i == 1 {
                assert_eq!(r.pose, DT);
            }
            a.pose = r.pose;
            a.phase = e.phase;
            a.palier = e.palier;
        }
        assert_eq!(a.pose, -1.0);
    }

    #[test]
    fn le_retour_differe_le_service_jusqu_au_couloir() {
        let mut e = Etat {
            phase: ENVOL,
            genre: PRISME,
            envol: 1.,
            voyages: 3,
            ..Etat::default()
        };
        let mut a = Avant {
            phase: ENVOL,
            abri: true,
            voyages: 3,
            ..entree()
        };
        let r = pas(&mut e, &a, DT);
        assert!(r.proteger && r.atterrir && !r.servir && r.pose == 0.);
        assert_eq!(e.phase, RETOUR_AU_COULOIR);
        e.retour = 1.;
        a.phase = e.phase;
        a.pose = r.pose;
        let r = pas(&mut e, &a, DT);
        assert!(r.voyage && e.voyages == 4 && e.phase == SOBRE);
        assert!(r.proteger && !r.servir && r.pose == DT);
    }

    #[test]
    fn service_au_seuil_inclus() {
        for pose in [0.18_f32.next_down(), 0.18] {
            let a = Avant {
                abri: true,
                pose,
                ..entree()
            };
            let r = pas(&mut Etat::default(), &a, 0.);
            assert_eq!(r.servir, pose == 0.18);
            assert_eq!(r.pose, if r.servir { -1. } else { pose });
        }
    }

    #[test]
    fn la_fin_interdit_le_service_et_ne_declenche_qu_un_choc() {
        let mut e = Etat {
            phase: FIN_DE_NUIT,
            fin: 0.86,
            ..Etat::default()
        };
        let mut a = Avant {
            abri: true,
            pose: 0.5,
            fin: 0.85,
            ..entree()
        };
        let r = pas(&mut e, &a, 0.);
        assert!(r.preparer_fin && r.choc && r.proteger && !r.servir && r.pose == 0.5);
        a.fin = e.fin;
        a.phase = e.phase;
        let r = pas(&mut e, &a, DT);
        assert!(!r.preparer_fin && !r.choc && !r.servir);
    }

    #[test]
    fn une_onde_au_changement_de_palier() {
        let mut e = Etat {
            phase: MONTEE,
            genre: PRISME,
            palier: 2.,
            ..Etat::default()
        };
        let a = Avant {
            phase: MONTEE,
            palier: 1.,
            ..entree()
        };
        assert!(pas(&mut e, &a, 0.).onde);
    }

    #[test]
    fn reprise_murs_choix_seuils_et_cote() {
        let r = trip_reprise_murs(0.0, 10000.0, 1);
        assert!(!r.suivante && r.position == 1700.0 && r.cote == -1.0 && r.flancs);
        assert_eq!((r.seuil_mur, r.seuil_obstacle), (2600.0, 2030.0));

        let r = trip_reprise_murs(5000.0, 6000.0, 2);
        assert!(r.suivante && r.position == 700.0 && r.cote == 1.0 && r.flancs);
        assert_eq!((r.seuil_mur, r.seuil_obstacle), (7600.0, 7030.0));
    }

    #[test]
    fn reprise_murs_egalite_et_borne_min() {
        let r = trip_reprise_murs(0.0, 1960.0, 0);
        assert!(r.suivante && r.position == 60.0 && !r.flancs);

        let r = trip_reprise_murs(100.0, 1800.0, 0);
        assert!(r.suivante && r.position == 60.0 && !r.flancs);
    }

    #[test]
    fn reprise_murs_flancs_seuil() {
        let r = trip_reprise_murs(1575.0, 3000.0, 0);
        assert!(r.suivante && r.position == 275.0 && !r.flancs);

        let r = trip_reprise_murs(1576.0, 3000.0, 0);
        assert!(r.suivante && r.position == 276.0 && r.flancs);
    }

    #[test]
    fn reprise_murs_coupure_en_double_puis_float() {
        let r = trip_reprise_murs(16777216.0, 16779177.0, 0);
        assert!(!r.suivante && r.position == 16778916.0);
        assert_eq!((r.seuil_mur, r.seuil_obstacle), (16779816.0, 16779246.0));
    }
}
