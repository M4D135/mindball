//! Pilotage à la souris. L'objet et le charme passent après la parade.
//! La main, la temporisation et la lecture du mouvement viennent de Ferro.
use super::{
    anneaux::{Anneau, PRISE_ANNEAU},
    cibles::{Recherche, trip_cibles},
    objets::{K_RAYON_OBJET, Objet},
    robot::{Commande, Situation},
};
use crate::rencontre::{
    Cible, NB_CIBLES,
    butin::{ATTENTE_CHARME, COTE_CHARME},
    vive,
};
use ferro_arcade::humain::{self, Niveau, Pilote};

fn regarder(cibles: &[Cible], danger: bool, avance: f32, t_boule: f32) -> Option<(&Cible, f32)> {
    let mut quand = 1.3;
    let mut trouve = None;
    for k in cibles {
        if !vive(k) {
            continue;
        }
        if danger && !k.danger {
            continue;
        }
        if !danger && !k.cadeau {
            continue;
        }
        if k.vz >= 0.0 || k.z <= 0.0 {
            continue;
        }
        let u = k.z / -k.vz;
        if u < quand && u < t_boule - avance {
            quand = u;
            trouve = Some((k, u));
        }
    }
    trouve
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_pilote_humain(
    s: &Situation,
    objets: &[Objet; 2],
    anneaux: &[Anneau; 4],
    boss: &[Cible; NB_CIBLES],
    butin: &[Cible; NB_CIBLES],
    main: &mut Pilote,
    cible_main: &mut i32,
    debutant: bool,
    actif: bool,
    initialiser: bool,
    parties: u32,
) -> Commande {
    if initialiser {
        let niveau = if debutant {
            Niveau::Debutant
        } else {
            Niveau::Habitue
        };
        let profil = humain::profil(niveau, humain::Commande::Souris);
        main.reprendre(&profil, 20_261_222 + 7919 * u64::from(parties));
    }
    let l = &s.lecture;
    let a = l.lire(s.approches, s.revenait);
    let mut v = l.vue(&a);
    let d = l.demi;
    let rate = a.retour && a.rater(if s.scenario == 4 { 3 } else { s.rate_un_sur });
    if rate {
        v.boule_x = if v.boule_x.abs() <= v.portee + 25. {
            v.course_x
        } else {
            0.
        };
        v.vitesse_x = 0.;
    }
    let plan = s.plan;
    let t_boule = a.delai;
    let recherche = Recherche {
        scenario: s.scenario,
        voyages: s.voyages,
        plan,
        vitesse: l.avance,
        temps_boule: t_boule,
        vol: a.en_vol,
        humain: true,
        rate,
    };
    let visee = trip_cibles(&recherche, objets, anneaux);
    let mut cible: i32 = 0;
    if visee.objet >= 0 {
        let o = &objets[visee.objet as usize];
        cible = 1;
        v.boule_x = o.x;
        v.boule_y = -o.y;
        v.profondeur = f32::max(0.0, o.z - plan);
        v.vitesse_x = 0.0;
        v.vitesse_y = 0.0;
        v.vitesse_profondeur = -o.vitesse;
        v.portee = d + K_RAYON_OBJET;
        v.collee = false;
        v.en_jeu = true;
    } else if visee.anneau >= 0 {
        let a = &anneaux[visee.anneau as usize];
        cible = 2;
        v.boule_x = a.x;
        v.boule_y = -a.y;
        v.profondeur = f32::max(0.0, a.z - plan);
        v.vitesse_x = 0.0;
        v.vitesse_y = 0.0;
        v.vitesse_profondeur = -l.avance;
        v.portee = PRISE_ANNEAU;
        v.collee = false;
        v.en_jeu = true;
    }

    let mut cible_mobile = None;
    if s.boss {
        cible_mobile = regarder(boss, true, 0.15, t_boule).map(|p| (3, p));
    }
    if cible_mobile.is_none() && s.choix > 1. && t_boule > 0.6 {
        cible = 5;
        v.boule_x = if s.venus % 2 != 0 {
            COTE_CHARME
        } else {
            -COTE_CHARME
        };
        v.boule_y = 0.;
        v.profondeur = ATTENTE_CHARME;
        v.vitesse_x = 0.;
        v.vitesse_y = 0.;
        v.vitesse_profondeur = -ATTENTE_CHARME;
        v.collee = false;
        v.en_jeu = true;
    }
    if cible_mobile.is_none() && cible == 0 && actif {
        cible_mobile = regarder(butin, false, 0.35, t_boule).map(|p| (4, p));
    }
    if let Some((quoi, (c, quand))) = cible_mobile {
        cible = quoi;
        v.boule_x = c.x + c.vx * quand;
        v.boule_y = -(c.y + c.vy * quand);
        v.profondeur = c.z;
        v.vitesse_x = 0.0;
        v.vitesse_y = 0.0;
        v.vitesse_profondeur = c.vz;
        v.portee = d + 0.7 * c.lx;
        v.collee = false;
        v.en_jeu = true;
    }
    // Une nouvelle décision interrompt le suivi pendant un pas.
    if cible != *cible_main {
        *cible_main = cible;
        v.en_jeu = false;
    }
    let g = main.pas(&v);
    Commande {
        vitre: [
            (g.x / v.course_x).clamp(-1., 1.),
            (g.y / v.course_y).clamp(-1., 1.),
        ],
        approches: a.numero,
        revenait: a.retour,
        lancer: g.lancer && cible == 0,
        avancer: s.fonce
            || (!debutant && cible == 0 && a.en_vol && !a.retour && l.profondeur > 260.),
        robot: false,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn urgence_et_marge_stricte() {
        let c = Cible {
            genre: 1,
            danger: true,
            z: 100.,
            vz: -200.,
            mort: -1.,
            ..Default::default()
        };
        let v = [
            Cible { z: 125., ..c },
            c,
            Cible {
                z: 10.,
                mort: 0.,
                ..c
            },
        ];
        assert_eq!(regarder(&v, true, 0.15, 1.), Some((&v[1], 0.5)));
        assert!(regarder(&v, true, 0.15, 0.65).is_none());
        assert!(regarder(&v, false, 0.35, 1.).is_none());
    }
    #[test]
    fn parade_avant_charme_et_cadeau() {
        let mut s = Situation {
            choix: 1.2,
            boss: true,
            ..Default::default()
        };
        s.lecture.monde = [540., 340.];
        let mut v = [Cible::default(); NB_CIBLES];
        v[0] = Cible {
            genre: 1,
            danger: true,
            cadeau: true,
            z: 100.,
            vz: -200.,
            mort: -1.,
            ..Default::default()
        };
        let mut main = Pilote::default();
        let mut cible = 0;
        for (boss, choix, attendu) in [(true, 1.2, 3), (false, 1.2, 5), (false, 1., 4)] {
            s.boss = boss;
            s.choix = choix;
            let c = trip_pilote_humain(
                &s,
                &[Objet::default(); 2],
                &[Anneau::default(); 4],
                &v,
                &v,
                &mut main,
                &mut cible,
                false,
                true,
                true,
                1,
            );
            assert_eq!(cible, attendu);
            assert!(!c.lancer && !c.avancer);
        }
    }
}
