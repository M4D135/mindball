//! État du jeu et actions des menus (classe `Jeu` de `Mac.mm`), sans AppKit.
//!
//! La fenêtre peut rappeler le jeu au milieu d'une action : passer en
//! portrait redessine une image, ouvrir une boîte lui retire le premier plan.
//! Tout l'état vit donc dans des cellules, et aucun emprunt ne traverse un
//! appel au [`Systeme`].
use super::Resultat;
use super::captures::Essai;
use super::entrees::{Clavier, Pad, Souris};
use super::format::Rect;
use super::systeme::{Demande, Systeme};
use crate::menu_mac::{Action, Clic, Ecran, Etat, Menu, Toile, Vol};
use crate::rendu_mac::ressources::Appareil;
use crate::rendu_mac::{Moteur, Rythme};
use objc2_metal::MTLDevice;
use ricochey::attract::Cycle;
use ricochey::decors::Plateforme;
use ricochey::decors::vitrail::Collecte;
use ricochey::depot_mac::{Options, Profil};
use ricochey::effets::Effets;
use ricochey::modes::{Edition, Mode};
use ricochey::partie::{Partie, VueSasMobile, reprise_ui};
use ricochey::progression::stage_reprise;
use ricochey::realisation::Realisateur;
use ricochey::reglages::{self, Reglages};
use ricochey::reprise::{Point, Reprise};
use ricochey::route_voyage::{Action as Choix, EtatV3};
use ricochey::scene::Scene;
use ricochey::sequenceur::genre as signal;
use std::cell::{Cell, RefCell};
use std::path::Path;
use std::sync::Arc;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::mpsc::{Sender, channel, sync_channel};

/// Écrit les anciens points de Voyage hors du fil du jeu, dans l'ordre
/// (`fileVoyage`).
pub(super) struct FileVoyage {
    travaux: Sender<Box<dyn FnOnce() + Send>>,
    echec: Arc<AtomicBool>,
}
impl FileVoyage {
    fn ouvrir() -> Option<Self> {
        let (travaux, recus) = channel::<Box<dyn FnOnce() + Send>>();
        std::thread::Builder::new()
            .name("fr.estrasse.ricochey.voyage".into())
            .spawn(move || recus.into_iter().for_each(|t| t()))
            .ok()?;
        Some(Self {
            travaux,
            echec: Arc::default(),
        })
    }
    fn ecrire(&self, fichier: String, point: Reprise) {
        let echec = Arc::clone(&self.echec);
        // Le fil vit autant que la file : l'envoi ne peut pas échouer.
        let _ = self.travaux.send(Box::new(move || {
            if !Profil::new(fichier).sauver_voyage(&point) {
                echec.store(true, Ordering::SeqCst);
                eprintln!("Ricochey : point de Voyage non écrit.");
            }
        }));
    }
    /// Attend la fin des écritures demandées.
    pub(super) fn vider(&self) {
        let (fini, attente) = sync_channel(1);
        let envoi = self.travaux.send(Box::new(move || {
            let _ = fini.send(());
        }));
        if envoi.is_ok() {
            let _ = attente.recv();
        }
    }
}

pub struct Application<S: Systeme> {
    pub systeme: S,
    /// Contrôles de `--essai` ; absents en jeu.
    pub(super) essai: Option<Essai>,
    pub(super) partie: RefCell<Partie>,
    pub(super) etat: Cell<Etat>,
    pub(super) menu: RefCell<Menu>,
    pub(super) toile: RefCell<Toile>,
    pub(super) reglages: RefCell<Reglages>,

    // Sauvegardes.
    pub(super) profil: RefCell<Option<Profil>>,
    pub(super) point_voyage: Cell<Option<Reprise>>,
    pub(super) voyage_invalide: Cell<bool>,
    pub(super) file_voyage: Option<FileVoyage>,
    pub(super) dernier_stage_profil: Cell<i32>,
    /// La partie en cours compte pour les records.
    pub(super) partie_profil: Cell<bool>,
    pub(super) retour_sans_ecriture_demo: Cell<bool>,

    // Démonstration.
    pub(super) attract: RefCell<Cycle>,
    pub(super) realisateur: RefCell<Realisateur>,

    // Commandes du joueur.
    pub(super) clavier: Cell<Clavier>,
    pub(super) pad: Cell<Pad>,
    pub(super) souris: Cell<Souris>,
    /// Touche qui a quitté la démonstration : elle n'agit plus avant d'être
    /// relâchée.
    pub(super) touche_demo: Cell<Option<u16>>,

    // Fenêtre.
    pub(super) cadre_large: Cell<Rect>,
    pub(super) bascule_plein_ecran: Cell<bool>,
    /// Orientation demandée en plein écran : portrait ou non.
    pub(super) orientation_apres_plein_ecran: Cell<Option<bool>>,

    // Image.
    pub(super) moteur: RefCell<Moteur>,
    pub(super) scene: RefCell<Scene>,
    pub(super) suivi_sas_mobile: Cell<VueSasMobile>,
    pub(super) effets: RefCell<Effets>,
    pub(super) collecte: Cell<Collecte>,
    pub(super) rythme: Cell<Rythme>,
    pub(super) pulsation: Cell<ricochey::son::pulsation::Pulsation>,
    pub(super) pilote_voyage: RefCell<ricochey::partie::pilote_voyage::PiloteVoyage>,
    /// Heure de la dernière image, 0 avant la première.
    pub(super) ancien: Cell<f64>,
    /// Temps de jeu en attente d'un pas.
    pub(super) reste: Cell<f64>,
    pub(super) images: Cell<u32>,
    pub(super) audio: Cell<bool>,
    /// Nom du processeur graphique.
    pub(super) gpu: String,
}

impl<S: Systeme> Application<S> {
    /// Lit les sauvegardes, charge les ressources puis ouvre le son.
    /// `profil` est le chemin de `Profil.plist`.
    pub fn new(
        systeme: S,
        gpu: &Appareil,
        ressources: &Path,
        profil: Option<String>,
        essai: Option<Essai>,
    ) -> Resultat<Self> {
        let options = essai.as_ref().map(|e| e.rendu).unwrap_or_default();
        let mut etat = Etat {
            route_voyage_v3: essai.as_ref().is_none_or(|e| e.campagne),
            ..Etat::default()
        };
        if etat.route_voyage_v3 && profil.is_none() {
            etat.nature_voyage_v3 = EtatV3::Invalide;
        }
        if let Some((w, h)) = essai.as_ref().and_then(Essai::taille) {
            systeme.poser_taille(w, h);
        }
        let mut a = Self {
            systeme,
            partie: RefCell::new(Partie::new(false, Plateforme::Mac)),
            etat: Cell::new(etat),
            menu: RefCell::default(),
            toile: RefCell::default(),
            reglages: RefCell::default(),
            profil: RefCell::new(None),
            point_voyage: Cell::new(None),
            voyage_invalide: Cell::new(false),
            file_voyage: None,
            dernier_stage_profil: Cell::new(-1),
            partie_profil: Cell::new(false),
            retour_sans_ecriture_demo: Cell::new(false),
            attract: RefCell::default(),
            realisateur: RefCell::default(),
            clavier: Cell::default(),
            pad: Cell::default(),
            souris: Cell::default(),
            touche_demo: Cell::new(None),
            cadre_large: Cell::default(),
            bascule_plein_ecran: Cell::new(false),
            orientation_apres_plein_ecran: Cell::new(None),
            scene: RefCell::default(),
            suivi_sas_mobile: Cell::default(),
            effets: RefCell::default(),
            collecte: Cell::default(),
            rythme: Cell::default(),
            pulsation: Cell::default(),
            pilote_voyage: RefCell::default(),
            ancien: Cell::new(0.),
            reste: Cell::new(0.),
            images: Cell::new(0),
            audio: Cell::new(false),
            gpu: gpu.name().to_string(),
            moteur: RefCell::new(Moteur::nouveau(gpu, ressources, options)?),
            essai,
        };
        if let Some(chemin) = profil {
            a.ouvrir_profil(chemin);
        }
        if let Some(e) = &a.essai {
            e.preparer(&a.menu, &a.etat);
        }
        // Un essai sans fenêtre reste muet.
        if a.essai.as_ref().is_none_or(|e| !e.hors_ecran) {
            a.audio.set(a.systeme.son_ouvrir());
        }
        a.appliquer_audio();
        Ok(a)
    }
    fn ouvrir_profil(&mut self, chemin: String) {
        let mut profil = Profil::new(chemin);
        let mut reglages = Reglages::default();
        self.file_voyage = FileVoyage::ouvrir();
        self.lire_point_voyage(&profil);
        if self.etat.get().route_voyage_v3 {
            self.lire_capsules(&profil);
        }
        if !profil.lire(&mut reglages) {
            eprintln!("Ricochey : profil illisible, original conservé.");
        }
        if !profil.lire_records() {
            eprintln!("Ricochey : records FERRO illisibles, original conservé.");
        }
        let o = profil.options;
        self.changer(|e| {
            e.voyage_non_sauve = self.voyage_invalide.get();
            e.bareme_score = 2;
            (e.son_actif, e.musique_active) = (o.son, o.musique);
            (e.confort, e.palette, e.grand_hud) = (o.confort, o.palette, o.grand_hud);
            (e.plein_ecran, e.difficulte) = (o.plein_ecran, o.difficulte);
            e.croisiere_rapide = o.croisiere_rapide;
            e.effets = reglages::en_pourcent(reglages.effets);
            e.musique = reglages::en_pourcent(reglages.musique);
            e.langue = reglages.langue;
            e.sensibilite = reglages::en_pourcent(reglages.sensibilite);
        });
        if o.portrait {
            self.systeme.poser_taille(690., 1100.);
        }
        self.profil.replace(Some(profil));
        self.reglages.replace(reglages);
        self.rafraichir_progression();
    }

    // --- Accès --------------------------------------------------------------
    pub fn etat(&self) -> Etat {
        self.etat.get()
    }
    pub fn images(&self) -> u32 {
        self.images.get()
    }
    pub fn partie_profil(&self) -> bool {
        self.partie_profil.get()
    }
    pub fn audio(&self) -> bool {
        self.audio.get()
    }
    pub fn a_profil(&self) -> bool {
        self.profil.borrow().is_some()
    }
    pub fn gpu_nom(&self) -> &str {
        &self.gpu
    }
    pub(super) fn changer(&self, f: impl FnOnce(&mut Etat)) {
        let mut e = self.etat.get();
        f(&mut e);
        self.etat.set(e);
    }
    /// Démonstration demandée par le joueur.
    pub(super) fn presentation(&self) -> bool {
        self.attract.borrow().presentation()
    }
    /// Le jeu avance et se fait entendre.
    pub(super) fn en_vol(&self) -> bool {
        let e = self.etat.get();
        e.ecran == Ecran::Jeu && (!e.demo || self.presentation())
    }
    fn mesurer_fenetre(&self) {
        let (w, h) = self.systeme.taille();
        self.partie.borrow_mut().fenetre(w, h);
    }

    // --- Démonstration --------------------------------------------------------
    /// Un geste du joueur ramène au titre. Vrai si une démonstration tournait.
    pub(super) fn geste_attract(&self) -> bool {
        let maintenant = self.systeme.maintenant();
        let actif = self.attract.borrow_mut().geste(maintenant);
        if actif {
            self.changer(|e| {
                (e.demo, e.ecran) = (false, Ecran::Titre);
                (e.avance, e.boost) = (false, false);
            });
            self.oublier_vol();
            self.arreter_manette();
        }
        actif
    }
    /// Rien ne reste du vol précédent, ni commande tenue ni effet.
    fn oublier_vol(&self) {
        self.partie_profil.set(false);
        self.dernier_stage_profil.set(-1);
        self.reste.set(0.);
        self.effets.replace(Effets::default());
        self.relacher_clavier();
    }
    pub fn perdre_premier_plan(&self) {
        self.menu.borrow_mut().relacher();
        // Une notification ou une autre fenêtre ne quitte pas un vol demandé.
        if !self.presentation() {
            self.geste_attract();
        }
        self.relacher_clavier();
        self.touche_demo.set(None);
        self.souris.update(|s| Souris {
            reperee: false,
            ..s
        });
    }
    fn demarrer_presentation(&self) {
        let maintenant = self.systeme.maintenant();
        if !self.attract.borrow_mut().lancer_presentation(maintenant) {
            return;
        }
        // La mise en scène fixe son gabarit d'après la fenêtre à son départ.
        self.mesurer_fenetre();
        let e = self.etat.get();
        let (partie_prete, ferro) = {
            let mut p = self.partie.borrow_mut();
            let prete = p.demarrer_presentation(e.difficulte, e.croisiere_rapide);
            (prete, p.ferro())
        };
        if !partie_prete {
            self.geste_attract();
            return;
        }
        self.retour_sans_ecriture_demo.set(true);
        self.realisateur.borrow_mut().nouveau();
        self.changer(|e| {
            e.bareme_score = bareme(ferro);
            e.mode = i32::from(Mode::INFINI.0);
            (e.ecran, e.demo) = (Ecran::Jeu, true);
            e.nouveau_record = false;
        });
        self.oublier_vol();
        self.pad.update(Pad::centrer);
        self.systeme.son_lancer();
    }

    // --- Sauvegardes ------------------------------------------------------------
    pub(super) fn appliquer_audio(&self) {
        let e = self.etat.get();
        let r = {
            let mut r = self.reglages.borrow_mut();
            r.effets = reglages::depuis_pourcent(e.effets);
            r.musique = reglages::depuis_pourcent(e.musique);
            r.sensibilite = reglages::depuis_pourcent(e.sensibilite);
            r.langue = e.langue;
            *r
        };
        self.systeme.son_reglages(&r);
        let si = |actif, volume| if actif { volume } else { 0. };
        self.systeme
            .son_volumes(si(e.son_actif, r.effets), si(e.musique_active, r.musique));
    }
    pub(super) fn rafraichir_progression(&self) {
        let profil = self.profil.borrow();
        let Some(p) = profil.as_ref() else {
            return;
        };
        self.changer(|e| {
            let scores = if e.bareme_score == 2 {
                &p.records_ferro
            } else {
                &p.progression
            };
            for (mode, record) in (0..).map(Mode).zip(&mut e.records) {
                *record = scores.meilleur(mode);
            }
            for (mode, termines) in (0..).map(Mode).zip(&mut e.termines) {
                *termines = p
                    .progression
                    .stages_termines(mode)
                    .max(p.records_ferro.stages_termines(mode));
            }
        });
    }
    pub(super) fn enregistrer_profil(&self) {
        let (largeur, hauteur) = self.systeme.taille();
        let e = self.etat.get();
        let mut profil = self.profil.borrow_mut();
        let Some(p) = profil.as_mut().filter(|p| !p.corrompu()) else {
            return;
        };
        p.options = Options {
            son: e.son_actif,
            musique: e.musique_active,
            confort: e.confort,
            palette: e.palette,
            grand_hud: e.grand_hud,
            portrait: hauteur > largeur,
            plein_ecran: e.plein_ecran,
            difficulte: e.difficulte,
            croisiere_rapide: e.croisiere_rapide,
        };
        if !p.sauver(&self.reglages.borrow()) {
            eprintln!("Ricochey : sauvegarde non écrite.");
        }
    }
    fn lire_point_voyage(&self, profil: &Profil) {
        let lu = profil.lire_voyage();
        self.voyage_invalide.set(lu.is_err());
        let point = lu.unwrap_or_default();
        self.poser_point_voyage(point);
    }
    fn poser_point_voyage(&self, point: Option<Reprise>) {
        self.point_voyage.set(point);
        let reprise = a_reprendre(point);
        self.changer(|e| e.reprise_voyage = reprise.map_or(-1, |r| r.section));
    }
    fn lire_capsules(&self, profil: &Profil) {
        let lecture = profil.lire_v3();
        self.changer(|e| {
            e.nature_voyage_v3 = lecture.etat;
            e.sas_voyage_v3 = lecture.section();
        });
    }
    fn relire_capsules(&self) {
        if let Some(p) = self.profil.borrow().as_ref() {
            self.lire_capsules(p);
        }
    }
    pub(super) fn enregistrer_point_voyage(&self) {
        let partie = self.partie.borrow();
        let profil = self.profil.borrow();
        let e = self.etat.get();
        if e.route_voyage_v3
            && let Some(point) = partie.point_voyage_loot()
        {
            let Some(p) = profil.as_ref().filter(|_| !e.demo) else {
                return;
            };
            if !p.sauver_v3(point) {
                self.changer(|e| e.voyage_non_sauve = true);
            }
            self.lire_capsules(p);
            return; // Les anciens formats ne reçoivent aucun point V3.
        }
        if self.essai.is_some() || e.demo || !partie.voyage_long() || self.voyage_invalide.get() {
            return;
        }
        let (Some(p), Some(file)) = (profil.as_ref(), &self.file_voyage) else {
            return;
        };
        let point = partie.sauvegarde_voyage();
        self.poser_point_voyage(Some(point));
        file.ecrire(p.destination().to_owned(), point);
    }
    /// Reprend l'échec d'une écriture différée, comme le ferait la boucle
    /// d'évènements entre deux images.
    pub fn relever_ecritures(&self) {
        if let Some(f) = &self.file_voyage
            && f.echec.swap(false, Ordering::SeqCst)
        {
            self.changer(|e| e.voyage_non_sauve = true);
        }
    }
    /// Attend les écritures en cours.
    pub fn vider_ecritures(&self) {
        if let Some(f) = &self.file_voyage {
            f.vider();
        }
    }
    pub(super) fn terminer_partie(&self, victoire: bool) {
        if victoire && self.partie.borrow().voyage_long() {
            self.enregistrer_point_voyage();
        }
        if self.profil.borrow().is_none() || !self.partie_profil.get() {
            return;
        }
        let nouveau = {
            let partie = self.partie.borrow();
            let (mode, stage, score) = (partie.mode(), partie.etat().stage, partie.etat().score);
            self.inscrire(partie.ferro(), |records| {
                if victoire {
                    records.terminer_stage(mode, stage, score);
                }
                records.terminer_partie(mode, score)
            })
        };
        self.changer(|e| e.nouveau_record = nouveau);
        self.partie_profil.set(false);
        self.rafraichir_progression();
        self.enregistrer_profil();
    }
    /// Section franchie dans un épisode ou en Infini.
    pub(super) fn terminer_stage(&self) {
        let nouveau = {
            let partie = self.partie.borrow();
            let (mode, score) = (partie.mode(), partie.etat().score);
            self.inscrire(partie.ferro(), |records| {
                records.terminer_stage(mode, self.dernier_stage_profil.get(), score)
            });
            partie.etat().stage
        };
        self.dernier_stage_profil.set(nouveau);
        self.rafraichir_progression();
        self.enregistrer_profil();
    }
    /// Change les records du barème de la partie. Ceux de FERRO ont leur
    /// propre fichier, écrit aussitôt.
    fn inscrire(
        &self,
        ferro: bool,
        f: impl FnOnce(&mut ricochey::progression::Progression) -> bool,
    ) -> bool {
        let mut profil = self.profil.borrow_mut();
        let Some(p) = profil.as_mut() else {
            return false;
        };
        let nouveau = f(if ferro {
            &mut p.records_ferro
        } else {
            &mut p.progression
        });
        if ferro && !p.sauver_records() {
            eprintln!("Ricochey : records FERRO non écrits.");
        }
        nouveau
    }
    /// Le jeu se ferme.
    pub fn fermer_partie(&self) {
        self.vider_ecritures();
        let e = self.etat.get();
        if e.demo
            || self.partie.borrow().arcade()
            || (self.retour_sans_ecriture_demo.get() && e.ecran == Ecran::Titre)
        {
            return;
        }
        if self.partie_profil.get() {
            self.terminer_partie(false);
        } else {
            self.enregistrer_profil();
        }
    }

    // --- Départs ----------------------------------------------------------------
    /// Démarre le mode choisi, à la section `stage` ou à celle de la reprise.
    pub(super) fn commencer(&self, stage: Option<i32>) {
        if self.geste_attract() {
            return;
        }
        let e = self.etat.get();
        if self.essai.is_none() && !e.disponible(Edition::Atelier) {
            return;
        }
        let mode = Mode(e.mode as u8);
        let stage = stage.unwrap_or_else(|| {
            self.profil.borrow().as_ref().map_or(0, |p| {
                stage_reprise(&p.progression, mode).max(stage_reprise(&p.records_ferro, mode))
            })
        });
        self.nouvelle_partie();
        if !self.partie.borrow_mut().demarrer(mode, stage, e.difficulte) {
            return;
        }
        if mode == Mode::INFINI {
            self.partie
                .borrow_mut()
                .croisiere_rapide(e.croisiere_rapide);
        }
        self.retour_sans_ecriture_demo.set(false);
        self.decoller();
        self.dernier_stage_profil
            .set(self.partie.borrow().etat().stage);
        self.partie_profil.set(self.profil.borrow().is_some());
    }
    fn nouvelle_partie(&self) {
        self.partie.replace(Partie::new(true, Plateforme::Mac));
        self.changer(|e| e.bareme_score = bareme(true));
        self.rafraichir_progression();
    }
    /// Montre la partie qui vient d'être préparée.
    fn decoller(&self) {
        self.changer(|e| {
            e.nouveau_record = false;
            e.ecran = Ecran::Jeu;
        });
        self.oublier_vol();
        self.mesurer_fenetre();
        self.pad.update(Pad::centrer);
        self.systeme.son_lancer();
    }
    /// Voyage d'avant les capsules, repris à son dernier sas s'il existe et
    /// si le joueur n'en demande pas un nouveau.
    pub(super) fn commencer_voyage(&self, neuf: bool) {
        if self.geste_attract() {
            return;
        }
        let long = self.essai.as_ref().is_none_or(Essai::voyage_long);
        let reprise = a_reprendre(self.point_voyage.get()).filter(|_| long && !neuf);
        let prete = {
            let mut p = Partie::new(true, Plateforme::Mac);
            let prete = match &reprise {
                Some(r) => p.reprendre_voyage(r),
                None if long => p.demarrer_voyage(0, 0),
                None => p.demarrer_arcade(),
            };
            self.partie.replace(p);
            prete
        };
        if !prete {
            return;
        }
        self.changer(|e| e.bareme_score = bareme(true));
        self.rafraichir_progression();
        let rapide = self.etat.get().croisiere_rapide;
        self.partie.borrow_mut().croisiere_rapide(long && rapide);
        if long && reprise.is_none() && neuf {
            self.enregistrer_point_voyage();
        }
        if long && self.essai.is_some() {
            let p = self.partie.borrow();
            println!(
                "VOYAGE LONG : {} sections, {:.2} km à vitesse normale.",
                p.nombre_sections(),
                p.longueur_voyage() / 100000.
            );
        }
        self.decoller();
    }
    fn entrer_capsules(&self) {
        self.relire_capsules();
        let ferro = self.partie.borrow().ferro();
        self.changer(|e| {
            e.vol = Vol::Voyage;
            e.bareme_score = bareme(ferro);
        });
        let rapide = self.etat.get().croisiere_rapide;
        self.partie.borrow_mut().croisiere_rapide(rapide);
        self.decoller();
    }
    /// Remplacer un Voyage terminé demande une confirmation.
    fn confirmer_rejeu(&self) {
        if self.systeme.feuille() || self.etat.get().ecran != Ecran::Titre {
            return;
        }
        let Some(lecture) = self.profil.borrow().as_ref().map(Profil::lire_v3) else {
            return;
        };
        let Some(termine) = lecture.point.filter(|_| lecture.etat == EtatV3::Termine) else {
            return self.relire_capsules();
        };
        let tr = |fr, en, es| match self.etat.get().langue {
            1 => en,
            2 => es,
            _ => fr,
        };
        self.systeme.demander(Demande {
            message: tr(
                "Commencer un nouveau Voyage ?",
                "Start a new Journey?",
                "¿Empezar un viaje nuevo?",
            ),
            detail: tr(
                "Le Voyage terminé sera archivé. Ton ancien Voyage reste intact.",
                "Your completed Journey will be archived. Your older Journey is not changed.",
                "Se archivará el viaje terminado. Tu viaje anterior no cambiará.",
            ),
            boutons: [
                (tr("Annuler", "Cancel", "Cancelar"), "\r"),
                (tr("Nouveau Voyage", "New Journey", "Nuevo viaje"), ""),
            ],
            termine,
            sobre: self.etat.get().confort || self.systeme.reduire_transparence(),
        });
    }
    /// Réponse à la boîte de confirmation.
    pub fn repondre(&self, termine: &Point, accepte: bool) {
        if !accepte || self.profil.borrow().is_none() || self.etat.get().ecran != Ecran::Titre {
            return;
        }
        let graine = self.systeme.graine();
        let relance = self.profil.borrow().as_ref().is_some_and(|p| {
            let partie = &mut self.partie.borrow_mut();
            reprise_ui::recommencer(p, partie, termine, true, graine)
        });
        if relance {
            self.entrer_capsules();
        } else {
            self.refuser_capsules();
        }
    }
    fn refuser_capsules(&self) {
        self.relire_capsules();
        self.changer(|e| e.voyage_non_sauve = true);
    }
    fn choisir_voyage(&self, choix: Choix) {
        let e = self.etat.get();
        if !e.route_voyage_v3 || self.profil.borrow().is_none() || e.ecran != Ecran::Titre {
            return;
        }
        self.vider_ecritures();
        if let Some(p) = self.profil.borrow().as_ref() {
            self.lire_point_voyage(p);
            self.lire_capsules(p);
        }
        let e = self.etat.get();
        if !e.porte_voyage().autorise(choix) {
            return;
        }
        match choix {
            Choix::ReprendreAncien => return self.commencer_voyage(false),
            Choix::RecommencerCapsules => return self.confirmer_rejeu(),
            _ => {}
        }
        let mut graine = self.systeme.graine();
        if self.essai.as_ref().is_some_and(|e| e.campagne) {
            graine = Essai::GRAINE;
        }
        let annonce = if choix == Choix::CreerCapsules {
            -1
        } else {
            e.sas_voyage_v3
        };
        let lancee =
            self.profil.borrow().as_ref().is_some_and(|p| {
                reprise_ui::lancer(p, &mut self.partie.borrow_mut(), annonce, graine)
            });
        if lancee {
            self.entrer_capsules();
        } else {
            self.refuser_capsules();
        }
    }

    // --- Actions des menus ----------------------------------------------------------
    pub(super) fn faire(&self, action: Action) {
        self.agir(Clic { action, valeur: 0 });
    }
    /// Exécute ce qu'un clic, une touche ou la manette demande.
    pub(super) fn agir(&self, c: Clic) {
        use Action as A;
        if c.action == A::Aucune || self.geste_attract() {
            return;
        }
        self.systeme.son_interface(signal::CLIC);
        let avant = self.etat.get();
        let mut reglage = false;
        let mut regler = |f: &dyn Fn(&mut Etat)| {
            self.changer(f);
            reglage = true;
        };
        match c.action {
            A::Mode => self.changer(|e| e.mode = c.valeur),
            A::Jouer => {
                if (1..=3).contains(&c.valeur) {
                    self.changer(|e| e.mode = c.valeur - 1);
                }
                self.commencer(None);
            }
            A::Infini => {
                if avant.infini {
                    self.changer(|e| {
                        e.vol = Vol::Infini;
                        e.mode = i32::from(Mode::INFINI.0);
                    });
                    self.commencer(None);
                }
            }
            A::Demonstration => {
                if avant.ecran == Ecran::Titre {
                    self.demarrer_presentation();
                }
            }
            A::Arcade | A::NouveauVoyage => {
                self.changer(|e| e.vol = Vol::Voyage);
                if avant.route_voyage_v3 {
                    self.choisir_voyage(choix_voyage(c.valeur));
                } else {
                    // Sans capsules, seuls les essais passent ici : la boîte
                    // de confirmation de l'original ne s'ouvre jamais.
                    self.commencer_voyage(c.action == A::NouveauVoyage);
                }
            }
            A::CarteJouer => {
                self.changer(|e| e.mode = i32::from(Mode::EPISODE_1.0));
                // Une section négative vaut une reprise.
                self.commencer((c.valeur >= 0).then_some(c.valeur));
            }
            A::Carte => self.changer(|e| e.ecran = Ecran::Carte),
            A::Options => self.changer(|e| e.ecran = Ecran::Options),
            A::Aide => self.changer(|e| {
                e.aide_en_pause = e.ecran == Ecran::Pause;
                e.ecran = Ecran::Aide;
            }),
            A::Retour if avant.aide_en_pause => self.changer(|e| {
                e.aide_en_pause = false;
                e.ecran = Ecran::Pause;
            }),
            A::Retour | A::Menu => {
                self.changer(|e| e.aide_en_pause = false);
                self.terminer_partie(false);
                self.changer(|e| {
                    e.ecran = Ecran::Titre;
                    e.bareme_score = 2;
                });
                self.rafraichir_progression();
                self.relacher_clavier();
            }
            A::Pause => {
                self.changer(|e| e.ecran = Ecran::Pause);
                self.relacher_clavier();
            }
            A::Reprendre => self.changer(|e| e.ecran = Ecran::Jeu),
            A::Rejouer => self.rejouer(),
            A::Difficulte => regler(&|e| e.difficulte = c.valeur),
            A::CroisiereRapide => regler(&|e| e.croisiere_rapide = c.valeur == 1),
            A::Effets => regler(&|e| e.effets = c.valeur),
            A::Musique => regler(&|e| e.musique = c.valeur),
            A::SonActif => regler(&|e| e.son_actif = c.valeur != 0),
            A::MusiqueActive => regler(&|e| e.musique_active = c.valeur != 0),
            A::Sensibilite => regler(&|e| e.sensibilite = c.valeur),
            A::Confort => regler(&|e| e.confort = !e.confort),
            A::Palette => regler(&|e| e.palette = !e.palette),
            A::GrandHUD => regler(&|e| e.grand_hud = !e.grand_hud),
            A::Langue => regler(&|e| e.langue = c.valeur),
            A::PleinEcran => {
                if !self.bascule_plein_ecran.replace(true) {
                    self.systeme.basculer_plein_ecran();
                }
            }
            A::Orientation => {
                if !self.bascule_plein_ecran.get() {
                    let (largeur, hauteur) = self.systeme.taille();
                    let portrait = largeur >= hauteur;
                    if self.systeme.plein_ecran() {
                        self.orientation_apres_plein_ecran.set(Some(portrait));
                        self.bascule_plein_ecran.set(true);
                        self.systeme.basculer_plein_ecran();
                    } else {
                        self.dimensionner(portrait);
                        reglage = true;
                    }
                }
            }
            // La mise à jour n'existe pas dans C1.
            A::MiseAJour | A::VoyageV3 | A::Aucune => {}
        }
        self.appliquer_audio();
        if reglage {
            self.enregistrer_profil();
        }
    }
    fn rejouer(&self) {
        let e = self.etat.get();
        let (capsules, long, arcade) = {
            let p = self.partie.borrow();
            let capsules = p.point_voyage_loot().is_some();
            (capsules, p.voyage_long(), p.arcade())
        };
        if e.route_voyage_v3 && capsules {
            self.faire(Action::Menu);
            return self.choisir_voyage(if e.ecran == Ecran::Fin {
                Choix::ReprendreCapsules
            } else {
                Choix::RecommencerCapsules
            });
        }
        let gagne = e.ecran == Ecran::Victoire;
        if long || (arcade && gagne) {
            return self.commencer_voyage(false);
        }
        if gagne {
            return self.commencer(Some(0));
        }
        self.partie.borrow_mut().rejouer();
        self.oublier_vol();
        self.dernier_stage_profil
            .set(self.partie.borrow().etat().stage);
        self.partie_profil
            .set(self.profil.borrow().is_some() && !self.partie.borrow().arcade());
        self.changer(|e| {
            e.nouveau_record = false;
            e.ecran = Ecran::Jeu;
        });
        self.systeme.son_lancer();
    }

    // --- Fenêtre --------------------------------------------------------------------
    /// Une bascule en plein écran commence, demandée par le jeu ou par macOS.
    pub fn transition_plein_ecran(&self) {
        self.bascule_plein_ecran.set(true);
    }
    pub fn plein_ecran_echoue(&self) {
        self.bascule_plein_ecran.set(false);
        self.orientation_apres_plein_ecran.set(None);
        let plein = self.systeme.plein_ecran();
        self.changer(|e| e.plein_ecran = plein);
        self.enregistrer_profil();
    }
    pub fn plein_ecran_reel(&self, plein: bool) {
        self.bascule_plein_ecran.set(false);
        self.changer(|e| e.plein_ecran = plein);
        if !plein && let Some(portrait) = self.orientation_apres_plein_ecran.take() {
            self.dimensionner(portrait);
        }
        self.enregistrer_profil();
    }
    /// La vue a changé de taille. Le rendu suit toujours ; la simulation
    /// garde le gabarit de son départ jusqu'à la fin du vol.
    pub fn redimensionner(&self) {
        let e = self.etat.get();
        if !super::format::fige_monde(e.ecran >= Ecran::Jeu, e.aide_en_pause) {
            self.mesurer_fenetre();
        }
    }
}

/// Numéro du barème affiché par le menu.
fn bareme(ferro: bool) -> i32 {
    if ferro { 2 } else { 1 }
}
fn a_reprendre(point: Option<Reprise>) -> Option<Reprise> {
    point.filter(|r| !ricochey::depot::terminee(r))
}
/// Choix porté par la valeur d'un clic.
fn choix_voyage(valeur: i32) -> Choix {
    [
        Choix::ReprendreAncien,
        Choix::CreerCapsules,
        Choix::ReprendreCapsules,
        Choix::RecommencerCapsules,
    ]
    .into_iter()
    .find(|c| *c as i32 == valeur)
    .unwrap_or_default()
}
