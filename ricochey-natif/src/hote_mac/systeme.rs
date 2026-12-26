//! Ce que le jeu demande au Mac : horloge, fenêtre, manette et son.
//! [`super::fenetre`] s'adresse au vrai système, le banc à un faux.
use super::entrees::Manette;
use super::format::Rect;
use ricochey::partie::Partie;
use ricochey::reglages::Reglages;
use ricochey::reprise::Point;
use ricochey::son::{PhaseMusicale, Variante};
use ricochey::types::GenreBonus;

/// Boîte de confirmation, en feuille de la fenêtre. Le second bouton accepte.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Demande {
    pub message: &'static str,
    pub detail: &'static str,
    /// Texte et raccourci clavier.
    pub boutons: [(&'static str, &'static str); 2],
    /// Voyage terminé à remplacer, rendu avec la réponse.
    pub termine: Point,
    /// Verre sobre : Confort ou transparence réduite.
    pub sobre: bool,
}

/// Arguments de `son::voyage`.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct CapSonore {
    pub actif: bool,
    pub cibles: i32,
    pub etape: i32,
    pub arrivee: bool,
    pub turbo: bool,
    pub inverse: bool,
    pub polarite: i32,
}

/// Aucun appel ne se fait pendant un emprunt de l'application : la fenêtre
/// peut répondre tout de suite (redimensionnée, elle redessine le jeu).
pub trait Systeme {
    // --- Horloge et hasard ---------------------------------------------------
    /// `CACurrentMediaTime`, en secondes.
    fn maintenant(&self) -> f64;
    /// Huit octets de `arc4random_buf`.
    fn graine(&self) -> u64;

    // --- Vue -----------------------------------------------------------------
    /// Taille de la vue du jeu, en points.
    fn taille(&self) -> (f64, f64);
    fn poser_taille(&self, largeur: f64, hauteur: f64);

    // --- Fenêtre -------------------------------------------------------------
    fn fenetre_active(&self) -> bool;
    /// Une boîte de confirmation est ouverte.
    fn feuille(&self) -> bool;
    fn plein_ecran(&self) -> bool;
    fn basculer_plein_ecran(&self);
    /// Partie de l'écran sans menu ni Dock ; `None` sans fenêtre ou sans écran.
    fn ecran_visible(&self) -> Option<Rect>;
    fn cadre(&self) -> Rect;
    fn contenu_du_cadre(&self, cadre: Rect) -> Rect;
    fn cadre_du_contenu(&self, contenu: Rect) -> Rect;
    fn poser_cadre(&self, cadre: Rect);
    fn poser_minimum(&self, largeur: f64, hauteur: f64);
    /// `setContentSize:`, pour les essais.
    fn poser_contenu(&self, largeur: f64, hauteur: f64);
    /// La réponse revient par `Application::repondre`.
    fn demander(&self, demande: Demande);
    /// Réglage d'accessibilité de macOS.
    fn reduire_transparence(&self) -> bool;

    // --- Manette -------------------------------------------------------------
    /// Première manette à profil complet, avec un numéro propre à l'appareil.
    fn manette(&self) -> Option<(usize, Manette)>;

    // --- Son -----------------------------------------------------------------
    fn son_ouvrir(&self) -> bool;
    /// Volumes du joueur appliqués par le synthétiseur, en plus de `volumes`.
    fn son_reglages(&self, r: &Reglages);
    fn son_volumes(&self, effets: f32, musique: f32);
    fn son_interface(&self, genre: u8);
    fn son_lancer(&self);
    fn son_pas(&self, jeu: &Partie, turbo: bool, reactif: bool);
    fn son_ambiance(&self, en_jeu: bool, turbo: bool, vies: i32, arcade: i32);
    fn son_filtre(&self, dose: f32, capsule: GenreBonus, variante: Variante, confort: bool);
    fn son_infini(&self, atelier: i32);
    fn son_voyage(&self, cap: CapSonore);
    fn son_phase(&self) -> PhaseMusicale;
}
