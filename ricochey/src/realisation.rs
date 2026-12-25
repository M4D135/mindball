//! Réalisation de la Démo (`RealisationDemo.hpp`) : entre deux actions, la
//! caméra quitte le cockpit pour montrer la navette du dehors.
//! Preuve : `controles/comparer-scene.sh`.
//!
//! Le réalisateur lit la partie après le pas, sans rien y changer. La raquette
//! est à `travel` ; le pilote est assis derrière elle.
use crate::nombres::{borner, hypot3, lerp_std, max_std, min_std, sinus_cosinus};
use crate::partie::Partie;
use crate::simulation::genre;
use crate::types::{Section, est};

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Genre {
    #[default]
    Cockpit,
    Poursuite,
    Laterale,
    Passage,
    Baie,
}
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Point {
    pub x: f32,
    pub y: f32,
    pub z: f32,
}
const fn point(x: f32, y: f32, z: f32) -> Point {
    Point { x, y, z }
}
/// Recul de la navette derrière la raquette, indépendant du zoom et de la
/// poussée.
pub const RECUL_NAVETTE: f32 = 195.;
pub fn position_navette(p: &Partie) -> f32 {
    p.etat().travel as f32 - RECUL_NAVETTE
}
/// Plan de caméra. Le cockpit est la vue ordinaire du jeu.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Plan {
    pub genre: Genre,
    pub oeil: Point,
    pub lacet: f32,
    pub tangage: f32,
    pub focale: f32,
}
impl Plan {
    /// Vrai pour un plan extérieur.
    pub fn exterieur(&self) -> bool {
        self.genre != Genre::Cockpit
    }
}
/// Pas de jeu passés au cockpit entre deux plans, et après une action.
const COCKPIT_MINIMUM: i64 = 6 * 120;
const REPRISE_ACTION: i64 = 2 * 120;
/// Fenêtre assez grande et assez large pour un plan extérieur.
pub fn format(largeur: f64, hauteur: f64) -> bool {
    largeur >= 800. && hauteur >= 450. && largeur >= 1.48 * hauteur
}
pub fn regarder(genre: Genre, oeil: Point, cible: Point, focale: f32) -> Plan {
    let (x, y, z) = (cible.x - oeil.x, cible.y - oeil.y, cible.z - oeil.z);
    Plan {
        genre,
        oeil,
        lacet: x.atan2(z),
        tangage: y.atan2(x.hypot(z)),
        focale,
    }
}
/// Vrai si la navette, à l'abscisse `z`, tient dans l'image : les huit coins
/// de son enveloppe, avec la projection du nuanceur.
pub fn navette_cadree(p: &Plan, z: f64, aspect: f32, demi_hauteur: f32) -> bool {
    if aspect < 1.48 || demi_hauteur < 50. {
        return false;
    }
    let (sy, cy) = sinus_cosinus(p.lacet);
    let (sp, cp) = sinus_cosinus(p.tangage);
    let f = p.focale / demi_hauteur;
    let (mut gauche, mut droite) = (1f32, -1f32);
    for a in [-67f32, 67.] {
        for b in [-54f32, 19.] {
            for c in [-113f32, 118.] {
                let (x, y, d) = (a - p.oeil.x, b - p.oeil.y, z as f32 + c - p.oeil.z);
                let avant = sy * x + cy * d;
                let profondeur = sp * y + cp * avant;
                if profondeur < 24. {
                    return false;
                }
                let u = (cy * x - sy * d) * f / (aspect * profondeur);
                let v = (cp * y - sp * avant) * f / profondeur;
                if u.abs() > 0.89 || v.abs() > 0.86 {
                    return false;
                }
                gauche = min_std(gauche, u);
                droite = max_std(droite, u);
            }
        }
    }
    droite - gauche > 0.23
}
/// Vrai si rien n'occupe la section entre deux abscisses. Une dalle entière
/// arrête un plan même si elle laisse passer la bille.
pub fn volume_libre(s: &Section, mini: f64, maxi: f64) -> bool {
    if mini <= 35. || maxi >= f64::from(s.longueur) - 60. {
        return false;
    }
    let chevauche = |a: f64, b: f64| a <= maxi && b >= mini;
    for g in &s.portes {
        if chevauche(g.z.into(), (g.z + borner(g.epaisseur, 40., 700.)).into()) {
            return false;
        }
    }
    for o in &s.obstacles {
        // Sphère de rotation et plus grande excursion en profondeur.
        let r = 0.5 * f64::from(hypot3(o.largeur, o.hauteur, o.profondeur));
        let a = if est(&o.mode, "move_z") || est(&o.mode, "orbit") {
            f64::from(o.amplitude.abs())
        } else {
            0.
        };
        let centre = f64::from(o.z) + f64::from(o.profondeur) * 0.5;
        if chevauche(centre - r - a, centre + r + a) {
            return false;
        }
    }
    let aimante =
        |m: &crate::types::Aimant| chevauche(f64::from(m.z) - 130., f64::from(m.z) + 130.);
    !s.aimants.iter().any(aimante)
}
/// Un rebond que la vue du cockpit doit montrer.
pub fn rebond_porteur(p: &Partie) -> bool {
    let porteurs = [genre::PAROI, genre::FOND, genre::PRISE];
    p.evenements().iter().any(|q| porteurs.contains(&q.genre))
}
/// Une action en cours : service, choc, bonus pris ou tout proche.
pub fn action_visible(p: &Partie) -> bool {
    let e = p.etat();
    if e.ball_stuck || e.service_differe || p.choc_coque() > 0.001 || !p.contacts().is_empty() {
        return true;
    }
    let actions = [
        genre::BONUS,
        genre::PORTE,
        genre::OBSTACLE,
        genre::BUMPER,
        genre::MANQUE,
        genre::BOUCLIER,
    ];
    if p.evenements().iter().any(|q| actions.contains(&q.genre)) {
        return true;
    }
    for (i, capsule) in p.section().bonus.iter().enumerate() {
        if p.pris(i as i32) {
            continue;
        }
        let z = f64::from(capsule.z);
        let pres = |profondeur: f32| (z - (e.travel + f64::from(profondeur))).abs() < 115.;
        if (z - e.travel).abs() < 90. || pres(e.ball_depth) {
            return true;
        }
        if e.extras.actives().iter().any(|b| pres(b.z)) {
            return true;
        }
    }
    false
}
/// Estimation prudente d'une action dans les `secondes` qui viennent : elle
/// sert seulement à ne pas commencer un plan.
pub fn action_bientot(p: &Partie, secondes: f64) -> bool {
    let e = p.etat();
    let avance = max_std(90., f64::from(e.speed)) + 70.;
    let echelle = 0.52 + avance * 0.00022;
    let prochain = |xy: [f64; 2], vitesse: [f64; 2], spin: [f64; 2], z: f32, vz: f32| {
        let proche = |axe: usize, limite: f64| {
            let estime = xy[axe] + secondes * echelle * vitesse[axe];
            estime.abs() + spin[axe].abs() * 0.14 > limite
        };
        if proche(0, 0.90) || proche(1, 0.76) {
            return true;
        }
        let vz = f64::from(vz);
        let profondeur = f64::from(z) + secondes * (vz - avance);
        (vz < avance && profondeur < 140.) || (vz > avance && profondeur > 3330.)
    };
    prochain(
        e.ball,
        e.ball_velocity,
        e.ball_spin,
        e.ball_depth,
        e.ball_depth_velocity,
    ) || e
        .extras
        .actives()
        .iter()
        .any(|b| prochain(b.p, b.v, b.spin, b.z, b.vz))
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Realisateur {
    pub plan: Plan,
    /// Plan d'entrée interpolé en démo 90 s, et fondu d'entrée de 0 à 1.
    pub plan_precedent: Plan,
    pub fondu: f32,
    /// Tick où le plan a commencé, premier tick du prochain, et fin de la
    /// retenue après une action.
    pub debut: i64,
    pub prochain: i64,
    pub jusque: i64,
    pub section: i32,
    /// Plans déjà tournés ; les trois angles se suivent.
    pub index: i32,
    /// Côté de la caméra, -1 à gauche.
    pub cote: i32,
    /// Abscisse du poste fixe devant lequel la navette passe.
    pub borne_fixe: f64,
}
impl Default for Realisateur {
    fn default() -> Self {
        Self {
            plan: Plan::default(),
            plan_precedent: Plan::default(),
            fondu: 1.,
            debut: 0,
            prochain: 70,
            jusque: 0,
            section: -1,
            index: 0,
            cote: -1,
            borne_fixe: 0.,
        }
    }
}
impl Realisateur {
    pub fn nouveau(&mut self) {
        *self = Self::default();
    }
    /// Retour au cockpit ; un plan de passage ou de baie change le côté.
    pub fn cockpit(&mut self, t: i64) {
        if self.plan.exterieur() {
            if matches!(self.plan.genre, Genre::Passage | Genre::Baie) {
                self.cote = -self.cote;
            }
            self.prochain = t + COCKPIT_MINIMUM;
            self.plan = Plan::default();
            self.plan_precedent = Plan::default();
            self.fondu = 1.;
        }
    }
    /// Interpolation continue d'entrée sur un plan extérieur.
    pub fn interpoler(a: Plan, b: Plan, u: f32) -> Plan {
        let s = u * u * (3. - 2. * u);
        Plan {
            genre: b.genre,
            oeil: Point {
                x: lerp_std(a.oeil.x, b.oeil.x, s),
                y: lerp_std(a.oeil.y, b.oeil.y, s),
                z: lerp_std(a.oeil.z, b.oeil.z, s),
            },
            lacet: lerp_std(a.lacet, b.lacet, s),
            tangage: lerp_std(a.tangage, b.tangage, s),
            focale: lerp_std(a.focale, b.focale, s),
        }
    }
    /// Après le pas de la partie. `vision` : une capsule déforme déjà l'image.
    pub fn pas(
        &mut self,
        p: &Partie,
        demo: bool,
        confort: bool,
        largeur: f64,
        hauteur: f64,
        vision: bool,
    ) {
        let e = p.etat();
        let tick = e.tick;
        if !demo || confort || !format(largeur, hauteur) {
            return self.cockpit(tick);
        }
        let demo90 = p.presentation90();
        let pause_mini = if demo90 { 4 * 120 } else { COCKPIT_MINIMUM };
        if self.section != e.stage {
            if self.section >= 0 {
                self.prochain = self.prochain.max(tick + if demo90 { 150 } else { 240 });
            }
            self.cockpit(tick);
            self.section = e.stage;
        }
        if rebond_porteur(p) {
            self.cockpit(tick);
            self.jusque = self.jusque.max(tick + 24);
            return;
        }
        if vision || action_visible(p) || e.speed < 90. {
            // L'arrêt à la grille ne condamne pas le départ.
            if tick > 36 {
                self.cockpit(tick);
                self.jusque = tick + REPRISE_ACTION;
            }
            return;
        }
        let z = position_navette(p);
        let limite = p.monde().x as f32 - 52.;
        if limite < 235. {
            return self.cockpit(tick);
        }
        let aspect = (largeur / hauteur) as f32;
        let demi = p.monde().y as f32;
        let cote = self.cote as f32;
        let focale_cockpit = p.focale(false);
        let plan_cockpit = Plan {
            genre: Genre::Cockpit,
            oeil: point(0., 0., e.travel as f32 - focale_cockpit),
            lacet: 0.,
            tangage: 0.,
            focale: focale_cockpit,
        };
        let modele = |genre: Genre, age: i64, fixe: f64| match genre {
            Genre::Poursuite => {
                let elan = if demo90 {
                    borner(age as f32 / 245., 0., 1.)
                } else {
                    0.
                };
                let oeil = point(
                    cote * (145. - 18. * elan),
                    -92. + 12. * elan,
                    z - 345. - 28. * elan,
                );
                regarder(genre, oeil, point(0., -10., z + 24. + 16. * elan), 377.)
            }
            Genre::Baie => {
                let u = borner(age as f32 / 220., 0., 1.);
                let oeil = point(
                    -cote * min_std(215., limite),
                    -62. - 16. * u,
                    z - 315. + 35. * u,
                );
                regarder(genre, oeil, point(0., -10., z + 24.), 368.)
            }
            Genre::Laterale => {
                let u = borner(age as f32 / 205., 0., 1.);
                let oeil = point(cote * min_std(300., limite), -65., z - 105. - 65. * u);
                regarder(genre, oeil, point(0., -12., z + 18.), 355.)
            }
            _ => {
                let oeil = point(cote * min_std(280., limite), -75., fixe as f32);
                regarder(genre, oeil, point(0., -12., z + 13.), 352.)
            }
        };
        let possible = |q: &Plan, avant: f32| {
            let mini = min_std(f64::from(z - 146.), f64::from(q.oeil.z - 36.));
            let devant = f64::from(z) + 145. + f64::from(avant);
            let maxi = max_std(max_std(devant, e.travel + 100.), f64::from(q.oeil.z) + 36.);
            navette_cadree(q, z.into(), aspect, demi) && volume_libre(p.section(), mini, maxi)
        };
        if self.plan.exterieur() {
            let age = tick - self.debut;
            let prochaine = modele(self.plan.genre, age, self.borne_fixe);
            let (duree, passee) = match self.plan.genre {
                Genre::Passage => (165, f64::from(z) > self.borne_fixe + 275.),
                Genre::Laterale => (205, false),
                Genre::Baie => (220, false),
                _ => (245, false),
            };
            if age >= duree || passee || !possible(&prochaine, 90.) {
                self.cockpit(tick);
                if demo90 {
                    self.prochain = tick + pause_mini;
                }
                return;
            }
            if demo90 && self.fondu < 1. {
                self.fondu = min_std(1., self.fondu + 1. / 42.);
                self.plan = Self::interpoler(self.plan_precedent, prochaine, self.fondu);
            } else {
                self.plan = prochaine;
            }
            return;
        }
        if tick < self.prochain || tick < self.jusque {
            return;
        }
        // Réserver un plan lisible, pas un aller-retour au premier rebond.
        if action_bientot(p, 0.76) {
            return;
        }
        // Angles successifs ; en démo 90 s avec baie, Baie entre dans la rotation.
        let genre = if demo90 && p.section().theme.baie_spatiale {
            const GENRES90: [Genre; 4] = [
                Genre::Baie,
                Genre::Poursuite,
                Genre::Laterale,
                Genre::Passage,
            ];
            GENRES90[self.index as usize % 4]
        } else {
            const GENRES: [Genre; 3] = [Genre::Poursuite, Genre::Laterale, Genre::Passage];
            GENRES[self.index as usize % 3]
        };
        let fixe = f64::from(z) + 100.;
        let essai = modele(genre, 0, fixe);
        if !possible(&essai, min_std(570., e.speed * 0.74)) {
            return;
        }
        if demo90 {
            self.plan_precedent = plan_cockpit;
            self.fondu = 0.18;
            self.plan = Self::interpoler(self.plan_precedent, essai, self.fondu);
        } else {
            self.plan_precedent = Plan::default();
            self.fondu = 1.;
            self.plan = essai;
        }
        self.debut = tick;
        self.borne_fixe = fixe;
        self.index = self.index.wrapping_add(1);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::infini::Plateforme;

    #[test]
    fn formats_et_cadrage() {
        assert!(format(1280., 720.) && !format(1000., 700.) && !format(790., 450.));
        let z = 2000.;
        let plan = regarder(
            Genre::Poursuite,
            point(-145., -92., z - 345.),
            point(0., -10., z + 24.),
            377.,
        );
        assert!(plan.exterieur() && plan.lacet > 0. && plan.tangage > 0.);
        assert!(navette_cadree(&plan, z.into(), 16. / 9., 260.));
        assert!(!navette_cadree(&plan, z.into(), 4. / 3., 260.));
        assert!(!navette_cadree(&plan, f64::from(z) - 600., 16. / 9., 260.));
        assert!(!Plan::default().exterieur());
    }
    #[test]
    fn couloir_occupe() {
        let mut s = Section {
            longueur: 5000.,
            ..Section::default()
        };
        assert!(volume_libre(&s, 100., 900.));
        assert!(!volume_libre(&s, 35., 900.) && !volume_libre(&s, 100., 4940.));
        s.portes.push(crate::types::Porte {
            z: 950.,
            epaisseur: 10.,
            ..Default::default()
        });
        assert!(volume_libre(&s, 100., 949.) && !volume_libre(&s, 100., 950.));
        assert!(!volume_libre(&s, 990., 1200.) && volume_libre(&s, 991., 1200.));
    }
    #[test]
    fn la_demo_quitte_le_cockpit() {
        let mut p = Partie::new(true, Plateforme::Mac);
        assert!(p.demarrer_presentation(1, false));
        let mut r = Realisateur::default();
        let mut exterieurs = 0;
        for _ in 0..120 * 60 {
            p.pas(&p.pilote_presentation());
            r.pas(&p, true, false, 1280., 720., false);
            let confort = r;
            exterieurs += usize::from(r.plan.exterieur());
            // En Confort ou dans une fenêtre étroite, la vue reste au cockpit.
            let mut calme = confort;
            calme.pas(&p, true, true, 1280., 720., false);
            assert!(!calme.plan.exterieur());
        }
        assert!(exterieurs > 100);
        r.nouveau();
        assert_eq!(r, Realisateur::default());
    }
}
