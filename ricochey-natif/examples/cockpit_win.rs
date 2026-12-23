//! Accueil et tableau de bord Windows de C1, côté Rust de
//! `controles/cockpit-win-c1.cpp` : même tirage, mêmes appels et même flux
//! binaire. Lancer `controles/comparer-cockpit-win.sh`.
use ricochey::cloison;
use ricochey::infini::Plateforme;
use ricochey::modes::Mode;
use ricochey::partie::{Partie, essais};
use ricochey::reprise::Reprise;
use ricochey::route_voyage::Action;
use ricochey_natif::menu_win::accueil::{Accueil, CibleAccueil, ImagePont, Zone};
use ricochey_natif::menu_win::cockpit::{
    Affichage, AvisSauvegarde, Cockpit, EtatCockpit, LangueAide, aide_voyage, cockpit_etat,
    texte_sauvegarde, traduire,
};
use ricochey_natif::menu_win::consigne::{self, Phase};
use ricochey_natif::menu_win::faux::{Faux, Reglages};
use ricochey_natif::menu_win::gdi::{Gdi, Poignee, large};
use std::fs::File;
use std::io::BufWriter;
use std::path::Path;

const LANGUES: [LangueAide; 3] = [
    LangueAide::Francais,
    LangueAide::Anglais,
    LangueAide::Espagnol,
];
const AVIS: [AvisSauvegarde; 3] = [
    AvisSauvegarde::Aucun,
    AvisSauvegarde::EnCours,
    AvisSauvegarde::Echec,
];
const PHASES: [Phase; 10] = [
    Phase::Normale,
    Phase::Viser,
    Phase::Renvoyer,
    Phase::SasInitial,
    Phase::Avancer,
    Phase::Relancer,
    Phase::Duel,
    Phase::SasBossOuvre,
    Phase::MurBriques,
    Phase::Breche,
];
const CIBLES: [CibleAccueil; 7] = [
    CibleAccueil::Aucune,
    CibleAccueil::Voyage,
    CibleAccueil::Infini,
    CibleAccueil::Nouveau,
    CibleAccueil::Aide,
    CibleAccueil::Options,
    CibleAccueil::Demo,
];
const ACTIONS: [Action; 5] = [
    Action::Aucune,
    Action::ReprendreAncien,
    Action::CreerCapsules,
    Action::ReprendreCapsules,
    Action::RecommencerCapsules,
];
const NOMS: [&str; 7] = [
    "",
    "VERROU",
    "GARDIEN DU SEUIL",
    "Cœur d'Éole · épreuve n°3",
    "UN NOM DE RENCONTRE BIEN TROP LONG POUR SA COLONNE",
    "Ω",
    "A&B\tC",
];
#[rustfmt::skip]
const TAILLES: [(i32, i32); 19] = [
    (1100, 690), (1280, 720), (440, 956), (409, 606), (1920, 1080), (800, 600), (600, 800), (3840, 2160),
    (320, 240), (240, 320), (1000, 1000), (1, 1), (0, 0), (-5, 100), (100, -5), (0, 700), (700, 0), (30, 2000),
    (2000, 30),
];
const VERSIONS: [&str; 3] = [
    "",
    "0.1.9 (54)",
    "0.1.9 (54) · VOYAGE C1 · PROFIL TEMPORAIRE DE DÉVELOPPEMENT",
];
const LIBELLES: [Option<&str>; 5] = [
    None,
    None,
    Some("NOUVEAU"),
    Some("RECOMMENCER"),
    Some("REPRENDRE L'ANCIEN VOYAGE"),
];
#[rustfmt::skip]
const PHOTOS: [(f32, f32); 7] = [(1536., 1024.), (1024., 1536.), (1., 1.), (4000., 300.), (0., 5.), (5., 0.), (0., 0.)];
const FENETRES: [(f64, f64); 5] = [
    (1100., 690.),
    (1280., 720.),
    (440., 956.),
    (409., 606.),
    (1920., 1080.),
];

struct Banc {
    graine: u64,
    gdi: Faux,
}
impl Banc {
    // SplitMix64, identique dans le témoin C++.
    fn tirer(&mut self) -> u64 {
        self.graine = self.graine.wrapping_add(0x9e37_79b9_7f4a_7c15);
        let mut z = self.graine;
        z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb);
        z ^ (z >> 31)
    }
    fn entier(&mut self, n: i32) -> i32 {
        (self.tirer() % n as u64) as i32
    }
    fn sur(&mut self, n: i32) -> bool {
        self.entier(n) == 0
    }
    fn reel(&mut self, a: f32, b: f32) -> f32 {
        a + (b - a) * ((self.tirer() >> 40) as f32 / 16777216.)
    }
    fn parmi<T: Copy>(&mut self, valeurs: &[T]) -> T {
        valeurs[self.entier(valeurs.len() as i32) as usize]
    }

    fn e(&self, x: i32) {
        self.gdi.monde(|m| m.e(x));
    }
    fn b(&self, x: bool) {
        self.gdi.monde(|m| m.code(x.into()));
    }
    // Un NaN calculé n'a ni signe ni charge fixés : les deux côtés écrivent le même.
    fn f(&self, x: f32) {
        let bits = if x.is_nan() { 0x7fc0_0000 } else { x.to_bits() };
        self.e(bits as i32);
    }
    fn t(&self, texte: &str) {
        self.gdi.monde(|m| m.lettres(&large(texte)));
    }
    fn zone(&self, r: Zone) {
        [r.x, r.y, r.w, r.h].into_iter().for_each(|x| self.f(x));
    }
    /// Objets GDI vivants et sélection d'un contexte : rien ne doit fuir.
    fn bilan(&self, dc: Poignee) {
        self.e(self.gdi.vivants());
        if dc.nulle() {
            return;
        }
        let (s, pile) = self.gdi.selection(dc);
        [s.image, s.brosse, s.stylo, s.police, pile]
            .into_iter()
            .for_each(|x| self.e(x));
    }
    fn reglages(&self, f: impl FnOnce(&mut Reglages)) {
        self.gdi.monde(|m| f(&mut m.reglages));
    }
    fn metrique(&mut self) {
        let etroitesse = self.parmi(&[560, 560, 560, 560, 380, 700, 900, 1400, 2600, 60]);
        let interligne = self.parmi(&[133, 133, 133, 133, 100, 160, 170, 175, 210, 300]);
        let panne_mesure = self.parmi(&[0, 0, 0, 0, 0, 0, 1, 2, 5]);
        self.reglages(|r| {
            (r.etroitesse, r.interligne, r.panne_mesure) = (etroitesse, interligne, panne_mesure);
        });
    }

    // --- Consignes ---------------------------------------------------------
    fn consignes(&mut self) {
        for bits in 0..128 {
            for cibles in [-1, 0, 2, 5, 6, 7] {
                for volees in [-1, 0, 1] {
                    for requis in [0, 3, 6] {
                        let e = consigne::Etat {
                            bille_collee: bits & 1 != 0,
                            premier_sas: bits & 2 != 0,
                            sas_initial_ouvert: bits & 4 != 0,
                            boss: bits & 8 != 0,
                            sas_boss_passable: bits & 16 != 0,
                            cloison_briques: bits & 32 != 0,
                            breche: bits & 64 != 0,
                            cibles,
                            volees,
                            requis,
                        };
                        self.e(consigne::lire(e) as i32);
                    }
                }
            }
        }
        self.e(consigne::lire(consigne::Etat::default()) as i32);
        for phase in PHASES {
            for langue in LANGUES {
                for k in 0..4 {
                    self.t(aide_voyage(phase, langue, k & 1 != 0, k & 2 != 0));
                }
            }
        }
        for avis in AVIS {
            for langue in LANGUES {
                self.t(texte_sauvegarde(avis, langue));
            }
        }
        for langue in LANGUES {
            self.t(traduire(langue, "un", "one", "uno"));
        }
    }

    // --- Tableau de bord ---------------------------------------------------
    #[rustfmt::skip]
    fn etat(&self, e: &EtatCockpit) {
        for x in [e.section, e.chapitre, e.total, e.cibles, e.sceaux, e.nb_sceaux, e.cap, e.percee, e.vitesse,
            e.vies, e.score, e.combo, e.secondes_demo] {
            self.e(x);
        }
        for x in [e.portrait, e.voyage, e.ancre, e.sortie, e.charge, e.lancer, e.turbo, e.armure, e.confort,
            e.link, e.alerte, e.pause] {
            self.b(x);
        }
        self.t(&e.nom);
        self.e(e.langue as i32);
        self.e(e.phase as i32);
        self.b(e.passage_boss);
        self.b(e.alternateur);
        self.b(e.attente_service);
        self.e(e.sauvegarde as i32);
    }
    fn tracer(&self, c: &mut Cockpit<Faux>, e: &EtatCockpit) {
        let r = match c.tracer(e) {
            Ok(trace) => trace.into(),
            Err(x) => {
                let message = x.to_string();
                self.e(message.len() as i32);
                self.gdi.monde(|m| m.octets(message.as_bytes()));
                2
            }
        };
        self.e(r);
        self.e(c.largeur() as i32);
        self.e(c.hauteur() as i32);
        self.b(!c.octets().is_null());
        self.b(c.compteur_complet());
        self.b(c.aide_complete());
        self.t(c.aide_affichee());
    }
    fn etat_au_hasard(&mut self) -> EtatCockpit {
        let mut e = EtatCockpit {
            section: self.entier(200) - 1,
            chapitre: self.parmi(&[0, 0, 1, 2, 2, 3, 4, 4, 5, 6, -1, 7, 9]),
            total: self.parmi(&[160, 160, 2, 50, 1000000]),
            cibles: self.entier(8),
            sceaux: self.entier(7),
            nb_sceaux: self.parmi(&[0, 0, 0, 3, 6]),
            ..EtatCockpit::default()
        };
        if self.sur(5) {
            e.sceaux = e.nb_sceaux;
        }
        e.cap = self.entier(3) - 1;
        e.percee = self.parmi(&[0, 0, 1, 16, 31, 32, -3, 700]);
        e.vitesse = self.entier(300) * 10;
        e.vies = self.parmi(&[3, 3, 1, 0, -1, 9, 100]);
        e.score = if self.sur(6) {
            -self.entier(5000)
        } else {
            self.entier(2000000000)
        };
        e.combo = self.entier(60);
        e.secondes_demo = self.parmi(&[-1, -1, -1, 0, 17, 180]);
        e.portrait = self.sur(3);
        e.voyage = !self.sur(4);
        e.ancre = self.sur(2);
        e.sortie = self.sur(3);
        e.charge = self.sur(2);
        e.lancer = self.sur(3);
        e.turbo = self.sur(3);
        e.armure = self.sur(3);
        e.confort = self.sur(4);
        e.link = self.sur(4);
        e.alerte = self.sur(4);
        e.pause = self.sur(5);
        e.nom = self.parmi(&NOMS).to_owned();
        // Un nom coupé par un caractère nul : DrawTextW s'arrête là. Ce texte n'est
        // pas mesuré : le tableau de bord ne mesure que compteur, conseils et avis.
        if self.sur(40) {
            e.nom = "AB\0CD".to_owned();
        }
        e.langue = LANGUES[self.entier(3) as usize];
        e.phase = PHASES[self.entier(10) as usize];
        e.passage_boss = self.sur(3);
        e.alternateur = self.sur(3);
        e.attente_service = self.sur(6);
        e.sauvegarde = if self.sur(8) {
            AVIS[1 + self.entier(2) as usize]
        } else {
            AvisSauvegarde::Aucun
        };
        e
    }
    /// Chaque panneau central devant chaque métrique, dans les trois langues
    /// et les deux orientations : toutes les façons de rentrer ou non dans sa
    /// boîte.
    fn panneaux(&mut self) {
        let mut c = Cockpit::new(self.gdi.clone());
        for etroitesse in [60, 380, 560, 700, 900, 1400, 2600] {
            for interligne in [100, 133, 160, 170, 175, 210, 300] {
                for langue in LANGUES {
                    for k in 0..12 {
                        let mut e = EtatCockpit {
                            section: 106,
                            total: 160,
                            vies: 3,
                            voyage: true,
                            langue,
                            portrait: k & 1 != 0,
                            ..EtatCockpit::default()
                        };
                        match k / 2 {
                            0 => e.sauvegarde = AvisSauvegarde::EnCours,
                            1 => e.sauvegarde = AvisSauvegarde::Echec,
                            2 => e.vies = 0,
                            3 => (e.vies, e.voyage) = (0, false),
                            4 => e.pause = true,
                            _ => e.phase = Phase::Avancer,
                        }
                        self.reglages(|r| (r.etroitesse, r.interligne) = (etroitesse, interligne));
                        self.tracer(&mut c, &e);
                    }
                }
            }
        }
        self.reglages(|r| *r = Reglages::default());
    }
    fn etats(&mut self, n: i32) {
        self.panneaux();
        for _ in 0..40 * n {
            {
                let mut c = Cockpit::new(self.gdi.clone());
                let mut e = EtatCockpit::default();
                for i in 0..24 {
                    self.metrique();
                    let (contexte, image, pixels) = (self.sur(60), self.sur(50), self.sur(70));
                    self.reglages(|r| {
                        (r.panne_contexte, r.panne_image, r.image_sans_pixels) =
                            (contexte, image, pixels);
                    });
                    // Un seul champ change parfois : l'égalité doit le voir.
                    if i == 0 || !self.sur(5) {
                        e = self.etat_au_hasard();
                    } else {
                        match self.entier(6) {
                            0 => e.pause = !e.pause,
                            1 => e.nom += "!",
                            2 => e.sauvegarde = AVIS[(e.sauvegarde as usize + 1) % 3],
                            3 => e.attente_service = !e.attente_service,
                            4 => e.portrait = !e.portrait,
                            _ => {} // inchangé : rien n'est retracé
                        }
                    }
                    self.etat(&e);
                    self.tracer(&mut c, &e);
                    self.reglages(|r| {
                        (r.panne_contexte, r.panne_image, r.image_sans_pixels) =
                            (false, false, false);
                    });
                    if self.sur(4) {
                        self.tracer(&mut c, &e);
                    }
                    if self.sur(9) {
                        c.invalider();
                        self.tracer(&mut c, &e);
                    }
                    self.bilan(c.contexte());
                }
            }
            self.bilan(Poignee::NULLE);
        }
        self.reglages(|r| *r = Reglages::default());
    }

    // --- Parties réelles ---------------------------------------------------
    fn partie(&self, ferro: bool) -> Partie {
        Partie::new(ferro, Plateforme::Windows)
    }
    fn jouer(&self, p: &mut Partie, n: i32, presentation: bool) {
        for _ in 0..n {
            if p.etat().lives < 3 {
                p.etat_mut().lives = 5;
            }
            let mut c = if presentation {
                p.pilote_presentation()
            } else {
                p.pilote()
            };
            if !presentation {
                c.lancer = p.etat().ball_stuck;
            }
            p.pas(&c);
            if p.perdu() || p.victoire() {
                p.pas(&c);
                p.rejouer();
            }
        }
    }
    fn echantillon(&mut self, p: &Partie, c: &mut Cockpit<Faux>) {
        let vue = Affichage {
            nom: p.section().nom.to_string(),
            portrait: self.sur(3),
            confort: self.sur(4),
            turbo: self.sur(4),
            pause: self.sur(8),
            demo: self.sur(5),
            langue: LANGUES[self.entier(3) as usize],
        };
        let mut e = cockpit_etat(p, vue);
        self.etat(&e);
        if self.sur(12) {
            e.sauvegarde = AVIS[1 + self.entier(2) as usize];
        }
        self.tracer(c, &e);
    }
    fn bousculer(&mut self, p: &mut Partie) {
        match self.entier(9) {
            0 => self.jouer(p, 60, false),
            1 => {
                let longueur = p.section().longueur;
                p.etat_mut().travel = self.reel(0., longueur).into();
                p.resituer_bille();
            }
            2 => {
                let z = if cloison::est_prisme(p.section()) {
                    cloison::Z_PRISME
                } else {
                    cloison::Z
                };
                let bord = if self.sur(2) {
                    z - 2600.
                } else {
                    z + cloison::EPAISSEUR
                };
                let ecart = self.reel(-40., 40.);
                p.etat_mut().travel = if self.sur(4) {
                    f64::from(bord)
                } else {
                    f64::from(bord) + f64::from(ecart)
                };
                p.resituer_bille();
            }
            3 => {
                for i in 0..p.section().obstacles.len() {
                    if self.sur(3) {
                        p.casser(i, false);
                        p.vider_vies(i);
                    }
                }
            }
            4 => {
                let volees = self.entier(3);
                let e = p.etat_mut();
                e.ball_stuck = !e.ball_stuck;
                e.volleys = volees;
            }
            5 => {
                let percee = self.parmi(&[0., 0., 0.2, 0.22, 3.5, 6.99, 7., 9., -1.]);
                let vitesse = self.parmi(&[0., 9.99, 10., 655.5, 1234.5, 2999.99, -5.]);
                let (bouclier, service) = (self.sur(2), self.sur(2));
                let e = p.etat_mut();
                (e.pierce_time, e.speed) = (percee, vitesse);
                (e.shield, e.service_differe) = (bouclier, service);
            }
            6 => {
                let tick = p.etat().tick - i64::from(self.entier(120));
                p.dater_choc(tick);
            }
            7 => self.jouer(p, 200, false),
            _ => {
                let saut = self.entier(30000);
                let (vies, score, combo) =
                    (self.entier(4), self.entier(2000000) - 1000, self.entier(40));
                let e = p.etat_mut();
                e.tick += i64::from(saut);
                (e.lives, e.score, e.combo) = (vies, score, combo);
                p.resituer_bille();
            }
        }
    }
    fn fenetre(&mut self, p: &mut Partie) {
        let (largeur, hauteur) = FENETRES[self.entier(5) as usize];
        p.fenetre(largeur, hauteur);
    }
    fn parties(&mut self, n: i32) {
        let mut c = Cockpit::new(self.gdi.clone());
        let c = &mut c;
        self.echantillon(&self.partie(false), c);
        // Chaque section du Voyage.
        for i in 0..160 {
            let mut p = self.partie(false);
            self.fenetre(&mut p);
            let r = Reprise {
                section: i,
                polarite: self.entier(3) - 1,
                score: self.entier(1000000),
                vies: 1 + self.entier(5),
                tick: self.entier(100000).into(),
                bouclier: self.sur(2),
                bareme: 2,
            };
            self.b(p.reprendre_voyage(&r));
            self.echantillon(&p, c);
            for _ in 0..4 + 2 * n {
                self.bousculer(&mut p);
                self.echantillon(&p, c);
            }
        }
        // Les cloisons de briques : bords exacts de l'annonce, puis chaque
        // obstacle cassé seul, brique ou non.
        for i in 0..160 {
            let depart = |p: &mut Partie| {
                let r = Reprise {
                    section: i,
                    bareme: 2,
                    ..Reprise::default()
                };
                p.reprendre_voyage(&r) && cloison::presente(p.section())
            };
            let mut p = self.partie(false);
            if !depart(&mut p) {
                continue;
            }
            self.e(i);
            p.etat_mut().ball_stuck = false;
            let z = if cloison::est_prisme(p.section()) {
                cloison::Z_PRISME
            } else {
                cloison::Z
            };
            for bord in [z - 2600., z + cloison::EPAISSEUR] {
                for pas in [-2000i64, -1, 0, 1, 2000] {
                    // Le réel voisin, puis de quoi s'éloigner franchement.
                    let voisin = f64::from(bord).to_bits().wrapping_add(pas as u64);
                    p.etat_mut().travel = f64::from_bits(voisin);
                    self.echantillon(&p, c);
                    p.etat_mut().travel = f64::from(bord) + pas as f64;
                    self.echantillon(&p, c);
                }
            }
            for o in 0..p.section().obstacles.len() {
                let mut q = self.partie(false);
                self.b(depart(&mut q));
                q.etat_mut().ball_stuck = false;
                q.etat_mut().travel = f64::from(z) - 1000.;
                q.casser(o, false);
                q.vider_vies(o);
                self.echantillon(&q, c);
            }
        }
        // Les trois rencontres : modules cassés un à un, puis le sas qui s'ouvre.
        for k in 0..3 * n {
            let mut p = self.partie(true);
            self.fenetre(&mut p);
            let r = Reprise {
                section: 53 * (k % 3) + 52,
                bareme: 2,
                ..Reprise::default()
            };
            self.b(p.reprendre_voyage(&r));
            // Les trois premières fois tout est cassé : le sas s'ouvre à coup sûr.
            let garde = if k < 3 { 99 } else { self.entier(8) as usize };
            for i in (0..p.section().obstacles.len()).filter(|i| *i != garde) {
                p.vider_vies(i);
                p.casser(i, false);
                if self.sur(2) {
                    self.echantillon(&p, c);
                }
            }
            // L'ouverture dure 90 pas : chacun est relevé, pour voir l'instant
            // exact où la bille peut passer.
            for _ in 0..130 {
                self.jouer(&mut p, 1, false);
                self.echantillon(&p, c);
            }
            for _ in 0..60 {
                self.jouer(&mut p, 12, false);
                self.echantillon(&p, c);
            }
        }
        // Le premier sas : six cibles, puis l'ouverture.
        for k in 0..2 * n {
            let mut p = self.partie(true);
            self.fenetre(&mut p);
            let pret = if k % 2 != 0 {
                let polarite = self.entier(3) - 1;
                p.demarrer_voyage(0, polarite)
            } else {
                p.demarrer_arcade()
            };
            self.b(pret);
            self.echantillon(&p, c);
            for i in 0..6 {
                p.casser(i, false);
                p.vider_vies(i);
                if self.sur(2) {
                    let volees = self.entier(2);
                    let e = p.etat_mut();
                    (e.ball_stuck, e.volleys) = (false, volees);
                }
                self.echantillon(&p, c);
            }
            for _ in 0..8 {
                self.jouer(&mut p, 30, false);
                self.echantillon(&p, c);
            }
        }
        // L'essaim : la charge prise ou manquée.
        for k in 0..2 * n {
            let mut p = self.partie(false);
            self.fenetre(&mut p);
            let polarite = self.entier(3) - 1;
            self.b(p.demarrer_voyage(2, polarite));
            for t in 0..30 {
                self.jouer(&mut p, 120, false);
                if k % 2 != 0 && t == 2 {
                    p.etat_mut().travel = self.reel(2000., 9000.).into();
                    p.resituer_bille();
                }
                self.echantillon(&p, c);
            }
        }
        for _ in 0..2 * n {
            let mut p = self.partie(false);
            self.fenetre(&mut p);
            let graine = self.tirer();
            let premiere = self.entier(200);
            let difficulte = self.entier(4);
            self.b(p.demarrer_infini(graine, premiere, difficulte));
            for _ in 0..8 {
                self.echantillon(&p, c);
                self.bousculer(&mut p);
            }
        }
        for _ in 0..2 * n {
            let mut p = self.partie(false);
            self.fenetre(&mut p);
            let difficulte = self.entier(3);
            let rapide = self.sur(2);
            self.b(p.demarrer_presentation(difficulte, rapide));
            for _ in 0..8 {
                self.echantillon(&p, c);
                self.jouer(&mut p, 400, true);
            }
        }
        for mode in [
            Mode::EPISODE_1,
            Mode::EPISODE_2,
            Mode::EPISODE_3,
            Mode::DEFI,
            Mode::INFINI,
        ] {
            let mut p = self.partie(false);
            self.fenetre(&mut p);
            let section = self.entier(50);
            let difficulte = self.entier(3);
            self.b(p.demarrer(mode, section, difficulte));
            for _ in 0..4 {
                self.echantillon(&p, c);
                self.bousculer(&mut p);
            }
        }
        self.bilan(c.contexte());
    }
    /// Conversions hors du domaine défini par C++ : le témoin n'a pour règle
    /// que celle du processeur de ce Mac. À part, pour que cela se voie.
    fn indefinis(&mut self) {
        let mut c = Cockpit::new(self.gdi.clone());
        let mut p = self.partie(false);
        self.b(p.demarrer_voyage(2, 0));
        for x in [f32::NAN, f32::INFINITY, f32::NEG_INFINITY, 1e30, -1e30, 3e9] {
            p.etat_mut().pierce_time = x;
            self.echantillon(&p, &mut c);
            p.etat_mut().pierce_time = 0.;
            p.etat_mut().speed = x;
            self.echantillon(&p, &mut c);
            p.etat_mut().speed = 100.;
        }
    }

    // --- Accueil -----------------------------------------------------------
    fn accueil(&mut self, dc: Poignee, image: Option<Poignee>, k: usize) {
        let (w, h) = if k < TAILLES.len() || self.sur(3) {
            if k < TAILLES.len() {
                TAILLES[k]
            } else {
                self.parmi(&TAILLES)
            }
        } else {
            let w = 200 + self.entier(2400);
            (w, 200 + self.entier(1600))
        };
        let (reprise, infini_choisi, avertissement) = (self.sur(2), self.sur(2), self.sur(3));
        let focus = CIBLES[self.entier(7) as usize];
        let langue = self.entier(5) - 1;
        let version = self.parmi(&VERSIONS).to_owned();
        let route = if self.sur(3) {
            None
        } else {
            Some(ACTIONS[self.entier(5) as usize])
        };
        let secondaire = self.sur(2);
        let libelle_secondaire = self.parmi(&LIBELLES);
        let a = Accueil {
            w,
            h,
            reprise,
            infini_choisi,
            avertissement,
            focus,
            langue,
            version,
            route,
            secondaire,
            libelle_secondaire,
        };
        self.b(a.vertical());
        self.b(a.deux_routes());
        [a.sx(), a.sy(), a.marge(), a.coin()]
            .into_iter()
            .for_each(|x| self.f(x));
        self.zone(a.panneau());
        self.zone(a.photo());
        for infini in [false, true] {
            self.zone(a.carte(infini));
            self.zone(a.action(infini));
        }
        [a.nouveau(), a.demo(), a.aide(), a.options()]
            .into_iter()
            .for_each(|z| self.zone(z));
        for (largeur, hauteur) in PHOTOS {
            self.zone(a.recadrage(largeur, hauteur));
        }
        self.t(a.tr("un", "one", "uno"));
        // La grille des zones, puis les bords exacts de chacune.
        for j in 0..=24 {
            for i in 0..=24 {
                self.e(a.cible(-8 + i * (w + 16) / 24, -8 + j * (h + 16) / 24) as i32);
            }
        }
        let zones = [
            a.carte(false),
            a.carte(true),
            a.nouveau(),
            a.demo(),
            a.aide(),
            a.options(),
            a.action(false),
        ];
        for z in zones {
            for fx in [z.x, z.x + z.w] {
                for fy in [z.y, z.y + z.h] {
                    for dx in -1..=1 {
                        for dy in -1..=1 {
                            let (x, y) = ((fx * a.sx()) as i32 + dx, (fy * a.sy()) as i32 + dy);
                            self.e(a.cible(x, y) as i32);
                        }
                    }
                }
            }
        }
        for _ in 0..12 {
            let x = self.entier(3000) - 300;
            let y = self.entier(2400) - 300;
            self.e(a.cible(x, y) as i32);
        }
        self.metrique();
        let panne = self.sur(12);
        self.reglages(|r| r.panne_graphique = panne);
        let sas = if self.sur(4) {
            self.entier(100000) - 500
        } else {
            1 + self.entier(160)
        };
        a.dessiner(&mut self.gdi, dc, sas, image);
        self.reglages(|r| r.panne_graphique = false);
        self.bilan(dc);
    }
    fn accueils(&mut self, n: usize) {
        let dc = self.gdi.create_compatible_dc(Poignee::NULLE);
        for k in 0..150 * n {
            self.accueil(dc, None, k);
        }
        // La photo du pont : ouvertures réussies ou non, puis les mêmes écrans.
        const CAS: [(i32, i32, u32, u32); 9] = [
            (1, 0, 1536, 1024),
            (0, 3, 1536, 1024),
            (0, 0, 0, 1024),
            (0, 0, 1536, 0),
            (0, 0, 1536, 1024),
            (0, 0, 1024, 1536),
            (0, 7, 9, 9),
            (0, 0, 1, 1),
            (0, 0, 4000, 300),
        ];
        {
            let mut pont = ImagePont::new(self.gdi.clone());
            for (session, photo, largeur, hauteur) in CAS {
                self.reglages(|r| {
                    (r.statut_session, r.statut_photo) = (session, photo);
                    (r.largeur_photo, r.hauteur_photo) = (largeur, hauteur);
                });
                pont.ouvrir(Path::new("Ressources/pont.png"));
                self.b(pont.image().is_some());
                self.bilan(Poignee::NULLE);
                for _ in 0..12 * n {
                    self.accueil(dc, pont.image(), 1000);
                }
            }
        }
        self.bilan(Poignee::NULLE);
        {
            let jamais_ouvert = ImagePont::new(self.gdi.clone());
            self.b(jamais_ouvert.image().is_some());
        }
        {
            let mut refuse = ImagePont::new(self.gdi.clone());
            self.reglages(|r| r.statut_session = 2);
            refuse.ouvrir(Path::new("absent.png"));
            self.reglages(|r| (r.statut_session, r.statut_photo) = (0, 2));
            refuse.ouvrir(Path::new("absent.png"));
            self.b(refuse.image().is_some());
        }
        self.reglages(|r| *r = Reglages::default());
        self.gdi.delete_dc(dc);
        self.bilan(Poignee::NULLE);
    }
    // --- Valeurs limites ---------------------------------------------------
    // Bornes des entiers, réels voisins des seuils, fenêtres démesurées ou
    // sans surface, textes vides, très longs ou coupés par un zéro.
    fn etat_demo(&self, p: &Partie, c: &mut Cockpit<Faux>, demo: bool, langue: usize) {
        let vue = Affichage {
            nom: p.section().nom.to_string(),
            demo,
            langue: LANGUES[langue],
            ..Affichage::default()
        };
        let e = cockpit_etat(p, vue);
        self.etat(&e);
        self.tracer(c, &e);
    }
    fn accueil_limite(
        &mut self,
        dc: Poignee,
        image: Option<Poignee>,
        (w, h): (i32, i32),
        forme: usize,
    ) {
        const LIBELLES: [Option<&str>; 3] = [None, Some(""), Some("X")];
        let versions = [String::new(), "1\u{0}2".to_owned(), "9".repeat(2500)];
        const LANGUES: [i32; 7] = [i32::MIN, -1, 0, 1, 2, 3, i32::MAX];
        const TOUS_SAS: [i32; 5] = [i32::MIN, -1, 0, 160, i32::MAX];
        let a = Accueil {
            w,
            h,
            reprise: forme & 1 != 0,
            infini_choisi: forme & 2 != 0,
            avertissement: forme & 4 != 0,
            focus: CIBLES[forme % 7],
            langue: LANGUES[forme % 7],
            version: versions[forme % 3].clone(),
            route: (!forme.is_multiple_of(4)).then(|| ACTIONS[forme % 5]),
            secondaire: forme & 8 != 0,
            libelle_secondaire: LIBELLES[forme % 3],
        };
        self.b(a.vertical());
        self.b(a.deux_routes());
        self.f(a.sx());
        self.f(a.sy());
        const POINTS: [i32; 6] = [i32::MIN, -1, 0, 1, 1000, i32::MAX];
        for x in POINTS {
            for y in POINTS {
                self.e(a.cible(x, y) as i32);
            }
        }
        for (largeur, hauteur) in [
            (1., 65535.),
            (65535., 1.),
            (4294967296., 2147483648.),
            (1e-30, 1e30),
        ] {
            self.zone(a.recadrage(largeur, hauteur));
        }
        let etroitesse = if forme.is_multiple_of(2) { 560 } else { 2600 };
        self.reglages(|r| r.etroitesse = etroitesse);
        a.dessiner(&mut self.gdi, dc, TOUS_SAS[forme % 5], image);
        self.reglages(|r| r.etroitesse = 560);
        self.bilan(dc);
    }
    fn limites(&mut self) {
        const MIN: i32 = i32::MIN;
        const MAX: i32 = i32::MAX;
        // Tableau de bord : chaque entier à ses bornes, seul puis tous ensemble.
        {
            let mut c = Cockpit::new(self.gdi.clone());
            for champ in 0..=12usize {
                for b in [MIN, MIN + 1, -1, 0, 1, 5, 6, 7, MAX - 1, MAX] {
                    for forme in 0..8 {
                        let mut e = EtatCockpit {
                            section: 1,
                            total: 160,
                            vies: 3,
                            voyage: forme & 1 != 0,
                            portrait: forme & 2 != 0,
                            ancre: forme & 4 != 0,
                            langue: LANGUES[champ % 3],
                            ..EtatCockpit::default()
                        };
                        let champs = [
                            &mut e.section,
                            &mut e.chapitre,
                            &mut e.total,
                            &mut e.cibles,
                            &mut e.sceaux,
                            &mut e.nb_sceaux,
                            &mut e.cap,
                            &mut e.vitesse,
                            &mut e.vies,
                            &mut e.score,
                            &mut e.combo,
                            &mut e.secondes_demo,
                        ];
                        for (i, x) in champs.into_iter().enumerate() {
                            if champ == 12 || champ == i {
                                *x = b;
                            }
                        }
                        self.tracer(&mut c, &e);
                    }
                }
            }
            // La jauge de percée, tant que 224 × percée tient dans un entier.
            for percee in [-9586980, -33, -32, -1, 0, 1, 32, 33, 64, 1 << 20, 9586980] {
                for portrait in [false, true] {
                    let e = EtatCockpit {
                        section: 70,
                        total: 160,
                        vies: 3,
                        voyage: true,
                        ancre: true,
                        chapitre: 2,
                        percee,
                        portrait,
                        ..EtatCockpit::default()
                    };
                    self.tracer(&mut c, &e);
                }
            }
            // Noms de rencontre : très long, fait de zéros, commençant par un zéro.
            let noms = [
                "W".repeat(3000),
                "\u{0}".repeat(4),
                "\u{0}ABC".to_owned(),
                "\u{ffff}\u{d7ff}".to_owned(),
                "A\u{0}".to_owned(),
            ];
            for nom in noms {
                for forme in 0..4 {
                    let e = EtatCockpit {
                        section: 53,
                        total: 160,
                        vies: 3,
                        voyage: true,
                        nb_sceaux: 6,
                        sceaux: forme,
                        portrait: forme & 1 != 0,
                        passage_boss: forme & 2 != 0,
                        nom: nom.clone(),
                        ..EtatCockpit::default()
                    };
                    self.etat(&e);
                    self.tracer(&mut c, &e);
                }
            }
            self.bilan(c.contexte());
        }
        // Ce que la partie donne à lire, autour des seuils.
        {
            let mut c = Cockpit::new(self.gdi.clone());
            let c = &mut c;
            let mut p = self.partie(false);
            self.b(p.demarrer_voyage(2, 0));
            #[allow(clippy::excessive_precision)]
            let percees = [
                -0.,
                1e-45,
                0.21874999,
                0.21875,
                0.2187501,
                3.4999998,
                6.9999995,
                7.,
                7.0000005,
                f32::MAX,
                f32::MIN,
            ];
            for x in percees {
                p.etat_mut().pierce_time = x;
                self.etat_demo(&p, c, false, 0);
            }
            p.etat_mut().pierce_time = 0.;
            for x in [
                -0.,
                1e-45,
                9.999999,
                10.,
                19.999998,
                20.,
                2.14748e9,
                f32::MIN,
            ] {
                p.etat_mut().speed = x;
                self.etat_demo(&p, c, false, 1);
            }
            p.etat_mut().speed = 100.;
            // Secondes de démo : pas négatifs, seuils, puis un quotient au-delà de 32 bits.
            let depart = p.etat().tick;
            for t in [
                -1099511627776i64,
                -840,
                -1,
                0,
                119,
                120,
                21599,
                21600,
                21719,
                21720,
                515396081760,
            ] {
                p.etat_mut().tick = t;
                self.etat_demo(&p, c, true, 2);
                self.etat_demo(&p, c, false, 2);
            }
            p.etat_mut().tick = depart;
            for x in [MIN, -1, 0, 1, MAX] {
                let e = p.etat_mut();
                (e.lives, e.score, e.combo, e.volleys) = (x, x, x, x);
                self.etat_demo(&p, c, false, 0);
            }
            p.etat_mut().lives = 3;
            for x in [MIN, -2, -1, 0, 159, 160, MAX - 1] {
                p.etat_mut().stage = x;
                self.etat_demo(&p, c, false, 0);
            }
        }
        // Devant chaque cloison de briques : avancées qui ne sont pas des
        // nombres ordinaires.
        for i in 0..160 {
            let mut p = self.partie(false);
            let r = Reprise {
                section: i,
                bareme: 2,
                ..Reprise::default()
            };
            if !p.reprendre_voyage(&r) || !cloison::presente(p.section()) {
                continue;
            }
            self.e(i);
            let mut c = Cockpit::new(self.gdi.clone());
            p.etat_mut().ball_stuck = false;
            #[allow(clippy::excessive_precision)]
            let avancees = [
                f64::NAN,
                f64::INFINITY,
                f64::NEG_INFINITY,
                f64::MAX,
                f64::MIN,
                5e-324,
                -0.,
                3099.9999999999995,
                3100.,
                3203.,
                3302.9999999999995,
            ];
            for x in avancees {
                p.etat_mut().travel = x;
                self.etat_demo(&p, &mut c, false, 0);
            }
        }
        // Accueil : fenêtres démesurées, d'un point, sans surface, aux bornes.
        {
            let dc = self.gdi.create_compatible_dc(Poignee::NULLE);
            #[rustfmt::skip]
            const TAILLES: [(i32, i32); 17] = [
                (30000, 20000), (20000, 30000), (1, 100000), (100000, 1), (2, 3), (3, 2), (1, 2), (441, 440), (440, 441),
                (1280, 1281), (1281, 1280), (65536, 65536), (MIN, MIN), (MAX, MIN), (MIN, MAX), (0, MAX), (MAX, 0),
            ];
            let mut forme = 0;
            for t in TAILLES {
                for _ in 0..7 {
                    self.accueil_limite(dc, None, t, forme);
                    forme += 1;
                }
            }
            let mut pont = ImagePont::new(self.gdi.clone());
            for (largeur, hauteur) in [
                (0xffff_ffffu32, 0x8000_0000u32),
                (1, 0xffff_ffff),
                (0x8000_0000, 1),
            ] {
                self.reglages(|r| (r.largeur_photo, r.hauteur_photo) = (largeur, hauteur));
                pont.ouvrir(Path::new("pont.png"));
                self.b(pont.image().is_some());
                for t in TAILLES {
                    self.accueil_limite(dc, pont.image(), t, forme);
                    forme += 1;
                }
            }
            self.reglages(|r| *r = Reglages::default());
            self.gdi.delete_dc(dc);
            // Comme le témoin : la photo et la session partent après le contexte.
            drop(pont);
        }
        self.bilan(Poignee::NULLE);
    }
}

fn main() {
    let arguments: Vec<String> = std::env::args().collect();
    let [_, flux, graine, taille, scenarios @ ..] = &arguments[..] else {
        panic!("usage : cockpit_win FLUX GRAINE TAILLE SCÉNARIO…");
    };
    // Même origine des graines d'Infini que le tirage fixe du témoin.
    assert!(essais::fixer_graines(0x0123_4567_89ab_cdef));
    let sortie = BufWriter::new(File::create(flux).expect("ouverture du flux"));
    let mut banc = Banc {
        graine: graine.parse().expect("graine"),
        gdi: Faux::new(Box::new(sortie)),
    };
    let n: i32 = taille.parse().expect("taille");
    for nom in scenarios {
        match nom.as_str() {
            "consignes" => banc.consignes(),
            "etats" => banc.etats(n),
            "parties" => banc.parties(n),
            "indefinis" => banc.indefinis(),
            "accueils" => banc.accueils(n as usize),
            "limites" => banc.limites(),
            _ => panic!("scénario inconnu : {nom}"),
        }
    }
    banc.gdi.vider();
}
