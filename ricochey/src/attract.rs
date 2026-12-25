//! Démo de l'écran titre (`Attract.hpp`) : après cinq secondes sans geste,
//! une section de démonstration est jouée pendant quarante-cinq secondes.
//! L'horloge est celle du mur, pas celle de la simulation.
//!
//! Les deux clients ont la même présentation à la demande depuis le palier B.

/// Secondes d'attente au titre, puis durée d'une démo.
pub const ATTENTE: f64 = 5.;
pub const DUREE: f64 = 45.;
/// Sections montrées tour à tour.
pub const SECTIONS: [i32; 5] = [0, 4, 9, 14, 19];

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Cycle {
    entree: f64,
    debut: f64,
    index: usize,
    active: bool,
    presentation: bool,
}
impl Default for Cycle {
    fn default() -> Self {
        Self {
            entree: -1.,
            debut: 0.,
            index: 0,
            active: false,
            presentation: false,
        }
    }
}
impl Cycle {
    /// Section de la démo qui commence à l'instant, sinon rien.
    pub fn prochain(&mut self, maintenant: f64, au_titre: bool, autorise: bool) -> Option<i32> {
        if self.active {
            return None;
        }
        if !au_titre || !autorise || self.entree < 0. || maintenant < self.entree {
            self.entree = maintenant;
            return None;
        }
        if maintenant - self.entree <= ATTENTE {
            return None;
        }
        self.active = true;
        self.debut = maintenant;
        let section = SECTIONS[self.index];
        self.index = (self.index + 1) % SECTIONS.len();
        Some(section)
    }
    /// Présentation demandée par le joueur : elle dure jusqu'à la fin de sa
    /// partie.
    pub fn lancer_presentation(&mut self, maintenant: f64) -> bool {
        if self.active {
            return false;
        }
        self.active = true;
        self.presentation = true;
        self.debut = maintenant;
        true
    }
    pub fn presentation(&self) -> bool {
        self.presentation
    }
    /// Un geste du joueur arrête la démo en cours. Vrai s'il y en avait une.
    pub fn geste(&mut self, maintenant: f64) -> bool {
        self.entree = maintenant;
        if !self.active {
            return false;
        }
        self.active = false;
        self.presentation = false;
        true
    }
    /// Prise en main directe de la démo, sans retour au titre ni saut d'état.
    pub fn prendre_en_main(&mut self, maintenant: f64) -> bool {
        if !self.active || !self.presentation {
            return false;
        }
        self.entree = maintenant;
        self.active = false;
        self.presentation = false;
        true
    }
    /// La démo est finie et le titre doit revenir.
    pub fn a_rendre(&self, maintenant: f64, partie_terminee: bool) -> bool {
        self.active && (partie_terminee || (!self.presentation && maintenant - self.debut > DUREE))
    }
    pub fn actif(&self) -> bool {
        self.active
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn attente_puis_demo() {
        let mut c = Cycle::default();
        assert_eq!(c.prochain(10., true, true), None);
        assert_eq!(c.prochain(15., true, true), None);
        assert_eq!(c.prochain(15.1, true, true), Some(0));
        assert!(c.actif() && c.prochain(99., true, true).is_none());
        assert!(!c.a_rendre(60., false) && c.a_rendre(60.2, false) && c.a_rendre(16., true));
        assert!(c.geste(20.) && !c.geste(21.));
        // Hors du titre, l'attente repart.
        assert_eq!(c.prochain(40., false, true), None);
        assert_eq!(c.prochain(44., true, true), None);
        assert_eq!(c.prochain(45.5, true, true), Some(4));
        c.geste(46.);
        let suite: Vec<_> = (0..5)
            .filter_map(|i| {
                let t = 100. + 10. * f64::from(i);
                let s = c.prochain(t, true, true);
                c.geste(t - 6.);
                s
            })
            .collect();
        assert_eq!(suite, [9, 14, 19, 0, 4]);
    }
    #[test]
    fn presentation_sans_limite() {
        let mut c = Cycle::default();
        assert!(c.lancer_presentation(3.) && !c.lancer_presentation(4.));
        assert!(c.presentation() && !c.a_rendre(1e6, false) && c.a_rendre(4., true));
        assert!(c.geste(5.) && !c.presentation() && !c.actif());
    }
    #[test]
    fn prise_en_main_directe() {
        let mut c = Cycle::default();
        assert!(!c.prendre_en_main(1.));
        assert!(
            c.lancer_presentation(2.) && c.prendre_en_main(3.) && !c.actif() && !c.presentation()
        );
        assert!(!c.prendre_en_main(4.));
        // Une démo d'attract ne se prend pas en main ainsi.
        let mut c = Cycle::default();
        assert_eq!(c.prochain(10., true, true), None);
        assert_eq!(c.prochain(15.1, true, true), Some(0));
        assert!(!c.prendre_en_main(16.) && c.actif());
    }
}
