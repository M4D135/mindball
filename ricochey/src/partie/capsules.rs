//! Prise des capsules en vol par la bille, puis par la raquette.
use super::{GenreContact, Partie, R, navigation::Trajet, vers_monde};
use crate::loot::{self, P, RAYON_OBJET};
use crate::nombres::max_std;
use crate::simulation::{Etat, genre};
use crate::types::gabarit::EPAISSEUR_RAQUETTE;
use crate::types::{Bonus, V};

fn lieu(b: &Bonus) -> P {
    P {
        x: b.x.into(),
        y: b.y.into(),
        z: b.z.into(),
    }
}

struct Prise {
    /// Part du pas où la capsule est touchée.
    contact: f64,
    index: Option<usize>,
    /// Pour le journal d'atelier.
    #[cfg_attr(not(any(test, feature = "essais")), expect(dead_code))]
    raquette: bool,
}

impl Partie {
    /// `pre` est l'état du pas avant la résolution des chocs.
    pub(super) fn collecter_en_vol(&mut self, avant: &Etat, pre: &Etat, raquette: bool) {
        let apres = self.etat();
        if avant.stage != apres.stage || avant.lives != apres.lives {
            return;
        }
        let mut prise = Prise {
            contact: 2.,
            index: None,
            raquette: false,
        };
        // Aucune corde ne relie l'entrée et la sortie d'un rebond, ni un
        // service à la position précédente.
        let rompue = |g: u8| {
            use genre::{BUMPER, FOND, MANQUE, OBSTACLE, PAROI, PORTE, PRISE, TEMPS};
            matches!(
                g,
                PRISE | MANQUE | PAROI | FOND | TEMPS | PORTE | OBSTACLE | BUMPER
            )
        };
        let continue_ = self.contacts.is_empty()
            && avant.extras.nombre == apres.extras.nombre
            && !self.evenements().iter().any(|e| rompue(e.genre));
        if continue_ {
            let libre = |e: &Etat| !e.ball_stuck && !e.service_differe;
            if libre(avant) && libre(pre) {
                let (a, b) = (
                    (avant.ball, avant.ball_depth),
                    (apres.ball, apres.ball_depth),
                );
                self.balayer(&mut prise, avant, a, b);
            }
            for (a, b) in avant.extras.actives().iter().zip(apres.extras.actives()) {
                self.balayer(&mut prise, avant, (a.p, a.z), (b.p, b.z));
            }
        }
        // Un bloc cassé pendant ce pas ne donne pas une prise de l'autre côté.
        let casse = |c: &super::ContactVisuel| c.genre == GenreContact::Casse;
        if raquette
            && !self.contacts.iter().any(casse)
            && pre.travel == apres.travel
            && avant.paddle_bonus_scale == apres.paddle_bonus_scale
        {
            self.balayer_raquette(&mut prise, avant);
        }
        if let Some(i) = prise.index {
            self.simulation.ramasser(i as i32);
            #[cfg(any(test, feature = "essais"))]
            self.journaliser(i, prise.contact, prise.raquette);
        }
    }

    /// Capsules encore à prendre. Un Multi attend qu'une bille soit en jeu.
    fn capsules_libres(&self) -> impl Iterator<Item = (usize, &Bonus)> {
        let e = self.etat();
        let sans_bille = e.service_differe || e.ball_stuck;
        let toutes = self.section().bonus.iter().enumerate();
        toutes.filter(move |(i, b)| !(self.pris(*i as i32) || sans_bille && b.genre == "multi"))
    }

    fn balayer(
        &self,
        prise: &mut Prise,
        avant: &Etat,
        (a, za): ([f64; 2], f32),
        (b, zb): ([f64; 2], f32),
    ) {
        let point = |p: [f64; 2], z: f64| {
            let V { x, y } = vers_monde(self.monde(), p, R);
            P { x, y, z }
        };
        let debut = point(a, avant.travel + f64::from(za));
        let fin = point(b, self.etat().travel + f64::from(zb));
        for (i, v) in self.capsules_libres() {
            let t = loot::premier_contact(debut, fin, lieu(v), R + RAYON_OBJET);
            if t < prise.contact {
                prise.contact = t;
                prise.index = Some(i);
            }
        }
    }

    fn balayer_raquette(&self, prise: &mut Prise, avant: &Etat) {
        let m = self.monde();
        let apres = self.etat();
        let demi = f64::from(self.demi_raquette());
        let epaisseur = f64::from(EPAISSEUR_RAQUETTE);
        let cadre = P {
            x: demi,
            y: demi,
            z: epaisseur * 0.5,
        };
        let centre = |e: &Etat| {
            let V { x, y } = vers_monde(m, e.paddle, demi);
            let z = e.travel + epaisseur;
            P { x, y, z }
        };
        let normaliser = |p: P| V::new(p.x / max_std(40., m.x - R), -p.y / max_std(40., m.y - R));
        let (depuis, vers) = (centre(avant), centre(apres));
        for (i, v) in self.capsules_libres() {
            let cible = lieu(v);
            let t = loot::contact_raquette(depuis, vers, cible, cadre);
            // À égalité, la bille puis la première capsule gardent la prise.
            let plus_tot = t < prise.contact;
            if !plus_tot {
                continue;
            }
            let cc = loot::position(depuis, vers, t);
            let contact = loot::proche(cc, cible, cadre);
            let depart = P {
                x: depuis.x + contact.x - cc.x,
                y: depuis.y + contact.y - cc.y,
                z: depuis.z + contact.z - cc.z,
            };
            let libre = |a: P, b: P, debut: f64| {
                let trajet = Trajet {
                    collee: true,
                    stricte: true,
                    debut,
                    fin: t,
                    ..Trajet::new(normaliser(a), a.z, normaliser(b), b.z)
                };
                self.decor.champ_libre(apres.tick, trajet)
            };
            if libre(depart, contact, 0.) && libre(contact, cible, t) {
                *prise = Prise {
                    contact: t,
                    index: Some(i),
                    raquette: true,
                };
            }
        }
    }
}
