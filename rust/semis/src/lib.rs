//! Essai de règle pour RICOCHEY : les rebonds construisent le couloir.
//!
//! Le verre laisse passer sa couleur et la boule le brise ; elle rebondit sur
//! les autres et y fait pousser la sienne.

pub mod grille;
pub mod image;
#[cfg(test)]
pub mod interface;
pub mod niveaux;
pub mod pilote;
pub mod salle;

#[cfg(test)]
mod essais;
