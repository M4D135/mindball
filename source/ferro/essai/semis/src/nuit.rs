//! Une nuit comporte huit étapes. Le record historique compte soixante
//! graduations par étape. L'hôte conserve la liste ordonnée des lieux visités.
use crate::progression::{AUCUN, ENVOL, Etat, FIN_DE_NUIT, MONTEE, NIVEAU_POSE, SOMMET};

const HEURES: i32 = 8;
const SOUFFLES: i32 = 3;

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct LieuTraverse {
    pub genre: i32,
    pub variante: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Parcours {
    pub heures: i32,
    pub avance: f32,
    pub souffles: i32,
    pub aube: bool,
    pub numero: i32,
    pub voyages_vu: i32,
    pub avance_plafond: f32,
    pub genre_vu: i32,
    pub variante_vu: i32,
    pub lieu_vu: bool,
}

const _: () = {
    assert!(size_of::<LieuTraverse>() == 8);
    assert!(size_of::<Parcours>() == 40 && align_of::<Parcours>() == 4);
    assert!(std::mem::offset_of!(Parcours, numero) == 16);
    assert!(std::mem::offset_of!(Parcours, lieu_vu) == 36);
};

impl Default for Parcours {
    fn default() -> Self {
        Self {
            heures: 0,
            avance: 0.0,
            souffles: SOUFFLES,
            aube: false,
            numero: 1,
            voyages_vu: -1,
            avance_plafond: 0.0,
            genre_vu: 0,
            variante_vu: 0,
            lieu_vu: false,
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_nuit_recommencer(n: &mut Parcours, numero: i32) {
    *n = Parcours {
        numero,
        ..Parcours::default()
    };
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_nuit_suivre(
    n: &mut Parcours,
    e: &Etat,
    ajouts: &mut [LieuTraverse; 2],
) -> u32 {
    if n.aube {
        return 0;
    }
    // Deux passages peuvent coïncider si la dernière image achève la
    // nuit en même temps qu'elle valide le voyage précédent.
    let mut nb = 0;
    if e.voyages < n.voyages_vu {
        n.voyages_vu = e.voyages;
        n.heures = 0;
        n.avance_plafond = 0.0;
        n.lieu_vu = false;
    }
    if n.voyages_vu < 0 {
        n.voyages_vu = e.voyages;
    }
    if e.voyages > n.voyages_vu {
        if n.lieu_vu {
            ajouts[0] = LieuTraverse {
                genre: n.genre_vu,
                variante: n.variante_vu,
            };
            nb = 1;
        }
        n.heures = HEURES.min(e.voyages);
        n.avance_plafond = 0.0;
        n.lieu_vu = false;
        n.voyages_vu = e.voyages;
    } else {
        n.heures = n.heures.max(HEURES.min(e.voyages));
    }
    if e.phase == FIN_DE_NUIT && e.envol >= 1.0 && e.palier >= SOMMET && e.genre != AUCUN {
        if !n.lieu_vu {
            n.genre_vu = e.genre;
            n.variante_vu = e.variante;
        }
        ajouts[nb as usize] = LieuTraverse {
            genre: n.genre_vu,
            variante: n.variante_vu,
        };
        n.lieu_vu = false;
        n.heures = HEURES;
        n.avance = 1.0;
        n.avance_plafond = 1.0;
        n.aube = true;
        return nb + 1;
    }
    if e.genre != AUCUN && (e.phase == MONTEE || e.phase == ENVOL) {
        n.genre_vu = e.genre;
        n.variante_vu = e.variante;
        n.lieu_vu = true;
    }
    // Un raté peut faire perdre un palier, jamais une graduation déjà gagnée.
    if e.phase == ENVOL {
        n.avance_plafond = 1.0;
    } else if e.phase == MONTEE && e.genre != AUCUN {
        let depart = if e.voyages == 0 { 1.0 } else { NIVEAU_POSE };
        n.avance_plafond = n
            .avance_plafond
            .max(((e.palier - depart + e.elan) / (SOMMET - depart)).clamp(0.0, 1.0));
    }
    n.avance = n.avance_plafond;
    nb
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_nuit_minutes(n: &Parcours) -> i32 {
    if n.aube {
        return HEURES * 60;
    }
    (n.heures * 60 + (n.avance * 60.0).round() as i32).clamp(0, HEURES * 60)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_nuit_etape(n: &Parcours) -> i32 {
    if n.aube {
        HEURES
    } else {
        1 + n.heures.clamp(0, HEURES - 1)
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_nuit_bonus(nuits_gagnees: i32) -> f32 {
    1.0 + 0.24f32.min(0.06 * nuits_gagnees.max(0) as f32)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_nuit_rang(nuits_gagnees: i32) -> i32 {
    nuits_gagnees.clamp(0, 4)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_nuit_cherte(nuits_gagnees: i32) -> f32 {
    1.0 + 0.35 * trip_nuit_rang(nuits_gagnees) as f32
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_nuit_reprise(n: &Parcours) -> bool {
    !n.aube && trip_nuit_minutes(n) >= 60 && n.souffles > 0
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn depart_et_montee_premier_trip() {
        let mut n = Parcours::default();
        let mut e = Etat::default();
        let mut ajouts = [LieuTraverse::default(); 2];
        assert_eq!(trip_nuit_suivre(&mut n, &e, &mut ajouts), 0);
        assert_eq!((n.heures, n.avance, n.souffles, n.numero), (0, 0.0, 3, 1));
        assert!(!n.aube && trip_nuit_minutes(&n) == 0);
        e.phase = MONTEE;
        e.genre = 1;
        e.variante = 0;
        e.palier = 1.0;
        e.elan = 0.5;
        trip_nuit_suivre(&mut n, &e, &mut ajouts);
        assert_eq!(n.avance, 0.125);
        e.palier = 2.0;
        e.elan = 0.0;
        trip_nuit_suivre(&mut n, &e, &mut ajouts);
        assert_eq!(n.avance, 0.25);
        e.elan = 1.0;
        trip_nuit_suivre(&mut n, &e, &mut ajouts);
        assert_eq!(n.avance, 0.5);
        e.palier = 1.0;
        e.elan = 0.0;
        trip_nuit_suivre(&mut n, &e, &mut ajouts);
        assert_eq!((n.avance, trip_nuit_minutes(&n)), (0.5, 30));
    }

    #[test]
    fn changement_voyage_et_depart_suivants() {
        let mut n = Parcours::default();
        let mut e = Etat {
            phase: MONTEE,
            genre: 1,
            variante: 0,
            palier: 1.0,
            ..Etat::default()
        };
        trip_nuit_suivre(&mut n, &e, &mut [LieuTraverse::default(); 2]);
        e.voyages = 1;
        e.genre = 2;
        e.variante = 2;
        e.palier = 2.0;
        e.elan = 1.0;
        let mut ajouts = [LieuTraverse::default(); 2];
        assert_eq!(trip_nuit_suivre(&mut n, &e, &mut ajouts), 1);
        assert_eq!(
            ajouts[0],
            LieuTraverse {
                genre: 1,
                variante: 0
            }
        );
        assert_eq!((n.heures, n.avance), (1, 1.0 / 3.0));
    }

    #[test]
    fn retour_arriere_remet_le_parcours() {
        let mut n = Parcours {
            heures: 2,
            avance: 0.5,
            voyages_vu: 2,
            avance_plafond: 0.5,
            lieu_vu: true,
            ..Parcours::default()
        };
        let e = Etat::default();
        assert_eq!(
            trip_nuit_suivre(&mut n, &e, &mut [LieuTraverse::default(); 2]),
            0
        );
        assert_eq!(
            (n.heures, n.avance, n.avance_plafond, n.lieu_vu),
            (0, 0.0, 0.0, false)
        );
    }

    #[test]
    fn demi_minutes_et_etapes() {
        let mut n = Parcours {
            heures: 0,
            avance: 0.125,
            ..Parcours::default()
        };
        assert_eq!(trip_nuit_minutes(&n), 8);
        assert_eq!(trip_nuit_etape(&n), 1);
        n.heures = 1;
        n.avance = 0.375;
        assert_eq!(trip_nuit_minutes(&n), 83);
        n.heures = -1;
        n.avance = 0.0;
        assert_eq!(trip_nuit_etape(&n), 1);
        n.heures = 8;
        assert_eq!(trip_nuit_etape(&n), 8);
        n.aube = true;
        assert_eq!((trip_nuit_etape(&n), trip_nuit_minutes(&n)), (8, 480));
    }

    #[test]
    fn aube_une_seule_fois() {
        let mut n = Parcours::default();
        let mut e = Etat {
            voyages: 7,
            phase: MONTEE,
            genre: 1,
            variante: 2,
            palier: 1.0,
            ..Etat::default()
        };
        let mut ajouts = [LieuTraverse::default(); 2];
        assert_eq!(trip_nuit_suivre(&mut n, &e, &mut ajouts), 0);
        assert_eq!(n.heures, 7);
        assert!(!n.aube);
        e.phase = FIN_DE_NUIT;
        e.envol = 1.0;
        e.palier = SOMMET;
        assert_eq!(trip_nuit_suivre(&mut n, &e, &mut ajouts), 1);
        assert_eq!(
            ajouts[0],
            LieuTraverse {
                genre: 1,
                variante: 2
            }
        );
        assert!(n.aube && n.heures == 8 && n.avance == 1.0);
        assert_eq!(trip_nuit_minutes(&n), 480);
        assert!(!trip_nuit_reprise(&n));
        assert_eq!(trip_nuit_suivre(&mut n, &e, &mut ajouts), 0);
    }

    #[test]
    fn deux_lieux_en_fin_de_voyage() {
        let mut n = Parcours::default();
        let mut e = Etat {
            phase: MONTEE,
            genre: 1,
            variante: 0,
            ..Etat::default()
        };
        trip_nuit_suivre(&mut n, &e, &mut [LieuTraverse::default(); 2]);
        e.voyages = 1;
        e.phase = FIN_DE_NUIT;
        e.genre = 2;
        e.variante = 3;
        e.envol = 1.0;
        e.palier = SOMMET;
        let mut ajouts = [LieuTraverse::default(); 2];
        assert_eq!(trip_nuit_suivre(&mut n, &e, &mut ajouts), 2);
        assert_eq!(
            ajouts,
            [
                LieuTraverse {
                    genre: 1,
                    variante: 0
                },
                LieuTraverse {
                    genre: 2,
                    variante: 3
                }
            ]
        );
        assert!(n.aube);
    }

    #[test]
    fn reprise_bonus_rang_cherte_recommencer() {
        let mut n = Parcours::default();
        assert!(!trip_nuit_reprise(&n));
        n.heures = 1;
        assert!(trip_nuit_reprise(&n));
        n.souffles = 0;
        assert!(!trip_nuit_reprise(&n));
        trip_nuit_recommencer(&mut n, 3);
        assert_eq!(
            (
                n.heures,
                n.avance,
                n.souffles,
                n.numero,
                n.aube,
                n.voyages_vu
            ),
            (0, 0.0, 3, 3, false, -1)
        );
        assert_eq!(trip_nuit_bonus(0), 1.0);
        assert_eq!(trip_nuit_bonus(4), 1.24);
        assert_eq!(trip_nuit_bonus(10), 1.24);
        assert_eq!(trip_nuit_bonus(-2), 1.0);
        assert!(trip_nuit_bonus(1) > 1.05 && trip_nuit_bonus(1) < 1.07);
        assert_eq!(
            (trip_nuit_rang(-1), trip_nuit_rang(3), trip_nuit_rang(12)),
            (0, 3, 4)
        );
        assert_eq!(trip_nuit_cherte(0), 1.0);
        assert!((trip_nuit_cherte(4) - 2.4).abs() < 1e-5);
        assert_eq!(trip_nuit_cherte(20), trip_nuit_cherte(4));
    }
}
