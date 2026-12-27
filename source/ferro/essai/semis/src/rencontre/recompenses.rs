//! Balles sauvées, séries interrompues et cadeaux des rencontres.
use super::{Cible, NB_CIBLES};
use crate::bonus::{self, Etat};
use crate::secrets::Renvois;

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct SuiteRate {
    pub cause: i32,
    pub signal: bool,
    pub blessure: bool,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Trouvaille {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub plan: f32,
    pub demi_x: f32,
    pub demi_y: f32,
    pub produit: i32,
    pub connus: u32,
    pub malus: u32,
    pub sure: bool,
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_arene_rate(
    b: &mut Etat,
    series: &mut Renvois,
    occupe: bool,
    joue: bool,
) -> SuiteRate {
    let cause = bonus::trip_bonus_sauver(b);
    if cause != -1 {
        return SuiteRate {
            cause,
            signal: false,
            blessure: false,
        };
    }
    bonus::trip_bonus_rate(b);
    series.coeurs = 0;
    series.immobiles = 0;

    SuiteRate {
        cause: -1,
        signal: occupe,
        blessure: joue && occupe,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_tenter_butin(b: &mut Etat, pause: f32, sure: bool, guirlande: bool) -> bool {
    // Une récompense garantie ou une pause ne doit pas consommer de tirage.
    if !sure && (pause > 0.0 || bonus::hasard(&mut b.tirage) > 0.60) {
        return false;
    }
    if sure && guirlande {
        bonus::trip_bonus_guirlande(b);
    }
    true
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_arene_trouvaille(
    b: &mut Etat,
    cibles: &mut [Cible; NB_CIBLES],
    pause: &mut f32,
    t: &Trouvaille,
) -> bool {
    // Le tirage appartient à la partie même si les 56 places sont prises.
    let loot = bonus::trip_bonus_tirer_loot(b, t.produit, t.sure, t.connus, t.malus);
    let Some(cible) = cibles.iter_mut().find(|c| c.genre == 0) else {
        return false;
    };
    // Éviter les bornes inversées si le monde n'est pas encore initialisé par l'hôte.
    let borner = |u: f32, rayon: f32| {
        if rayon >= 0.0 {
            u.clamp(-rayon, rayon)
        } else {
            u
        }
    };
    *cible = Cible {
        genre: 1 + loot,
        x: borner(t.x, t.demi_x - 95.0),
        y: borner(t.y, t.demi_y - 85.0),
        z: (t.z - t.plan).clamp(260.0, 1500.0),
        lx: 42.0,
        ly: 42.0,
        lz: 42.0,
        cadeau: true,
        ronde: true,
        solide: false,
        vz: -430.0, // cm/s vers la vitre
        finit: 0.45,
        ..Cible::default()
    };
    *pause = 6.5;
    true
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn filet_preserve_series_et_appui() {
        let mut b = Etat::default();
        b.loots[bonus::FILET as usize] = 0.5;
        let mut r = Renvois::default();
        r.coeurs = 4;
        r.immobiles = 5;
        let suite = trip_arene_rate(&mut b, &mut r, true, true);
        assert_eq!(
            suite,
            SuiteRate {
                cause: -2,
                signal: false,
                blessure: false
            }
        );
        assert_eq!(
            (r.coeurs, r.immobiles, b.rates_de_suite, b.appui),
            (4, 5, 0, 0)
        );
    }

    fn trouvaille() -> Trouvaille {
        Trouvaille {
            x: 1000.0,
            y: -1000.0,
            z: 2000.0,
            plan: 100.0,
            demi_x: 520.0,
            demi_y: 340.0,
            produit: 7,
            connus: 0,
            malus: 0,
            sure: true,
        }
    }

    #[test]
    fn rate_sans_sauvegarde_signal_et_blessure() {
        let mut b = Etat::default();
        let mut series = Renvois::default();
        series.coeurs = 3;
        series.immobiles = 2;
        let suite = trip_arene_rate(&mut b, &mut series, false, true);
        assert_eq!(
            suite,
            SuiteRate {
                cause: -1,
                signal: false,
                blessure: false
            }
        );
        assert_eq!(series.coeurs, 0);
        assert_eq!(series.immobiles, 0);
        assert_eq!(b.rates_de_suite, 1);

        let suite = trip_arene_rate(&mut b, &mut series, true, false);
        assert!(suite.signal);
        assert!(!suite.blessure);

        let suite = trip_arene_rate(&mut b, &mut series, true, true);
        assert!(suite.signal);
        assert!(suite.blessure);
    }

    #[test]
    fn tenter_butin_pause_et_hasard() {
        let mut b = Etat::default();
        let avant = b.tirage;
        assert!(!trip_tenter_butin(&mut b, 1.0, false, false));
        assert_eq!(b.tirage, avant);
        assert!(trip_tenter_butin(&mut b, 1.0, true, false));
        assert_eq!(b.tirage, avant);
        assert!(trip_tenter_butin(&mut b, 1.0, true, true));
        assert_eq!(b.tirage, avant);
        assert_eq!(b.loots[bonus::ATTIRE as usize], 4.5);
        b.tirage = 5;
        assert!(!trip_tenter_butin(&mut b, 0.0, false, false));
        // Le tirage tombe exactement sur le seuil de 60 %.
        b.tirage = 18_968;
        assert!(trip_tenter_butin(&mut b, 0.0, false, false));
        assert_eq!(b.tirage, 556_439_961);
    }

    #[test]
    fn trouvaille_layout_et_creation() {
        assert_eq!(core::mem::size_of::<SuiteRate>(), 8);
        assert_eq!(core::mem::offset_of!(SuiteRate, signal), 4);
        assert_eq!(core::mem::offset_of!(SuiteRate, blessure), 5);
        assert_eq!(core::mem::size_of::<Trouvaille>(), 40);
        assert_eq!(core::mem::offset_of!(Trouvaille, produit), 24);
        assert_eq!(core::mem::offset_of!(Trouvaille, sure), 36);
        let mut b = Etat::default();
        let mut cibles = [Cible::default(); NB_CIBLES];
        cibles[0].genre = 9;
        let mut pause = 0.0;
        assert!(trip_arene_trouvaille(
            &mut b,
            &mut cibles,
            &mut pause,
            &trouvaille()
        ));
        let c = &cibles[1];
        assert_eq!(cibles[0].genre, 9);
        assert!(c.genre >= 1);
        assert_eq!(c.x, 425.0);
        assert_eq!(c.y, -255.0);
        assert_eq!(c.z, 1500.0);
        assert_eq!((c.lx, c.ly, c.lz), (42.0, 42.0, 42.0));
        assert!(c.cadeau && c.ronde && !c.solide);
        assert_eq!(c.vz, -430.0);
        assert_eq!(c.finit, 0.45);
        assert_eq!(pause, 6.5);
    }

    #[test]
    fn trouvaille_hors_bornes_sans_panic() {
        let mut b = Etat::default();
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut pause = 1.0;
        let mut t = trouvaille();
        t.demi_x = 10.0;
        t.demi_y = 10.0;
        assert!(trip_arene_trouvaille(&mut b, &mut cibles, &mut pause, &t));
        assert_eq!(cibles[0].x, 1000.0);
        assert_eq!(cibles[0].y, -1000.0);
        for cible in cibles.iter_mut() {
            cible.genre = 1;
        }
        pause = 2.0;
        let mut attendu = Etat {
            tirage: b.tirage,
            ..Etat::default()
        };
        let mut voulu = Etat {
            tirage: b.tirage,
            ..Etat::default()
        };
        let avant = cibles;
        bonus::trip_bonus_tirer_loot(&mut attendu, t.produit, t.sure, t.connus, t.malus);
        assert!(!trip_arene_trouvaille(
            &mut voulu,
            &mut cibles,
            &mut pause,
            &t
        ));
        assert_eq!(pause, 2.0);
        assert_eq!(attendu.tirage, voulu.tirage);
        assert_eq!(cibles, avant);
    }
}
