//! Résultat d'un échange et retour au couloir. Le carnet et ses écritures
//! restent à l'hôte, qui conserve l'ordre des messages et des signaux.
use crate::{bonus, progression};

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Bilan {
    pub aide: i32,
    pub souffles: i32,
    pub vaincus: i32,
    pub reussies: i32,
    pub gagne: bool,
}
const _: () = {
    assert!(std::mem::size_of::<Bilan>() == 20 && std::mem::offset_of!(Bilan, gagne) == 16);
};

// Codes du message de l'aventure, distincts des signaux du duel.
const VAINCU: i32 = 5;
const PARTI: i32 = 6;
const REUSSI: i32 = 8;
const FINIE: i32 = 9;
const EMPORTE: i32 = 13;

#[unsafe(no_mangle)]
pub extern "C" fn trip_arene_resultat(
    b: &mut bonus::Etat,
    r: &mut Bilan,
    salle: bool,
    victoire: bool,
) -> i32 {
    if victoire {
        r.aide = (r.aide - 1).max(0);
        // Une salle rapporte un souffle sans ouvrir le passage du rival.
        let message = if salle {
            r.reussies += 1;
            b.souffles += 1;
            REUSSI
        } else {
            r.vaincus += 1;
            r.gagne = true;
            VAINCU
        };
        bonus::trip_bonus_payer(b, 25);
        message
    } else {
        r.gagne = false;
        r.aide = (r.aide + 1).min(3);
        bonus::trip_bonus_payer(b, 10);
        if salle {
            FINIE
        } else if r.souffles > 1 {
            r.souffles -= 1;
            EMPORTE
        } else {
            PARTI
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_arene_souffle(
    b: &mut bonus::Etat,
    souffles: &mut i32,
    age: f32,
    dernier_souffle: bool,
) -> bool {
    // Ne jamais écraser l'annonce précédente ni dépenser le stock au plafond.
    if b.souffles > 0 && *souffles < 6 && age > 1.2 && (!dernier_souffle || age > 2.2) {
        b.souffles -= 1;
        *souffles += 1;
        true
    } else {
        false
    }
}

#[repr(i32)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Suite {
    Couloir,
    Revanche,
    Charmes,
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_arene_fin(e: &mut progression::Etat, salle: bool, gagne: bool) -> Suite {
    if !salle && gagne {
        return Suite::Charmes;
    }
    e.gardien = progression::ATTENDU;
    if salle {
        return Suite::Couloir;
    }
    // Le même rival garde le passage. Il repart du service.
    e.elan = 0.;
    Suite::Revanche
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn seule_la_revanche_coupe_l_elan() {
        for (salle, gagne, suite) in [
            (true, true, Suite::Couloir),
            (true, false, Suite::Couloir),
            (false, true, Suite::Charmes),
            (false, false, Suite::Revanche),
        ] {
            let mut e = progression::Etat {
                gardien: 2,
                elan: 0.75,
                ..Default::default()
            };
            assert_eq!(trip_arene_fin(&mut e, salle, gagne), suite);
            assert_eq!(e.gardien, if suite == Suite::Charmes { 2 } else { 1 });
            assert_eq!(e.elan, if suite == Suite::Revanche { 0. } else { 0.75 });
        }
    }

    fn essai(reserve: i32, nuit: i32, age: f32, dernier: bool) -> (bool, i32, i32) {
        let mut b = bonus::Etat {
            souffles: reserve,
            ..Default::default()
        };
        let mut s = nuit;
        let ok = trip_arene_souffle(&mut b, &mut s, age, dernier);
        (ok, b.souffles, s)
    }

    fn paie(eclats: i32, salle: bool, victoire: bool) -> (i32, i32, i32) {
        let mut b = bonus::Etat {
            eclats,
            ..Default::default()
        };
        let mut r = Bilan {
            souffles: 1,
            ..Default::default()
        };
        trip_arene_resultat(&mut b, &mut r, salle, victoire);
        (b.souffles, b.eclats, b.achetes)
    }

    #[test]
    fn victoires_gardien_et_salle() {
        for (salle, aide, code, apres, vaincus, reussies, reserve) in [
            (false, 2, 5, 1, 1, 0, 0),
            (false, 0, 5, 0, 1, 0, 0),
            (true, 0, 8, 0, 0, 1, 1),
            (true, 3, 8, 2, 0, 1, 1),
        ] {
            let mut b = bonus::Etat::default();
            let mut r = Bilan {
                aide,
                souffles: 4,
                ..Default::default()
            };
            assert_eq!(trip_arene_resultat(&mut b, &mut r, salle, true), code);
            assert_eq!(
                (r.aide, r.souffles, r.vaincus, r.reussies),
                (apres, 4, vaincus, reussies)
            );
            assert_eq!(
                (r.gagne, b.souffles, b.eclats, b.gagnes, b.achetes),
                (!salle, reserve, 25, 25, 0)
            );
        }
    }

    #[test]
    fn defaites_et_dernier_souffle() {
        for (salle, nuit, code, apres) in [
            (false, 2, 13, 1),
            (false, 1, 6, 1),
            (false, 0, 6, 0),
            (true, 3, 9, 3),
            (true, 1, 9, 1),
        ] {
            let mut b = bonus::Etat::default();
            let mut r = Bilan {
                aide: 2,
                souffles: nuit,
                gagne: true,
                ..Default::default()
            };
            assert_eq!(trip_arene_resultat(&mut b, &mut r, salle, false), code);
            assert_eq!(
                (r.aide, r.souffles, r.gagne, b.eclats, b.gagnes),
                (3, apres, false, 10, 10)
            );
        }
    }

    #[test]
    fn payer_franchit_le_prix() {
        assert_eq!(paie(75, false, true), (1, 0, 1));
        assert_eq!(paie(74, false, true), (0, 99, 0));
        assert_eq!(paie(90, false, false), (1, 0, 1));
        assert_eq!(paie(89, false, false), (0, 99, 0));
        assert_eq!(paie(250, false, true), (2, 25, 2));
        assert_eq!(paie(75, true, true), (2, 0, 1));
        assert_eq!(paie(75, true, false), (0, 85, 0));
    }

    #[test]
    fn souffle_seuils_stricts() {
        assert_eq!(essai(1, 0, 1.2, false), (false, 1, 0));
        assert_eq!(essai(1, 0, 1.2_f32.next_up(), false), (true, 0, 1));
        assert_eq!(essai(1, 0, 1.21, true), (false, 1, 0));
        assert_eq!(essai(1, 0, 2.2, true), (false, 1, 0));
        assert_eq!(essai(1, 0, 2.2_f32.next_up(), true), (true, 0, 1));
        assert_eq!(essai(1, 5, 3.0, false), (true, 0, 6));
        assert_eq!(essai(1, 6, 3.0, false), (false, 1, 6));
        assert_eq!(essai(0, 0, 3.0, false), (false, 0, 0));
    }

    #[test]
    fn accumulation_tirage_remises_repetees() {
        let mut b = bonus::Etat::default();
        let mut r = Bilan {
            aide: 1,
            ..Default::default()
        };
        trip_arene_resultat(&mut b, &mut r, false, true);
        trip_arene_resultat(&mut b, &mut r, false, true);
        assert_eq!(
            (r.aide, r.vaincus, b.eclats, b.gagnes, b.tirage),
            (0, 2, 50, 50, 88_172_645)
        );
        let mut b = bonus::Etat {
            souffles: 2,
            ..Default::default()
        };
        let mut s = 0;
        assert!(trip_arene_souffle(&mut b, &mut s, 1.21, false));
        assert!(!trip_arene_souffle(&mut b, &mut s, 1.21, true));
        assert!(trip_arene_souffle(&mut b, &mut s, 2.21, true));
        assert!(!trip_arene_souffle(&mut b, &mut s, 2.21, true));
        assert_eq!((b.souffles, s, b.tirage), (0, 2, 88_172_645));
    }
}
