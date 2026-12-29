//! Démarrage, raccourci de reprise et déroulement du matin derrière le menu.
use super::*;

const DEPART_COURT: f32 = 0.205;
const AIR_OUVRE: f32 = 0.53;
const PANNEAU_MATIN: f32 = 0.40;

pub fn film(q: f32) -> f32 {
    if q < CHEZ_LUI {
        q / CHEZ_LUI * DUREE_CHEZ_LUI
    } else {
        DUREE_CHEZ_LUI + (q - CHEZ_LUI) / (1.0 - CHEZ_LUI) * DUREE_SORTIE
    }
}
#[unsafe(export_name = "trip_cycle_recommencer")]
pub extern "C" fn recommencer(e: &mut Etat) {
    *e = Etat {
        gardiens: e.gardiens,
        aube: e.aube,
        scene: e.scene,
        decalage: e.decalage,
        lieuImpose: e.lieuImpose,
        ..Etat::default()
    };
}
#[unsafe(export_name = "trip_cycle_depart")]
pub extern "C" fn depart(e: &Etat) -> f32 {
    if e.courte { DEPART_COURT } else { 0.0 }
}
#[unsafe(export_name = "trip_cycle_poser")]
pub extern "C" fn poser(e: &mut Etat, courte: bool) {
    e.courte = courte;
    e.sortie = depart(e);
    e.horloge = film(e.sortie);
}
#[unsafe(export_name = "trip_cycle_partir")]
pub extern "C" fn partir(e: &mut Etat, encore: bool) {
    *e = Etat::default();
    poser(e, encore);
}
#[unsafe(export_name = "trip_cycle_duree_son")]
pub extern "C" fn duree_son(e: &Etat) -> f32 {
    if e.sortie >= 1.0 {
        0.0
    } else {
        (film(AIR_OUVRE) - film(depart(e))) / AIR_OUVRE
    }
}
#[unsafe(export_name = "trip_cycle_chez_lui")]
pub extern "C" fn chez_lui(e: &Etat, premier: i32, mauvais: bool) -> i32 {
    if mauvais {
        return 4;
    }
    match (premier, trip_lieuVoulu(e, premier)) {
        (DUB, _) => 2,
        (ENFER, _) => 0,
        (_, 2) => 1,
        (_, 3) => 3,
        _ => 0,
    }
}
#[unsafe(export_name = "trip_cycle_vivre_matin")]
pub extern "C" fn vivre_matin(e: &mut Etat, dt: f32) {
    if e.phase == FIN_DE_NUIT && e.matin {
        e.horloge += dt;
        e.fin = (e.fin + dt / MATIN).min(1.0);
    }
}
#[unsafe(export_name = "trip_cycle_passer")]
pub extern "C" fn passer(e: &mut Etat) -> bool {
    if e.sortie >= 1.0 {
        return false;
    }
    e.passee = true;
    true
}
#[unsafe(export_name = "trip_cycle_recul")]
pub extern "C" fn recul(fin: f32) -> f32 {
    let t = ((fin - 0.14) / 0.72).clamp(0.0, 1.0);
    let a = (fin / 0.2).clamp(0.0, 1.0);
    6200.0 * t.powf(2.3) - 16.0 * (std::f32::consts::PI * a).sin()
}
#[unsafe(export_name = "trip_cycle_finie")]
pub extern "C" fn finie(e: &Etat) -> bool {
    e.phase == FIN_DE_NUIT && e.fin >= if e.matin { PANNEAU_MATIN } else { 1.0 }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn deux_departs_et_un_seul_passage() {
        let mut e = Etat::default();
        partir(&mut e, false);
        let complet = duree_son(&e);
        assert!(hors_jeu(&e));
        partir(&mut e, true);
        assert!(e.horloge > 0.0 && duree_son(&e) > 0.0 && duree_son(&e) < complet);
        assert!(passer(&mut e));
        for _ in 0..60 {
            trip_pas(&mut e, 1.0 / 120.0);
        }
        assert!(!passer(&mut e) && !hors_jeu(&e));
        assert_eq!(duree_son(&e), 0.0);
    }
    #[test]
    fn reprise_conserve_le_decor_et_le_matin_continue() {
        let mut e = Etat {
            aube: 3,
            lieuImpose: true,
            scene: 4,
            gardiens: true,
            visites: [0, 1, 1, 1],
            decalage: 2,
            ..Default::default()
        };
        recommencer(&mut e);
        assert_eq!(
            (e.aube, e.lieuImpose, e.scene, e.gardiens, e.visites),
            (3, true, 4, true, [0; 4])
        );
        assert_eq!(chez_lui(&e, PRISME, false), 1);
        assert_eq!(chez_lui(&e, DUB, false), 2);
        assert_eq!(chez_lui(&e, DUB, true), 4);
        e.phase = FIN_DE_NUIT;
        e.matin = true;
        vivre_matin(&mut e, 5.);
        assert!(!finie(&e));
        vivre_matin(&mut e, 1.);
        assert!(finie(&e));
        vivre_matin(&mut e, 60.);
        assert_eq!(e.fin, 1.);
    }
}
