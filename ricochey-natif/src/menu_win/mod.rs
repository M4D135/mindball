//! Accueil et tableau de bord Windows.
//!
//! La mise en page et l'ordre des appels sont communs à toutes les machines,
//! derrière le trait [`gdi::Gdi`] : le même code se compare à l'original sur
//! Mac (`controles/comparer-cockpit-win.sh`) et dessine sous Windows.
pub mod accueil;
pub mod cockpit;
pub mod consigne;
#[cfg(any(test, feature = "essais"))]
pub mod faux;
pub mod gdi;
#[cfg(windows)]
pub mod gdi_win;

pub use accueil::{Accueil, CibleAccueil, ImagePont, Zone};
pub use cockpit::{
    Affichage, AvisSauvegarde, Cockpit, EtatCockpit, LangueAide, TamponIndisponible, cockpit_etat,
};
