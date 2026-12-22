//! Réglages du joueur partagés par le jeu et le son.
//!
//! L'original les garde dans quatre variables globales, lues par le fil du
//! son. Ici l'hôte en est propriétaire et en passe une copie à chaque lecteur.

/// Bornes de la sensibilité enregistrée.
pub const SENSIBILITE_MIN: f32 = 0.25;
pub const SENSIBILITE_MAX: f32 = 2.;

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Reglages {
    /// Volumes de 0 à 1, appliqués en plus du volume général.
    pub musique: f32,
    pub effets: f32,
    /// Vitesse au clavier et à la manette. La souris vise en absolu.
    pub sensibilite: f32,
    /// 0 français, 1 anglais, 2 espagnol.
    pub langue: i32,
}
impl Default for Reglages {
    fn default() -> Self {
        Self {
            musique: 1.,
            effets: 1.,
            sensibilite: 1.,
            langue: 0,
        }
    }
}

/// Pourcentage du menu vers la valeur du jeu.
pub fn depuis_pourcent(p: i32) -> f32 {
    p as f32 / 100.
}
/// Valeur du jeu vers le pourcentage du menu, par `std::lround`. La sauvegarde
/// arrondit autrement : `arrondi_i32(x * 100.)`, puis ses bornes.
pub fn en_pourcent(x: f32) -> i32 {
    (x * 100.).round() as i32
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn aller_retour_des_pourcentages() {
        for p in 0..=400 {
            assert_eq!(en_pourcent(depuis_pourcent(p)), p);
        }
        assert_eq!(en_pourcent(SENSIBILITE_MIN), 25);
    }
}
