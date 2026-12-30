//! Prise des capsules en vol par la bille, puis par la raquette.
use super::{GenreContact, Partie, navigation::Trajet};
use crate::loot::P;
use crate::simulation::{Etat, genre};
use crate::types::Bonus;
use ferro_arcade::collecte::{Prise, Segment};

fn lieu(b: &Bonus) -> P {
    P {
        x: b.x.into(),
        y: b.y.into(),
        z: b.z.into(),
    }
}

impl Partie {
    /// `pre` est l'état du pas avant la résolution des chocs.
    pub(super) fn collecter_en_vol(&mut self, avant: &Etat, pre: &Etat, raquette: bool) {
        let apres = self.etat();
        if avant.stage != apres.stage || avant.lives != apres.lives {
            return;
        }
        let mut prise = Prise::default();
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
            let s = Segment {
                a: avant.paddle.into(),
                z0: avant.travel,
                b: apres.paddle.into(),
                z1: apres.travel,
            };
            prise.raquette(
                self.monde(),
                s,
                self.demi_raquette().into(),
                self.capsules_libres(),
                |s, debut, fin| {
                    self.decor.champ_libre(
                        apres.tick,
                        Trajet {
                            collee: true,
                            stricte: true,
                            debut,
                            fin,
                            ..Trajet::new(s.a, s.z0, s.b, s.z1)
                        },
                    )
                },
            );
        }
        if let Ok(i) = usize::try_from(prise.index) {
            self.simulation.ramasser(i as i32);
            #[cfg(any(test, feature = "essais"))]
            self.journaliser(i, prise.contact, prise.raquette);
        }
    }

    /// Capsules encore à prendre. Un Multi attend qu'une bille soit en jeu.
    fn capsules_libres(&self) -> impl Iterator<Item = (usize, P)> {
        let e = self.etat();
        let sans_bille = e.service_differe || e.ball_stuck;
        let toutes = self.section().bonus.iter().enumerate();
        toutes
            .filter(move |(i, b)| !(self.pris(*i as i32) || sans_bille && b.genre == "multi"))
            .map(|(i, b)| (i, lieu(b)))
    }

    fn balayer(
        &self,
        prise: &mut Prise,
        avant: &Etat,
        (a, za): ([f64; 2], f32),
        (b, zb): ([f64; 2], f32),
    ) {
        let s = Segment {
            a: a.into(),
            z0: avant.travel + f64::from(za),
            b: b.into(),
            z1: self.etat().travel + f64::from(zb),
        };
        prise.bille(self.monde(), s, self.capsules_libres());
    }
}
