//! Pulsation de la scène, lue sur la dernière trame terminée (`Pulsation.hpp`).
//!
//! Les marqueurs de la file en préparation ne doivent pas annoncer la
//! prochaine phrase à l'écran.
use super::PhaseMusicale;
use crate::nombres::{borner, lerp_std};

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Pulsation {
    niveau: [f32; 4],
}
impl Pulsation {
    /// Suit la phase musicale ; renvoie les quatre niveaux, dans l'ordre
    /// énergie, poussée, capsule, objectif.
    pub fn suivre(&mut self, son: &PhaseMusicale, dt: f32, actif: bool) -> [f32; 4] {
        if !actif || !son.audible || son.couches == 0 {
            self.niveau = [0.; 4];
            return self.niveau;
        }
        let pas = borner(dt, 0., 1. / 30.);
        let filtre = |x: &mut f32, cible: f32, taux: f32| {
            *x = lerp_std(*x, cible, 1. - (-pas * taux).exp());
        };
        // Attaque courte, extinction plus lente. Aucun saut lumineux au
        // passage d'une croche. Les trois dernières voies sont superposables.
        let energie = 4. * son.basses / (1. + 3. * son.basses);
        let taux = if energie > self.niveau[0] { 13. } else { 5.5 };
        filtre(&mut self.niveau[0], energie, taux);
        filtre(
            &mut self.niveau[1],
            if son.couches & 2 != 0 { 1. } else { 0. },
            4.,
        );
        filtre(
            &mut self.niveau[2],
            if son.couches & 4 != 0 { 1. } else { 0. },
            4.,
        );
        filtre(
            &mut self.niveau[3],
            if son.couches & 8 != 0 { 1. } else { 0. },
            4.,
        );
        self.niveau
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn extinction_a_zero() {
        let mut p = Pulsation::default();
        let phase = PhaseMusicale {
            basses: 1.,
            audible: true,
            couches: 15,
            ..PhaseMusicale::default()
        };
        assert!(p.suivre(&phase, 0.016, true)[0] > 0.);
        assert_eq!(p.suivre(&phase, 0.016, false), [0.; 4]);
        assert!(p.suivre(&phase, 0.016, true)[0] > 0.);
    }
}
