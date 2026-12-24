//! Conseil à afficher pendant le Voyage (`ConsigneVoyage.hpp` de Windows).

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Phase {
    #[default]
    Normale,
    Viser,
    Renvoyer,
    SasInitial,
    Avancer,
    Relancer,
    Duel,
    SasBossOuvre,
    MurBriques,
    Breche,
}
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Etat {
    pub bille_collee: bool,
    pub premier_sas: bool,
    pub sas_initial_ouvert: bool,
    pub boss: bool,
    pub sas_boss_passable: bool,
    pub cibles: i32,
    pub volees: i32,
    pub requis: i32,
    pub cloison_briques: bool,
    pub breche: bool,
}

pub fn lire(e: Etat) -> Phase {
    if e.bille_collee {
        return Phase::Relancer;
    }
    if e.boss {
        if e.sas_boss_passable {
            return Phase::Avancer;
        }
        return if e.cibles < e.requis {
            Phase::Duel
        } else {
            Phase::SasBossOuvre
        };
    }
    if e.cloison_briques {
        return if e.breche {
            Phase::Breche
        } else {
            Phase::MurBriques
        };
    }
    if !e.premier_sas {
        return Phase::Normale;
    }
    if e.sas_initial_ouvert {
        return Phase::Avancer;
    }
    if e.cibles >= 6 {
        return Phase::SasInitial;
    }
    if e.volees == 0 {
        Phase::Viser
    } else {
        Phase::Renvoyer
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn ordre_des_priorites() {
        let tout = Etat {
            bille_collee: true,
            premier_sas: true,
            sas_initial_ouvert: true,
            boss: true,
            sas_boss_passable: true,
            cibles: 6,
            volees: 1,
            requis: 6,
            cloison_briques: true,
            breche: true,
        };
        assert_eq!(lire(tout), Phase::Relancer);
        let boss = Etat {
            bille_collee: false,
            ..tout
        };
        assert_eq!(lire(boss), Phase::Avancer);
        let ferme = Etat {
            sas_boss_passable: false,
            ..boss
        };
        assert_eq!(lire(ferme), Phase::SasBossOuvre);
        assert_eq!(lire(Etat { cibles: 5, ..ferme }), Phase::Duel);
        let mur = Etat {
            boss: false,
            ..ferme
        };
        assert_eq!(lire(mur), Phase::Breche);
        assert_eq!(lire(Etat::default()), Phase::Normale);
        let sas = Etat {
            premier_sas: true,
            ..Etat::default()
        };
        assert_eq!(lire(sas), Phase::Viser);
        assert_eq!(lire(Etat { volees: -1, ..sas }), Phase::Renvoyer);
        assert_eq!(lire(Etat { cibles: 6, ..sas }), Phase::SasInitial);
    }
}
