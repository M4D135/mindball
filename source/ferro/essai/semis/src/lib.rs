//! Règles de Mindball : les rebonds construisent le couloir.
//!
//! Le verre laisse passer sa couleur et la boule le brise ; elle rebondit sur
//! les autres et y fait pousser la sienne.

pub mod bareme;
pub mod bonus;
mod chambre;
pub mod commandes;
mod couloir;
pub mod effets;
mod film;
pub mod frappe;
pub mod geometrie;
pub mod grille;
pub mod image;
pub mod interface;
pub mod livre;
mod loge;
pub mod matiere;
pub mod miroir;
pub mod multiples;
pub mod murs;
pub mod niveaux;
pub mod passages;
pub mod pause;
pub mod nuit;
pub mod physique;
pub mod pilote;
mod poses;
pub mod prises;
pub mod progression;
pub mod rencontre;
pub mod salle;
pub mod secrets;
pub mod service;
pub mod traversee;
mod signature;
mod toile;
mod verre;
pub mod vitesse;
pub mod volumes;

#[cfg(test)]
mod essais;
