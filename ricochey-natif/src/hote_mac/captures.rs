//! Contrôles de `--essai` : campagne du Voyage, clavier, manette, départs du
//! titre et leurs captures PNG (parties `RICOCHEY_QA` de `Mac.mm`).
//!
//! Seuls les contrôles utiles aux comparaisons sont repris. Les poses figées
//! de l'original se comparent par `controles/comparer-rendu-mac.sh`.
use super::etats::Application;
use super::systeme::Systeme;
use super::{Arret, Resultat};
use crate::menu_mac::{Action, Ecran, Etat, Horloge, Menu, Vol};
use crate::rendu_mac::{Capture, Options, Phase};
use ricochey::depot_mac::Profil;
use ricochey::effets::Effets;
use ricochey::manette::Stick;
use ricochey::modes::Mode;
use ricochey::partie::{Partie, SECONDES_PRESENTATION};
use ricochey::reprise::Point;
use ricochey::route_voyage::{Action as Choix, EtatV3};
use ricochey::scene::Scene;
use ricochey::simulation::{Commandes, genre};
use std::cell::{Cell, RefCell};
use std::path::{Path, PathBuf};

use super::entrees::{EntreePad, Touche};

/// Image à garder.
pub(super) enum Photo {
    Aucune,
    Fichier(&'static str),
}

pub struct Essai {
    pub rendu: Options,
    pub hors_ecran: bool,
    /// Voyage entier en profil neuf : défaite, reprise, courbe puis sas 3.
    pub campagne: bool,
    clavier: bool,
    croisiere: bool,
    /// Manette simulée ; vrai pour la fenêtre compacte.
    pub(super) manette: Option<bool>,
    /// Départ demandé au titre : « demo », « infini » ou « voyage ».
    choix: Option<String>,
    demo_complete: bool,
    long: bool,
    /// Contrôle des effets ; vrai en Confort.
    effets: Option<bool>,
    dossier: Option<PathBuf>,
    profil: Option<String>,
    /// Phases musicales relues, dans l'ordre des images.
    phases: Option<RefCell<std::vec::IntoIter<(u32, Phase)>>>,
    limite: u32,

    impacts: Cell<u32>,
    etincelles: Cell<u32>,
    objets: Cell<usize>,
    captures: Cell<u32>,
    impact_vu: Cell<bool>,
    /// Point écrit au premier sas, à retrouver après la défaite.
    garde: Cell<Option<Point>>,
    courbe_reprise: Cell<bool>,
    photos_courbe: Cell<usize>,
}

/// Réel écrit par `%a` ou en décimal, comme le relit `scanf`.
fn reel(texte: &str) -> Option<f32> {
    let Some(hexa) = texte.strip_prefix("0x") else {
        return texte.parse().ok();
    };
    let (mantisse, exposant) = hexa.split_once('p')?;
    let (entier, fraction) = mantisse.split_once('.').unwrap_or((mantisse, ""));
    let mut valeur = u64::from_str_radix(entier, 16).ok()? as f64;
    for (i, c) in fraction.chars().enumerate() {
        valeur += f64::from(c.to_digit(16)?) * 16f64.powi(-(i as i32) - 1);
    }
    Some((valeur * 2f64.powi(exposant.parse().ok()?)) as f32)
}
fn lire_phases(texte: &str) -> Option<Vec<(u32, Phase)>> {
    let ligne = |l: &str| {
        let mots: Vec<_> = l.split_whitespace().collect();
        let [image, temps, mesure, basses, audible] = mots[..] else {
            return None;
        };
        let phase = Phase {
            temps: reel(temps)?,
            mesure: reel(mesure)?,
            basses: reel(basses)?,
            audible: audible.parse::<u32>().ok()? != 0,
        };
        Some((image.parse().ok()?, phase))
    };
    texte.lines().map(ligne).collect()
}
/// Le profil d'un essai ne peut pas être celui du joueur : dossier neuf
/// `/tmp/ricochey-profil-ui.*`, sans lien symbolique.
fn verifier_profil(chemin: &str) -> Resultat<()> {
    let fichier = Path::new(chemin);
    let isole = || {
        let tmp = std::fs::canonicalize("/tmp").ok()?;
        let dossier = std::fs::canonicalize(fichier.parent()?).ok()?;
        let nom = dossier.file_name()?.to_str()?;
        Some(
            dossier.parent()? == tmp
                && nom.starts_with("ricochey-profil-ui.")
                && !fichier.is_symlink(),
        )
    };
    exiger(
        isole() == Some(true),
        "Le profil QA doit vivre dans un dossier temporaire d’essai",
    )
}
fn exiger(ok: bool, raison: &str) -> Resultat<()> {
    if ok { Ok(()) } else { Err(raison.into()) }
}

impl Essai {
    /// Graine du Voyage de la campagne.
    pub(super) const GRAINE: u64 = 0x5ba9_df30_0001;

    /// Contrôle demandé par l'environnement.
    pub fn lire(variable: impl Fn(&str) -> Option<String>) -> Resultat<Self> {
        let v = |nom: &str| variable(&format!("RICOCHEY_QA_{nom}"));
        let oui = |nom: &str| v(nom).as_deref() == Some("oui");
        let hors_ecran = v("HORS_ECRAN").is_some();
        let campagne = v("CAMPAGNE").is_some();
        let profil = v("PROFIL");
        let dossier = variable("RICOCHEY_CAPTURES").map(PathBuf::from);
        if campagne {
            exiger(
                hors_ecran && profil.is_some() && dossier.is_some() && v("MESURE").is_none(),
                "Voyage QA hors écran isolé uniquement",
            )?;
        }
        if let Some(p) = &profil {
            exiger(campagne, "Profil d’essai : campagne uniquement")?;
            verifier_profil(p)?;
        }
        let phases = match variable("FERRO_PHASES") {
            Some(chemin) => {
                let texte = std::fs::read_to_string(&chemin).ok();
                let lues = texte.and_then(|t| lire_phases(&t));
                let lues = lues.ok_or_else(|| format!("Phases musicales illisibles : {chemin}"))?;
                Some(RefCell::new(lues.into_iter()))
            }
            None => None,
        };
        Ok(Self {
            rendu: Options::essai(&variable),
            hors_ecran,
            campagne,
            clavier: oui("CLAVIER"),
            croisiere: oui("CLAVIER") && oui("VERIF_CROISIERE"),
            manette: match v("MANETTE").as_deref() {
                Some("compact") => Some(true),
                Some("paysage") => Some(false),
                _ => None,
            },
            choix: v("CHOIX_VOL"),
            demo_complete: oui("DEMO_COMPLETE"),
            long: oui("VOYAGE_LONG"),
            effets: v("FX").map(|x| x == "confort"),
            dossier,
            profil,
            phases,
            limite: if campagne { 2000 } else { 240 },
            impacts: Cell::new(0),
            etincelles: Cell::new(0),
            objets: Cell::new(0),
            captures: Cell::new(0),
            impact_vu: Cell::new(false),
            garde: Cell::new(None),
            courbe_reprise: Cell::new(false),
            photos_courbe: Cell::new(0),
        })
    }
    pub fn profil(&self) -> Option<&str> {
        self.profil.as_deref()
    }
    /// Vérification de démarrage : quatre images du titre, sans profil ni
    /// audio, jamais conclue par un essai.
    pub fn verification() -> Self {
        Self {
            rendu: crate::rendu_mac::Options::default(),
            hors_ecran: true,
            campagne: false,
            clavier: false,
            croisiere: false,
            manette: None,
            choix: None,
            demo_complete: false,
            long: false,
            effets: None,
            dossier: None,
            profil: None,
            phases: None,
            limite: u32::MAX,
            impacts: Cell::new(0),
            etincelles: Cell::new(0),
            objets: Cell::new(0),
            captures: Cell::new(0),
            impact_vu: Cell::new(false),
            garde: Cell::new(None),
            courbe_reprise: Cell::new(false),
            photos_courbe: Cell::new(0),
        }
    }
    /// Images dessinées au plus sans fenêtre.
    pub fn images_hors_ecran(&self) -> u32 {
        if self.campagne {
            2001
        } else if self.demo_complete {
            3000
        } else {
            64
        }
    }
    pub(super) fn taille(&self) -> Option<(f64, f64)> {
        self.campagne.then_some((640., 414.))
    }
    pub(super) fn voyage_long(&self) -> bool {
        self.long || self.vol("voyage")
    }
    fn vol(&self, nom: &str) -> bool {
        self.choix.as_deref() == Some(nom)
    }
    pub(super) fn preparer(&self, menu: &RefCell<Menu>, etat: &Cell<Etat>) {
        if self.phases.is_some() {
            menu.borrow_mut().temps = Horloge::Fixe(10.05);
        }
        if let Some(confort) = self.effets {
            let mut e = etat.get();
            e.confort = confort;
            etat.set(e);
        }
    }
    /// Temps de jeu d'une image : fixe, sauf pour une présentation.
    pub(super) fn temps(&self, presentation: bool, dt: f64) -> f64 {
        if self.campagne || (self.hors_ecran && self.vol("demo") && self.demo_complete) {
            8. / 120.
        } else if presentation {
            dt
        } else {
            1. / 60.
        }
    }
    /// Phase musicale rejouée pour cette image.
    pub(super) fn phase(&self, image: u32) -> Resultat<Option<Phase>> {
        let Some(phases) = &self.phases else {
            return Ok(None);
        };
        match phases.borrow_mut().next() {
            Some((numero, phase)) if numero == image => Ok(Some(phase)),
            _ => Err(format!("Phase musicale absente à l’image {image}").into()),
        }
    }
    pub(super) fn compter(&self, p: &Partie, effets: &Effets) {
        self.etincelles
            .set(self.etincelles.get().max(effets.nombre()));
        for e in p.evenements() {
            match e.genre {
                genre::BONUS if self.hors_ecran => {
                    let e = p.etat();
                    println!("COLLECTE section={} tick={}", e.stage + 1, e.tick);
                }
                genre::PORTE | genre::OBSTACLE | genre::BUMPER => {
                    self.impacts.update(|n| n + 1);
                }
                _ => {}
            }
        }
    }
    pub(super) fn enregistrer(&self, photo: Photo, c: &mut Capture) {
        if let (Photo::Fichier(nom), Some(d)) = (photo, &self.dossier)
            && c.ecrire_png(&d.join(nom))
        {
            self.captures.update(|n| n + 1);
        }
    }
}

/// Étapes d'un contrôle : la première qui échoue arrête le programme.
struct Etapes {
    controle: &'static str,
    image: u32,
    code: i32,
}
impl Etapes {
    fn exiger(&self, ok: bool, nom: &str) -> Resultat<()> {
        if ok {
            return Ok(());
        }
        eprintln!("{} {} : {nom}", self.controle, self.image);
        Err(Arret::Code(self.code))
    }
}

impl<S: Systeme> Application<S> {
    fn vise(&self, a: Action) -> bool {
        self.focus().action == a
    }
    /// Entrées simulées avant la simulation de l'image.
    pub(super) fn jouer_essai(&self, essai: &Essai) -> Resultat<()> {
        let image = self.images.get();
        if image == 1 && essai.vol("infini") {
            self.changer(|e| e.orienter_vol(Etat::direction_vol(0.9, 0.)));
        }
        if let Some(compacte) = essai.manette {
            return self.jouer_manette(image, compacte);
        }
        if essai.clavier {
            return self.jouer_clavier(image, essai.croisiere);
        }
        if image == 12 {
            self.partir(essai)?;
        }
        Ok(())
    }
    fn partir(&self, essai: &Essai) -> Resultat<()> {
        if essai.campagne {
            exiger(
                self.etat().ecran == Ecran::Titre
                    && self.etat().porte_voyage().principale == Choix::CreerCapsules,
                "Titre de campagne ou profil neuf absent",
            )?;
            self.changer(|e| e.vol = Vol::Voyage);
            self.agir(self.etat().confirmer_vol());
            let p = self.partie.borrow();
            return exiger(
                self.etat().ecran == Ecran::Jeu
                    && p.point_voyage_loot().is_some()
                    && p.etat().stage == 0,
                "Voyage V3 non lancé",
            );
        }
        if essai.vol("demo") {
            self.faire(Action::Demonstration);
            if !self.presentation() || !self.etat().demo || self.partie_profil.get() {
                return Err(Arret::Code(31));
            }
            println!("DÉPART TITRE : circuit de démonstration ; {SECONDES_PRESENTATION} s.");
            return Ok(());
        }
        if essai.choix.is_some() {
            let infini = essai.vol("infini");
            self.agir(self.etat().confirmer_vol());
            let p = self.partie.borrow();
            let sections = p.nombre_sections();
            let bon = self.etat().ecran == Ecran::Jeu
                && if infini {
                    p.mode() == Mode::INFINI
                } else {
                    p.arcade() && sections == 160
                };
            let nom = if infini { "Infini" } else { "Voyage" };
            println!(
                "DÉPART TITRE : {nom} ; {sections} sections ; correct={}.",
                i32::from(bon)
            );
            return if bon { Ok(()) } else { Err(Arret::Code(8)) };
        }
        if essai.long {
            self.faire(Action::Arcade);
        } else {
            self.commencer(Some(0));
        }
        Ok(())
    }

    fn jouer_clavier(&self, image: u32, croisiere: bool) -> Resultat<()> {
        use Action as A;
        let etapes = Etapes {
            controle: "CLAVIER QA, frame",
            image,
            code: 23,
        };
        let frapper = |code: u16, majuscule: bool| {
            self.touche(&Touche {
                code,
                repetee: false,
                majuscule,
                raccourci: false,
                lettres: "",
            });
        };
        let (entree, tab, espace, echap) = (36, 48, 49, 53);
        let e = || self.etat();
        let (ok, nom) = match image {
            1 => {
                self.systeme.poser_contenu(440., 680.);
                return Ok(());
            }
            4..=8 | 10 | 11 | 19 | 24 => {
                frapper(tab, false);
                let (cible, nom) = match image {
                    4 => (A::Arcade, "Tab Voyage"),
                    5 => (A::Infini, "Tab Infini"),
                    6 => (A::Demonstration, "Tab Démo"),
                    7 => (A::Aide, "Tab Aide"),
                    8 => (A::Options, "Tab Options"),
                    10 => (A::Retour, "Tab Retour"),
                    11 => (A::Confort, "Tab Confort"),
                    _ => (A::Reprendre, "Tab Reprendre"),
                };
                (self.vise(cible), nom)
            }
            9 => {
                frapper(entree, false);
                (e().ecran == Ecran::Options, "Entrée Options")
            }
            12 => {
                frapper(espace, false);
                (e().confort, "Espace active Confort")
            }
            13 => {
                for _ in 0..36 {
                    if self.vise(A::CroisiereRapide) {
                        break;
                    }
                    frapper(tab, false);
                }
                etapes.exiger(self.vise(A::CroisiereRapide), "Tab Croisière rapide")?;
                let attendu = !e().croisiere_rapide;
                frapper(entree, false);
                if croisiere {
                    println!(
                        "CROISIÈRE MENU : {} -> {}.",
                        i32::from(!attendu),
                        i32::from(attendu)
                    );
                }
                (
                    e().croisiere_rapide == attendu,
                    "Entrée règle Croisière rapide",
                )
            }
            14 => {
                frapper(echap, false);
                (e().ecran == Ecran::Titre, "Échap retour au titre")
            }
            15 => {
                frapper(entree, false);
                let vol = e().ecran == Ecran::Jeu && self.partie.borrow().arcade();
                (vol, "Entrée lance Voyage")
            }
            18 => {
                frapper(echap, false);
                (e().ecran == Ecran::Pause, "Échap pause")
            }
            20 => {
                frapper(tab, true);
                (self.vise(A::Menu), "Maj+Tab Menu")
            }
            21 => {
                frapper(tab, true);
                (self.vise(A::Aide), "Maj+Tab Aide")
            }
            22 => {
                frapper(entree, false);
                (
                    e().ecran == Ecran::Aide && e().aide_en_pause,
                    "Aide depuis Pause",
                )
            }
            23 => {
                frapper(echap, false);
                (
                    e().ecran == Ecran::Pause && !e().aide_en_pause,
                    "Échap retourne à Pause",
                )
            }
            25 => {
                frapper(espace, false);
                (
                    e().ecran == Ecran::Jeu && e().confort,
                    "Espace reprend la partie",
                )
            }
            _ => return Ok(()),
        };
        etapes.exiger(ok, nom)
    }

    fn jouer_manette(&self, image: u32, compacte: bool) -> Resultat<()> {
        use Action as A;
        use Ecran as E;
        let etapes = Etapes {
            controle: "MANETTE QA image",
            image,
            code: 52,
        };
        let axe = |x: f64, y: f64| EntreePad {
            axe: Stick { x, y },
            ..EntreePad::default()
        };
        let (bas, repos) = (axe(0., -1.), EntreePad::default());
        let a = EntreePad { a: true, ..repos };
        let b = EntreePad { b: true, ..repos };
        let menu = EntreePad {
            menu: true,
            ..repos
        };
        let gachette = EntreePad {
            avance: true,
            ..repos
        };
        if image == 1 && compacte {
            self.systeme.poser_contenu(440., 680.);
        }
        let entree = match image {
            4 | 6 | 15 | 22 | 29 | 37 | 39 | 45 | 47 | 49 | 53 | 55 => bas,
            5 => axe(0., -0.52),
            8 | 9 | 11 | 13 | 17 | 18 | 26 | 27 | 31 | 32 | 41 | 51 | 57 | 58 | 64 | 65 => a,
            12 => EntreePad { a: true, ..menu },
            20 | 68 => menu,
            24 => axe(0., 1.),
            33 => EntreePad {
                avance: true,
                ..axe(0.82, -0.79)
            },
            34 | 35 | 43 | 60 | 69 | 70 | 72 => b,
            62 => axe(-1., 0.),
            67 => gachette,
            _ => repos,
        };
        self.router_manette(entree, true);
        let e = self.etat();
        let jeu = e.ecran == E::Jeu;
        let pad = self.pad.get();
        let (ok, nom) = match image {
            4 => (self.vise(A::Infini), "Croix bas : Infini"),
            5 => (self.vise(A::Infini), "Axe tenu : pas de nouvelle sélection"),
            6 => (self.vise(A::Infini), "Hystérésis : pas de double avance"),
            8 => (
                jeu && self.partie.borrow().mode() == Mode::INFINI && !pad.avance,
                "A ouvre Infini sans avancer",
            ),
            9 => (
                jeu && !pad.avance,
                "A maintenu à l'entrée ne fait pas avancer",
            ),
            11 => (pad.avance, "A neuf en jeu avance normalement"),
            12 => (
                e.ecran == E::Pause && !pad.avance,
                "Pause coupe les entrées de jeu",
            ),
            13 => (e.ecran == E::Pause, "A tenu ne traverse pas Pause"),
            15 => (self.vise(A::Reprendre), "Croix : Reprendre"),
            17 => (jeu && !pad.avance, "A reprend sans avancer"),
            18 => (!pad.avance, "A maintenu après reprise"),
            20 => (e.ecran == E::Pause, "Menu met en pause"),
            22 => (self.vise(A::Reprendre), "Première commande de Pause"),
            24 => (self.vise(A::Menu), "Navigation inverse vers Accueil"),
            26 => (e.ecran == E::Titre, "A revient au pont"),
            27 => (e.ecran == E::Titre, "A tenu au pont ne relance rien"),
            29 => (self.vise(A::Demonstration), "Croix : Démo"),
            31 => (
                e.demo && self.presentation() && !self.partie_profil.get(),
                "A lance la Démo",
            ),
            32 => (e.demo, "A maintenu ne quitte pas la Démo"),
            33 => {
                etapes.exiger(
                    e.demo,
                    "Une direction et une gâchette ne quittent pas la Démo",
                )?;
                self.perdre_premier_plan();
                etapes.exiger(self.etat().demo, "Le défocus ne quitte pas la Démo")?;
                self.molette();
                (self.etat().demo, "La molette ne quitte pas la Démo")
            }
            34 => (e.ecran == E::Titre && !e.demo, "B neuf quitte la Démo"),
            35 => (
                e.ecran == E::Titre && !pad.boost,
                "B maintenu ne déclenche pas de boost",
            ),
            37 => (
                self.vise(A::Demonstration),
                "Retour de Démo : sélection cohérente",
            ),
            39 => (self.vise(A::Aide), "Croix : Aide"),
            41 => (e.ecran == E::Aide, "A ouvre l’Aide"),
            43 => (e.ecran == E::Titre, "B quitte l’Aide"),
            49 => (self.vise(A::Options), "Croix : Options"),
            51 => (e.ecran == E::Options, "A ouvre Options"),
            53 => (self.vise(A::Retour), "Options : Retour"),
            55 => (self.vise(A::Confort), "Options : Confort"),
            57 => (e.confort, "A règle le Confort"),
            58 => (e.confort, "A tenu ne rebascule pas"),
            60 => (e.ecran == E::Titre, "B quitte Options"),
            62 => (self.vise(A::Arcade), "Croix gauche sélectionne Voyage"),
            64 => {
                let p = self.partie.borrow();
                let voyage = p.voyage_long() && p.nombre_sections() == 160;
                (
                    jeu && voyage && !pad.avance,
                    "A lance le Voyage 160 sans avancer",
                )
            }
            65 => (!pad.avance, "A tenu en Voyage ne fait pas avancer"),
            67 => (pad.avance, "Gâchette d’avance indépendante"),
            68 => (e.ecran == E::Pause, "Pause du Voyage"),
            69 => (jeu && !pad.boost, "B reprend sans donner de boost"),
            70 => (!pad.boost, "B tenu pendant la reprise reste inhibé"),
            72 => (pad.boost, "Nouveau B en jeu donne le boost"),
            _ => return Ok(()),
        };
        etapes.exiger(ok, nom)
    }

    /// Après la défaite voulue, reprend au premier sas.
    pub(super) fn reprendre_campagne(&self, essai: &Essai) -> Resultat<()> {
        if !essai.campagne || self.etat().ecran != Ecran::Fin {
            return Ok(());
        }
        let garde = essai.garde.get();
        {
            let p = self.partie.borrow();
            let e = p.etat();
            exiger(
                !essai.courbe_reprise.get() && garde.is_some() && e.stage == 1 && e.travel > 4000.,
                "Défaite inattendue",
            )?;
            println!("FIN tick={} s={:.3}", e.tick, e.travel);
        }
        self.faire(Action::Rejouer);
        let p = self.partie.borrow();
        exiger(
            self.etat().ecran == Ecran::Jeu
                && garde.is_some_and(|g| p.sauvegarde_voyage() == g.reprise)
                && p.point_voyage_loot() == garde.as_ref()
                && p.etat().travel == 0.,
            "Reprise différente du point",
        )?;
        essai.courbe_reprise.set(true);
        Ok(())
    }
    pub(super) fn commandes_essai(&self, essai: &Essai, c: &mut Commandes) {
        if essai.croisiere {
            (c.avance, c.turbo, c.absolue) = (true, false, true);
            (c.x, c.y) = (0., 0.);
        }
        if !essai.campagne {
            return;
        }
        let p = self.partie.borrow();
        let e = p.etat();
        *c = p.pilote();
        c.turbo = false;
        (c.avance, c.lancer) = (!e.ball_stuck, e.ball_stuck);
        if !essai.courbe_reprise.get() && e.stage == 1 && e.travel > 4000. {
            // Fuir la bille jusqu'à perdre toutes les vies.
            let fuir = |x: f64| if x > 0. { -1. } else { 1. };
            (c.x, c.y) = (fuir(e.ball[0]), fuir(e.ball[1]));
        }
    }
    /// Au passage d'un sas, relit le point que le jeu vient d'écrire. Vrai si
    /// l'image s'arrête là.
    pub(super) fn controler_sas(&self, essai: &Essai, ancienne: i32) -> Resultat<bool> {
        if !essai.campagne {
            return Ok(false);
        }
        let p = self.partie.borrow();
        let lecture = self.profil.borrow().as_ref().map(Profil::lire_v3);
        let lu = lecture
            .filter(|l| l.etat != EtatV3::Invalide)
            .and_then(|l| l.point)
            .filter(|l| Some(l) == p.point_voyage_loot() && l.reprise == p.sauvegarde_voyage())
            .ok_or("Sas absent du disque")?;
        if ancienne == 0 {
            essai.garde.set(Some(lu));
        }
        let r = lu.reprise;
        println!(
            "SAS {} tick={} vies={} score={}",
            r.section + 1,
            r.tick,
            r.vies,
            r.score
        );
        Ok(true)
    }

    pub(super) fn choisir_photo(&self, essai: &Essai, scene: &Scene) -> Resultat<Photo> {
        let image = self.images.get();
        if self.etat().ecran >= Ecran::Jeu {
            essai.objets.set(scene.objets.len());
        }
        // Premier choc lumineux du contrôle des effets.
        let impact = essai.effets.is_some()
            && self.effets.borrow().generation != 0
            && !essai.impact_vu.replace(true);
        let nom = if essai.campagne && self.photo_courbe(essai, scene)? {
            ["Entree.png", "Milieu.png", "Sortie.png"][essai.photos_courbe.get() - 1]
        } else if essai.campagne && self.etat().ecran == Ecran::Fin {
            "Fin.png"
        } else if essai.manette.is_some() {
            match image {
                24 => "Pad-Pause.png",
                29 => "Pad-Titre-Demo.png",
                41 => "Pad-Aide.png",
                57 => "Pad-Options-Confort.png",
                73 => "Pad-Voyage.png",
                _ => return Ok(Photo::Aucune),
            }
        } else if essai.clavier {
            match image {
                6 => "Clavier-Titre.png",
                12 => "Clavier-Confort.png",
                20 => "Clavier-Pause.png",
                34 => "Clavier-Instruments.png",
                _ => return Ok(Photo::Aucune),
            }
        } else if impact {
            "Impact.png"
        } else {
            match image {
                3 => "Menu.png",
                170 => "Tunnel.png",
                _ => return Ok(Photo::Aucune),
            }
        };
        if essai.dossier.is_none() {
            return Ok(Photo::Aucune);
        }
        Ok(Photo::Fichier(nom))
    }
    /// Trois vues de la courbe, après la reprise.
    fn photo_courbe(&self, essai: &Essai, scene: &Scene) -> Resultat<bool> {
        let rang = essai.photos_courbe.get();
        let p = self.partie.borrow();
        let e = p.etat();
        let atteinte = [4200., 4950., 5650.]
            .get(rang)
            .is_some_and(|d| e.travel >= *d);
        if !essai.courbe_reprise.get() || e.stage != 1 || !atteinte {
            return Ok(false);
        }
        let [x, y, z, w] = scene.vue.oeil.0;
        exiger(
            w > 0. && x == 0. && y == 0.,
            "Projection de la courbe absente",
        )?;
        essai.photos_courbe.set(rang + 1);
        println!("COURBE {:.3} oeil={z:.3} ancre={w:.3}", e.travel);
        Ok(true)
    }

    /// Fin d'un contrôle, une fois l'image dessinée.
    pub(super) fn conclure_essai(&self, essai: &Essai) -> Resultat<()> {
        let images = self.images.get();
        let captures = essai.captures.get();
        let (largeur, hauteur) = self.systeme.taille();
        let finir = |ok: bool, code: i32| Err(Arret::Code(if ok { 0 } else { code }));
        let e = self.etat();
        let demandees = |n: u32| essai.dossier.is_none() || captures == n;
        let (stage, tick) = {
            let p = self.partie.borrow();
            (p.etat().stage, p.etat().tick)
        };
        if essai.campagne {
            if essai.courbe_reprise.get() && stage == 2 {
                exiger(
                    essai.photos_courbe.get() == 3 && captures >= 6,
                    "Captures incomplètes",
                )?;
                self.faire(Action::Menu);
                exiger(self.etat().ecran == Ecran::Titre, "Retour au titre")?;
                println!(
                    "PASS Voyage Metal hors écran, défaite, reprise, courbe et sas 3, retour au titre, images={images}"
                );
                return finir(true, 0);
            }
            if images >= essai.limite {
                return Err(Arret::Code(86));
            }
        }
        if let Some(compacte) = essai.manette
            && images == 76
        {
            let (l, h) = if compacte {
                (440., 680.)
            } else {
                (1100., 690.)
            };
            let pad = self.pad.get();
            let ok = (largeur - l).abs() < 1.
                && (hauteur - h).abs() < 1.
                && e.ecran == Ecran::Jeu
                && e.confort
                && demandees(5)
                && !pad.avance
                && !pad.boost;
            println!(
                "MANETTE NATIVE SIMULÉE : Infini, Démo, Aide, Options, Confort, Pause et Voyage 160 ; \
                 A/B maintenus sans action parasite ; {largeur:.0} × {hauteur:.0} ; captures={captures} ; correct={}.",
                i32::from(ok)
            );
            return finir(ok, 53);
        }
        if essai.croisiere && images == 62 {
            let p = self.partie.borrow();
            let v = p.etat().speed;
            let attendue = if e.croisiere_rapide { 525. } else { 500. };
            let ok = p.voyage_long() && v == attendue;
            println!(
                "CROISIÈRE NATIVE : App Voyage, choix={}, vitesse={v:.2} u/s, correct={}.",
                i32::from(e.croisiere_rapide),
                i32::from(ok)
            );
            return finir(ok, 56);
        }
        if essai.clavier && !essai.croisiere && images == 42 {
            let ok = largeur <= 440.1
                && hauteur <= 680.1
                && hauteur > 640.
                && e.ecran == Ecran::Jeu
                && e.confort
                && demandees(4);
            println!(
                "CLAVIER NATIF: Tab/Maj+Tab, Entrée/Espace, Options, Confort, Voyage et Pause ; \
                 {largeur:.0} × {hauteur:.0}, {captures} captures, correct={}.",
                i32::from(ok)
            );
            return finir(ok, 24);
        }
        if essai.vol("demo") {
            return self.conclure_demo(essai, images, stage, tick);
        }
        if images < essai.limite {
            return Ok(());
        }
        let (generation, etincelles) = (self.effets.borrow().generation, essai.etincelles.get());
        println!(
            "GPU={} menu=12 images={images} objets={} pas={tick} impacts={} audio={} captures={captures} lumières={generation} max_étincelles={etincelles}",
            self.gpu,
            essai.objets.get(),
            essai.impacts.get(),
            if self.audio.get() {
                "sortie ouverte"
            } else {
                "indisponible"
            },
        );
        let mut ok = essai.objets.get() != 0
            && tick > 100
            && (essai.choix.is_some() || essai.impacts.get() > 0)
            && demandees(if essai.effets.is_some() { 3 } else { 2 });
        if essai.effets.is_some() {
            ok &= generation > 0 && (e.confort == (etincelles == 0));
        }
        finir(ok, 3)
    }
    fn conclure_demo(&self, essai: &Essai, images: u32, stage: i32, tick: i64) -> Resultat<()> {
        let e = self.etat();
        let calme = !self.partie_profil.get();
        if essai.demo_complete {
            if images <= 12 || e.demo {
                return Ok(());
            }
            let p = self.partie.borrow();
            let fini = e.ecran == Ecran::Titre
                && calme
                && stage >= 6
                && tick == i64::from(120 * SECONDES_PRESENTATION)
                && !p.perdu()
                && !p.victoire();
            println!(
                "DÉMONSTRATION NATIVE COMPLÈTE : {tick} pas, secteur {}, retour au titre={}.",
                stage + 1,
                i32::from(fini)
            );
            return Err(Arret::Code(if fini { 0 } else { 33 }));
        }
        if images < 240 {
            return Ok(());
        }
        let distance = self.partie.borrow().etat().travel;
        let vol = e.demo && self.presentation() && calme && tick >= 120 && distance > 100.;
        self.touche(&Touche {
            code: 53,
            repetee: false,
            majuscule: false,
            raccourci: false,
            lettres: "\u{1b}",
        });
        let retour = self.etat().ecran == Ecran::Titre && !self.etat().demo;
        let calme = !self.partie_profil.get();
        println!(
            "DÉMONSTRATION NATIVE : secteur={} distance={distance:.2} pas={tick} ; retour Échap={}, profil désactivé={}.",
            stage + 1,
            i32::from(retour),
            i32::from(calme)
        );
        Err(Arret::Code(if vol && retour && calme { 0 } else { 32 }))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn phases_relues() {
        assert_eq!(reel("0x1.8p-1"), Some(0.75));
        assert_eq!(reel("0x0p+0"), Some(0.));
        assert_eq!(reel("0.25"), Some(0.25));
        assert_eq!(reel("0x1.gp0"), None);
        let lues = lire_phases("12 0x1p-1 0.5 1 1\n13 0 0 0 0\n").unwrap();
        assert_eq!(lues[0].0, 12);
        assert!(lues[0].1.audible && !lues[1].1.audible);
        assert!(lire_phases("12 0.5\n").is_none());
    }
    #[test]
    fn essais_isoles() {
        let essai = |liste: &[(&str, &str)]| {
            Essai::lire(|nom| {
                let v = liste.iter().find(|(n, _)| *n == nom)?;
                Some(v.1.to_owned())
            })
        };
        // La campagne exige un dossier de captures et un profil à part.
        assert!(essai(&[("RICOCHEY_QA_CAMPAGNE", "oui")]).is_err());
        assert!(essai(&[("RICOCHEY_QA_PROFIL", "/tmp/Profil.plist")]).is_err());
        assert!(verifier_profil("/tmp/Profil.plist").is_err());
        assert!(verifier_profil("Profil.plist").is_err());
        let e = essai(&[("RICOCHEY_QA_MANETTE", "compact")]).ok().unwrap();
        assert_eq!((e.manette, e.images_hors_ecran()), (Some(true), 64));
        assert_eq!(e.temps(false, 0.02), 1. / 60.);
        assert_eq!(e.temps(true, 0.02), 0.02);
    }
}
