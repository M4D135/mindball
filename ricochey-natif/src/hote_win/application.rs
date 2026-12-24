//! État de l'application et actions du joueur (`Application` de
//! `Fenetre.cpp`).
//!
//! Windows rappelle la procédure de la fenêtre au milieu de ses propres
//! fonctions. L'état vit donc dans des cellules, et chaque `RefCell` est
//! rendu avant un appel qui touche à la fenêtre ou au menu.
use super::entrees::{EvenementsPad, Gestes, MANETTES};
use super::systeme::*;
use super::{CONFORT, CROISIERE, DELAI_CONTROLE, DEMO, INFINI, LANGUE_ES, LANGUE_FR, MUET};
use super::{Echec, NOUVEAU, PAUSE, REJOUER, TITRE, TITRE_PONT, VOYAGE};
use crate::menu_win::cockpit::{Affichage, texte_sauvegarde, traduire};
use crate::menu_win::gdi::Poignee;
use crate::menu_win::{
    Accueil, AvisSauvegarde, CibleAccueil, Cockpit, ImagePont, LangueAide, cockpit_etat,
};
use crate::rendu_dx::refraction::refraction;
use crate::rendu_dx::{Image, Moteur, volume_capsule};
use ricochey::boss;
use ricochey::depot::win32::{Croisiere, DepotVoyageV3, ReprisesVoyage};
use ricochey::depot::{Lecture, terminee};
use ricochey::effets::Effets;
use ricochey::manette::Stick;
use ricochey::modes::Mode;
use ricochey::nombres::{borner, lerp_std};
use ricochey::pilote::V;
use ferro_rendu::V4;
use ricochey::partie::{Partie, SECONDES_PRESENTATION, VueSasMobile, repos, souris};
use ricochey::realisation::{self, Realisateur};
use ricochey::reprise::{File, Point, Reprise};
use ricochey::route_voyage::{Action, EtatV3, Porte, orienter};
use ricochey::scene::{self, Options, Plateforme, Scene, sas};
use ricochey::simulation::Commandes;
use ricochey::son::Variante;
use ricochey::types::GenreBonus;
use std::cell::{Cell, RefCell};
use std::path::{Path, PathBuf};

/// Fermeture demandée pendant une sauvegarde. Elle remplace toute autre suite
/// sans interrompre l'écriture ni détruire la fenêtre.
pub const FERMER: i32 = -1;

/// Une partie neuve du barème FERRO, aux dimensions de la fenêtre.
fn partie_ferro(w: u32, h: u32) -> Partie {
    let mut p = Partie::new(true, Plateforme::Windows);
    p.fenetre(w.into(), h.into());
    p
}
/// Une partie du barème classique, comme `Partie{}`.
pub(super) fn partie_classique() -> Partie {
    Partie::new(false, Plateforme::Windows)
}
/// Remplace `jeu` par la reprise, ou par un Voyage neuf. Sans effet si le
/// départ échoue.
pub(super) fn lancer_voyage(
    jeu: &mut Partie,
    reprise: Option<&Reprise>,
    neuf: bool,
    (w, h): (u32, u32),
) -> bool {
    let mut prochaine = partie_ferro(w, h);
    let ok = match reprise {
        Some(r) if !neuf && !terminee(r) => prochaine.reprendre_voyage(r),
        _ => prochaine.demarrer_voyage(0, 0),
    };
    if ok {
        *jeu = prochaine;
    }
    ok
}
fn en_cours(p: Option<Reprise>) -> bool {
    p.is_some_and(|p| !terminee(&p))
}

// L'ordre des champs est celui de leur destruction : d'abord le fil de
// sauvegarde, puis Direct3D, la photo, les anciens dépôts et le cockpit.
pub struct Application<S: Systeme> {
    /// Écrit les points V3 hors du fil du jeu.
    pub file_v3: RefCell<Option<File>>,
    pub rendu: RefCell<Option<Moteur<S::D3d>>>,
    pub pont: RefCell<ImagePont<S::Gdi>>,
    pub sauvegardes: RefCell<ReprisesVoyage>,
    pub cockpit: RefCell<Cockpit<S::Gdi>>,
    pub systeme: S,
    pub jeu: RefCell<Partie>,
    pub cadre: RefCell<Scene>,
    suivi_sas_mobile: Cell<VueSasMobile>,
    gabarit_sas_mobile: Cell<V>,
    pub effets: RefCell<Effets>,
    pub entree: Cell<Commandes>,
    pub depot_v3: DepotVoyageV3<S::Disque>,
    /// Faux dans les essais des anciens Voyages, sans les capsules.
    route_produit: bool,
    pub lecture_v3: Cell<Lecture>,
    pub echec_v3: Cell<bool>,
    /// Action à reprendre une fois la sauvegarde finie, zéro sans attente.
    pub suite_v3: Cell<i32>,
    pub avis_v3: Cell<AvisSauvegarde>,
    pub graine_recette: Cell<u64>,
    /// Ralentit chaque écriture. Fixé avant la création du rédacteur.
    pub controle_reprise: Cell<bool>,
    /// Dernier point des Voyages V1 et V2.
    pub point: Cell<Option<Reprise>>,
    croisiere: RefCell<Croisiere<S::Disque>>,
    pub pause: Cell<bool>,
    pub confort: Cell<bool>,
    muet: Cell<bool>,
    /// Une partie occupe la fenêtre, à la place de l'accueil.
    pub actif: Cell<bool>,
    pub presentation: Cell<bool>,
    realisateur: RefCell<Realisateur>,
    /// Fenêtre d'essai, plus grande que l'écran s'il le faut.
    pub taille_capture: Cell<bool>,
    pub selection: Cell<i32>,
    langue: Cell<LangueAide>,
    pub focus: Cell<CibleAccueil>,
    pub version_pont: RefCell<String>,
    clavier_pad: Cell<EvenementsPad>,
    axe_pad: Cell<Stick>,
    pub(super) lisse_pad: Cell<Stick>,
    pub visee_pad: Cell<bool>,
    avance_pad: Cell<bool>,
    turbo_pad: Cell<bool>,
    service_pad: Cell<bool>,
    pub clic: Cell<bool>,
    pub(super) droite: Cell<bool>,
    pub(super) avance: Cell<bool>,
    pub avance_bis: Cell<bool>,
    pub(super) boost: Cell<bool>,
    pub lancer: Cell<bool>,
    pub(super) lancer_clic: Cell<bool>,
    tempo: Cell<f32>,
    dernier_temps: Cell<f32>,
    derniere_mesure: Cell<f32>,
    pub souris: Cell<(i32, i32)>,
    pub taille: Cell<(u32, u32)>,
    pub fenetre: Cell<Fenetre>,
    dessin: Cell<bool>,
}

impl<S: Systeme> Application<S> {
    /// `destination` : fichier du plus ancien Voyage ; les autres dépôts
    /// partagent son dossier.
    pub fn new(systeme: S, destination: &Path, produit: bool) -> Result<Self, Echec> {
        let sauvegardes = ReprisesVoyage::ouvrir(&systeme.disque(), destination)?;
        let dossier = destination.parent().map_or_else(PathBuf::new, Path::to_owned);
        let depot_v3 = DepotVoyageV3::new(systeme.disque(), dossier);
        let lecture = if produit {
            depot_v3.lire()
        } else {
            Lecture::ABSENTE
        };
        Ok(Self {
            file_v3: RefCell::new(None),
            rendu: RefCell::new(None),
            pont: RefCell::new(ImagePont::new(systeme.gdi())),
            point: Cell::new(sauvegardes.initial().point),
            sauvegardes: RefCell::new(sauvegardes),
            cockpit: RefCell::new(Cockpit::new(systeme.gdi())),
            jeu: RefCell::new(partie_classique()),
            cadre: RefCell::default(),
            suivi_sas_mobile: Cell::default(),
            gabarit_sas_mobile: Cell::new(V::NUL),
            effets: RefCell::default(),
            entree: Cell::new(repos()),
            depot_v3,
            route_produit: produit,
            lecture_v3: Cell::new(lecture),
            echec_v3: Cell::new(false),
            suite_v3: Cell::new(0),
            avis_v3: Cell::new(AvisSauvegarde::Aucun),
            graine_recette: Cell::new(0),
            controle_reprise: Cell::new(false),
            croisiere: RefCell::new(Croisiere::new(systeme.disque())),
            pause: Cell::new(false),
            confort: Cell::new(false),
            muet: Cell::new(false),
            actif: Cell::new(false),
            presentation: Cell::new(false),
            realisateur: RefCell::default(),
            taille_capture: Cell::new(false),
            selection: Cell::new(VOYAGE),
            langue: Cell::new(LangueAide::Francais),
            focus: Cell::new(CibleAccueil::Aucune),
            version_pont: RefCell::default(),
            clavier_pad: Cell::default(),
            axe_pad: Cell::default(),
            lisse_pad: Cell::default(),
            visee_pad: Cell::new(false),
            avance_pad: Cell::new(false),
            turbo_pad: Cell::new(false),
            service_pad: Cell::new(false),
            clic: Cell::new(false),
            droite: Cell::new(false),
            avance: Cell::new(false),
            avance_bis: Cell::new(false),
            boost: Cell::new(false),
            lancer: Cell::new(false),
            lancer_clic: Cell::new(false),
            tempo: Cell::new(0.),
            dernier_temps: Cell::new(0.),
            derniere_mesure: Cell::new(0.),
            souris: Cell::new((550, 345)),
            taille: Cell::new((1100, 690)),
            fenetre: Cell::new(Fenetre::default()),
            dessin: Cell::new(false),
            systeme,
        })
    }

    // --- Voyages proposés ----------------------------------------------------
    fn routes(&self) -> Porte {
        orienter(en_cours(self.point.get()), self.lecture_v3.get().etat)
    }
    pub(super) fn deux_routes(&self) -> bool {
        if self.route_produit {
            self.routes().secondaire != Action::Aucune
        } else {
            en_cours(self.point.get())
        }
    }
    fn reprendre_principal(&self) -> bool {
        if self.route_produit {
            let p = self.routes().principale;
            p == Action::ReprendreCapsules || p == Action::ReprendreAncien
        } else {
            en_cours(self.point.get())
        }
    }
    pub fn sas_principal(&self) -> i32 {
        if self.route_produit
            && self.routes().principale == Action::ReprendreCapsules
            && let Some(p) = self.lecture_v3.get().point
        {
            return p.reprise.section + 1;
        }
        self.point.get().map_or(0, |p| p.section + 1)
    }
    fn traduire<'a>(&self, fr: &'a str, en: &'a str, es: &'a str) -> &'a str {
        traduire(self.langue.get(), fr, en, es)
    }
    fn nom_route(&self, r: Action) -> &'static str {
        match r {
            Action::ReprendreAncien => {
                self.traduire("Ancien Voyage", "Old Journey", "Viaje anterior")
            }
            Action::CreerCapsules => self.traduire("Nouveau Voyage", "New Journey", "Nuevo Viaje"),
            Action::ReprendreCapsules => {
                self.traduire("Reprendre Voyage", "Resume Journey", "Continuar viaje")
            }
            Action::RecommencerCapsules => {
                self.traduire("Recommencer", "Restart Journey", "Reiniciar viaje")
            }
            Action::Aucune => self.traduire("Indisponible", "Unavailable", "No disponible"),
        }
    }

    // --- Accueil -------------------------------------------------------------
    pub fn accueil(&self) -> Accueil<'static> {
        let (w, h) = self.taille.get();
        Accueil {
            w: w as i32,
            h: h as i32,
            reprise: self.reprendre_principal(),
            infini_choisi: self.selection.get() == INFINI,
            avertissement: self.sauvegardes.borrow().avertissement()
                || self.echec_v3.get()
                || self.lecture_v3.get().etat == EtatV3::Invalide,
            focus: self.focus.get(),
            langue: self.langue.get() as i32,
            version: self.version_pont.borrow().clone(),
            route: self.route_produit.then(|| self.routes().principale),
            secondaire: self.deux_routes(),
            libelle_secondaire: self
                .route_produit
                .then(|| self.nom_route(self.routes().secondaire)),
        }
    }
    pub fn repeindre(&self) {
        let f = self.fenetre.get();
        if f != Fenetre::default() && !self.actif.get() {
            self.systeme.invalider(f);
        }
    }
    pub(super) fn peindre_accueil(&self, dc: Poignee) {
        let photo = self.pont.borrow().image();
        let mut gdi = self.systeme.gdi();
        self.accueil()
            .dessiner(&mut gdi, dc, self.sas_principal(), photo);
    }
    /// Oublie tout ce qui est tenu.
    pub fn relacher(&self) {
        for touche in [
            &self.clic,
            &self.droite,
            &self.avance,
            &self.avance_bis,
            &self.boost,
            &self.lancer,
            &self.lancer_clic,
        ] {
            touche.set(false);
        }
        self.liberer_pad();
        let mut pad = self.clavier_pad.get();
        pad.proteger();
        self.clavier_pad.set(pad);
    }
    fn liberer_pad(&self) {
        for geste in [
            &self.visee_pad,
            &self.avance_pad,
            &self.turbo_pad,
            &self.service_pad,
        ] {
            geste.set(false);
        }
        self.axe_pad.set(Stick::default());
        self.lisse_pad.set(Stick::default());
    }
    /// La croix parcourt six boutons, sans la reprise qui n'existe pas.
    fn orienter_pad(&self, direction: i32) {
        use CibleAccueil as C;
        const ORDRE: [C; 6] = [
            C::Voyage,
            C::Infini,
            C::Nouveau,
            C::Demo,
            C::Aide,
            C::Options,
        ];
        let depart = usize::from(self.selection.get() != VOYAGE);
        let mut i = position(&ORDRE, self.focus.get()).unwrap_or(depart);
        loop {
            i = tourner(i, direction, ORDRE.len());
            if i != 2 || self.deux_routes() {
                break;
            }
        }
        let choix = ORDRE[i];
        self.focus.set(choix);
        if choix == C::Voyage || choix == C::Nouveau {
            self.selection.set(VOYAGE);
        }
        if choix == C::Infini {
            self.selection.set(INFINI);
        }
        self.repeindre();
    }
    pub(super) fn tabuler_titre(&self, sens: i32) {
        use CibleAccueil as C;
        let premiere = if self.selection.get() == VOYAGE {
            C::Voyage
        } else {
            C::Infini
        };
        let boucle = [premiere, C::Nouveau, C::Aide, C::Options, C::Demo];
        let focus = self.focus.get();
        let mut i = 0;
        if focus != C::Aucune {
            i = position(&boucle, focus).unwrap_or(0);
        }
        loop {
            i = tourner(i, sens, boucle.len());
            if i != 1 || self.deux_routes() {
                break;
            }
        }
        self.focus.set(boucle[i]);
        self.repeindre();
    }
    pub(super) fn agir_accueil(&self, cible: CibleAccueil, (x, y): (i32, i32)) {
        let f = self.fenetre.get();
        match cible {
            CibleAccueil::Voyage => self.action(VOYAGE),
            CibleAccueil::Infini => self.action(INFINI),
            CibleAccueil::Nouveau => self.action(NOUVEAU),
            CibleAccueil::Demo => self.action(DEMO),
            CibleAccueil::Aide => {
                let texte = self.traduire(
                    "Dirige la raquette à la souris.\nClic gauche ou Espace : lancer et avancer.\nClic droit ou S : turbo.\nÉchap : pause.",
                    "Move the paddle with the mouse.\nLeft click or Space: serve and move.\nRight click or S: boost.\nEscape: pause.",
                    "Mueve la pala con el ratón.\nClic izquierdo o Espacio: saca y avanza.\nClic derecho o S: turbo.\nEsc: pausa.",
                );
                let titre =
                    self.traduire("Ricochey · Aide", "Ricochey · Help", "Ricochey · Ayuda");
                self.systeme
                    .avertir(f, texte, titre, MB_OK | MB_ICONINFORMATION);
            }
            CibleAccueil::Options => {
                let options = self.systeme.sous_menu(self.systeme.menu_de(f), 1);
                let p = self.systeme.vers_ecran(f, [x, y]);
                self.systeme
                    .ouvrir_menu(options, TPM_LEFTALIGN | TPM_RIGHTBUTTON, p, f);
            }
            CibleAccueil::Aucune => {}
        }
    }
    pub(super) fn confirmer_titre(&self) {
        let choix = match (self.focus.get(), self.selection.get()) {
            (CibleAccueil::Aucune, VOYAGE) => CibleAccueil::Voyage,
            (CibleAccueil::Aucune, _) => CibleAccueil::Infini,
            (focus, _) => focus,
        };
        let l = self.accueil();
        let o = l.options();
        let x = ((o.x + o.w * 0.5) * l.sx()) as i32;
        let y = ((o.y + o.h) * l.sy()) as i32;
        self.agir_accueil(choix, (x, y));
    }

    // --- Manette -------------------------------------------------------------
    pub fn router_pad(&self, etat: &EtatManette, source: u32, active: bool) {
        let mut pad = self.clavier_pad.get();
        let g: Gestes = pad.actualiser(etat, source, active);
        self.clavier_pad.set(pad);
        if self.suite_v3.get() != 0 {
            if g.nouveau_a {
                self.action(REJOUER);
            }
            let mut pad = self.clavier_pad.get();
            pad.proteger();
            return self.clavier_pad.set(pad);
        }
        if !g.disponible {
            return self.liberer_pad();
        }
        if self.presentation.get() {
            if g.nouveau_a
                || g.nouveau_b
                || g.nouveau_menu
                || g.nouveau_y
                || g.nouvelle_action
                || g.direction != 0
                || g.nouvelle_visee
            {
                self.quitter_demo();
            }
            return;
        }
        if !self.actif.get() {
            if g.nouveau_b {
                self.focus.set(CibleAccueil::Aucune);
                return self.repeindre();
            }
            if g.direction != 0 {
                self.orienter_pad(g.direction);
            }
            if g.nouveau_a {
                self.confirmer_titre();
            }
            return;
        }
        let (perdu, victoire) = {
            let jeu = self.jeu.borrow();
            (jeu.perdu(), jeu.victoire())
        };
        if perdu {
            if g.nouveau_a {
                self.action(REJOUER);
            } else if g.nouveau_y {
                self.action(TITRE);
            }
            return;
        }
        if self.pause.get() {
            if g.nouveau_y {
                self.action(TITRE);
            } else if g.nouveau_a || g.nouveau_b || g.nouveau_menu {
                self.action(PAUSE);
            }
            return;
        }
        if g.nouveau_menu {
            return self.action(PAUSE);
        }
        if victoire {
            if g.nouveau_a {
                self.action(REJOUER);
            }
            return;
        }
        self.axe_pad.set(g.axe);
        if g.visee {
            self.visee_pad.set(true);
        }
        self.avance_pad.set(g.avance);
        self.turbo_pad.set(g.turbo);
        self.service_pad.set(self.service_pad.get() | g.service);
    }

    // --- Sauvegardes ---------------------------------------------------------
    pub fn afficher_point(&self) {
        let mut nom = match self.point.get() {
            Some(p) if !terminee(&p) => {
                format!("Reprendre Voyage · sas {}/160", p.section + 1)
            }
            _ => "Commencer Voyage".into(),
        };
        if self.route_produit {
            nom = self.nom_route(self.routes().principale).into();
        }
        nom += "\t1";
        let (s, f) = (&self.systeme, self.fenetre.get());
        let jouer = s.sous_menu(s.menu_de(f), 0);
        if jouer.nul() {
            return;
        }
        s.modifier_ligne(jouer, VOYAGE, MF_BYCOMMAND | MF_STRING, &nom);
        if self.route_produit {
            let autre = format!("{}\tN", self.nom_route(self.routes().secondaire));
            let etat = if self.deux_routes() {
                MF_ENABLED
            } else {
                MF_GRAYED
            };
            s.modifier_ligne(jouer, NOUVEAU, MF_BYCOMMAND | MF_STRING | etat, &autre);
            let etat = if self.routes().principale == Action::Aucune {
                MF_GRAYED
            } else {
                MF_ENABLED
            };
            s.activer(jouer, VOYAGE, MF_BYCOMMAND | etat);
        }
        s.retracer_menu(f);
    }
    fn preparer_file_v3(&self) {
        let mut file = self.file_v3.borrow_mut();
        if file.is_some() || self.jeu.borrow().point_voyage_loot().is_none() {
            return;
        }
        let depot = self.depot_v3.clone();
        let controle = self.controle_reprise.get();
        // Sans fil disponible, le dépôt reste synchrone.
        *file = File::ouvrir(move |p, precedent| {
            // Jamais de délai sur le fil du jeu, même si le rédacteur manque
            // et que le dépôt repasse en direct.
            if controle {
                S::dormir(DELAI_CONTROLE);
            }
            depot.sauver(&p, precedent.as_ref())
        })
        .ok();
    }
    fn file<R>(&self, f: impl FnOnce(&File) -> R) -> Option<R> {
        self.file_v3.borrow().as_ref().map(f)
    }
    pub fn file_occupee(&self) -> bool {
        self.file(File::occupee).unwrap_or(false)
    }
    pub fn file_en_erreur(&self) -> bool {
        self.file(File::erreur).unwrap_or(false)
    }
    fn attendre_v3(&self) {
        if self.file(File::vider) == Some(false) {
            self.echec_v3.set(true);
        }
        if self.echec_v3.get() {
            self.lecture_v3.set(self.depot_v3.lire());
        }
    }
    /// Retient `ordre` tant qu'une écriture est en cours ou en échec. Faux :
    /// l'appelant agit tout de suite.
    pub(super) fn differer_v3(&self, ordre: i32) -> bool {
        if self.suite_v3.get() != 0 {
            if self.avis_v3.get() == AvisSauvegarde::Echec {
                // Après l'erreur affichée, fermer garde l'ancien fichier ; R
                // réessaie la même écriture.
                if ordre == FERMER {
                    return false;
                }
                if ordre == REJOUER && self.file(File::retenter) == Some(true) {
                    self.avis_v3.set(AvisSauvegarde::EnCours);
                    self.afficher_titre_vol();
                }
            } else if ordre == FERMER {
                self.suite_v3.set(FERMER);
            }
            return true;
        }
        if !matches!(ordre, REJOUER | TITRE | INFINI | FERMER)
            || !self.file_occupee() && !self.file_en_erreur()
        {
            return false;
        }
        self.suite_v3.set(ordre);
        self.avis_v3.set(AvisSauvegarde::EnCours);
        self.relacher();
        if self.systeme.capture() == self.fenetre.get() {
            self.systeme.relacher_capture();
        }
        self.taire_vol();
        self.afficher_titre_vol();
        true
    }
    /// Éteint filtre, ambiance et cap du vol.
    fn taire_vol(&self) {
        self.eteindre_filtre();
        self.systeme.son_ambiance(false, false, 0, -1);
        self.systeme.son_voyage(CapSonore::default());
    }
    fn eteindre_filtre(&self) {
        let classique = Variante::Classique;
        self.systeme
            .son_filtre(0., GenreBonus::Brouillard, classique, false);
    }
    /// Appelé à chaque tour de boucle, fenêtre réduite comprise. Le jeu ne
    /// fait aucun pas pendant l'attente : rien ne remplit la file entre ce
    /// contrôle et la suite.
    pub fn avancer_attente_v3(&self) {
        let suite = self.suite_v3.get();
        if suite == 0 || self.avis_v3.get() == AvisSauvegarde::Echec || self.file_occupee() {
            return;
        }
        if self.file_en_erreur() {
            self.echec_v3.set(true);
            self.avis_v3.set(AvisSauvegarde::Echec);
            return self.afficher_titre_vol();
        }
        // Un nouveau vol prend le format réel de la fenêtre ; réduite, elle
        // annonce (0, 0). Le retour au titre et la fermeture restent permis.
        let (w, h) = self.taille.get();
        if (suite == REJOUER || suite == INFINI) && (w == 0 || h == 0) {
            return;
        }
        self.suite_v3.set(0);
        self.avis_v3.set(AvisSauvegarde::Aucun);
        self.echec_v3.set(false);
        if suite == FERMER {
            return self.systeme.detruire_fenetre(self.fenetre.get());
        }
        self.action(suite);
        if self.actif.get() {
            self.afficher_titre_vol();
        }
    }
    pub fn afficher_titre_vol(&self) {
        let f = self.fenetre.get();
        if self.suite_v3.get() != 0 {
            let avis = texte_sauvegarde(self.avis_v3.get(), self.langue.get());
            let attente = format!("{avis} · {TITRE_PONT}");
            return self.systeme.titrer(f, &attente);
        }
        let mut nom = String::from(TITRE_PONT);
        nom += if self.controle_reprise.get() && self.file_occupee() {
            " · ECRITURE EN COURS · "
        } else {
            " · "
        };
        {
            let jeu = self.jeu.borrow();
            let e = jeu.etat();
            nom += if self.pause.get() {
                "PAUSE · "
            } else if jeu.victoire() {
                "VICTOIRE · "
            } else if jeu.perdu() {
                "FIN · "
            } else {
                ""
            };
            nom += if self.presentation.get() {
                "Démonstration"
            } else if jeu.arcade() {
                "Voyage"
            } else if jeu.mode() == Mode::INFINI {
                "Infini"
            } else {
                "Épisode 1"
            };
            nom += &format!(" · {} · ", nom_section(&jeu));
            if jeu.arcade() {
                nom += &format!("Chapitre {}/7 · ", jeu.chapitre(e.stage) + 1);
            }
            nom += &format!("Section {}", e.stage + 1);
            if jeu.arcade() {
                nom += "/160";
            }
            nom += if jeu.ferro() {
                " · Score FERRO 2 "
            } else {
                " · Score classique "
            };
            nom += &format!("{} · Vies {}", e.score, e.lives);
            nom += match self.rendu.borrow().as_ref().map(Moteur::warp) {
                None => "",
                Some(true) => " · WARP",
                Some(false) => " · Direct3D",
            };
            if boss::est_boss(jeu.section()) {
                let requis = boss::requis(jeu.section());
                nom += &format!(" · Sceaux {}/{requis}", jeu.noyaux_detruits());
            }
            if e.ball_stuck && self.actif.get() {
                nom += " · Lance la bille pour avancer";
            } else if jeu.choc_coque() > 0.08 {
                nom += " · Impact coque : turbo coupé";
            }
        }
        if self.file_en_erreur() {
            self.echec_v3.set(true);
        }
        if self.sauvegardes.borrow().avertissement() || self.echec_v3.get() {
            nom += " · Point de Voyage non sauvegardé";
        }
        self.systeme.titrer(f, &nom);
    }
    fn enregistrer(&self) {
        if !self.actif.get() || self.presentation.get() || !self.jeu.borrow().voyage_long() {
            return;
        }
        let capsules = self.jeu.borrow().point_voyage_loot().copied();
        if self.route_produit
            && let Some(p) = capsules
        {
            let precedent = self.lecture_v3.get().point;
            if Some(p) == precedent {
                return;
            }
            // `lecture_v3` suit la dernière demande en vol. Le dépôt compare
            // toujours son prédécesseur avec le fichier réellement présent.
            let en_vol = self.file(|f| (f.proposer_en_vol(p, precedent), f.erreur()));
            let retenu = match en_vol {
                None if self.echec_v3.get() => return,
                None => self.depot_v3.sauver(&p, precedent.as_ref()),
                Some((retenu, _)) => retenu,
            };
            let erreur = en_vol.is_some_and(|(_, erreur)| erreur);
            self.echec_v3.set(!retenu || erreur);
            if retenu {
                let etat = if terminee(&p.reprise) {
                    EtatV3::Termine
                } else {
                    EtatV3::Actif
                };
                self.lecture_v3.set(Lecture {
                    etat,
                    point: Some(p),
                });
            }
            self.afficher_point();
            if self.controle_reprise.get() {
                self.afficher_titre_vol();
            }
            return;
        }
        let candidate = self.jeu.borrow().sauvegarde_voyage();
        let accepte = self.sauvegardes.borrow().proposer(candidate);
        if accepte {
            self.point.set(Some(candidate));
            self.afficher_point();
        }
    }

    // --- Départs ---------------------------------------------------------------
    /// Réglages communs à tous les départs.
    fn activer(&self) {
        *self.effets.borrow_mut() = Effets::default();
        self.pause.set(false);
        self.actif.set(true);
        self.relacher();
        self.focus.set(CibleAccueil::Aucune);
    }
    /// Graine imposée par un essai, fenêtre cachée.
    fn graine_essai(&self) -> u64 {
        let graine = self.graine_recette.get();
        if self.taille_capture.get() && !self.systeme.est_visible(self.fenetre.get()) {
            graine
        } else {
            0
        }
    }
    fn commencer(&self, quoi: i32, neuf: bool) {
        self.suivi_sas_mobile.set(VueSasMobile::default());
        let taille @ (w, h) = self.taille.get();
        let point = self.point.get();
        let reprendre = quoi == VOYAGE && !neuf && en_cours(point);
        let ok = if quoi == VOYAGE {
            lancer_voyage(&mut self.jeu.borrow_mut(), point.as_ref(), neuf, taille)
        } else {
            *self.jeu.borrow_mut() = partie_ferro(w, h);
            let graine = if self.graine_recette.get() != 0 {
                self.graine_essai()
            } else {
                0
            };
            let mut jeu = self.jeu.borrow_mut();
            if graine != 0 {
                jeu.demarrer_infini(graine, 0, 1)
            } else {
                jeu.demarrer(Mode::INFINI, 0, 1)
            }
        };
        if !ok {
            return;
        }
        let rapide = self.croisiere.borrow().rapide;
        self.jeu.borrow_mut().croisiere_rapide(rapide);
        self.activer();
        self.selection.set(quoi);
        if quoi == VOYAGE && !reprendre {
            self.enregistrer();
        }
        self.eteindre_filtre();
        self.systeme.son_lancer();
    }
    fn activer_voyage(&self) {
        self.preparer_file_v3();
        self.suivi_sas_mobile.set(VueSasMobile::default());
        let rapide = self.croisiere.borrow().rapide;
        self.jeu.borrow_mut().croisiere_rapide(rapide);
        self.activer();
        self.selection.set(VOYAGE);
        self.afficher_point();
        if self.controle_reprise.get() {
            self.afficher_titre_vol();
        }
        self.eteindre_filtre();
        self.systeme.son_lancer();
    }
    /// `confirme` : le Voyage terminé que le joueur accepte d'archiver.
    fn choisir_voyage(&self, choix: Action, confirme: Option<Point>) -> bool {
        self.attendre_v3();
        self.lecture_v3.set(self.depot_v3.lire());
        if !self.routes().autorise(choix) {
            return false;
        }
        let taille @ (w, h) = self.taille.get();
        let v3 = self.lecture_v3.get().point;
        match choix {
            Action::ReprendreAncien => {
                let point = self.point.get();
                if point.is_none()
                    || !lancer_voyage(&mut self.jeu.borrow_mut(), point.as_ref(), false, taille)
                {
                    return false;
                }
            }
            Action::ReprendreCapsules => {
                let mut reprise = partie_classique();
                reprise.fenetre(w.into(), h.into());
                if !v3.is_some_and(|p| reprise.reprendre_voyage_loot(&p)) {
                    return false;
                }
                *self.jeu.borrow_mut() = reprise;
            }
            _ => {
                let recommence = choix == Action::RecommencerCapsules;
                if recommence && (confirme.is_none() || v3 != confirme) {
                    return false;
                }
                let mut graine = 0;
                if self.taille_capture.get() {
                    graine = self.graine_essai();
                }
                if graine == 0 {
                    let haut = u64::from(self.systeme.hasard());
                    graine = haut << 32 | u64::from(self.systeme.hasard());
                    graine = graine.max(1);
                }
                let mut neuf = partie_classique();
                neuf.fenetre(w.into(), h.into());
                if !neuf.demarrer_voyage_loot(true, false, graine) {
                    return false;
                }
                let Some(p) = neuf.point_voyage_loot().copied() else {
                    return false;
                };
                let ok = match confirme {
                    Some(ancien) if recommence => self.depot_v3.renouveler(&ancien, &p, true),
                    _ => self.depot_v3.sauver(&p, None),
                };
                if !ok {
                    self.echec_v3.set(true);
                    return false;
                }
                self.lecture_v3.set(Lecture {
                    etat: EtatV3::Actif,
                    point: Some(p),
                });
                *self.jeu.borrow_mut() = neuf;
            }
        }
        self.echec_v3.set(false);
        self.activer_voyage();
        true
    }
    fn action_voyage_produit(&self, choix: Action) {
        if choix == Action::Aucune {
            return;
        }
        self.attendre_v3();
        let lecture = self.depot_v3.lire();
        if !orienter(en_cours(self.point.get()), lecture.etat).autorise(choix) {
            self.lecture_v3.set(lecture);
            self.afficher_point();
            return self.repeindre();
        }
        let recommence = choix == Action::RecommencerCapsules;
        if recommence {
            let question = self.traduire(
                "Archiver le Voyage terminé et repartir du premier sas ?",
                "Archive the completed Journey and start from the first airlock?",
                "¿Archivar el viaje terminado y empezar desde la primera esclusa?",
            );
            if !self.confirmer(question, self.nom_route(choix)) {
                return;
            }
        }
        if !self.choisir_voyage(choix, lecture.point.filter(|_| recommence)) {
            self.afficher_point();
            self.repeindre();
        }
    }
    fn confirmer(&self, question: &str, titre: &str) -> bool {
        let genre = MB_ICONQUESTION | MB_YESNO | MB_DEFBUTTON2;
        self.systeme
            .avertir(self.fenetre.get(), question, titre, genre)
            == IDYES
    }
    fn commencer_demo(&self) {
        if self.actif.get() {
            return;
        }
        // Comme Infini : dimensions de la fenêtre et croisière du joueur.
        let (w, h) = self.taille.get();
        let rapide = self.croisiere.borrow().rapide;
        *self.jeu.borrow_mut() = partie_ferro(w, h);
        if !self.jeu.borrow_mut().demarrer_presentation(1, rapide) {
            return;
        }
        self.realisateur.borrow_mut().nouveau();
        self.presentation.set(true);
        self.activer();
        self.systeme.son_lancer();
    }
    pub fn revenir_titre(&self) {
        if !self.actif.get() {
            return;
        }
        self.presentation.set(false);
        self.actif.set(false);
        self.pause.set(false);
        let f = self.fenetre.get();
        if self.systeme.capture() == f {
            self.systeme.relacher_capture();
        }
        self.attendre_v3();
        if self.route_produit {
            self.lecture_v3.set(self.depot_v3.lire());
            self.afficher_point();
        }
        self.focus.set(CibleAccueil::Aucune);
        self.relacher();
        *self.effets.borrow_mut() = Effets::default();
        self.taire_vol();
        // GDI ne reprend la fenêtre qu'une fois DXGI parti.
        let rendu = self.rendu.borrow_mut().take();
        drop(rendu);
        self.cockpit.borrow_mut().invalider();
        self.systeme.titrer(f, TITRE_PONT);
        self.repeindre();
    }
    pub(super) fn quitter_demo(&self) {
        if self.presentation.get() {
            self.revenir_titre();
        }
    }

    // --- Commandes du menu et du clavier ---------------------------------------
    pub fn action(&self, n: i32) {
        if self.differer_v3(n) {
            return;
        }
        let (s, f) = (&self.systeme, self.fenetre.get());
        if (LANGUE_FR..=LANGUE_ES).contains(&n) {
            self.langue.set(match n - LANGUE_FR {
                1 => LangueAide::Anglais,
                2 => LangueAide::Espagnol,
                _ => LangueAide::Francais,
            });
            let langues = s.sous_menu(s.sous_menu(s.menu_de(f), 1), 3);
            if !langues.nul() {
                s.cocher_parmi(langues, [LANGUE_FR, LANGUE_ES], n);
            }
            return self.repeindre();
        }
        if n == CROISIERE {
            let prochain = !self.croisiere.borrow().rapide;
            if !self.croisiere.borrow().sauver(prochain) {
                s.avertir(
                    f,
                    "Le choix de croisière n’a pas pu être enregistré.",
                    "Ricochey FERRO",
                    MB_OK | MB_ICONWARNING,
                );
                return;
            }
            // La prochaine partie lit le choix ; rien ne change en plein vol.
            self.croisiere.borrow_mut().rapide = prochain;
            return self.cocher(CROISIERE, prochain);
        }
        if self.presentation.get() {
            return self.quitter_demo();
        }
        match n {
            TITRE => return self.revenir_titre(),
            DEMO => return self.commencer_demo(),
            VOYAGE | NOUVEAU if self.route_produit => {
                if !self.actif.get() {
                    let r = self.routes();
                    self.action_voyage_produit(if n == VOYAGE {
                        r.principale
                    } else {
                        r.secondaire
                    });
                }
                return;
            }
            VOYAGE | INFINI => self.commencer(n, false),
            NOUVEAU => self.nouveau_voyage(),
            REJOUER if self.actif.get() => self.rejouer(),
            PAUSE if self.actif.get() => {
                if self.jeu.borrow().perdu() {
                    return;
                }
                self.pause.set(!self.pause.get());
                self.relacher();
                if self.pause.get() {
                    self.eteindre_filtre();
                }
            }
            CONFORT => {
                let confort = !self.confort.get();
                self.confort.set(confort);
                if confort {
                    self.eteindre_filtre();
                }
                self.cocher(CONFORT, confort);
            }
            MUET => {
                let muet = !self.muet.get();
                self.muet.set(muet);
                if muet {
                    s.son_volumes(0., 0.);
                } else {
                    s.son_volumes(0.7, 0.55);
                }
                self.cocher(MUET, muet);
            }
            _ => {}
        }
    }
    fn cocher(&self, ligne: i32, oui: bool) {
        let menu = self.systeme.menu_de(self.fenetre.get());
        let etat = if oui { MF_CHECKED } else { MF_UNCHECKED };
        self.systeme.cocher(menu, ligne, MF_BYCOMMAND | etat);
    }
    /// Hors du produit, un Voyage neuf remplace le point du même barème.
    fn nouveau_voyage(&self) {
        if let Some(p) = self.point.get().filter(|p| !terminee(p)) {
            let question = if p.bareme == 1 {
                self.traduire(
                    "Le Voyage classique sera conservé. Commencer un nouveau Voyage FERRO 2 ?",
                    "The classic Journey will be kept. Start a new FERRO 2 Journey?",
                    "Se conservará el Viaje clásico. ¿Empezar un nuevo Viaje FERRO 2?",
                )
            } else {
                self.traduire(
                    "Le point de reprise FERRO 2 sera remplacé. Recommencer à partir du premier sas ?",
                    "This will replace your FERRO 2 checkpoint. Start from the first airlock?",
                    "Se sustituirá tu punto de control FERRO 2. ¿Empezar desde la primera esclusa?",
                )
            };
            let titre = self.traduire("Nouveau Voyage", "New Journey", "Nuevo Viaje");
            if !self.confirmer(question, titre) {
                return;
            }
        }
        self.commencer(VOYAGE, true);
    }
    fn rejouer(&self) {
        let (long, capsules, victoire, infini) = {
            let jeu = self.jeu.borrow();
            (
                jeu.voyage_long(),
                jeu.point_voyage_loot().is_some(),
                jeu.victoire(),
                jeu.mode() == Mode::INFINI,
            )
        };
        if long && self.route_produit {
            self.action_voyage_produit(match (capsules, victoire) {
                (true, true) => Action::RecommencerCapsules,
                (true, false) => Action::ReprendreCapsules,
                (false, _) => Action::ReprendreAncien,
            });
        } else if long {
            self.commencer(VOYAGE, false);
        } else if infini {
            // Seul un nouveau vol prend le format de la fenêtre.
            self.commencer(INFINI, false);
        } else {
            self.jeu.borrow_mut().rejouer();
            *self.effets.borrow_mut() = Effets::default();
            self.pause.set(false);
            self.relacher();
        }
    }

    // --- Un pas et une image -----------------------------------------------------
    fn musique_jeu(&self, jeu: &Partie) {
        if self.pause.get() {
            return;
        }
        let en_vol = self.actif.get() && !jeu.perdu() && !jeu.victoire();
        let atelier = if en_vol {
            jeu.section().theme.atelier_musical
        } else {
            -1
        };
        if atelier >= 0 {
            return self.systeme.son_infini(atelier);
        }
        let e = jeu.etat();
        self.systeme.son_voyage(CapSonore {
            actif: jeu.arcade() && (en_vol || jeu.victoire()),
            cibles: jeu.cibles_arcade(),
            etape: jeu.chapitre(e.stage),
            arrivee: jeu.victoire(),
            turbo: jeu.boost() > 0.38,
            inverse: e.pierce_time > 0.,
            polarite: jeu.polarite(),
        });
    }
    fn commandes(&self) -> Commandes {
        let mut c = self.entree.get();
        if self.visee_pad.get() {
            let vise = self.axe_pad.get().courbe();
            let lisse = self.lisse_pad.get().suivre(vise, 1. / 120.);
            self.lisse_pad.set(lisse);
            c.absolue = false;
            c.x = lisse.x as f32 * Stick::GAIN;
            c.y = lisse.y as f32 * Stick::GAIN;
        } else {
            let ((x, y), (w, h)) = (self.souris.get(), self.taille.get());
            souris(&mut c, x.into(), y.into(), w.into(), h.into());
        }
        c.avance = self.clic.get()
            || self.avance.get()
            || self.avance_bis.get()
            || self.avance_pad.get();
        c.turbo = self.droite.get() || self.boost.get() || self.turbo_pad.get();
        let lancers = [&self.lancer, &self.lancer_clic, &self.service_pad];
        c.lancer = lancers.iter().any(|l| l.get());
        lancers.iter().for_each(|l| l.set(false));
        c
    }
    /// Un pas de 1/120 s. Faux quand rien n'a bougé : attente, pause, fin.
    pub fn pas(&self) -> bool {
        if self.suite_v3.get() != 0 || !self.actif.get() || self.pause.get() {
            return false;
        }
        let (fini, obstruee) = {
            let jeu = self.jeu.borrow();
            let demo = self.presentation.get();
            let fini = jeu.victoire() || jeu.perdu();
            (fini, demo && !fini && jeu.obstruction_demo().is_some())
        };
        if fini {
            return false;
        }
        if obstruee {
            self.quitter_demo();
            return false;
        }
        let presentation = self.presentation.get();
        let entree = if presentation {
            self.jeu.borrow().pilote_presentation()
        } else {
            self.commandes()
        };
        self.entree.set(entree);
        let (cibles, salle, change) = {
            let mut jeu = self.jeu.borrow_mut();
            let (cibles, salle) = (jeu.cibles_arcade(), jeu.etat().stage);
            jeu.pas(&entree);
            let change = jeu.etat().stage != salle || jeu.victoire();
            (cibles, salle, jeu.voyage_long() && change)
        };
        if change {
            self.enregistrer();
        }
        let confort = self.confort.get();
        let finie = {
            let jeu = self.jeu.borrow();
            let mut effets = self.effets.borrow_mut();
            if jeu.arcade() {
                if jeu.cibles_arcade() != cibles {
                    effets.accent_arcade(GenreBonus::Double);
                } else if jeu.chapitre(jeu.etat().stage) != jeu.chapitre(salle) {
                    effets.accent_arcade(GenreBonus::Bouclier);
                }
            }
            let neon = scene::palette_neon(&jeu.section().theme, false);
            effets.pas(&jeu, neon, confort);
            if presentation {
                let (w, h) = self.taille.get();
                let vision = effets.dose_capsule(confort) > 0.001;
                let mut plan = self.realisateur.borrow_mut();
                plan.pas(&jeu, true, confort, w.into(), h.into(), vision);
            }
            let turbo = entree.turbo && turbo_actif(&jeu);
            let cibles = if jeu.arcade() {
                jeu.cibles_arcade()
            } else {
                -1
            };
            let fini = jeu.victoire() || jeu.perdu();
            let s = &self.systeme;
            s.son_ambiance(true, turbo, jeu.etat().lives, cibles);
            s.son_pas(&jeu, turbo);
            let dose = if fini {
                0.
            } else {
                effets.deformation_son(confort)
            };
            s.son_filtre(dose, effets.capsule_son, Variante::Classique, confort);
            self.musique_jeu(&jeu);
            fini || jeu.etat().tick >= i64::from(120 * SECONDES_PRESENTATION)
        };
        if presentation && finie {
            self.quitter_demo();
        }
        true
    }
    pub fn en_dessin(&self) -> bool {
        self.dessin.get()
    }
    /// Une image. `ecoule` en secondes depuis la précédente ; `cockpit`,
    /// `presenter` et `ferrures` ne sont faux que dans les essais.
    pub fn dessiner(
        &self,
        ecoule: f32,
        cockpit: bool,
        presenter: bool,
        ferrures: bool,
    ) -> Result<(), Echec> {
        self.dessin.set(true);
        let r = self.dessiner_image(ecoule, cockpit, presenter, ferrures);
        self.dessin.set(false);
        r
    }
    fn dessiner_image(
        &self,
        ecoule: f32,
        avec_cockpit: bool,
        presenter: bool,
        ferrures: bool,
    ) -> Result<(), Echec> {
        let mut rendu = self.rendu.borrow_mut();
        let Some(rendu) = rendu.as_mut() else {
            return Err("Moteur Direct3D absent".into());
        };
        let jeu = &*self.jeu.borrow();
        let effets = &*self.effets.borrow();
        let mut cadre = self.cadre.borrow_mut();
        let cadre = &mut *cadre;
        let (w, h) = self.taille.get();
        let (confort, pause) = (self.confort.get(), self.pause.get());
        let presentation = self.presentation.get();
        rendu.dimensionner(w, h)?;
        // La fenêtre et le tableau de bord changent de taille ; le vaisseau
        // garde celle de son départ, même en pause ou au bilan.
        let jeu_normal = self.actif.get() && !presentation;
        let mut suivi = self.suivi_sas_mobile.get();
        if !jeu_normal || self.gabarit_sas_mobile.get() != jeu.monde() {
            suivi = VueSasMobile::default();
        }
        self.gabarit_sas_mobile.set(jeu.monde());
        let options = Options {
            confort,
            ajuster_portrait: jeu_normal,
            ..Options::default()
        };
        let suivre = jeu_normal.then_some(&mut suivi);
        cadre.construire(jeu, w as f32, h as f32, &options, Some(effets), suivre);
        self.suivi_sas_mobile.set(suivi);
        let audio = self.systeme.son_phase();
        let vibre = audio.audible
            && self.actif.get()
            && !self.muet.get()
            && !pause
            && !confort
            && !jeu.victoire()
            && !jeu.perdu();
        if vibre {
            self.dernier_temps.set(audio.temps);
            self.derniere_mesure.set(audio.mesure);
        }
        let vers = if vibre { 1. } else { 0. };
        self.tempo.set(if confort {
            0.
        } else {
            lerp_std(self.tempo.get(), vers, borner(ecoule * 8., 0., 1.))
        });
        cadre.reflet.rythme = V4([
            self.dernier_temps.get(),
            self.derniere_mesure.get(),
            self.tempo.get(),
            0.,
        ]);
        let lampe = effets.lumiere(confort);
        rendu.lumiere(lampe.position, lampe.teinte);
        if avec_cockpit {
            let demande = self.droite.get() || self.boost.get() || self.turbo_pad.get();
            let vue = Affichage {
                nom: nom_section(jeu).to_owned(),
                portrait: h > w,
                confort,
                turbo: demande && turbo_actif(jeu),
                pause,
                demo: presentation,
                langue: self.langue.get(),
            };
            let mut etat = cockpit_etat(jeu, vue);
            etat.sauvegarde = self.avis_v3.get();
            let mut tableau = self.cockpit.borrow_mut();
            if tableau.tracer(&etat)? {
                let (w, h) = (tableau.largeur(), tableau.hauteur());
                rendu.charger_cockpit(w, h, tableau.image())?;
            }
        }
        let mut volume = volume_capsule(cadre, effets, confort, true, true, true);
        if effets.capsule_active() && effets.capsule_son == GenreBonus::RealiteBleue {
            let audio = self.systeme.son_phase();
            let basses = if audio.audible { audio.basses } else { 0. };
            let [dose, age, ..] = volume.dose.0;
            volume.glyphes = V4([dose, age, audio.temps, basses]);
        }
        if effets.capsule_active() {
            cadre.reflet.arcade.0[0] = 0.;
            cadre.reflet.optique = V4::default();
        }
        let oeil = sas::oeil(cadre, effets, confort, Plateforme::Windows);
        let vision = refraction(cadre, jeu, effets, confort, true);
        if presentation
            && !confort
            && realisation::format(w.into(), h.into())
            && effets.dose_capsule(false) <= 0.001
        {
            // Charger avant la première coupe, sans effet sur la simulation.
            rendu.preparer_exterieur_demo();
            let plan = self.realisateur.borrow().plan;
            let z = realisation::position_navette(jeu);
            if rendu.rendre_exterieur_demo(cadre, &plan, z, avec_cockpit, presenter)? {
                return Ok(());
            }
        }
        let image = Image {
            cockpit: avec_cockpit,
            presenter,
            ferrures,
            volume,
            oeil: &oeil,
            vision,
            ..Image::default()
        };
        rendu.rendre(cadre, &image)?;
        Ok(())
    }

    // --- Moteur et essais ----------------------------------------------------
    /// Moteur Direct3D de `fenetre`, ou hors écran sans elle.
    pub fn creer_rendu(&self, fenetre: Fenetre, warp: bool) -> Result<(), Echec> {
        let racine = super::ressources(&self.systeme)?;
        let reglages = crate::rendu_dx::Reglages::default();
        let m = Moteur::nouveau(self.systeme.d3d(), fenetre.0, warp, &racine, reglages)?;
        *self.rendu.borrow_mut() = Some(m);
        Ok(())
    }
    pub fn sans_rendu(&self) -> bool {
        self.rendu.borrow().is_none()
    }
    pub fn rendu_warp(&self) -> bool {
        self.rendu.borrow().as_ref().is_some_and(Moteur::warp)
    }
    pub fn croisiere_rapide(&self) -> bool {
        self.croisiere.borrow().rapide
    }
    /// État entier de l'application, pour le banc.
    #[cfg(any(test, feature = "essais"))]
    pub fn releve(&self) -> Vec<u64> {
        let b = |c: &Cell<bool>| u64::from(c.get());
        let i = |x: i32| x as u32 as u64;
        let r = |x: f32| u64::from(x.to_bits());
        let d = |x: f64| x.to_bits();
        let l = self.lecture_v3.get();
        let (jeu, effets) = (self.jeu.borrow(), self.effets.borrow());
        let (e, c) = (jeu.etat(), self.entree.get());
        let (axe, lisse, monde) = (self.axe_pad.get(), self.lisse_pad.get(), jeu.monde());
        let ((x, y), (w, h)) = (self.souris.get(), self.taille.get());
        let suivi = self.suivi_sas_mobile.get();
        let mut v = vec![
            i(self.suite_v3.get()),
            i(self.avis_v3.get() as i32),
            b(&self.echec_v3),
            i(l.etat as i32),
            b(&self.pause),
            b(&self.confort),
            b(&self.muet),
            b(&self.actif),
            b(&self.presentation),
            u64::from(self.croisiere_rapide()),
            i(self.selection.get()),
            i(self.langue.get() as i32),
            i(self.focus.get() as i32),
            d(axe.x),
            d(axe.y),
            d(lisse.x),
            d(lisse.y),
            b(&self.visee_pad),
            b(&self.avance_pad),
            b(&self.turbo_pad),
            b(&self.service_pad),
            b(&self.clic),
            b(&self.droite),
            b(&self.avance),
            b(&self.avance_bis),
            b(&self.boost),
            b(&self.lancer),
            b(&self.lancer_clic),
            r(self.tempo.get()),
            r(self.dernier_temps.get()),
            r(self.derniere_mesure.get()),
            i(x),
            i(y),
            w.into(),
            h.into(),
            u64::from(self.sans_rendu()),
            u64::from(self.file_v3.borrow().is_some()),
            r(c.x),
            r(c.y),
            u64::from(c.absolue),
            u64::from(c.avance),
            u64::from(c.turbo),
            u64::from(c.lancer),
            d(monde.x),
            d(monde.y),
            e.tick as u64,
            d(e.travel),
            r(e.speed),
            i(e.stage),
            i(e.score),
            i(e.lives),
            d(e.paddle[0]),
            d(e.paddle[1]),
            d(e.ball[0]),
            d(e.ball[1]),
            r(e.ball_depth),
            u64::from(e.ball_stuck),
            u64::from(jeu.ferro()),
            r(effets.dose_capsule(false)),
            i(suivi.section),
            d(suivi.pose.z),
        ];
        let reprise = |v: &mut Vec<u64>, p: Option<Reprise>| {
            v.push(u64::from(p.is_some()));
            let p = p.unwrap_or_default();
            v.extend([i(p.section), i(p.polarite), i(p.score), i(p.vies)]);
            v.extend([p.tick as u64, u64::from(p.bouclier), i(p.bareme)]);
        };
        reprise(&mut v, self.point.get());
        for p in [l.point, jeu.point_voyage_loot().copied()] {
            reprise(&mut v, p.map(|p| p.reprise));
            v.push(p.map_or(0, |p| p.graine));
        }
        v
    }
}
fn turbo_actif(jeu: &Partie) -> bool {
    jeu.boost() > 0.02 && jeu.choc_coque() <= 0.08 && !jeu.etat().ball_stuck
}
pub(super) fn nom_section(jeu: &Partie) -> &str {
    &jeu.section().nom
}
fn position(liste: &[CibleAccueil], cible: CibleAccueil) -> Option<usize> {
    liste.iter().position(|c| *c == cible)
}
/// Case suivante dans un cercle de `n` ; `sens` vaut -1 ou 1.
fn tourner(i: usize, sens: i32, n: usize) -> usize {
    (i as i32 + sens).rem_euclid(n as i32) as usize
}
/// Aucune manette : ce que rend `XInput::echantillon` sans elle.
pub const SANS_MANETTE: u32 = MANETTES;
