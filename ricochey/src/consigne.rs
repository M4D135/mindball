//! Consignes affichées pendant le Voyage (`ConsigneVoyage.hpp`).

/// Moment de la section, dans l'ordre de l'original : le menu en tire le
/// code du rappel.
#[repr(i32)]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Phase {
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

/// Opacité d'un conseil selon l'horloge du jeu, indépendante de la fréquence
/// de rendu. Redessiner, mettre en pause et reprendre ne relancent pas un
/// conseil expiré.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Rappel {
    pub section: i32,
    pub code: i32,
    pub vu: i64,
    pub debut: i64,
}
impl Default for Rappel {
    fn default() -> Self {
        Self {
            section: -1,
            code: -1,
            vu: -1,
            debut: 0,
        }
    }
}
impl Rappel {
    pub fn lire(&mut self, section: i32, code: i32, tick: i64, confort: bool) -> f32 {
        if self.section != section || self.code != code || tick < self.vu {
            self.section = section;
            self.code = code;
            self.debut = tick;
        }
        self.vu = tick;
        if code == 0 {
            return 0.;
        }
        let age = tick.wrapping_sub(self.debut);
        let entre = if confort {
            1.
        } else {
            borner(age as f32 / 28.)
        };
        entre * borner(530i64.wrapping_sub(age) as f32 / 96.)
    }
}
/// `std::clamp` entre 0 et 1 : un NaN traverse.
fn borner(x: f32) -> f32 {
    if x < 0. {
        0.
    } else if 1. < x {
        1.
    } else {
        x
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    // Les transitions vérifiées par tests/Accueil.mm.
    #[test]
    fn phases() {
        let e = Etat::default();
        assert_eq!(lire(e), Phase::Normale);
        let sas = Etat {
            premier_sas: true,
            ..e
        };
        assert_eq!(lire(sas), Phase::Viser);
        let renvoi = Etat {
            cibles: 1,
            volees: 1,
            ..sas
        };
        assert_eq!(lire(renvoi), Phase::Renvoyer);
        let six = Etat {
            cibles: 6,
            volees: 2,
            ..sas
        };
        assert_eq!(lire(six), Phase::SasInitial);
        let ouvert = Etat {
            sas_initial_ouvert: true,
            ..six
        };
        assert_eq!(lire(ouvert), Phase::Avancer);
        let boss = Etat {
            boss: true,
            cibles: 1,
            requis: 2,
            ..e
        };
        assert_eq!(lire(boss), Phase::Duel);
        let fini = Etat { cibles: 2, ..boss };
        assert_eq!(lire(fini), Phase::SasBossOuvre);
        let passe = Etat {
            sas_boss_passable: true,
            ..fini
        };
        assert_eq!(lire(passe), Phase::Avancer);
        let mur = Etat {
            cloison_briques: true,
            ..e
        };
        assert_eq!(lire(mur), Phase::MurBriques);
        let breche = Etat {
            breche: true,
            ..mur
        };
        assert_eq!(lire(breche), Phase::Breche);
        for etat in [breche, passe] {
            let collee = Etat {
                bille_collee: true,
                ..etat
            };
            assert_eq!(lire(collee), Phase::Relancer);
        }
    }

    #[test]
    fn rappel_expire_sans_repartir() {
        let mut r = Rappel::default();
        assert_eq!(r.lire(3, 7, 100, false), 0.);
        assert_eq!(r.lire(3, 7, 114, false), 0.5);
        assert_eq!(r.lire(3, 7, 128, false), 1.);
        assert_eq!(r.lire(3, 7, 100 + 530, false), 0.);
        // Une pause ne remonte pas l'horloge : le conseil reste éteint.
        assert_eq!(r.lire(3, 7, 100 + 530, false), 0.);
        // L'horloge recule seulement à un nouveau départ.
        assert_eq!(r.lire(3, 7, 5, true), 1.);
        assert_eq!(r.lire(3, 0, 6, true), 0.);
        // Aucun débordement aux extrêmes.
        r.lire(1, 2, i64::MIN, false);
        r.lire(1, 2, i64::MAX, false);
    }
}
