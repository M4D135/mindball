//! Application Mac de RICOCHEY C1 (`Mac.mm`).
//!
//! [`etats`] tient l'état et les actions, [`entrees`] le clavier, la souris et
//! la manette, [`dessin`] une image, [`format`] la taille de la fenêtre,
//! [`captures`] les contrôles de `--essai`. Tout ce qui touche au Mac passe
//! par [`systeme::Systeme`] ; [`fenetre`] en est la version AppKit.
pub mod captures;
pub mod confirmation;
pub mod dessin;
pub mod entrees;
pub mod etats;
pub mod fenetre;
pub mod format;
pub mod systeme;

/// Pourquoi le programme s'arrête.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Arret {
    /// Panne : son texte va au journal.
    Panne(String),
    /// Fin d'un contrôle, avec le code rendu au système.
    Code(i32),
}
impl From<String> for Arret {
    fn from(texte: String) -> Self {
        Self::Panne(texte)
    }
}
impl From<&str> for Arret {
    fn from(texte: &str) -> Self {
        Self::Panne(texte.into())
    }
}
pub type Resultat<T> = Result<T, Arret>;
