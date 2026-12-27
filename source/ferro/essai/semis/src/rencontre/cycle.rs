//! Un pas des rencontres, de la première boule au dernier projectile.
//! La fiche peut modifier le plateau entre deux reprises. Les emprunts
//! sont terminés avant que la main ne revienne au jeu.
use super::{
    Boule, Cible, Contact, NB_CIBLES, Trajet, actes, trip_rencontre_boule, trip_rencontre_ouvrir,
};

pub(super) const RETOUR_FINI: i32 = 0;
pub(super) const RETOUR_PAS: i32 = 1;
pub(super) const RETOUR_SIGNALER: i32 = 2;
pub(super) const RETOUR_DIRE: i32 = 3;
pub(super) const RETOUR_TERMINAL: i32 = 4;

const ETAPE_DEBUT: i32 = 0;
const ETAPE_APRES_PAS: i32 = 1;
const ETAPE_BOULES: i32 = 2;
const ETAPE_TRAJET: i32 = 3;
const ETAPE_PROJECTILES: i32 = 4;
const ETAPE_APRES_RENVOI: i32 = 5;

#[repr(C)]
pub struct Cycle {
    pub boules: [Boule; 6],
    pub rien: Boule,
    pub vitre: actes::Vitre,
    pub rayon: f32,
    pub dt: f32,
    pub nb: i32,
    pub but: i32,
    pub blessures: i32,
    pub avec_pas: i32,
    pub trajet: Trajet,
    pub etape: i32,
    pub joue: i32,
    pub i: i32,
    pub debut: u32,
    pub cible: i32,
    pub sorte: i32,
    pub projectile: i32,
    pub dure: i32,
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_rencontre_cycle(
    e: &mut actes::Etat,
    cibles: &mut [Cible; NB_CIBLES],
    avant: &mut [Boule; 6],
    t: &mut Cycle,
) -> i32 {
    loop {
        match t.etape {
            ETAPE_DEBUT => {
                // Ouverture unique du pas, puis éventuel rappel `pas`.
                trip_rencontre_ouvrir(e, cibles, t.dt);
                t.nb = t.nb.clamp(0, t.boules.len() as i32);
                t.etape = ETAPE_APRES_PAS;
                if t.avec_pas != 0 && e.phase == actes::JOUE {
                    if t.nb == 0 {
                        t.i = -1;
                    } else {
                        let mut i = 0;
                        while i < t.nb - 1 && !t.boules[i as usize].la {
                            i += 1;
                        }
                        t.i = i;
                    }
                    return RETOUR_PAS;
                }
            }
            ETAPE_APRES_PAS => {
                // Le rappel `pas` a pu changer la phase : on la relit.
                t.joue = i32::from(e.phase == actes::JOUE);
                t.i = 0;
                t.etape = ETAPE_BOULES;
            }
            ETAPE_BOULES | ETAPE_TRAJET => {
                let mut reprise = t.etape == ETAPE_TRAJET;
                while t.i < t.nb {
                    let i = t.i as usize;
                    if reprise || (t.joue != 0 && t.boules[i].la && avant[i].la) {
                        if !reprise {
                            t.trajet = Trajet {
                                contact: Contact::default(),
                                debut: 0,
                                cible: -1,
                            };
                        }
                        let sorte = trip_rencontre_boule(
                            e,
                            cibles,
                            &avant[i],
                            &mut t.boules[i],
                            t.rayon,
                            t.dt,
                            &mut t.trajet,
                        );
                        if sorte >= 0 {
                            // Au retour, poursuivre le même trajet après le coup.
                            t.etape = ETAPE_TRAJET;
                            t.cible = t.trajet.cible;
                            t.sorte = sorte;
                            return RETOUR_SIGNALER;
                        }
                    }
                    avant[i] = t.boules[i];
                    t.i += 1;
                    reprise = false;
                }
                t.debut = 0;
                t.etape = ETAPE_PROJECTILES;
            }
            ETAPE_PROJECTILES => {
                let mut action = actes::Action::default();
                let sorte =
                    actes::trip_rencontre_projectile(e, cibles, &t.vitre, t.debut, &mut action);
                if sorte == -1 {
                    t.sorte = actes::trip_rencontre_transition(e, cibles, t.but, t.blessures, t.dt);
                    return if t.sorte >= 0 {
                        RETOUR_TERMINAL
                    } else {
                        RETOUR_FINI
                    };
                }
                // La fiche peut ajouter une cible pendant le rappel. Ne garder
                // que l'indice de reprise, et laisser le projectile en vie.
                t.debut = action.indice as u32 + 1;
                t.i = -1;
                t.cible = action.indice;
                t.sorte = sorte;
                if action.cible < 0 && sorte != actes::SORTE_PRISE {
                    return RETOUR_DIRE;
                }
                let c = &cibles[action.indice as usize];
                t.rien = Boule {
                    x: c.x,
                    y: c.y,
                    z: c.z,
                    ..Default::default()
                };
                if action.cible >= 0 {
                    let k = &mut cibles[action.cible as usize];
                    t.dure = i32::from(k.dure);
                    k.dure = false;
                    t.projectile = action.indice;
                    t.cible = action.cible;
                    let force = e.force;
                    t.sorte = actes::trip_rencontre_frapper(e, k, force);
                    t.etape = ETAPE_APRES_RENVOI;
                }
                return RETOUR_SIGNALER;
            }
            ETAPE_APRES_RENVOI => {
                // Après le signal : protection restaurée si genre, puis mort.
                if cibles[t.cible as usize].genre != 0 {
                    cibles[t.cible as usize].dure = t.dure != 0;
                }
                cibles[t.projectile as usize].mort = 0.0;
                t.etape = ETAPE_PROJECTILES;
            }
            _ => return RETOUR_FINI,
        }
    }
}

const _: () = {
    use std::mem::{offset_of, size_of};
    assert!(size_of::<Cycle>() == 292 && offset_of!(Cycle, vitre) == 196);
    assert!(offset_of!(Cycle, rayon) == 208 && offset_of!(Cycle, trajet) == 232);
    assert!(offset_of!(Cycle, etape) == 260 && offset_of!(Cycle, debut) == 272);
    assert!(offset_of!(Cycle, dure) == 288);
};

#[cfg(test)]
mod tests {
    use super::*;

    struct Jeu {
        e: actes::Etat,
        cibles: [Cible; NB_CIBLES],
        avant: [Boule; 6],
        t: Cycle,
    }
    impl Jeu {
        fn nouveau(nb: i32) -> Self {
            Self {
                e: actes::Etat {
                    phase: actes::JOUE,
                    reste: 30.0,
                    force: 1,
                    ..Default::default()
                },
                cibles: [Cible::default(); NB_CIBLES],
                avant: [Boule::default(); 6],
                t: Cycle {
                    boules: [Boule::default(); 6],
                    rien: Boule::default(),
                    vitre: actes::Vitre {
                        demi: 82.0,
                        ..Default::default()
                    },
                    rayon: 40.0,
                    dt: 1.0 / 120.0,
                    nb,
                    but: 999,
                    blessures: 5,
                    avec_pas: 1,
                    trajet: Trajet {
                        contact: Contact::default(),
                        debut: 0,
                        cible: -1,
                    },
                    etape: 0,
                    joue: 0,
                    i: 0,
                    debut: 0,
                    cible: 0,
                    sorte: 0,
                    projectile: 0,
                    dure: 0,
                },
            }
        }
        fn suite(&mut self) -> i32 {
            trip_rencontre_cycle(&mut self.e, &mut self.cibles, &mut self.avant, &mut self.t)
        }
    }

    #[test]
    fn le_gardien_regarde_la_premiere_boule_presente_ou_la_derniere_si_aucune() {
        for (nombre, actives, choisie) in [
            (0, 0, -1),
            (1, 0, 0),
            (6, 0, 5),
            (6, 0b110100, 2),
            (4, 0b1011, 0),
        ] {
            let mut j = Jeu::nouveau(nombre);
            for (i, b) in j.t.boules.iter_mut().enumerate() {
                b.x = i as f32;
                b.la = actives & (1 << i) != 0;
            }
            assert_eq!(j.suite(), 1);
            assert_eq!(j.t.i, choisie);
            assert_eq!(j.suite(), 0);
            assert_eq!(j.e.depuis, j.t.dt);
            assert_eq!(j.avant[..nombre as usize], j.t.boules[..nombre as usize]);
        }
    }

    #[test]
    fn fin_de_pas_avec_bouclier_blessure_et_cadeau_cree_en_reaction() {
        let mut j = Jeu::nouveau(0);
        j.e.reste = j.t.dt;
        j.t.avec_pas = 0;
        j.t.but = 0;
        j.t.blessures = 1;
        j.cibles[0] = Cible {
            genre: 1,
            compte: true,
            dure: true,
            z: 400.0,
            ..Default::default()
        };
        j.cibles[1] = Cible {
            genre: 2,
            renvoyee: true,
            z: 420.0,
            ..Default::default()
        };
        j.cibles[2] = Cible {
            genre: 3,
            danger: true,
            x: 300.0,
            ..Default::default()
        };
        assert_eq!(j.suite(), 2);
        assert_eq!((j.t.cible, j.t.sorte, j.t.i, j.t.rien.z), (0, 3, -1, 420.0));
        assert!(!j.cibles[0].dure && super::super::vive(&j.cibles[1]));
        j.cibles[3] = Cible {
            genre: 90,
            cadeau: true,
            ..Default::default()
        };
        assert_eq!(j.suite(), 3);
        assert_eq!((j.t.cible, j.t.sorte, j.e.suite), (2, 6, 0));
        assert!(j.cibles[0].dure && !super::super::vive(&j.cibles[1]));
        assert_eq!(j.suite(), 2);
        assert_eq!((j.t.cible, j.t.sorte, j.t.i, j.t.rien.z), (3, 4, -1, 0.0));
        assert_eq!(j.suite(), 4);
        assert_eq!((j.t.sorte, j.e.points, j.e.blessures), (8, 20, 1));
        assert_eq!((j.e.temps, j.e.depuis, j.e.reste), (j.t.dt, 0.0, 0.0));
    }

    #[test]
    fn six_boules_ont_chacune_leur_propre_trajet() {
        let mut j = Jeu::nouveau(6);
        j.t.avec_pas = 0;
        for i in 0..6 {
            let x = 220.0 * i as f32;
            j.avant[i] = Boule {
                x,
                z: 170.0,
                la: true,
                ..Default::default()
            };
            j.t.boules[i] = Boule {
                x,
                z: 300.0,
                la: true,
                ..Default::default()
            };
            j.cibles[i] = Cible {
                genre: 1,
                x,
                z: 300.0,
                solide: false,
                ..Default::default()
            };
        }
        for i in 0..6 {
            assert_eq!(j.suite(), 2);
            assert_eq!((j.t.cible, j.t.sorte, j.t.i), (i, 4, i));
            j.t.boules[i as usize].vx = 50.0 + i as f32;
        }
        assert_eq!(j.suite(), 0);
        assert_eq!(j.avant, j.t.boules);
        assert_eq!(j.e.points, 60);
    }
}
