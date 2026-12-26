//! Menus et tableau de bord Mac (`Menu.mm` du client C1, options
//! `RICOCHEY_CANDIDAT_VOYAGE`, `RICOCHEY_VOYAGE_VIRAGE` et `RICOCHEY_QA`).
//!
//! Les dimensions virtuelles servent au dessin et aux zones de clic, en
//! points depuis le coin haut gauche. Mêmes appels CoreGraphics et CoreText
//! que l'original : `controles/comparer-menu-mac.sh` compare les pixels.
mod cockpit;
mod pages;
mod pieces;
pub mod quartz;
pub mod toile;
pub mod verre;
mod vol;

pub use quartz::{Contexte, Rect};
pub use toile::Toile;
pub use vol::{focale_affichee, titre_voyage};

use ricochey::consigne::Rappel;
use ricochey::modes::{Edition, Mode, peut_demarrer};
use ricochey::niveaux::episode_present;
use ricochey::nombres::max_std;
use ricochey::partie::Partie;
use ricochey::route_voyage::{self, EtatV3, Porte};
use ricochey::simulation::{Evenement, PAS, genre};
use toile::{Canevas, borner, plus_petit};

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, PartialOrd, Ord)]
pub enum Ecran {
    #[default]
    Titre,
    Carte,
    Options,
    Aide,
    Jeu,
    Pause,
    Fin,
    Victoire,
}
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Vol {
    #[default]
    Voyage,
    Infini,
}
/// Ce qu'un clic ou une validation au clavier demande à l'hôte. L'ordre est
/// celui de l'original.
#[repr(i32)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Action {
    #[default]
    Aucune,
    Mode,
    Jouer,
    Arcade,
    Carte,
    CarteJouer,
    Options,
    Aide,
    Retour,
    Orientation,
    Pause,
    Reprendre,
    Rejouer,
    Menu,
    Difficulte,
    Effets,
    Musique,
    SonActif,
    MusiqueActive,
    Sensibilite,
    Confort,
    Palette,
    PleinEcran,
    GrandHUD,
    Langue,
    MiseAJour,
    Infini,
    NouveauVoyage,
    Demonstration,
    CroisiereRapide,
    VoyageV3,
}
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Clic {
    pub action: Action,
    /// Mode 0..3, CarteJouer 0..49, Effets et Musique 0..100, Difficulte
    /// 0..2 ; -1 sur une glissière, jusqu'au clic qui lit sa position.
    pub valeur: i32,
}

/// Ce que l'hôte donne à afficher.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Etat {
    /// Échelle de score annoncée, sans conversion des records.
    pub bareme_score: i32,
    pub ecran: Ecran,
    /// Catalogue ou profil interne, pas la sélection du titre.
    pub mode: i32,
    pub vol: Vol,
    pub records: [i32; 5],
    /// Sections terminées par épisode.
    pub termines: [i32; 3],
    pub difficulte: i32,
    pub effets: i32,
    pub musique: i32,
    pub langue: i32,
    pub sensibilite: i32,
    pub son_actif: bool,
    pub musique_active: bool,
    pub confort: bool,
    pub palette: bool,
    pub plein_ecran: bool,
    pub grand_hud: bool,
    pub nouveau_record: bool,
    pub infini: bool,
    pub avance: bool,
    pub boost: bool,
    pub demo: bool,
    pub croisiere_rapide: bool,
    pub plan_exterieur_demo: bool,
    pub reduire_transparence: bool,
    pub aide_en_pause: bool,
    pub reprise_voyage: i32,
    pub voyage_non_sauve: bool,
    pub route_voyage_v3: bool,
    pub nature_voyage_v3: EtatV3,
    pub sas_voyage_v3: i32,
    /// Port d'essai des capsules : ni choix par défaut, ni sauvegarde publiée.
    pub proposer_voyage_v3: bool,
    pub reprise_voyage_v3: i32,
}
impl Default for Etat {
    fn default() -> Self {
        Self {
            bareme_score: 1,
            ecran: Ecran::Titre,
            mode: 0,
            vol: Vol::Voyage,
            records: [0; 5],
            termines: [0; 3],
            difficulte: 1,
            effets: 100,
            musique: 100,
            langue: 0,
            sensibilite: 100,
            son_actif: true,
            musique_active: true,
            confort: false,
            palette: false,
            plein_ecran: false,
            grand_hud: false,
            nouveau_record: false,
            infini: true,
            avance: false,
            boost: false,
            demo: false,
            croisiere_rapide: false,
            plan_exterieur_demo: false,
            reduire_transparence: false,
            aide_en_pause: false,
            reprise_voyage: -1,
            voyage_non_sauve: false,
            route_voyage_v3: false,
            nature_voyage_v3: EtatV3::Absent,
            sas_voyage_v3: -1,
            proposer_voyage_v3: false,
            reprise_voyage_v3: -1,
        }
    }
}
impl Etat {
    pub fn porte_voyage(&self) -> Porte {
        route_voyage::orienter(self.reprise_voyage >= 0, self.nature_voyage_v3)
    }
    /// Vrai si le mode courant peut démarrer dans cette édition du jeu.
    pub fn disponible(&self, edition: Edition) -> bool {
        (0..=4).contains(&self.mode)
            && peut_demarrer(Mode(self.mode as u8), self.infini, edition, episode_present)
    }
    pub fn orienter_vol(&mut self, direction: i32) {
        if direction < 0 {
            self.vol = Vol::Voyage;
        }
        if direction > 0 && self.infini {
            self.vol = Vol::Infini;
        }
    }
    pub fn confirmer_vol(&self) -> Clic {
        if self.vol == Vol::Infini && self.infini {
            return Clic {
                action: Action::Infini,
                valeur: 0,
            };
        }
        if !self.route_voyage_v3 {
            return Clic {
                action: Action::Arcade,
                valeur: 0,
            };
        }
        let choix = self.porte_voyage().principale;
        Clic {
            action: if choix == route_voyage::Action::Aucune {
                Action::Aucune
            } else {
                Action::Arcade
            },
            valeur: choix as i32,
        }
    }
    /// Sens demandé par un stick : à gauche ou en haut le Voyage (-1), à
    /// droite ou en bas l'Infini (1).
    pub fn direction_vol(x: f64, y: f64) -> i32 {
        let abs = |v: f64| if v >= 0. { v } else { -v };
        if abs(x) >= abs(y) {
            return if x > 0.55 {
                1
            } else if x < -0.55 {
                -1
            } else {
                0
            };
        }
        if y < -0.55 {
            1
        } else if y > 0.55 {
            -1
        } else {
            0
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Zone {
    pub rect: Rect,
    pub clic: Clic,
}
/// Zones cliquables d'une page en cours de dessin.
struct Zones<'a>(&'a mut Vec<Zone>);
impl Zones<'_> {
    fn ajouter(&mut self, rect: Rect, action: Action, valeur: i32) {
        // La bascule du Confort porte son état actuel, les autres le nouveau.
        let valeur = if action == Action::Confort {
            i32::from(valeur == 0)
        } else {
            valeur
        };
        self.0.push(Zone {
            rect,
            clic: Clic { action, valeur },
        });
    }
}

/// Heure qui anime l'accueil, en secondes.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub enum Horloge {
    /// `CFAbsoluteTimeGetCurrent`.
    #[default]
    Systeme,
    /// Heure imposée, pour comparer des images.
    Fixe(f64),
}


/// État interne du menu, pour les bancs.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Releve {
    pub ecran_zones: Ecran,
    pub focus: i32,
    pub appui: Rect,
    pub rappel: Rappel,
    pub dernier_stage: i32,
    pub dernier_score: i32,
    pub dernier_combo: i32,
    pub impact: f32,
    pub danger: f32,
    pub victoire: f32,
    pub horloge: f64,
    pub debut_stage: f64,
    pub debut_score: f64,
    pub debut_combo: f64,
    pub debut_parfait: f64,
    pub score: f64,
}

pub struct Menu {
    zones: Vec<Zone>,
    ecran_zones: Ecran,
    /// Rang de la zone choisie au clavier, -1 sans choix.
    focus: i32,
    /// Rectangle de la zone pressée, vide sans appui.
    appui: Rect,
    rappel: Rappel,
    dernier_stage: i32,
    dernier_score: i32,
    dernier_combo: i32,
    impact: f32,
    danger: f32,
    victoire: f32,
    horloge: f64,
    debut_stage: f64,
    debut_score: f64,
    debut_combo: f64,
    debut_parfait: f64,
    score: f64,
    pub temps: Horloge,
}
impl Default for Menu {
    fn default() -> Self {
        Self {
            zones: Vec::new(),
            ecran_zones: Ecran::Titre,
            focus: -1,
            appui: Rect::default(),
            rappel: Rappel::default(),
            dernier_stage: -1,
            dernier_score: 0,
            dernier_combo: 0,
            impact: 0.,
            danger: 0.,
            victoire: 0.,
            horloge: 0.,
            debut_stage: -2.,
            debut_score: -1.,
            debut_combo: -1.,
            debut_parfait: -1.,
            score: 0.,
            temps: Horloge::Systeme,
        }
    }
}
impl Menu {
    pub fn zones(&self) -> &[Zone] {
        &self.zones
    }
    pub fn releve(&self) -> Releve {
        Releve {
            ecran_zones: self.ecran_zones,
            focus: self.focus,
            appui: self.appui,
            rappel: self.rappel,
            dernier_stage: self.dernier_stage,
            dernier_score: self.dernier_score,
            dernier_combo: self.dernier_combo,
            impact: self.impact,
            danger: self.danger,
            victoire: self.victoire,
            horloge: self.horloge,
            debut_stage: self.debut_stage,
            debut_score: self.debut_score,
            debut_combo: self.debut_combo,
            debut_parfait: self.debut_parfait,
            score: self.score,
        }
    }
    /// Action de la zone du dessus en ce point de la dernière page dessinée.
    pub fn clic(&self, x: f64, y: f64) -> Clic {
        Self::chercher(&self.zones, x, y, None)
    }
    /// Comme `clic`, en gardant le rectangle de la zone pressée.
    pub fn presser(&mut self, x: f64, y: f64) -> Clic {
        Self::chercher(&self.zones, x, y, Some(&mut self.appui))
    }
    /// Fin d'un appui : le rectangle est vidé.
    pub fn relacher(&mut self) {
        self.appui = Rect::default();
    }
    fn chercher(zones: &[Zone], x: f64, y: f64, mut cible: Option<&mut Rect>) -> Clic {
        if let Some(ref mut cible) = cible {
            **cible = Rect::default();
        }
        let Some(zone) = zones.iter().rev().find(|z| z.rect.contient(x, y)) else {
            return Clic::default();
        };
        if let Some(ref mut cible) = cible {
            **cible = zone.rect;
        }
        let mut c = zone.clic;
        let glissiere = matches!(
            c.action,
            Action::Effets | Action::Musique | Action::Sensibilite
        );
        if c.valeur == -1 && glissiere {
            let t = borner((x - zone.rect.origine.x) / zone.rect.taille.largeur, 0., 1.);
            c.valeur = if c.action == Action::Sensibilite {
                (25. + t * 175.).round() as i32
            } else {
                (t * 100.).round() as i32
            };
        }
        c
    }
    /// Vrai si le clavier peut choisir cette zone sur l'écran dessiné.
    fn clavier(&self, c: Clic) -> bool {
        use Action as A;
        // Les boutons − et + couvrent les glissières.
        if c.action == A::Aucune || (c.valeur == -1 && c.action != A::VoyageV3) {
            return false;
        }
        let dialogue = matches!(c.action, A::Reprendre | A::Rejouer | A::Menu);
        match self.ecran_zones {
            Ecran::Titre => matches!(
                c.action,
                A::Arcade
                    | A::NouveauVoyage
                    | A::Infini
                    | A::Demonstration
                    | A::Aide
                    | A::Options
                    | A::Orientation
                    | A::VoyageV3
            ),
            Ecran::Options => true,
            Ecran::Aide => c.action == A::Retour,
            Ecran::Carte => matches!(c.action, A::Retour | A::CarteJouer),
            Ecran::Pause => c.action == A::Aide || dialogue,
            Ecran::Fin | Ecran::Victoire => dialogue,
            Ecran::Jeu => false,
        }
    }
    /// Passe au choix suivant ou précédent. Faux si l'écran affiché n'est
    /// pas celui de l'hôte ou n'offre aucun choix.
    pub fn tabuler(&mut self, courant: Ecran, direction: i32, vol: Vol) -> bool {
        if courant != self.ecran_zones || direction == 0 {
            return false;
        }
        let mut parcours: Vec<usize> = (0..self.zones.len())
            .filter(|i| self.clavier(self.zones[*i].clic))
            .collect();
        if parcours.is_empty() {
            self.focus = -1;
            return false;
        }
        if courant == Ecran::Titre {
            // Tri stable : les zones de même rang gardent l'ordre du dessin.
            parcours.sort_by_key(|i| match self.zones[*i].clic.action {
                Action::Arcade => 0,
                Action::NouveauVoyage => 1,
                Action::Infini => 2,
                Action::Demonstration => 3,
                Action::Aide => 4,
                Action::Options => 5,
                Action::VoyageV3 => 7,
                _ => 6,
            });
        }
        let n = parcours.len();
        let choix = match parcours.iter().position(|i| *i as i32 == self.focus) {
            None => {
                let vers_infini = courant == Ecran::Titre && direction > 0 && vol == Vol::Infini;
                let infini = |i: &&usize| self.zones[**i].clic.action == Action::Infini;
                let bout = if direction < 0 { n - 1 } else { 0 };
                match parcours.iter().find(infini) {
                    Some(i) if vers_infini => *i,
                    _ => parcours[bout],
                }
            }
            Some(place) => parcours[(place + if direction > 0 { 1 } else { n - 1 }) % n],
        };
        self.focus = choix as i32;
        true
    }
    /// Action du choix au clavier, vide s'il n'y en a pas sur cet écran.
    pub fn confirmer_focus(&self, courant: Ecran) -> Clic {
        let zone = usize::try_from(self.focus)
            .ok()
            .and_then(|i| self.zones.get(i));
        match zone {
            Some(z) if courant == self.ecran_zones && self.clavier(z.clic) => z.clic,
            _ => Clic::default(),
        }
    }
    pub fn effacer_focus(&mut self) {
        self.focus = -1;
    }
    /// Stimulus visuel d'atelier : ne touche ni au score ni à la simulation.
    pub fn signal_max(&mut self) {
        (self.impact, self.danger, self.victoire) = (1., 1., 1.);
    }
    fn dessiner_focus(&self, ctx: &Contexte) {
        // Retour d'appui fixe, sans déplacement de la cible ni animation.
        if self.appui.taille.largeur >= 8. && self.appui.taille.hauteur >= 8. {
            let r = self.appui.retrait(2., 2.);
            let rayon = plus_petit([
                18.,
                r.taille.largeur * 0.47,
                r.taille.hauteur * 0.47,
            ]);
            if let Some(chemin) = quartz::Chemin::arrondi(r, rayon, rayon) {
                ctx.sauver();
                ctx.couleur_fond(0.01, 0.04, 0.11, 0.21);
                ctx.couleur_trait(0.76, 1., 0.98, 0.93);
                ctx.epaisseur(1.8);
                ctx.ajouter(&chemin);
                ctx.remplir_et_tracer();
                ctx.restaurer();
            }
        }
        if self.confirmer_focus(self.ecran_zones).action == Action::Aucune {
            return;
        }
        let Some(zone) = usize::try_from(self.focus)
            .ok()
            .and_then(|i| self.zones.get(i))
        else {
            return;
        };
        let r = zone.rect;
        if r.taille.largeur < 8. || r.taille.hauteur < 8. {
            return;
        }
        // Un double trait fixe, visible sur le verre clair ou foncé quelle
        // que soit la palette. Rien ne clignote ni ne déplace la page.
        ctx.sauver();
        ctx.couleur_trait(0.01, 0.025, 0.048, 0.96);
        ctx.epaisseur(5.);
        let dedans = r.retrait(3., 3.);
        let rayon = plus_petit([
            19.,
            dedans.taille.largeur * 0.47,
            dedans.taille.hauteur * 0.47,
        ]);
        if let Some(chemin) = quartz::Chemin::arrondi(dedans, rayon, rayon) {
            ctx.ajouter(&chemin);
            ctx.tracer();
            ctx.couleur_trait(0.93, 1., 0.95, 1.);
            ctx.epaisseur(2.);
            ctx.ajouter(&chemin);
            ctx.tracer();
        }
        ctx.restaurer();
    }

    /// Éteint peu à peu les signaux de la coque, à la cadence du rendu.
    pub fn temps_effets(&mut self, dt: f32) {
        self.impact = max_std(0., self.impact - dt / 0.16);
        self.danger = max_std(0., self.danger - dt / 0.30);
        self.victoire = max_std(0., self.victoire - dt / 0.80);
    }
    /// À appeler après chaque pas de la partie, même si la vue affiche moins
    /// souvent : un évènement bref reste visible.
    pub fn pas(&mut self, jeu: &Partie) {
        self.evenements(jeu.etat().tick, jeu.evenements());
    }
    /// Le même pas, pour des évènements donnés.
    pub fn evenements(&mut self, tick: i64, evenements: &[Evenement]) {
        if tick <= 1 {
            (self.impact, self.danger, self.victoire) = (0., 0., 0.);
            self.debut_parfait = -2.;
        }
        self.temps_effets(PAS as f32);
        // Prise au bord extrême de la raquette.
        const RATTRAPAGE: i32 = 2;
        for ev in evenements {
            match ev.genre {
                genre::PRISE if ev.clutch || ev.aux == RATTRAPAGE => {
                    self.debut_parfait = tick as f64 * PAS;
                }
                genre::MANQUE => self.danger = 1.,
                genre::TEMPS | genre::PORTE => self.danger = max_std(self.danger, 0.85),
                genre::PASSAGE => self.impact = max_std(self.impact, 0.55),
                genre::BONUS => self.impact = max_std(self.impact, 0.50),
                genre::BOUCLIER => self.impact = 1.,
                genre::VICTOIRE => (self.victoire, self.impact) = (1., 1.),
                _ => {}
            }
        }
    }
    fn oublier_debuts(&mut self) {
        self.debut_stage = -2.;
        self.debut_score = -2.;
        self.debut_combo = -2.;
        self.debut_parfait = -2.;
    }

    /// Dessine l'écran demandé sur une image de `largeur` × `hauteur` points
    /// et relève ses zones cliquables.
    ///
    /// La langue vient de `etat`. L'original la recopiait à chaque dessin
    /// dans le réglage global du jeu : ici, l'hôte garde ce réglage.
    pub fn dessiner(
        &mut self,
        ctx: &Contexte,
        largeur: f64,
        hauteur: f64,
        etat: &Etat,
        jeu: &Partie,
    ) {
        self.zones.clear();
        if self.ecran_zones != etat.ecran {
            self.ecran_zones = etat.ecran;
            self.effacer_focus();
            self.relacher();
        }
        if largeur <= 0. || hauteur <= 0. {
            return;
        }
        let langue = etat.langue.clamp(0, 2);
        if etat.ecran > Ecran::Aide {
            self.dessiner_vol(ctx, [largeur, hauteur], etat, jeu, langue);
            return;
        }
        let portrait = hauteur > largeur;
        let choisir = |debout: f64, couche: f64| if portrait { debout } else { couche };
        self.dernier_stage = -1;
        if !etat.aide_en_pause {
            self.rappel = Rappel::default();
        }
        (self.dernier_score, self.dernier_combo) = (0, 0);
        (self.horloge, self.score) = (0., 0.);
        (self.impact, self.danger, self.victoire) = (0., 0., 0.);
        self.oublier_debuts();
        let mut zones = Zones(&mut self.zones);
        let page = |l: f64, t: f64| {
            let mut c = Canevas::new(ctx, largeur, hauteur, l, t, langue);
            c.solide = etat.confort || etat.reduire_transparence;
            c
        };
        match etat.ecran {
            Ecran::Titre => {
                let c = page(choisir(440., 1280.), choisir(956., 720.));
                pages::titre(&c, portrait, etat, &mut zones);
            }
            Ecran::Carte => {
                let mut c = Canevas::new(ctx, largeur, hauteur, 1376., 1032., langue);
                c.solide = etat.confort || etat.reduire_transparence;
                pages::fond_du_pont(&c, 1376., 1032.);
                pages::carte(&c, etat, &mut zones);
            }
            _ => {
                let c = page(choisir(672., 1280.), choisir(1210., 720.));
                pages::options(&c, portrait, etat, &mut zones);
            }
        }
        self.dessiner_focus(ctx);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use ricochey::infini::Plateforme;

    fn page(ecran: Ecran, largeur: usize, hauteur: usize) -> (Menu, Vec<u8>) {
        let mut ctx = Contexte::image_memoire(largeur, hauteur).unwrap();
        ctx.translater(0., hauteur as f64);
        ctx.echelle(1., -1.);
        let mut menu = Menu {
            temps: Horloge::Fixe(0.),
            ..Menu::default()
        };
        let etat = Etat {
            ecran,
            ..Etat::default()
        };
        let jeu = Partie::new(true, Plateforme::Mac);
        menu.dessiner(&ctx, largeur as f64, hauteur as f64, &etat, &jeu);
        (menu, ctx.octets().to_vec())
    }
    fn actions(menu: &Menu) -> Vec<Action> {
        menu.zones().iter().map(|z| z.clic.action).collect()
    }

    #[test]
    fn accueil_et_tabulation() {
        use Action::*;
        let (mut menu, pixels) = page(Ecran::Titre, 640, 360);
        assert!(pixels.chunks_exact(4).all(|p| p[3] == 255));
        assert_eq!(
            actions(&menu),
            [Orientation, Arcade, Infini, Demonstration, Aide, Options]
        );
        // Le clavier commence par le Voyage et garde l'orientation pour la fin.
        let mut tour = vec![];
        for _ in 0..7 {
            assert!(menu.tabuler(Ecran::Titre, 1, Vol::Voyage));
            tour.push(menu.confirmer_focus(Ecran::Titre).action);
        }
        assert_eq!(
            tour,
            [
                Arcade,
                Infini,
                Demonstration,
                Aide,
                Options,
                Orientation,
                Arcade
            ]
        );
        assert!(menu.tabuler(Ecran::Titre, -1, Vol::Voyage));
        assert_eq!(menu.confirmer_focus(Ecran::Titre).action, Orientation);
        assert!(!menu.tabuler(Ecran::Options, 1, Vol::Voyage));
        assert_eq!(menu.confirmer_focus(Ecran::Options), Clic::default());
        menu.effacer_focus();
        assert!(menu.tabuler(Ecran::Titre, 1, Vol::Infini));
        assert_eq!(menu.confirmer_focus(Ecran::Titre).action, Infini);
    }

    #[test]
    fn glissieres_et_bascules() {
        let (menu, _) = page(Ecran::Options, 1280, 720);
        let zone = |action, valeur| {
            let trouve = |z: &&Zone| z.clic == Clic { action, valeur };
            menu.zones().iter().find(trouve).unwrap().rect
        };
        let r = zone(Action::Sensibilite, -1);
        let y = r.origine.y + 1.;
        // Les boutons − et + recouvrent les bouts de la glissière.
        assert_eq!(
            menu.clic(r.origine.x + r.taille.largeur * 0.5, y).valeur,
            113
        );
        assert_eq!(menu.clic(r.origine.x - 20., y).valeur, 95);
        assert_eq!(
            menu.clic(r.origine.x + r.taille.largeur + 20., y).valeur,
            105
        );
        let r = zone(Action::Musique, -1);
        assert_eq!(
            menu.clic(r.origine.x + r.taille.largeur * 0.25, r.origine.y + 1.)
                .valeur,
            25
        );
        // Le Confort éteint porte 0, les autres bascules éteintes portent 1.
        zone(Action::Confort, 0);
        zone(Action::Palette, 1);
        assert_eq!(menu.clic(-5., -5.), Clic::default());
    }

    #[test]
    fn taille_nulle_sans_dessin() {
        let ctx = Contexte::image_memoire(4, 4).unwrap();
        let mut menu = Menu::default();
        let jeu = Partie::new(true, Plateforme::Mac);
        let etat = Etat {
            ecran: Ecran::Carte,
            ..Etat::default()
        };
        menu.dessiner(&ctx, 0., 4., &etat, &jeu);
        assert!(menu.zones().is_empty());
        assert_eq!(menu.releve().ecran_zones, Ecran::Carte);
    }

    #[test]
    fn signaux_de_coque() {
        let mut menu = Menu::default();
        let ev = |genre, clutch, aux| Evenement {
            genre,
            ball: [0.; 2],
            depth: 0.,
            strength: 0.,
            combo: 0,
            aux,
            clutch,
        };
        menu.evenements(
            50,
            &[ev(genre::PORTE, false, 0), ev(genre::PASSAGE, false, 0)],
        );
        let r = menu.releve();
        assert_eq!((r.impact, r.danger, r.victoire), (0.55, 0.85, 0.));
        menu.evenements(120, &[ev(genre::PRISE, false, 2)]);
        assert_eq!(menu.releve().debut_parfait, 1.);
        menu.evenements(121, &[ev(genre::PRISE, false, 1)]);
        assert_eq!(menu.releve().debut_parfait, 1.);
        // Un nouveau départ éteint tout.
        menu.signal_max();
        menu.evenements(1, &[]);
        let r = menu.releve();
        assert_eq!(
            (r.impact, r.danger, r.victoire, r.debut_parfait),
            (0., 0., 0., -2.)
        );
    }

    #[test]
    fn choix_du_vol() {
        assert_eq!(Etat::direction_vol(0.9, 0.), 1);
        assert_eq!(Etat::direction_vol(-0.9, 0.2), -1);
        assert_eq!(Etat::direction_vol(0.1, -0.9), 1);
        assert_eq!(Etat::direction_vol(0.1, 0.9), -1);
        assert_eq!(Etat::direction_vol(0.5, 0.5), 0);
        let mut e = Etat {
            infini: false,
            ..Etat::default()
        };
        e.orienter_vol(1);
        assert_eq!(e.vol, Vol::Voyage);
        e.infini = true;
        e.orienter_vol(1);
        assert_eq!(e.confirmer_vol().action, Action::Infini);
        e.orienter_vol(-1);
        assert_eq!(
            e.confirmer_vol(),
            Clic {
                action: Action::Arcade,
                valeur: 0
            }
        );
        e.route_voyage_v3 = true;
        e.nature_voyage_v3 = EtatV3::Invalide;
        assert_eq!(e.confirmer_vol().action, Action::Aucune);
        e.mode = 7;
        assert!(!e.disponible(Edition::Atelier));
    }
}
