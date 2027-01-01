//! Règles de Mindball : les rebonds construisent le couloir.
//!
//! Le verre laisse passer sa couleur et la boule le brise ; elle rebondit sur
//! les autres et y fait pousser la sienne.

pub use ferro_arcade::bareme;
pub mod bonus;
pub use ferro_arcade::chambre;
pub use ferro_arcade::commandes;
pub use ferro_arcade::couloir;
pub use ferro_arcade::effets;
pub use ferro_arcade::film;
mod fenetre_pc;
pub use ferro_arcade::frappe;
pub use ferro_arcade::geometrie;
#[cfg(windows)]
pub use ferro_dxbc as dxbc;
pub mod grille;
pub mod image;
pub mod image_trip;
pub mod interface;
pub mod journal;
mod lancement;
pub mod livre;
pub use ferro_arcade::decor::loge;
pub mod matiere;
pub use ferro_arcade::miroir;
pub use ferro_arcade::multiples;
pub use ferro_arcade::murs;
pub mod niveaux;
pub use ferro_arcade::passages;
pub mod nuit;
pub mod pause;
pub use ferro_arcade::physique;
pub mod pilote;
mod poses;
pub mod prises;
mod profil;
pub mod progression;
pub mod rencontre;
pub mod salle;
pub mod secrets;
pub use ferro_arcade::service;
pub use ferro_arcade::signature;
pub use ferro_arcade::toile;
pub use ferro_arcade::traversee;
pub use ferro_arcade::verre;
pub use ferro_arcade::vitesse;
pub use ferro_arcade::volumes;

#[cfg(test)]
mod essais;

pub use ferro_arcade::{avatar, fenetre};

#[cfg(any(windows, target_os = "macos"))]
mod sortie;
