//! Un pas de jeu, et les questions que la simulation pose au décor.
use super::decor::{AVANT, Decor, LIEU};
use super::navigation::{Trajet, ouverte};
use super::{Partie, R, RAYON, epaisseur, temps, vers_monde};
use crate::nombres::{borner, lerp_simple, max_std, min_std};
use crate::simulation::{Commandes, Etat, PAS, Simulation, Sondes};
use crate::types::{Porte, V};
use crate::{boss, cloison};

/// Sondes du décor pendant un pas.
struct Regards<'a> {
    decor: &'a Decor,
    /// Tick des sondes d'un pas simulé d'avance. L'original y lit encore la
    /// partie, restée au tick d'avant ; pendant le vrai pas, il lit l'état que
    /// la simulation est en train d'avancer.
    fige: Option<i64>,
    actives: bool,
    /// Le Voyage refuse aussi un service au contact d'un va-et-vient.
    service: bool,
    /// La bille était tenue au début du pas.
    collee: bool,
}
impl Regards<'_> {
    fn tick(&self, e: &Etat) -> i64 {
        self.fige.unwrap_or(e.tick)
    }
}
impl Sondes for Regards<'_> {
    fn raquette(&self, e: &Etat, a: [f64; 2], z0: f64, b: [f64; 2], z1: f64) -> bool {
        !self.actives
            || self
                .decor
                .champ_libre(self.tick(e), Trajet::new(a, z0, b, z1))
    }
    fn sortie(&self, e: &Etat, p: [f64; 2], z: f64) -> bool {
        let xy = vers_monde(self.decor.demi, p, R);
        !self.actives || self.decor.sphere_libre(xy, z, temps(self.tick(e)))
    }
    fn service(&self, e: &Etat, p: [f64; 2], z: f64) -> bool {
        let xy = vers_monde(self.decor.demi, p, R);
        !(self.actives && self.service) || self.decor.service_libre(xy, z, temps(self.tick(e)))
    }
    fn collee(&self, e: &Etat, a: [f64; 2], z0: f64, b: &mut [f64; 2], z1: f64) -> bool {
        if !(self.actives && self.collee) {
            return true;
        }
        let tick = self.tick(e);
        let trajet = |but: [f64; 2]| Trajet {
            collee: true,
            ..Trajet::new(a, z0, but, z1)
        };
        if self.decor.champ_libre(tick, trajet(*b)) {
            return true;
        }
        *b = a;
        // Une caisse peut avancer sur le point retenu. Accompagner son
        // déplacement seulement si la seconde corde est elle-même libre.
        let mut delta = [0f32; 2];
        let libre = self
            .decor
            .champ_libre_poussee(tick, trajet(a), Some(&mut delta));
        if libre || delta[0].hypot(delta[1]) <= 0. {
            return false;
        }
        let m = self.decor.demi;
        let x = max_std(40., m.x - R);
        let y = max_std(40., m.y - R);
        // Le repli est calculé en simple précision, comme le `FVector2D`
        // de l'original ; le champ libre le lit ensuite en double.
        let repli = [
            a[0] as f32 + (f64::from(delta[0]) / x) as f32,
            a[1] as f32 + (-f64::from(delta[1]) / y) as f32,
        ];
        let repli = [f64::from(repli[0]), f64::from(repli[1])];
        let limite = [borner(repli[0], -0.92, 0.92), borner(repli[1], -0.78, 0.78)];
        let possible = |q: [f64; 2]| {
            q[0].abs() <= 0.92 && q[1].abs() <= 0.78 && self.decor.champ_libre(tick, trajet(q))
        };
        if possible(limite) {
            *b = limite;
            return false;
        }
        if limite == repli {
            return false;
        }
        // La face oblique pousse contre la paroi. Chercher un glissement
        // court le long de celle-ci, en vérifiant chaque trajet entier.
        let tangent = if limite[0] != repli[0] {
            [0f32, (1. / y) as f32]
        } else {
            [(1. / x) as f32, 0f32]
        };
        let maximum = min_std(R * 0.25, 6. * f64::from(delta[0].hypot(delta[1])));
        for i in 1..=4 {
            let d = [
                tangent[0] * (maximum * i as f64 / 4.) as f32,
                tangent[1] * (maximum * i as f64 / 4.) as f32,
            ];
            let plus = [f64::from(limite[0] as f32 + d[0]), f64::from(limite[1] as f32 + d[1])];
            if possible(plus) {
                *b = plus;
                return false;
            }
            let moins = [f64::from(limite[0] as f32 - d[0]), f64::from(limite[1] as f32 - d[1])];
            if possible(moins) {
                *b = moins;
                return false;
            }
        }
        false
    }
}

/// La bille entière passe-t-elle cette cloison ? Une cloison cassable sans
/// trou est traversée.
pub(super) fn passe(g: &Porte, p: V, t: f32, demi: V) -> bool {
    if g.trous.is_empty() {
        g.cassable
    } else {
        ouverte(g, p, t, demi, RAYON)
    }
}

impl Partie {
    /// Un seul pas de 1/120 s. Ne pas appeler pendant la pause.
    pub fn pas(&mut self, entree: &Commandes) {
        self.oublier_impacts();
        self.simulation.evenements.clear();
        self.contacts.clear();
        if self.perdu() || self.victoire || self.decor.pack.section(self.decor.indice).is_none() {
            return;
        }
        let avant = *self.etat();
        let mut c = self.filtrer(*entree);
        // Même zoom pour une même séquence, quelle que soit la cadence.
        let (cible, rythme) = if c.turbo { (1., 6.) } else { (0., 3.2) };
        self.boost += (cible - self.boost) * rythme / 120.;
        self.expirer_charge();
        if !self.pose_forcee {
            self.retenir(&mut c, &avant);
            self.ceder_a_la_bille(&mut c, &avant);
        }
        let regards = Regards {
            decor: &self.decor,
            fige: None,
            actives: !self.pose_forcee,
            service: self.voyage_long(),
            collee: avant.ball_stuck || avant.glue_arm_time > 0.,
        };
        self.simulation.pas(c, &regards);
        // Résoudre un choc déplace la bille dans la simulation, alors que les
        // autres contacts lisent encore cette trajectoire.
        let apres = *self.etat();
        self.choisir_balise(&apres);

        let section = self.decor.indice;
        self.progresser(&avant, &apres);
        self.observer_retours(&avant, section);
        // Au raccord seulement : une prise faite après l'entrée ne doit pas
        // compter au score et réapparaître à la reprise.
        if (self.decor.indice != section || self.victoire) && !self.perdu() {
            let reprise = self.sauvegarde_voyage();
            if let Some(p) = &mut self.point_voyage_loot {
                p.reprise = reprise;
            }
        }
        if self.decor.indice == section && self.loot_en_vol() {
            self.collecter_en_vol(&avant, &apres, self.collecte_raquette());
        }
        self.devoiler_capsules();
        self.ouvrir_boss();
        self.ouvrir_sas();
    }

    /// Observer les vrais rebonds de la bille principale au dos d'un sas
    /// validé d'Infini, sans supposer que la porte de devant est ouverte.
    fn observer_retours(&mut self, avant: &Etat, section_avant: usize) {
        if self.salle_arcade || self.etat().mode != crate::modes::Mode::INFINI.0 {
            return;
        }
        let e = *self.etat();
        if e.travel >= self.plan_retour
            || (e.speed > 0. && self.retours_bloques < 2)
            || e.ball_stuck
            || e.service_differe
            || e.lives < avant.lives
            || e.volleys != avant.volleys
        {
            self.retours_bloques = 0;
        }
        if section_avant != self.decor.indice
            || e.speed != 0.
            || !(0..self.section().portes.len()).contains(&(self.porte_touchee as usize))
            || avant.ball_depth_velocity >= 0.
            || e.ball_depth_velocity <= 0.
        {
            return;
        }
        let masque = self.decor.ici.portes[self.porte_touchee as usize];
        if masque & 0x83 != 0x82 {
            return;
        }
        let g = &self.section().portes[self.porte_touchee as usize];
        let plan = f64::from(g.z) + f64::from(epaisseur(g)) + R;
        let m = self.monde();
        let vx = e.ball_velocity[0] * max_std(40., m.x - R);
        let vy = e.ball_velocity[1] * max_std(40., m.y - R);
        if e.travel >= plan - R && e.travel < plan && vx * vx + vy * vy < R * R {
            self.retours_bloques = if plan == self.plan_retour {
                min_std(self.retours_bloques + 1, 2)
            } else {
                1
            };
            self.plan_retour = plan;
        }
    }

    /// Commandes du joueur, sans turbo après un choc et sans avance devant
    /// les panneaux encore debout du sas d'arcade.
    fn filtrer(&self, mut c: Commandes) -> Commandes {
        c.invincible = false;
        if self.choc_coque() > 0.08 {
            c.turbo = false;
        }
        if self.avance_suspendue() {
            c.turbo = false;
            c.avance = false;
        }
        c.avance |= c.turbo;
        c
    }
    /// La capsule de l'essaim ne se prend plus une fois dépassée. Cette
    /// section n'a pas d'autre bonus, ni d'aimant.
    fn expirer_charge(&mut self) {
        let depassee = self.ancre_ici(2)
            && !self.charge_expiree
            && !self.simulation.est_pris(0)
            && self
                .section()
                .bonus
                .first()
                .is_some_and(|b| self.etat().travel > f64::from(b.z + 200.));
        if depassee {
            self.charge_expiree = true;
            self.simulation.charger(&[], &[]);
        }
    }
    /// Arrête le vaisseau avant le décor, devant un boss encore fermé ou tant
    /// qu'une bille est collée.
    fn retenir(&mut self, c: &mut Commandes, avant: &Etat) {
        let t = temps(avant.tick) + 1. / 120.;
        let course = (avant.travel, avant.travel + 14.);
        let route = self.decor.naviguer(course, 18., V::NUL, t, true);
        if route.solide.is_some() {
            c.limite = max_std(avant.travel, route.libre);
            if !avant.ball_stuck
                && avant.speed >= 380.
                && c.limite - avant.travel < f64::from(avant.speed) / 120.
                && self.choc_coque() <= 0.08
            {
                self.choc_coque_tick = avant.tick + 1;
                self.boost = 0.;
            }
        }
        if boss::est_boss(self.section()) {
            let debut = self.ouverture_boss_tick;
            c.limite = boss::ricochey_boss_vol(avant.tick, debut, avant.travel, c.limite);
        }
        if avant.ball_stuck {
            c.limite = avant.travel;
        }
    }

    /// À bout portant, la bille peut s'arrêter sur une cloison juste devant un
    /// vaisseau qui, lui, passerait. Le pas est alors essayé sur une copie,
    /// puis raccourci si la bille touche encore.
    fn ceder_a_la_bille(&self, c: &mut Commandes, avant: &Etat) {
        let proche = !avant.service_differe
            && !avant.ball_stuck
            && avant.ball_depth_velocity > 0.
            && avant.ball_depth < 14.;
        if !proche {
            return;
        }
        let regards = Regards {
            decor: &self.decor,
            fige: Some(avant.tick),
            actives: true,
            service: self.voyage_long(),
            collee: false,
        };
        let essayer = |simulation: &Simulation, c: Commandes| {
            let mut copie = simulation.clone();
            copie.pas(c, &regards);
            copie.etat
        };
        let hors_jeu = |e: &Etat| e.ball_stuck || e.service_differe;
        let atteint = |e: &Etat| e.travel + f64::from(e.ball_depth);
        let debut = atteint(avant);
        let mut projet = None;
        for n in self.decor.tranches() {
            for (g, masque) in n.section.portes.iter().zip(&n.traversee.portes) {
                if masque & LIEU != AVANT {
                    continue;
                }
                let face = n.origine + f64::from(g.z);
                let contact = face - R;
                let arret = contact - 0.5;
                if debut >= contact || arret < avant.travel || arret > avant.travel + 14. {
                    continue;
                }
                // Une seule projection, avec les commandes du premier essai.
                let v: &Etat = projet.get_or_insert_with(|| essayer(&self.simulation, *c));
                if hors_jeu(v) || v.travel <= arret || atteint(v) < contact {
                    continue;
                }
                let plan = if n.origine != 0. { contact } else { face };
                let traverse = |e: &Etat| {
                    let part = borner((plan - debut) / (atteint(e) - debut), 0., 1.);
                    let (a, b) = (V::from(avant.ball), V::from(e.ball));
                    let q = lerp_simple(a, b, f64::from(part as f32));
                    let t = ((avant.tick as f64 + part) * PAS) as f32;
                    passe(g, vers_monde(self.decor.demi, q, R), t, self.decor.demi)
                };
                if traverse(v) {
                    continue;
                }
                let limite = if c.limite < 0. {
                    arret
                } else {
                    min_std(c.limite, arret)
                };
                let court = essayer(&self.simulation, Commandes { limite, ..*c });
                if !hors_jeu(&court) && atteint(&court) >= contact && !traverse(&court) {
                    c.limite = limite;
                }
            }
        }
    }

    /// À l'observatoire, la première balise prise oriente l'ouverture et la
    /// salle suivante. Sans choix, les balises se rangent plus loin.
    fn choisir_balise(&mut self, apres: &Etat) {
        if !self.ancre_ici(3) || self.balises_rangees {
            return;
        }
        if self.simulation.est_pris(0) {
            self.polarite = -1;
        } else if self.simulation.est_pris(1) {
            self.polarite = 1;
        }
        if self.polarite == 0 && apres.travel <= 1200. {
            return;
        }
        self.balises_rangees = true;
        self.simulation.charger(&[], &[]);
        if self.polarite != 0 {
            let ici = self.decor.pack.section_mut(self.ancres[3] as usize);
            if let Some(t) = ici
                .and_then(|s| s.portes.first_mut())
                .and_then(|p| p.trous.first_mut())
            {
                t.x = 136. * self.polarite as f32;
                t.largeur = 530.;
            }
            self.orienter();
        }
    }
    fn devoiler_capsules(&mut self) {
        let s = self.decor.section();
        if !cloison::presente(s) {
            return;
        }
        for i in 0..cloison::NB_CAPSULES as i32 {
            let brique = usize::try_from(cloison::dependance(s, i));
            if brique.is_ok_and(|b| self.decor.ici.casse(b)) {
                self.simulation.devoiler(i);
            }
        }
    }
    fn ouvrir_boss(&mut self) {
        let s = self.section();
        if !boss::est_boss(s) {
            return;
        }
        let (tick, detruits) = (self.etat().tick, self.noyaux_detruits());
        let debut = self.ouverture_boss_tick;
        let h = boss::ricochey_boss_temps(tick, debut, detruits, boss::requis(s));
        if h.active == 0 {
            return;
        }
        self.ouverture_boss_tick = h.debut;
        let demi = self.monde();
        if let Some(s) = self.decor.pack.section_mut(self.decor.indice) {
            boss::progresser(s, detruits, h.fraction, demi);
        }
    }
    /// Les deux vantaux du sas d'arcade s'écartent dans la vraie géométrie.
    fn ouvrir_sas(&mut self) {
        if !self.salle_arcade || self.sortie_arcade || self.cibles_arcade() != 6 {
            return;
        }
        let tick = self.etat().tick;
        if self.ouverture_arcade == 0 {
            self.ouverture_arcade = tick;
        }
        let t = borner((tick - self.ouverture_arcade) as f32 / 72., 0., 1.);
        let entree = self.decor.pack.section_mut(0);
        if t > 0.
            && let Some(g) = entree.and_then(|s| s.portes.first_mut())
        {
            if g.trous.is_empty() {
                g.trous.push(crate::types::Trou::default());
            }
            let large = (self.decor.demi.x * 2. + 4.) as f32;
            g.trous[0].largeur = large * t * t * (3. - 2. * t);
            g.trous[0].hauteur = 2500.;
        }
        self.sortie_arcade = t >= 1.;
    }
}
