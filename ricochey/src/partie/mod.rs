//! Règles d'une partie : sections jouées, traversées, contacts et caméra
//! (`Partie.cpp` et `Partie.hpp`). Preuve : `controles/comparer-partie.sh`.
//!
//! Le pas fixe et la vue lisent les mêmes sections dans le même repère. Les
//! coordonnées normalisées de la simulation ont Y vers le haut, celles des
//! trous et des obstacles ont Y vers le bas.
//!
//! Tout ce que lisent les sondes de la simulation est dans [`Decor`], séparé
//! de la simulation elle-même : un pas peut ainsi l'interroger en avançant.
use crate::infini::Plateforme;
use crate::modes::Mode;
use crate::nombres::{borner, max_std};
use crate::reprise::Point;
use crate::simulation::{Commandes, Etat, Evenement, PAS, Simulation};
use crate::types::gabarit::RAYON_BILLE;
use crate::types::{Section, Texte, V};

mod arcade;
mod camera;
mod capsules;
mod conduite;
mod decor;
mod departs;
#[cfg(any(test, feature = "essais"))]
pub mod essais;
mod graines;
mod navigation;
mod pas;
pub mod pilote_voyage;
mod progression;
pub mod reprise_ui;
pub mod trajet;
mod voyage;

pub use camera::{PointVue, VueSasMobile};
pub use departs::{GRAINE_PRESENTATION, SECONDES_PRESENTATION, SECONDES_PRESENTATION90};
pub use navigation::Obstruction;

use decor::Decor;

const RAYON: f32 = RAYON_BILLE;
/// Le même en double précision.
const R: f64 = RAYON as f64;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum GenreContact {
    Porte,
    Obstacle,
    Casse,
}
/// Impact résolu pendant le dernier pas, pour le son et les effets.
#[derive(Clone, Debug, PartialEq)]
pub struct ContactVisuel {
    pub genre: GenreContact,
    /// Position normalisée, x à droite, y vers le haut.
    pub bille: V,
    /// Centre de la bille.
    pub profondeur: f64,
    /// Point touché sur la matière.
    pub surface: f64,
    pub origine: Origine,
}
/// Copie de ce que l'effet lit de la source : en Infini, la section touchée
/// peut être remplacée pendant le même pas.
#[derive(Clone, Debug, PartialEq)]
pub struct Origine {
    pub matiere: Texte,
    pub secteur: i32,
    pub longueur: f32,
    pub ouverture: f32,
    pub electrique: bool,
    /// Rang dans le secteur du choc, -1 quand il n'y en a pas.
    pub indice: i32,
}

/// Une partie en cours, sans rendu ni son.
#[derive(Clone)]
pub struct Partie {
    decor: Decor,
    simulation: Simulation,
    /// Barème FERRO, sinon celui de la version de référence.
    ferro: bool,
    plateforme: Plateforme,
    victoire: bool,
    /// Les sections du Voyage ou de l'arcade, pas un épisode.
    salle_arcade: bool,
    sortie_arcade: bool,
    charge_expiree: bool,
    /// Tick où la dernière cible de l'arcade est tombée, zéro avant.
    ouverture_arcade: i64,
    choc_coque_tick: i64,
    ouverture_boss_tick: i64,
    polarite: i32,
    /// Section de départ des sept chapitres.
    ancres: [i32; 7],
    voyage_long: bool,
    charge_prise_archive: bool,
    balises_rangees: bool,
    boost: f32,
    porte_touchee: i32,
    /// Retours bloqués au dos d'un sas d'Infini, pilote uniquement.
    retours_bloques: i32,
    plan_retour: f64,
    obstacle_touche: i32,
    contacts: Vec<ContactVisuel>,
    presentation90: bool,
    loot_en_vol: bool,
    vitrine_demo: bool,
    largeur_vitrine: i32,
    point_voyage_loot: Option<Point>,
    graine_infini: u64,
    position_infini: u64,
    difficulte_infini: i32,
    /// Placement d'atelier : ni navigation ni sondes jusqu'à la section
    /// suivante.
    pose_forcee: bool,
    #[cfg(any(test, feature = "essais"))]
    journal: bool,
}

/// Aucune commande : sans plafond, contrairement à `Commandes::default()`
/// dont la limite nulle retient le vaisseau à l'entrée de la section.
pub fn repos() -> Commandes {
    Commandes {
        limite: -1.,
        ..Commandes::default()
    }
}

fn temps(tick: i64) -> f32 {
    (tick as f64 * PAS) as f32
}
/// Point du monde d'une position normalisée par `course`, Y vers le bas.
fn vers_monde(demi: V, p: impl Into<V>, rayon: f64) -> V {
    let p = p.into();
    V::new(
        p.x * max_std(40., demi.x - rayon),
        -p.y * max_std(40., demi.y - rayon),
    )
}
/// Fond d'une porte, dont l'épaisseur utile est bornée.
fn epaisseur(g: &crate::types::Porte) -> f32 {
    borner(g.epaisseur, 40., 700.)
}

impl Partie {
    pub fn new(ferro: bool, plateforme: Plateforme) -> Self {
        Self {
            decor: Decor::default(),
            simulation: Simulation::new(),
            ferro,
            plateforme,
            victoire: false,
            salle_arcade: false,
            sortie_arcade: false,
            charge_expiree: false,
            ouverture_arcade: 0,
            choc_coque_tick: 0,
            ouverture_boss_tick: 0,
            polarite: 0,
            ancres: [0, 1, 2, 3, 4, 5, 6],
            voyage_long: false,
            charge_prise_archive: false,
            balises_rangees: false,
            boost: 0.,
            porte_touchee: -1,
            retours_bloques: 0,
            plan_retour: 0.,
            obstacle_touche: -1,
            contacts: Vec::new(),
            presentation90: false,
            loot_en_vol: false,
            vitrine_demo: false,
            largeur_vitrine: 0,
            point_voyage_loot: None,
            graine_infini: 0,
            position_infini: 0,
            difficulte_infini: 1,
            pose_forcee: false,
            #[cfg(any(test, feature = "essais"))]
            journal: false,
        }
    }

    pub fn ferro(&self) -> bool {
        self.ferro
    }
    pub fn plateforme(&self) -> Plateforme {
        self.plateforme
    }
    pub fn etat(&self) -> &Etat {
        &self.simulation.etat
    }
    pub fn mode(&self) -> Mode {
        Mode(self.etat().mode)
    }
    /// Section jouée, ou une section vide avant tout départ.
    pub fn section(&self) -> &Section {
        self.decor.section()
    }
    /// Section affichée derrière la section jouée.
    pub fn suivante(&self) -> Option<&Section> {
        self.decor.suivante()
    }
    /// Numéro que prendra la section suivante, -1 s'il n'y en a pas. Le
    /// compteur d'Infini n'a rien d'un rang : la partie n'a que deux places.
    pub fn indice_suivant(&self) -> i32 {
        if self.decor.infini {
            return (self.position_infini + 1).min(1_000_000_000) as i32;
        }
        self.decor.prochaine().map_or(-1, |i| i as i32)
    }
    pub fn nombre_sections(&self) -> usize {
        self.decor.pack.nombre()
    }
    pub fn titre(&self) -> &str {
        &self.decor.pack.titre
    }
    /// Demi-dimensions du couloir.
    pub fn monde(&self) -> V {
        self.decor.demi
    }
    pub fn temps(&self) -> f32 {
        temps(self.etat().tick)
    }
    pub fn demi_raquette(&self) -> f32 {
        self.simulation.demi_raquette(self.monde().into())
    }
    pub fn boost(&self) -> f32 {
        self.boost
    }
    /// Vibration après un arrêt du vaisseau contre le décor, de 1 à 0.
    pub fn choc_coque(&self) -> f32 {
        if self.choc_coque_tick <= 0 {
            return 0.;
        }
        let age = (self.etat().tick - self.choc_coque_tick) as f32;
        borner(1. - age / 96., 0., 1.)
    }
    pub fn casse(&self, i: usize) -> bool {
        self.decor.ici.casse(i)
    }
    /// Obstacle déjà cassé dans la section suivante.
    pub fn casse_apercu(&self, i: usize) -> bool {
        self.decor.apercu.casse(i)
    }
    pub fn pris(&self, i: i32) -> bool {
        (i == 0 && self.ancre_ici(2) && self.charge_expiree())
            || (self.ancre_ici(3) && self.balises_rangees)
            || self.simulation.est_pris(i)
    }
    pub fn victoire(&self) -> bool {
        self.victoire
    }
    pub fn presentation90(&self) -> bool {
        self.presentation90
    }
    pub fn prendre_en_main_presentation(&mut self) {
        self.presentation90 = false;
    }
    pub fn curseur_depuis_raquette(paddle: [f64; 2], largeur: f64, hauteur: f64) -> (f64, f64) {
        crate::demo_cronus::curseur_depuis_raquette(paddle, largeur, hauteur)
    }
    pub fn perdu(&self) -> bool {
        self.etat().lives <= 0
    }
    /// Dernière porte touchée pendant le pas, -1 sinon. Les destructions par
    /// perce et les balles du bonus Multi comptent, alors qu'elles ne donnent
    /// pas toutes un événement.
    pub fn impact_porte(&self) -> i32 {
        self.porte_touchee
    }
    pub fn impact_obstacle(&self) -> i32 {
        self.obstacle_touche
    }
    pub fn contacts(&self) -> &[ContactVisuel] {
        &self.contacts
    }
    pub fn evenements(&self) -> &[Evenement] {
        &self.simulation.evenements
    }
    pub fn croisiere_rapide(&mut self, active: bool) {
        self.simulation.rapide = active;
    }

    pub fn dimensions(&mut self, demi: V) {
        let utile = |x: f64| x.is_finite() && x > R;
        if utile(demi.x) && utile(demi.y) {
            self.decor.demi = demi;
            self.simulation.dimensions(demi.into());
        }
    }
    /// Couloir assorti à la fenêtre. Une taille nulle est ignorée.
    pub fn fenetre(&mut self, largeur: f64, hauteur: f64) {
        if !(largeur > 0. && hauteur > 0.) {
            return;
        }
        self.dimensions(if largeur < hauteur {
            V::new(360., 480.)
        } else {
            let rapport = borner((largeur / hauteur) as f32, 1.5, 2.4);
            V::new((260. * rapport).round().into(), 260.)
        });
    }
}

/// Vise un point de la vue, compté depuis son coin supérieur gauche.
pub fn souris(c: &mut Commandes, x: f64, y: f64, largeur: f64, hauteur: f64) {
    if !(largeur > 0. && hauteur > 0. && x.is_finite() && y.is_finite()) {
        return;
    }
    c.absolue = true;
    c.x = borner(x / largeur * 2. - 1., -1., 1.) as f32;
    c.y = borner(1. - y / hauteur * 2., -1., 1.) as f32;
}

#[cfg(test)]
mod tests {
    use super::*;

    fn jouer(p: &mut Partie, pas: usize) {
        for _ in 0..pas {
            p.pas(&p.pilote());
        }
    }

    #[test]
    fn sans_section_rien_ne_bouge() {
        let mut p = Partie::new(true, Plateforme::Mac);
        p.pas(&repos());
        p.rejouer();
        assert_eq!((p.etat().tick, p.indice_suivant()), (0, -1));
        assert!(p.suivante().is_none());
        assert!(!p.demarrer(Mode::EPISODE_1, 0, 1) || p.nombre_sections() == 50);
    }
    #[test]
    fn sas_d_arcade_ouvert_par_six_cibles() {
        let mut p = Partie::new(true, Plateforme::Mac);
        p.demarrer_arcade();
        for i in 0..6 {
            assert_eq!(p.cibles_arcade(), i);
            p.casser(i as usize, false);
        }
        jouer(&mut p, 40);
        assert!(!p.sortie_arcade() && p.section().portes[0].trous.len() == 1);
        jouer(&mut p, 40);
        assert!(p.sortie_arcade());
        p.rejouer();
        assert!(!p.sortie_arcade() && p.section().portes[0].trous.is_empty());
    }
    #[test]
    fn voyage_d_une_heure() {
        let mut p = Partie::new(true, Plateforme::Windows);
        assert!(p.demarrer_voyage(4, 1));
        assert_eq!(p.nombre_sections(), 160);
        assert!((p.longueur_voyage() - 1_800_000.).abs() < 1.);
        assert_eq!((p.chapitre(p.etat().stage), p.polarite()), (4, 1));
        let r = p.sauvegarde_voyage();
        let mut q = Partie::new(false, Plateforme::Windows);
        assert!(q.reprendre_voyage(&r));
        assert_eq!(q.sauvegarde_voyage(), r);
        assert_eq!(q.section(), p.section());
    }
    #[test]
    fn infini_garde_deux_sections() {
        let mut p = Partie::new(true, Plateforme::Mac);
        p.demarrer_infini(77, 3, 1);
        let suite = p.suivante().cloned();
        p.etat_mut().travel = f64::from(p.section().longueur) - 1.;
        p.etat_mut().ball_stuck = false;
        while p.etat().stage == 3 {
            let travel = f64::from(p.section().longueur) + 1.;
            p.etat_mut().travel = travel;
            p.pas(&p.pilote());
        }
        assert_eq!(Some(p.section()), suite.as_ref());
        assert_eq!((p.nombre_sections(), p.indice_suivant()), (2, 5));
    }
    #[test]
    fn presentation90_recompte_la_premiere_porte() {
        // L'aperçu périmé ne restaure pas la porte comptée en prévisualisation.
        let mut p = Partie::new(true, Plateforme::Mac);
        p.demarrer_presentation90(2, true);
        p.fenetre(1265., 808.);
        for _ in 0..1188 {
            let c = p.pilote_presentation90();
            p.pas(&c);
        }
        assert_eq!(
            (p.etat().stage, p.etat().score, p.etat().combo),
            (1, 273, 7)
        );
    }
    #[test]
    fn viseur_et_fenetre() {
        let mut c = repos();
        souris(&mut c, 320., 0., 640., 480.);
        assert_eq!((c.x, c.y, c.absolue), (0., 1., true));
        souris(&mut c, f64::NAN, 9., 640., 480.);
        assert_eq!((c.x, c.y), (0., 1.));
        let mut p = Partie::new(true, Plateforme::Mac);
        for ((l, h), demi) in [
            ((1280., 720.), V::new(462., 260.)),
            ((600., 800.), V::new(360., 480.)),
            ((0., 800.), V::new(360., 480.)),
            ((9000., 800.), V::new(624., 260.)),
        ] {
            p.fenetre(l, h);
            assert_eq!(p.monde(), demi);
        }
    }
}
