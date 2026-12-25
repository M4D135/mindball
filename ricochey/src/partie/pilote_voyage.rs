//! Pilotage automatique du Voyage uniquement (`PiloteVoyage.hpp`). Le
//! pilotage manuel et la Démo Infini ne passent jamais ici. La prévision
//! ne possède ni profil ni fenêtre.
use super::{Partie, souris};
use crate::boss;
use crate::nombres::{borner, max_std};
use crate::pilote::HUMAN_PADDLE_SPEED;
use crate::simulation::Commandes;

#[derive(Clone, Copy, Default)]
struct Plan {
    attente: i32,
    boost: i32,
    recentrer: bool,
    x: f32,
    y: f32,
}
impl Plan {
    const fn vide() -> Self {
        Self {
            attente: 0,
            boost: 0,
            recentrer: false,
            x: 0.,
            y: 0.,
        }
    }
}

pub struct PiloteVoyage {
    plan: Plan,
    attentes: i32,
    age: i32,
    section: i32,
    largeur: i32,
    hauteur: i32,
    prochain: i64,
    dernier_pas: i64,
    derniere_distance: f64,
    derniere_section: i32,
    immobile: i32,
}
impl Default for PiloteVoyage {
    fn default() -> Self {
        Self {
            plan: Plan::vide(),
            attentes: 0,
            age: 0,
            section: -1,
            largeur: 0,
            hauteur: 0,
            prochain: -1,
            dernier_pas: -1,
            derniere_distance: 0.,
            derniere_section: -1,
            immobile: 0,
        }
    }
}
impl PiloteVoyage {
    /// Trois secondes de vol à 120 Hz, réévaluées quatre fois par horizon.
    const HORIZON: i32 = 360;
    const INTERVALLE: i32 = 90;

    fn commande(jeu: &Partie, w: i32, h: i32, choix: Plan, n: i32) -> Commandes {
        let mut c = jeu.pilote();
        if choix.recentrer {
            // Décoller le renvoi de la paroi sans dépasser la vitesse habituelle.
            let axe = |position: f64, but: f32, demi_monade: f64| {
                let pas = f64::from(HUMAN_PADDLE_SPEED)
                    / 120.
                    / max_std(40., demi_monade - f64::from(jeu.demi_raquette()));
                borner(
                    borner(f64::from(but), -0.9, 0.9),
                    position - pas,
                    position + pas,
                ) as f32
            };
            c.x = axe(jeu.etat().paddle[0], c.x + choix.x, jeu.monde().x);
            c.y = axe(jeu.etat().paddle[1], c.y + choix.y, jeu.monde().y);
        }
        // La prévision doit voir la visée après son arrondi au pixel client.
        let (souris_x, souris_y) = (
            ((1. + f64::from(c.x)) * f64::from(w) * 0.5).round(),
            ((1. - f64::from(c.y)) * f64::from(h) * 0.5).round(),
        );
        souris(&mut c, souris_x, souris_y, f64::from(w), f64::from(h));
        c.avance = n >= choix.attente;
        c.turbo = n < choix.boost;
        c.lancer = jeu.etat().ball_stuck || (c.avance && !jeu.etat().advance_was_held);
        c
    }

    fn choisir(jeu: &Partie, w: i32, h: i32, repartir: bool) -> Plan {
        // Continuer si possible, sinon passer plus tôt au boost ou laisser
        // l'ouverture revenir. En dernier recours garder le plus long répit.
        const ESSAIS: [Plan; 17] = [
            Plan::vide(),
            Plan {
                boost: 6,
                ..Plan::vide()
            },
            Plan {
                boost: 18,
                ..Plan::vide()
            },
            Plan {
                boost: 48,
                ..Plan::vide()
            },
            Plan {
                attente: 3,
                ..Plan::vide()
            },
            Plan {
                attente: 6,
                ..Plan::vide()
            },
            Plan {
                attente: 9,
                ..Plan::vide()
            },
            Plan {
                attente: 12,
                ..Plan::vide()
            },
            Plan {
                attente: 16,
                ..Plan::vide()
            },
            Plan {
                attente: 21,
                ..Plan::vide()
            },
            Plan {
                attente: 27,
                ..Plan::vide()
            },
            Plan {
                attente: 34,
                ..Plan::vide()
            },
            Plan {
                attente: 41,
                ..Plan::vide()
            },
            Plan {
                attente: 50,
                ..Plan::vide()
            },
            Plan {
                attente: 62,
                ..Plan::vide()
            },
            Plan {
                attente: 75,
                ..Plan::vide()
            },
            Plan {
                attente: 90,
                ..Plan::vide()
            },
        ];
        let mut meilleur = Plan::default();
        let mut duree = -1;
        for choix in ESSAIS {
            let mut copie = jeu.clone();
            let mut n = 0;
            while n < Self::HORIZON {
                copie.pas(&Self::commande(&copie, w, h, choix, n));
                if copie.perdu() || copie.etat().lives < jeu.etat().lives {
                    break;
                }
                if copie.etat().stage != jeu.etat().stage {
                    return choix;
                }
                n += 1;
            }
            // Après six secondes de reports complets, essayer le premier
            // déplacement sûr jusqu'à la prochaine décision.
            if n == Self::HORIZON || (repartir && n >= Self::INTERVALLE) {
                return choix;
            }
            if n > duree {
                duree = n;
                meilleur = choix;
            }
        }
        // Si attendre encore tout un intervalle ne mène à aucun passage sûr,
        // rompre les renvois identiques le long du mur.
        if meilleur.attente == Self::INTERVALLE && jeu.etat().speed == 0. {
            let essai = Plan {
                attente: Self::INTERVALLE,
                recentrer: true,
                ..Plan::vide()
            };
            let mut copie = jeu.clone();
            for n in 0..Self::INTERVALLE {
                copie.pas(&Self::commande(&copie, w, h, essai, n));
                if copie.perdu() || copie.etat().lives < jeu.etat().lives {
                    return meilleur;
                }
            }
            return essai;
        }
        meilleur
    }

    /// Après 30 s dans un duel V3, changer le point de renvoi si des
    /// noyaux résistent. Les quatre visées passent par la même limite de
    /// vitesse, le même arrondi souris et les mêmes contacts que le jeu.
    fn duel(jeu: &Partie, w: i32, h: i32) -> Plan {
        const ESSAIS: [Plan; 4] = [
            Plan {
                recentrer: true,
                x: 0.12,
                ..Plan::vide()
            },
            Plan {
                recentrer: true,
                x: -0.12,
                ..Plan::vide()
            },
            Plan {
                recentrer: true,
                y: 0.12,
                ..Plan::vide()
            },
            Plan {
                recentrer: true,
                y: -0.12,
                ..Plan::vide()
            },
        ];
        let phase = ((jeu.etat().tick / Self::INTERVALLE as i64) % 4) as usize;
        let mut secours = Plan::default();
        for i in 0..4 {
            let choix = ESSAIS[(phase + i) % 4];
            let mut copie = jeu.clone();
            for n in 0..Self::INTERVALLE {
                copie.pas(&Self::commande(&copie, w, h, choix, n));
                if copie.perdu() || copie.etat().lives < jeu.etat().lives {
                    break;
                }
                if copie.noyaux_detruits() > jeu.noyaux_detruits() {
                    return choix;
                }
                if n + 1 == Self::INTERVALLE && !secours.recentrer {
                    secours = choix;
                }
            }
        }
        secours
    }

    pub fn mobile(jeu: &Partie) -> bool {
        if !jeu.voyage_long() {
            return false;
        }
        if boss::est_boss(jeu.section())
            && let Some(point) = jeu.point_voyage_loot()
            && jeu.etat().tick - point.reprise.tick > 30 * 120
            && jeu.noyaux_detruits() < boss::requis(jeu.section())
        {
            return true;
        }
        jeu.section().portes.iter().any(|porte| {
            porte
                .trous
                .iter()
                .any(|trou| matches!(&*trou.mode, "elevator" | "slider" | "grow"))
        })
    }

    /// Dans le seul Voyage automatique, ne pas reconduire une attente de
    /// 4,5 secondes devant une porte fixe. Finir les 90 pas du plan, car
    /// une seule impulsion ne suffit pas à sortir des rebonds.
    pub fn prevoir(&mut self, jeu: &Partie) -> bool {
        if !jeu.voyage_long() {
            return false;
        }
        let e = *jeu.etat();
        if e.tick != self.dernier_pas + 1
            || e.stage != self.derniere_section
            || e.travel != self.derniere_distance
        {
            self.immobile = 0;
        } else {
            self.immobile += 1;
        }
        self.dernier_pas = e.tick;
        self.derniere_section = e.stage;
        self.derniere_distance = e.travel;
        if Self::mobile(jeu) {
            return true;
        }
        if e.stage == 0 || boss::est_boss(jeu.section()) {
            return false;
        }
        self.immobile >= 6 * Self::INTERVALLE
            || (self.age < Self::INTERVALLE && e.tick == self.prochain && e.stage == self.section)
    }

    pub fn pas(&mut self, jeu: &Partie, w: i32, h: i32) -> Commandes {
        let e = *jeu.etat();
        let nouveau = e.tick != self.prochain
            || self.section != e.stage
            || w != self.largeur
            || h != self.hauteur;
        if nouveau || self.age >= Self::INTERVALLE {
            if nouveau {
                self.attentes = 0;
            }
            self.plan = if boss::est_boss(jeu.section()) {
                Self::duel(jeu, w, h)
            } else {
                Self::choisir(jeu, w, h, self.attentes >= 8)
            };
            self.attentes = if self.plan.attente == Self::INTERVALLE {
                (self.attentes + 1).min(8)
            } else {
                0
            };
            self.age = 0;
            self.section = e.stage;
            self.largeur = w;
            self.hauteur = h;
        }
        self.prochain = e.tick + 1;
        let age = self.age;
        self.age += 1;
        Self::commande(jeu, w, h, self.plan, age)
    }
}
