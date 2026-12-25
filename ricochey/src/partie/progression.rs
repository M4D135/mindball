//! Traversée des portes et des obstacles par les billes, puis passage à la
//! section suivante.
use super::decor::{
    APRES, AVANT, COMPTEE, DEDANS, DEDANS_RETOUR, LIEU, Traversee, en_avant, profondeur, situer,
    vies,
};
use super::pas::passe;
use super::{ContactVisuel, GenreContact, Origine, Partie, R, RAYON, epaisseur, vers_monde};
use crate::nombres::{borner, lerp_simple, max_std, min_std};
use crate::simulation::{Etat, PAS, Simulation};
use crate::types::{Obstacle, Porte, Section, V, est};
use crate::{cloison, portes};
use std::f32::consts::PI;

/// La bille s'arrête à un demi-centimètre de la matière.
const JEU: f64 = 0.5;

/// Trajet d'une bille pendant le pas, en coordonnées normalisées.
#[derive(Clone, Copy)]
struct Vol {
    de: V,
    vers: V,
    z0: f64,
    z1: f64,
    /// Tick au début du pas.
    tick: i64,
    demi: V,
}
impl Vol {
    fn delta(&self) -> f64 {
        self.z1 - self.z0
    }
    fn avance(&self) -> bool {
        self.delta() > 0.
    }
    fn franchit(&self, plan: f64) -> bool {
        if self.avance() {
            self.z0 < plan && self.z1 >= plan
        } else {
            self.z0 > plan && self.z1 <= plan
        }
    }
    fn part(&self, plan: f64) -> f64 {
        borner((plan - self.z0) / self.delta(), 0., 1.)
    }
    fn bille(&self, plan: f64) -> V {
        let part = self.part(plan) as f32;
        lerp_simple(self.de, self.vers, part.into())
    }
    fn point(&self, plan: f64) -> V {
        vers_monde(self.demi, self.bille(plan), R)
    }
    fn instant(&self, plan: f64) -> f32 {
        ((self.tick as f64 + self.part(plan)) * PAS) as f32
    }
    fn arrivee(&self) -> (V, f32) {
        let p = vers_monde(self.demi, self.vers, R);
        (p, super::temps(self.tick + 1))
    }
    /// Atteint-il la section suivante, bille comprise ?
    fn deborde(&self, longueur: f32) -> bool {
        max_std(self.z0, self.z1) + R >= f64::from(longueur)
    }
}

/// Section traversée et abscisse de son entrée.
#[derive(Clone, Copy)]
struct Lieu<'a> {
    section: &'a Section,
    decalage: f64,
}
/// Volume abordé, dans le sens de la bille : face d'entrée puis de sortie.
#[derive(Clone, Copy)]
struct Faces {
    devant: f64,
    fond: f64,
    entree: f64,
    sortie: f64,
    /// ±1 selon le sens de la bille.
    sens: f64,
}
impl Faces {
    fn new(devant: f64, epaisseur: f32, avance: bool) -> Self {
        let fond = devant + f64::from(epaisseur);
        let (entree, sortie, sens) = if avance {
            (devant, fond, 1.)
        } else {
            (fond, devant, -1.)
        };
        Self {
            devant,
            fond,
            entree,
            sortie,
            sens,
        }
    }
    /// Centre de la bille quand elle touche une face de son côté.
    fn contact(&self, face: f64) -> f64 {
        face - self.sens * R
    }
    fn arret(&self, face: f64) -> f64 {
        self.contact(face) - self.sens * JEU
    }
    fn contient(&self, z: f64) -> bool {
        z >= self.devant - R && z <= self.fond + R
    }
    fn contient_strictement(&self, z: f64) -> bool {
        z > self.devant - R && z < self.fond + R
    }
    /// Point de matière touché par une bille arrêtée en `z`.
    fn surface(&self, z: f64, vers_fond: bool) -> f64 {
        let ecart = if vers_fond { -(R + JEU) } else { R + JEU };
        borner(z + ecart, self.devant, self.fond)
    }
}
fn dedans(lieu: u8) -> bool {
    matches!(lieu, DEDANS | DEDANS_RETOUR)
}

/// Chocs des billes pendant un pas. Les emprunts laissent les sections
/// lisibles pendant que la simulation change.
struct Chocs<'a> {
    simulation: &'a mut Simulation,
    contacts: &'a mut Vec<ContactVisuel>,
    porte_touchee: &'a mut i32,
    obstacle_touche: &'a mut i32,
    /// Numéro de la section jouée.
    stage: i32,
    /// Bille assez loin de la raquette pour être reprise dans l'épaisseur.
    degagee: bool,
}

/// Fixe la matière et l'espace libre autour d'un contact.
fn ancrer(lieu: Lieu, stage: i32, z: f64, porte: Option<(&Porte, V)>, indice: i32) -> Origine {
    let s = lieu.section;
    let z = z - lieu.decalage;
    let mut avant = max_std(0., f64::from(s.longueur) - z);
    let mut arriere = max_std(0., z);
    for g in &s.portes {
        let face = f64::from(g.z);
        if face <= z {
            arriere = min_std(arriere, z - face);
        } else {
            avant = min_std(avant, face - z);
        }
    }
    let ouverture = porte.map_or(0.18, |(g, demi)| {
        let aire = g.trous.iter().fold(0f32, |aire, h| {
            let forme = |noms: &[&str]| noms.iter().any(|n| est(&h.forme, n));
            let facteur = if forme(&["round", "circle", "ellipse"]) {
                PI / 4.
            } else if forme(&["triangle", "losange", "diamond"]) {
                0.5
            } else {
                1.
            };
            aire + facteur * max_std(0., h.largeur * h.hauteur)
        });
        let couloir = max_std(1., 4. * demi.x * demi.y);
        borner(f64::from(aire) / couloir, 0., 0.92) as f32
    });
    Origine {
        matiere: s.theme.mur.clone(),
        secteur: stage + i32::from(lieu.decalage != 0.),
        longueur: borner(avant + arriere, 600., 12000.) as f32,
        ouverture,
        electrique: false,
        indice,
    }
}

impl Chocs<'_> {
    /// Vrai dès qu'un choc est résolu : la bille n'en a qu'un par pas.
    fn traverser(&mut self, lieu: Lieu, etat: &mut Traversee, vol: Vol) -> bool {
        let portes = lieu.section.portes.iter().zip(&mut etat.portes);
        for (i, (g, masque)) in portes.enumerate() {
            if self.porte(lieu, (i, g), masque, vol) {
                return true;
            }
        }
        (0..lieu.section.obstacles.len()).any(|i| self.obstacle(lieu, i, etat, vol))
    }

    /// Une bille partie de l'intérieur d'un volume y est replacée. Au plan de
    /// la raquette, elle doit pouvoir repartir librement.
    fn replacer(&self, lieu: u8, f: Faces, vol: Vol) -> u8 {
        if lieu != AVANT || !self.degagee || !f.contient(vol.z0) {
            lieu
        } else if vol.avance() {
            DEDANS
        } else {
            DEDANS_RETOUR
        }
    }

    fn porte(&mut self, lieu: Lieu, (i, g): (usize, &Porte), masque: &mut u8, vol: Vol) -> bool {
        let avance = vol.avance();
        let f = Faces::new(lieu.decalage + f64::from(g.z), epaisseur(g), avance);
        let (dehors, entre, sorti) = if avance {
            (AVANT, DEDANS, APRES)
        } else {
            (APRES, DEDANS_RETOUR, AVANT)
        };
        let mut ou = self.replacer(*masque & LIEU, f, vol);
        if ou == sorti {
            return false;
        }
        let ouvre = |plan| passe(g, vol.point(plan), vol.instant(plan), vol.demi);
        let bord = f.contact(f.entree);
        if ou == dehors && vol.franchit(bord) {
            // La section suivante est jugée au contact, l'autre à sa face.
            if !ouvre(if lieu.decalage != 0. { bord } else { f.entree }) {
                self.heurter(lieu, (i, g), f, vol, (f.arret(f.entree), !avance));
                return true;
            }
            ou = entre;
        }
        let mut touche = false;
        if dedans(ou) {
            if vol.franchit(f.contact(f.sortie)) && !ouvre(f.sortie) {
                self.heurter(lieu, (i, g), f, vol, (f.arret(f.sortie), !avance));
                touche = true;
            }
            if vol.franchit(f.sortie + f.sens * R) {
                if avance && *masque & COMPTEE == 0 {
                    self.simulation.porte_passee();
                    *masque |= COMPTEE;
                }
                ou = sorti;
            }
        }
        // Un volet peut se fermer autour d'une bille déjà dans l'épaisseur.
        if !touche && self.degagee && dedans(ou) && f.contient_strictement(vol.z1) {
            let (p, t) = vol.arrivee();
            if !passe(g, p, t, vol.demi) {
                self.heurter(lieu, (i, g), f, vol, rejeter(ou, f));
                touche = true;
            }
        }
        *masque = *masque & COMPTEE | ou;
        touche
    }
    fn heurter(
        &mut self,
        lieu: Lieu,
        (i, g): (usize, &Porte),
        f: Faces,
        vol: Vol,
        (z, vers_fond): (f64, bool),
    ) {
        self.simulation.rebond_porte(z, vers_fond);
        self.simulation.porte_touchee();
        if lieu.decalage == 0. {
            *self.porte_touchee = i as i32;
        }
        self.contacts.push(ContactVisuel {
            genre: GenreContact::Porte,
            bille: vol.bille(z),
            profondeur: z,
            surface: f.surface(z, vers_fond),
            origine: ancrer(lieu, self.stage, z, Some((g, vol.demi)), i as i32),
        });
    }

    fn obstacle(&mut self, lieu: Lieu, i: usize, etat: &mut Traversee, vol: Vol) -> bool {
        if etat.casses[i] {
            return false;
        }
        let o = &lieu.section.obstacles[i];
        let avance = vol.avance();
        let f = Faces::new(lieu.decalage + f64::from(o.z), profondeur(o), avance);
        let (dehors, entre, sorti) = if avance {
            (AVANT, DEDANS, APRES)
        } else {
            (APRES, DEDANS_RETOUR, AVANT)
        };
        let mut ou = self.replacer(etat.obstacles[i] & LIEU, f, vol);
        if ou == sorti {
            return false;
        }
        let touche = |p, t| portes::contient(o.into(), t, vol.demi, p, RAYON);
        let mut choc = None;
        let bord = f.contact(f.entree);
        if ou == dehors && vol.franchit(bord) {
            let plan = if lieu.decalage != 0. { bord } else { f.entree };
            if touche(vol.point(plan), vol.instant(plan)) {
                choc = Some((f.arret(f.entree), !avance));
            } else {
                ou = entre;
            }
        }
        if dedans(ou) && vol.franchit(f.sortie + f.sens * R) {
            ou = sorti;
        }
        // Un obstacle mobile peut balayer la bille de côté : elle ressort par
        // où elle est entrée.
        if choc.is_none() && self.degagee && dedans(ou) && f.contient_strictement(vol.z1) {
            let (p, t) = vol.arrivee();
            if touche(p, t) {
                choc = Some(rejeter(ou, f));
            }
        }
        etat.obstacles[i] = ou;
        let Some((z, vers_fond)) = choc else {
            return false;
        };
        if lieu.decalage == 0. {
            *self.obstacle_touche = i as i32;
        }
        let percee = self.percer(o, i, etat);
        let casse = percee || self.abimer(o, i, etat);
        etat.obstacles[i] = match (percee, avance, vers_fond) {
            (true, true, _) | (false, _, true) => APRES,
            _ => AVANT,
        };
        if !percee {
            self.simulation
                .rebond_obstacle(z, vers_fond, est(&o.genre, "bumper"));
        }
        self.contacts.push(ContactVisuel {
            genre: genre(casse),
            bille: vol.bille(z),
            profondeur: z,
            surface: f.surface(z, vers_fond),
            origine: Origine {
                electrique: !percee && est(&o.genre, "electric"),
                ..ancrer(lieu, self.stage, z, None, i as i32)
            },
        });
        true
    }
    /// Le bonus Perce détruit sans rebond tout ce qui n'est pas un boss.
    fn percer(&mut self, o: &Obstacle, i: usize, etat: &mut Traversee) -> bool {
        let perce = self.simulation.etat.pierce_time > 0. && !est(&o.genre, "boss");
        if perce {
            etat.vies[i] = 0;
            etat.casses[i] = true;
            self.simulation.brique(true);
        }
        perce
    }
    /// Retire une vie à un obstacle cassable. Vrai si c'était la dernière.
    fn abimer(&mut self, o: &Obstacle, i: usize, etat: &mut Traversee) -> bool {
        if !o.cassable || etat.vies[i] <= 0 {
            return false;
        }
        etat.vies[i] -= 1;
        let casse = etat.vies[i] <= 0;
        etat.casses[i] = casse;
        self.simulation.brique(casse);
        casse
    }

    /// Bille du bonus Multi : un seul plan par volume, sans suivi d'un pas à
    /// l'autre. Elle ne fait jamais reculer le joueur.
    fn traverser_extra(&mut self, lieu: Lieu, etat: &mut Traversee, vol: Vol, extra: i32) -> bool {
        let avance = vol.avance();
        let ici = lieu.decalage == 0.;
        let instant = |plan| {
            if ici {
                super::temps(vol.tick + 1)
            } else {
                vol.instant(plan)
            }
        };
        let contact = |genre, plan, f: Faces, origine| {
            // L'original repasse par le point du monde.
            let (p, m) = (vol.point(plan), vol.demi);
            ContactVisuel {
                genre,
                bille: V::new(p.x / max_std(40., m.x - R), -p.y / max_std(40., m.y - R)),
                profondeur: plan,
                surface: f.entree,
                origine,
            }
        };
        for (i, g) in lieu.section.portes.iter().enumerate() {
            let f = Faces::new(lieu.decalage + f64::from(g.z), epaisseur(g), avance);
            let plan = f.contact(f.entree);
            if !vol.franchit(plan) || passe(g, vol.point(plan), instant(plan), vol.demi) {
                continue;
            }
            self.simulation
                .rebond_extra(extra, f.arret(f.entree), !avance, false);
            if ici && *self.porte_touchee < 0 {
                *self.porte_touchee = i as i32;
            }
            let origine = ancrer(lieu, self.stage, plan, Some((g, vol.demi)), i as i32);
            self.contacts
                .push(contact(GenreContact::Porte, plan, f, origine));
            return true;
        }
        for (i, o) in lieu.section.obstacles.iter().enumerate() {
            if etat.casses[i] {
                continue;
            }
            let f = Faces::new(lieu.decalage + f64::from(o.z), profondeur(o), avance);
            let plan = f.contact(f.entree);
            if !vol.franchit(plan)
                || !portes::contient(o.into(), instant(plan), vol.demi, vol.point(plan), RAYON)
            {
                continue;
            }
            if ici && *self.obstacle_touche < 0 {
                *self.obstacle_touche = i as i32;
            }
            let percee = self.percer(o, i, etat);
            let casse = percee || self.abimer(o, i, etat);
            let origine = Origine {
                electrique: !percee && est(&o.genre, "electric"),
                ..ancrer(lieu, self.stage, plan, None, i as i32)
            };
            self.contacts.push(contact(genre(casse), plan, f, origine));
            if !percee {
                let bumper = est(&o.genre, "bumper");
                self.simulation
                    .rebond_extra(extra, f.arret(f.entree), !avance, bumper);
            }
            return true;
        }
        false
    }
}
fn genre(casse: bool) -> GenreContact {
    if casse {
        GenreContact::Casse
    } else {
        GenreContact::Obstacle
    }
}
/// Position et sens de sortie d'une bille prise dans l'épaisseur.
fn rejeter(lieu: u8, f: Faces) -> (f64, bool) {
    if lieu == DEDANS_RETOUR {
        (f.fond + R + JEU, true)
    } else {
        (f.devant - R - JEU, false)
    }
}

impl Partie {
    /// Remet tous les obstacles debout et situe la bille dans la section.
    pub(super) fn reprendre_traversees(&mut self) {
        self.retours_bloques = 0;
        self.plan_retour = 0.;
        self.simulation.virage = if self.decor.indice == 1 {
            self.debut_virage()
        } else {
            0.
        };
        let Some(s) = self.decor.pack.section(self.decor.indice) else {
            self.decor.ici = Traversee::default();
            self.decor.apercu = Traversee::default();
            self.decor.indice_apercu = -1;
            return;
        };
        let e = &self.simulation.etat;
        let (z, sens) = (e.travel + f64::from(e.ball_depth), en_avant(e));
        // Ici les plans de contact s'additionnent en simple précision.
        let plans = |face: f32, epaisseur: f32| {
            let fin = face + epaisseur + RAYON;
            (f64::from(face - RAYON), f64::from(fin))
        };
        let porte = |g: &Porte| match situer(z, plans(g.z, epaisseur(g)), sens) {
            // Une remise au-delà d'une porte ne la compte pas après coup.
            APRES => APRES | COMPTEE,
            lieu => lieu,
        };
        self.decor.ici = Traversee {
            portes: s.portes.iter().map(porte).collect(),
            obstacles: s
                .obstacles
                .iter()
                .map(|o| situer(z, plans(o.z, profondeur(o)), sens))
                .collect(),
            vies: s.obstacles.iter().map(vies).collect(),
            casses: vec![false; s.obstacles.len()],
        };
        let bonus: Vec<_> = (0..)
            .zip(&s.bonus)
            .map(|(i, b)| b.objet(cloison::dependance(s, i) >= 0))
            .collect();
        let aimants: Vec<_> = s.aimants.iter().map(Into::into).collect();
        self.simulation.ramassage = self.loot_en_vol();
        self.simulation.charger(&bonus, &aimants);
        self.preparer_apercu(false);
    }

    /// Situe la bille dans la section suivante. `conserver` garde ce qui y est
    /// déjà cassé ou compté.
    pub(super) fn preparer_apercu(&mut self, conserver: bool) {
        let numero = self.indice_suivant();
        let e = &self.simulation.etat;
        let (z, sens) = (e.travel + f64::from(e.ball_depth), en_avant(e));
        let base = f64::from(self.decor.section().longueur);
        let Some(i) = self.decor.prochaine() else {
            self.decor.apercu = Traversee::default();
            self.decor.indice_apercu = -1;
            self.decor.apercu_perime = false;
            return;
        };
        let Some(s) = self.decor.pack.section(i) else {
            return;
        };
        let etat = &mut self.decor.apercu;
        if !(conserver && self.decor.indice_apercu == numero && etat.convient(s)) {
            *etat = Traversee {
                portes: vec![0; s.portes.len()],
                obstacles: vec![0; s.obstacles.len()],
                vies: s.obstacles.iter().map(vies).collect(),
                casses: vec![false; s.obstacles.len()],
            };
            self.decor.indice_apercu = numero;
            self.decor.apercu_perime = false;
        }
        let lieu = |face: f32, epaisseur: f32| {
            let a = base + f64::from(face);
            situer(z, (a - R, a + f64::from(epaisseur) + R), sens)
        };
        for (masque, g) in etat.portes.iter_mut().zip(&s.portes) {
            *masque = *masque & COMPTEE | lieu(g.z, epaisseur(g));
        }
        for (masque, o) in etat.obstacles.iter_mut().zip(&s.obstacles) {
            *masque = lieu(o.z, profondeur(o));
        }
    }

    /// Une prise, une relance ou un service déplacent l'origine de traversée
    /// sans toucher au contenu de la section.
    fn resituer(&mut self, apres: &Etat) {
        self.preparer_apercu(true);
        let (z, sens) = (apres.travel + f64::from(apres.ball_depth), en_avant(apres));
        let lieu = |face: f32, epaisseur: f32| {
            let fond = f64::from(face + epaisseur);
            situer(z, (f64::from(face) - R, fond + R), sens)
        };
        let decor = &mut self.decor;
        let Some(s) = decor.pack.section(decor.indice) else {
            return;
        };
        for (masque, g) in decor.ici.portes.iter_mut().zip(&s.portes) {
            *masque = *masque & COMPTEE | lieu(g.z, epaisseur(g));
        }
        for (masque, o) in decor.ici.obstacles.iter_mut().zip(&s.obstacles) {
            *masque = lieu(o.z, profondeur(o));
        }
    }

    pub(super) fn progresser(&mut self, avant: &Etat, apres: &Etat) {
        if !self.decor.ici.convient(self.section()) {
            self.reprendre_traversees();
        }
        if apres.ball_stuck != avant.ball_stuck || avant.service_differe && !apres.service_differe {
            self.resituer(apres);
        }
        let prochaine = self.decor.prochaine();
        let decor = &mut self.decor;
        let demi = decor.demi;
        let Some(section) = decor.pack.section(decor.indice) else {
            return;
        };
        let longueur = section.longueur;
        let ici = Lieu {
            section,
            decalage: 0.,
        };
        let suite = prochaine
            .and_then(|i| decor.pack.section(i))
            .map(|section| Lieu {
                section,
                decalage: longueur.into(),
            });
        let mut chocs = Chocs {
            simulation: &mut self.simulation,
            contacts: &mut self.contacts,
            porte_touchee: &mut self.porte_touchee,
            obstacle_touche: &mut self.obstacle_touche,
            stage: apres.stage,
            degagee: apres.ball_depth > RAYON,
        };
        let vol = |(de, za): ([f64; 2], f32), (vers, zb): ([f64; 2], f32)| Vol {
            de: de.into(),
            vers: vers.into(),
            z0: avant.travel + f64::from(za),
            z1: apres.travel + f64::from(zb),
            tick: avant.tick,
            demi,
        };
        let en_jeu = |e: &Etat| !e.ball_stuck && !e.service_differe;
        let v = vol(
            (avant.ball, avant.ball_depth),
            (apres.ball, apres.ball_depth),
        );
        if en_jeu(avant) && en_jeu(apres) && v.delta().abs() > IMMOBILE {
            // Au raccord, la section rencontrée la première passe d'abord.
            let suite = suite.filter(|_| v.deborde(longueur));
            let mut choquer = |loin: bool| match suite {
                Some(suite) if loin => chocs.traverser(suite, &mut decor.apercu, v),
                _ => !loin && chocs.traverser(ici, &mut decor.ici, v),
            };
            let recule = !v.avance();
            let _ = choquer(recule) || choquer(!recule);
        }
        if avant.extras.nombre == apres.extras.nombre {
            let billes = avant.extras.actives().iter().zip(apres.extras.actives());
            for (k, (a, b)) in (0..).zip(billes) {
                let v = vol((a.p, a.z), (b.p, b.z));
                if v.delta().abs() <= IMMOBILE {
                    continue;
                }
                let suite = suite.filter(|_| v.deborde(longueur));
                let mut choquer = |loin: bool| match suite {
                    Some(suite) if loin => chocs.traverser_extra(suite, &mut decor.apercu, v, k),
                    _ => !loin && chocs.traverser_extra(ici, &mut decor.ici, v, k),
                };
                let recule = !v.avance();
                let _ = choquer(recule) || choquer(!recule);
            }
        }
        // Après la dernière vie, la dernière image du jeu reste en place.
        if !self.perdu() && apres.travel >= f64::from(longueur) {
            self.avancer_section();
        }
    }

    fn avancer_section(&mut self) {
        let Some(prochaine) = self.decor.prochaine() else {
            self.simulation.victoire();
            self.victoire = true;
            return;
        };
        if self.ancre_ici(2) {
            self.charge_prise_archive = self.simulation.est_pris(0);
        }
        // L'ouverture du boss précédent n'arme pas le suivant.
        self.ouverture_boss_tick = 0;
        // Les contacts déjà résolus dans l'aperçu restent acquis, sauf
        // pour l'aperçu périmé de la démo 90, où la traversée fraîche
        // l'emporte au raccord.
        let raccord =
            self.decor.indice_apercu == self.indice_suivant() && !self.decor.apercu_perime;
        let passage = std::mem::take(&mut self.decor.apercu);
        // Le pas a déjà déplacé le vaisseau et les billes au-delà du
        // raccord : conserver cette fraction de pas dans le nouveau repère.
        let mut avance = 0.;
        if self.voyage_long() {
            avance = max_std(0., self.etat().travel - f64::from(self.section().longueur));
            if self.debut_virage() > 0. {
                self.simulation
                    .raccorder_vitesse_virage(self.decor.indice == 0);
            }
        }
        self.decor.indice = prochaine;
        if self.decor.infini {
            self.position_infini += 1;
            let numero = self.position_infini.min(1_000_000_000) as i32;
            self.simulation.suivante(numero, 0.);
            let mut futur = self.secteur_infini(self.position_infini + 1);
            if self.presentation90 && (self.position_infini + 1).is_multiple_of(2) {
                futur.theme.baie_spatiale = true;
            }
            if let Some(place) = self.decor.pack.section_mut(1 - prochaine) {
                *place = futur;
            }
        } else {
            self.simulation.suivante(prochaine as i32, avance);
        }
        self.oublier_impacts();
        self.pose_forcee = false;
        self.reprendre_traversees();
        if raccord && passage.convient(self.section()) {
            self.decor.ici = passage;
        }
    }
}
/// `UE_DOUBLE_SMALL_NUMBER`.
const IMMOBILE: f64 = 1e-8;
