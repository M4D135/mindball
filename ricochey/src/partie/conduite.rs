//! Conduite automatique et pilote de la Démo.
use super::{Partie, R, RAYON, epaisseur, navigation::Trajet, temps};
use crate::nombres::{borner, max_std, min_std};
use crate::pilote::{self, V};
use crate::portes;
use crate::simulation::{Commandes, Etat, PAS};

/// Vitesse de la raquette tenue par le pilote, en unités par seconde.
const VITESSE_RAQUETTE: f32 = 2600.;

impl From<&Etat> for pilote::Etat {
    fn from(e: &Etat) -> Self {
        Self {
            balle: e.ball.into(),
            vitesse_balle: e.ball_velocity.into(),
            distance: e.travel,
            tick: e.tick,
            profondeur: e.ball_depth,
            vitesse_profondeur: e.ball_depth_velocity,
            vitesse: e.speed,
            reste: e.stage_time,
            bonus: e.paddle_bonus_scale,
            niveau: e.stage,
            renvois: e.volleys,
            mode: e.mode,
        }
    }
}

impl Partie {
    /// Vise et avance comme le pilote de démonstration du jeu, à la vitesse
    /// d'une raquette tenue par un joueur.
    pub fn pilote(&self) -> Commandes {
        const DT: f32 = PAS as f32;
        let e = self.etat();
        let demi = self.monde();
        let raquette: V = e.paddle.into();
        let cible = pilote::piloter(&e.into(), self.section(), demi, raquette, DT);
        let rayon = f64::from(self.demi_raquette());
        let axe = |depart: f64, but: f32, demi: f64| {
            let course = max_std(40., demi - rayon) as f32;
            let pas = f64::from(VITESSE_RAQUETTE * DT / course);
            let approche = depart + borner(f64::from(but) - depart, -pas, pas);
            borner(approche, -1., 1.) as f32
        };
        let mut commande = Commandes {
            absolue: true,
            x: axe(raquette.x, cible.x, demi.x),
            y: axe(raquette.y, cible.y, demi.y),
            avance: cible.avance,
            turbo: cible.turbo,
            ..super::repos()
        };
        // Quand la même face intercepte deux retours sans prise, avancer
        // juste assez pour replacer la raquette devant le point de contact.
        if !self.salle_arcade
            && e.mode == crate::modes::Mode::INFINI.0
            && self.retours_bloques >= 2
            && e.travel < self.plan_retour
            && !e.ball_stuck
            && !e.service_differe
        {
            commande.avance = true;
        }
        commande
    }

    /// Ce que rencontre l'œil de la Démo, en retrait de la raquette.
    pub fn obstruction_demo(&self) -> Option<super::Obstruction> {
        let e = self.etat();
        let oeil = e.travel - f64::from(self.focale(e.mode == crate::modes::Mode::INFINI.0));
        self.decor.obstruction(oeil, e.speed, e.tick)
    }

    pub fn pilote_presentation(&self) -> Commandes {
        let mut c = self.pilote();
        let e = self.etat();
        c.turbo = false;
        if e.ball_stuck {
            c.avance = false;
            c.lancer = true;
        } else if e.service_differe {
            self.viser_service(&mut c);
        } else {
            c.turbo = c.avance && self.espace_degage() && self.obstruction_demo().is_none();
        }
        c
    }

    /// Une poussée courte au début d'une section, si tout l'espace autour du
    /// vaisseau est vide et pas seulement le centre d'un trou.
    fn espace_degage(&self) -> bool {
        let trajet = self.etat().travel;
        let s = self.section();
        let libre = |z: f64, fin: f64| fin < trajet - 640. || z > trajet + 920.;
        (72. ..=460.).contains(&trajet)
            && trajet + 920. < f64::from(s.longueur)
            && s.portes
                .iter()
                .all(|g| libre(g.z.into(), (g.z + epaisseur(g)).into()))
            && s.obstacles.iter().all(|o| {
                let centre = f64::from(o.z) + f64::from(o.profondeur) * 0.5;
                let rayon = super::navigation::demi_diagonale(o);
                libre(centre - rayon, centre + rayon)
            })
    }

    /// Sans bille en jeu, amène la raquette devant une ouverture d'où le
    /// service sera possible.
    fn viser_service(&self, c: &mut Commandes) {
        let e = self.etat();
        let m = self.monde();
        let demi = f64::from(self.demi_raquette());
        let (rx, ry) = (max_std(40., m.x - demi), max_std(40., m.y - demi));
        let (bx, by) = (max_std(40., m.x - R), max_std(40., m.y - R));
        let depart = V::new(e.paddle[0] * rx, -e.paddle[1] * ry);
        let z = e.travel + 1.;
        let t = temps(e.tick) + 1. / 120.;

        let mut proche = 1e30;
        let mut cible = depart;
        let mut sonder = |q: V| {
            if q.x.abs() > min_std(rx, 0.92 * bx) || q.y.abs() > min_std(ry, 0.78 * by) {
                return;
            }
            let distance = (q.x - depart.x).hypot(q.y - depart.y);
            let balle = V::new(q.x / bx, -q.y / by);
            if distance < proche
                && self
                    .decor
                    .champ_libre(e.tick, Trajet::new(balle, z, balle, z))
                && self.decor.sphere_libre(q, z, t)
            {
                (proche, cible) = (distance, q);
            }
        };
        for g in &self.section().portes {
            if z < f64::from(g.z - RAYON) || z > f64::from(g.z + epaisseur(g) + RAYON) {
                continue;
            }
            for h in &g.trous {
                sonder(portes::centre(portes::ouvrir(h.into(), t, m)));
            }
        }
        // Une caisse latérale peut aussi barrer le service.
        const GRILLE: [f64; 5] = [-0.7, -0.35, 0., 0.35, 0.7];
        for x in GRILLE {
            for y in GRILLE {
                sonder(V::new(x * rx, y * ry));
            }
        }
        if proche < 1e29 {
            let pas = 0.60 * f64::from(VITESSE_RAQUETTE) * PAS;
            let vers = |depart: f64, cible: f64| depart + borner(cible - depart, -pas, pas);
            c.x = (vers(depart.x, cible.x) / rx) as f32;
            c.y = (-vers(depart.y, cible.y) / ry) as f32;
        }
    }
}
