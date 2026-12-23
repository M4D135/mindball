//! Choix de démarrage du Voyage. Les boutons visibles et l'action exécutée
//! dérivent de la même décision. « Ancien » désigne la reprise V1/V2 déjà
//! sélectionnée par son propre codec.

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum EtatV3 {
    #[default]
    Absent,
    Actif,
    Termine,
    Invalide,
}
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Action {
    #[default]
    Aucune,
    ReprendreAncien,
    CreerCapsules,
    ReprendreCapsules,
    RecommencerCapsules,
}
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Porte {
    pub principale: Action,
    pub secondaire: Action,
    pub capsules: EtatV3,
}

pub const fn orienter(ancien: bool, capsules: EtatV3) -> Porte {
    use Action::*;
    let (principale, secondaire) = match (capsules, ancien) {
        (EtatV3::Actif, true) => (ReprendreCapsules, ReprendreAncien),
        (EtatV3::Actif, false) => (ReprendreCapsules, Aucune),
        (EtatV3::Absent, true) => (ReprendreAncien, CreerCapsules),
        (EtatV3::Absent, false) => (CreerCapsules, Aucune),
        (EtatV3::Termine, true) => (ReprendreAncien, RecommencerCapsules),
        (EtatV3::Termine, false) => (RecommencerCapsules, Aucune),
        (EtatV3::Invalide, true) => (ReprendreAncien, Aucune),
        (EtatV3::Invalide, false) => (Aucune, Aucune),
    };
    Porte {
        principale,
        secondaire,
        capsules,
    }
}
impl Porte {
    pub fn autorise(self, a: Action) -> bool {
        a != Action::Aucune && (a == self.principale || a == self.secondaire)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn l_ancien_voyage_reste_propose() {
        for v3 in [
            EtatV3::Absent,
            EtatV3::Actif,
            EtatV3::Termine,
            EtatV3::Invalide,
        ] {
            assert!(orienter(true, v3).autorise(Action::ReprendreAncien));
            assert!(!orienter(false, v3).autorise(Action::ReprendreAncien));
            assert!(!orienter(true, v3).autorise(Action::Aucune));
        }
    }
}
