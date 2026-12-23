//! Voyage : une heure de couloir, sept salles, trois rencontres et les cent
//! cinquante sections des épisodes, avec ses points de reprise.
use super::{Partie, epaisseur};
use crate::cloison::{self, SECTION_PRISME};
use crate::niveaux::PackNiveaux;
use crate::reprise::{Point, Reprise, SECTIONS};
use crate::types::{Bonus, Section};
use crate::{boss, depot, loot, trame, voyage};

/// Une heure à la vitesse normale, sans turbo ni arrêt.
const LONGUEUR: f64 = 60. * 60. * 500.;
const PAR_CHAPITRE: usize = 25;

/// Contracte les espacements en profondeur. La géométrie des ouvertures ne
/// change ni de taille ni de place dans le plan.
fn contracter(s: &mut Section, k: f32) {
    s.longueur *= k;
    for g in &mut s.portes {
        g.z *= k;
        g.epaisseur *= k;
    }
    for o in &mut s.obstacles {
        o.z *= k;
        o.profondeur *= k;
    }
    for b in &mut s.bonus {
        b.z *= k;
    }
    for a in &mut s.aimants {
        a.z *= k;
        a.portee *= k;
    }
    for f in &mut s.arrivees {
        f.z *= k;
    }
}
/// Rendez-vous ajoutés à deux sections d'épisode.
fn rendez_vous(s: &mut Section, chapitre: usize, i: usize, k: f32) {
    if (chapitre, i) == (0, 4) {
        s.bonus.push(Bonus {
            id: "capsule-ganja-respiration".into(),
            genre: "ganja".into(),
            x: 112.,
            y: -63.,
            z: 7020.,
        });
    }
    // Paire hors de l'axe, assez tôt pour vivre les dix secondes de vision.
    if (chapitre, i) == (2, 20) {
        for (genre, x) in [("realite-rouge", -208.), ("realite-bleue", 208.)] {
            s.bonus.push(Bonus {
                id: genre.into(),
                genre: genre.into(),
                x,
                y: -34.,
                z: 960. * k,
            });
        }
    }
}
fn sans_trame() -> bool {
    #[cfg(any(test, feature = "essais"))]
    return std::env::var_os("RICOCHEY_QA_TRAME_TEMOIN").is_some();
    #[cfg(not(any(test, feature = "essais")))]
    false
}

impl Partie {
    /// Voyage depuis une salle. `polarite` ne compte qu'après la quatrième.
    pub fn demarrer_voyage(&mut self, debut: i32, polarite: i32) -> bool {
        if !self.demarrer_arcade() {
            return false;
        }
        let salles = std::mem::take(&mut self.decor.pack.sections);
        let mut episodes = Vec::with_capacity(3);
        let mut brut = 0.;
        for numero in 1..=3 {
            let Some(e) = PackNiveaux::charger(numero).filter(|e| e.nombre() == 50) else {
                return false;
            };
            brut += f64::from(e.longueur_totale());
            episodes.push(e);
        }
        let rencontres = [0, 1, 2].map(boss::section);
        let ajouts = salles.iter().chain(&rencontres);
        let ancre = ajouts.fold(0., |t, s| t + f64::from(s.longueur));
        let echelle = ((LONGUEUR - ancre) / brut) as f32;

        let mut etapes = episodes.into_iter().flat_map(|e| e.sections);
        let mut rencontres = rencontres.into_iter();
        let suite = &mut self.decor.pack.sections;
        let mut total = 0.;
        let mut poser = |suite: &mut Vec<Section>, s: Section| {
            total += f64::from(s.longueur);
            suite.push(s);
        };
        for (c, salle) in salles.into_iter().enumerate() {
            self.ancres[c] = suite.len() as i32;
            poser(suite, salle);
            if c == 6 {
                break;
            }
            for (i, mut s) in etapes.by_ref().take(PAR_CHAPITRE).enumerate() {
                contracter(&mut s, echelle);
                rendez_vous(&mut s, c, i, echelle);
                if suite.len() == SECTION_PRISME {
                    cloison::ajouter_prisme(&mut s);
                }
                if !sans_trame() {
                    trame::adapter(&mut s, suite.len());
                }
                poser(suite, s);
            }
            if c % 2 == 1
                && let Some(s) = rencontres.next()
            {
                poser(suite, s);
            }
        }
        if let Some(derniere) = suite.last_mut() {
            derniere.longueur += (LONGUEUR - total) as f32;
        }
        self.decor.pack.titre = "Voyage Prisme".into();
        self.voyage_long = true;
        let debut = debut.clamp(0, 6) as usize;
        if debut > 0 {
            self.sortie_arcade = true;
            self.decor.indice = self.ancres[debut] as usize;
            self.simulation.section(self.ancres[debut], false);
            if debut > 3 && polarite != 0 {
                self.polarite = if polarite < 0 { -1 } else { 1 };
                self.orienter();
            }
        }
        self.reprendre_traversees();
        true
    }
    /// Reporte le choix de l'observatoire sur l'entrée du déphaseur.
    pub(super) fn orienter(&mut self) {
        let signe = self.polarite;
        if let Some(s) = self.decor.pack.section_mut(self.ancres[4] as usize) {
            s.theme.teinte = if signe < 0 { 0.55 } else { 0.09 };
            if let Some(t) = s.portes.first_mut().and_then(|p| p.trous.first_mut()) {
                t.x = 125. * signe as f32;
            }
        }
    }

    pub fn reprendre_voyage(&mut self, r: &Reprise) -> bool {
        if !r.valide() || depot::terminee(r) {
            return false;
        }
        self.ferro = r.bareme == 2;
        if !self.demarrer_voyage(0, 0) {
            return false;
        }
        let section = r.section as usize;
        if section >= self.decor.pack.nombre() {
            return false;
        }
        self.decor.indice = section;
        self.sortie_arcade = section > 0;
        // Le choix ne dure qu'une fois la salle des balises quittée.
        if r.section > self.ancres[3] && r.polarite != 0 {
            self.polarite = r.polarite;
            self.balises_rangees = true;
            self.orienter();
        }
        self.simulation.section(r.section, false);
        let e = &mut self.simulation.etat;
        e.score = r.score;
        e.lives = r.vies;
        e.tick = r.tick;
        e.shield = r.bouclier;
        self.reprendre_traversees();
        true
    }
    pub fn sauvegarde_voyage(&self) -> Reprise {
        let e = self.etat();
        Reprise {
            section: if self.victoire {
                SECTIONS
            } else {
                self.decor.indice as i32
            },
            polarite: self.polarite,
            score: e.score.clamp(0, 100_000_000),
            vies: e.lives.clamp(1, 9),
            tick: e.tick.clamp(0, 1_000_000_000),
            bouclier: e.shield,
            bareme: if self.ferro { 2 } else { 1 },
        }
    }

    pub fn voyage_long(&self) -> bool {
        self.salle_arcade && self.voyage_long
    }
    pub fn longueur_voyage(&self) -> f64 {
        if self.salle_arcade {
            self.decor.pack.longueur_totale().into()
        } else {
            0.
        }
    }
    /// Chapitre d'une section, -1 hors du Voyage et de l'arcade.
    pub fn chapitre(&self, section: i32) -> i32 {
        if !self.salle_arcade {
            return -1;
        }
        let rang = self.ancres.partition_point(|a| *a <= section) as i32;
        (rang - 1).clamp(0, 6)
    }
    /// Vrai si la section ouvre ce chapitre.
    pub fn ancre(&self, chapitre: i32, section: i32) -> bool {
        let a = usize::try_from(chapitre).ok();
        self.salle_arcade && a.and_then(|c| self.ancres.get(c)) == Some(&section)
    }
    pub fn ancre_ici(&self, chapitre: i32) -> bool {
        self.ancre(chapitre, self.decor.indice as i32)
    }
    /// Balise choisie à l'observatoire : -1, 1 ou zéro sans choix.
    pub fn polarite(&self) -> i32 {
        self.polarite
    }
    /// Modules de la rencontre déjà détruits.
    pub fn noyaux_detruits(&self) -> i32 {
        let s = self.section();
        if !boss::est_boss(s) {
            return 0;
        }
        let cassables = s.obstacles.iter().enumerate().filter(|(_, o)| o.cassable);
        cassables.filter(|(i, _)| self.casse(*i)).count() as i32
    }

    /// Abscisse de la courbe du deuxième secteur, zéro s'il n'y en a pas. La
    /// salle d'entrée affiche déjà cette section : elle l'annonce plus loin.
    pub fn debut_virage(&self) -> f64 {
        if !self.voyage_long() || self.decor.indice > 1 {
            return 0.;
        }
        let Some(s) = self.decor.pack.section(1) else {
            return 0.;
        };
        let [_, entree, sortie, _] = &s.portes[..] else {
            return 0.;
        };
        if entree.id != "l01_g01" || sortie.id != "l01_g02" || !s.aimants.is_empty() {
            return 0.;
        }
        let dos = f64::from(entree.z + epaisseur(entree));
        let face = f64::from(sortie.z);
        if face - dos < voyage::LONGUEUR + 360. {
            return 0.;
        }
        let gene = |o: &crate::types::Obstacle| {
            f64::from(o.z + o.profondeur) > dos && f64::from(o.z) < face
        };
        if s.obstacles.iter().any(gene) {
            return 0.;
        }
        let entree = if self.decor.indice == 0 {
            self.section().longueur.into()
        } else {
            0.
        };
        entree + (dos + face - voyage::LONGUEUR) * 0.5
    }

    // Voyage avec capsules en vol.

    /// Nouvelle partie avec capsules, refusée si l'emplacement est pris.
    pub fn demarrer_voyage_loot(&mut self, choisie: bool, occupe: bool, graine: u64) -> bool {
        let Some(p) = Point::nouvelle(choisie, occupe, graine) else {
            return false;
        };
        self.ferro = true;
        // Un départ neuf garde la première bille de la campagne ordinaire :
        // passer par une reprise la remplacerait.
        if !self.demarrer_voyage(0, 0) {
            return false;
        }
        self.preparer_voyage_loot(p);
        true
    }
    pub fn reprendre_voyage_loot(&mut self, p: &Point) -> bool {
        if p.encoder().is_none() {
            return false;
        }
        let vierge = Reprise {
            bareme: 2,
            ..Reprise::default()
        };
        let prete = if p.reprise == vierge {
            // Elle garde aussi son plan, que le départ neuf remplacerait.
            self.ferro = true;
            self.demarrer_voyage(0, 0)
        } else {
            self.reprendre_voyage(&p.reprise)
        };
        if prete {
            self.preparer_voyage_loot(*p);
        }
        prete
    }
    fn preparer_voyage_loot(&mut self, p: Point) {
        self.point_voyage_loot = Some(p);
        for i in 0..self.decor.pack.nombre() {
            if self.section_a_capsules(i)
                && let Some(s) = self.decor.pack.section_mut(i)
            {
                loot::placer(s, p.graine, i as u64);
            }
        }
        self.reprendre_traversees();
    }
    /// Salles, rencontres, cloisons de briques et choix de réalité gardent
    /// leurs propres bonus.
    pub(super) fn section_a_capsules(&self, i: usize) -> bool {
        let Some(s) = self.decor.pack.section(i).filter(|_| self.voyage_long()) else {
            return false;
        };
        !(self.ancres.contains(&(i as i32))
            || boss::est_boss(s)
            || cloison::presente(s)
            || s.bonus
                .iter()
                .any(|b| matches!(&*b.genre, "realite-rouge" | "realite-bleue")))
    }
    /// Dernier point de reprise du Voyage avec capsules.
    pub fn point_voyage_loot(&self) -> Option<&Point> {
        self.point_voyage_loot.as_ref()
    }
    /// Les capsules se prennent au passage de la bille.
    pub fn loot_en_vol(&self) -> bool {
        self.point_voyage_loot.is_some() && self.section_a_capsules(self.decor.indice)
            || self.loot_en_vol && self.decor.infini
    }
    /// La raquette les prend aussi.
    pub fn collecte_raquette(&self) -> bool {
        match &self.point_voyage_loot {
            Some(p) => self.section_a_capsules(self.decor.indice) && p.plan == depot::PLAN,
            None => self.loot_en_vol && self.decor.infini,
        }
    }
}
