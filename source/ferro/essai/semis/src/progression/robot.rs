//! Décisions du robot parfait. La projection des trajectoires et le renvoi
//! par la bande appartiennent à Ferro. Les priorités de jeu restent ici.
use super::{
    AUCUN, ENVOL,
    anneaux::Anneau,
    cibles::{Recherche, trip_cibles},
    objets::Objet,
};
use crate::rencontre::{Cible, NB_CIBLES, butin::trip_butin_piloter};
use ferro_arcade::visee::{Lecture, Passage};

#[repr(C)]
#[derive(Default)]
pub struct Situation {
    pub lecture: Lecture,
    pub passage: Passage,
    pub plan: f32,
    pub temps: f32,
    pub choix: f32,
    pub scenario: i32,
    pub voyages: i32,
    pub phase: i32,
    pub vitres: i32,
    pub tentatives: i32,
    pub venus: i32,
    pub approches: i32,
    pub rate_un_sur: i32,
    pub revenait: bool,
    pub boss: bool,
    pub fonce: bool,
    pub absent: bool,
    pub fuit: bool,
}

#[repr(C)]
#[derive(Debug, PartialEq)]
pub struct Commande {
    pub vitre: [f32; 2],
    pub approches: i32,
    pub revenait: bool,
    pub lancer: bool,
    pub avancer: bool,
    pub robot: bool,
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_robot(
    s: &Situation,
    objets: &[Objet; 2],
    anneaux: &[Anneau; 4],
    boss: &[Cible; NB_CIBLES],
    butin: &[Cible; NB_CIBLES],
) -> Commande {
    let l = &s.lecture;
    let a = l.lire(s.approches, s.revenait);
    let r = Recherche {
        scenario: s.scenario,
        voyages: s.voyages,
        plan: s.plan,
        vitesse: l.avance,
        temps_boule: a.delai,
        vol: a.en_vol,
        humain: false,
        rate: false,
    };
    let v = trip_cibles(&r, objets, anneaux);
    let objet = objets.get(v.objet as usize);
    let anneau = anneaux.get(v.anneau as usize);
    // Le produit demandé en vol prime sur les cadeaux tardifs du gardien.
    let reserve = objet.is_some_and(|o| s.phase == ENVOL && o.cote == 0.);
    let mut cible = l.suivre(&a);
    if reserve || !trip_butin_piloter(boss, butin, s.boss, s.choix, s.venus, a.delai, &mut cible) {
        if let Some(o) =
            objet.filter(|_| reserve || anneau.is_none() || v.temps_objet <= v.temps_anneau)
        {
            cible = [o.x, o.y];
        } else if let Some(r) = anneau {
            cible = [r.x, r.y];
        }
    }
    let [x, y] = a.centre;
    if s.scenario == 1 && a.retour && s.vitres >= 2 && a.numero % 3 == 0 {
        cible = [-x, y];
    }
    if let Some(trou) = l.viser(&a, &s.passage, s.temps, s.tentatives) {
        cible = trou;
    }
    if a.rater(if s.scenario == 4 { 3 } else { s.rate_un_sur }) {
        cible = [
            if x.abs() <= l.demi + 40. + 25. {
                a.course[0]
            } else {
                0.
            },
            y,
        ];
    }
    let [cx, cy] = a.course;
    if s.absent {
        cible = [cx, -cy];
    }
    if s.fuit {
        cible = [if x > 0. { -cx } else { cx }, if y > 0. { -cy } else { cy }];
        if objets
            .iter()
            .any(|o| o.genre != AUCUN && !o.passe && o.z - s.plan < 40.)
        {
            cible[0] = 0.;
        }
    }
    Commande {
        vitre: a.normaliser(cible),
        approches: a.numero,
        revenait: a.retour,
        lancer: l.collee && l.retenue > 0.35,
        avancer: !s.absent
            && !s.fuit
            && (s.fonce || (a.en_vol && !a.retour && l.profondeur > 260.)),
        robot: !reserve,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn situation() -> Situation {
        Situation {
            lecture: Lecture {
                monde: [540., 340.],
                demi: 100.,
                balle: [0.5, -0.5],
                profondeur: 300.,
                vitesse_z: -1000.,
                rythme: 1.,
                ..Default::default()
            },
            passage: Passage {
                distance: -1.,
                ..Default::default()
            },
            choix: -1.,
            ..Default::default()
        }
    }
    fn jouer(s: &Situation, o: Objet) -> Commande {
        let v = [Cible::default(); NB_CIBLES];
        trip_robot(s, &[o, Objet::default()], &[Anneau::default(); 4], &v, &v)
    }
    #[test]
    fn contrat() {
        assert_eq!(size_of::<Situation>(), 216);
        assert_eq!(std::mem::offset_of!(Situation, revenait), 204);
        assert_eq!(size_of::<Commande>(), 16);
    }
    #[test]
    fn miroir_et_evitement() {
        let mut s = situation();
        s.scenario = 1;
        s.approches = 2;
        s.vitres = 2;
        let o = Objet::default();
        assert_eq!(jouer(&s, o).vitre, [-250. / 440., -150. / 240.]);
        s.scenario = 4;
        assert_eq!(jouer(&s, o).vitre, [0., -150. / 240.]);
        s.fonce = true;
        s.absent = true;
        let c = jouer(&s, o);
        assert!(!c.avancer);
        assert_eq!(c.vitre, [1., 1.]);
        s.fuit = true;
        assert_eq!(jouer(&s, o).vitre, [-1., 1.]);
        assert_eq!(jouer(&s, Objet { genre: 1, ..o }).vitre, [0., 1.]);
    }
    #[test]
    fn priorite_de_la_commande_en_vol() {
        let mut s = situation();
        s.phase = ENVOL;
        s.choix = 2.;
        s.lecture.vitesse_z = 500.;
        let o = Objet {
            genre: 1,
            x: 110.,
            y: 60.,
            ..Default::default()
        };
        let c = jouer(&s, o);
        assert!(!c.robot && c.avancer);
        assert_eq!(c.vitre, [0.25, -0.25]);
        assert!(jouer(&s, Objet { cote: 1., ..o }).robot);
    }
}
