//! À la relance, garder les portes déjà comptées. Lors d’un impact,
//! séparer le dégât, la destruction du bloc et le passage sans rebond.

use super::{ALLER, APRES, AVANT, FRANCHIE, RETOUR};

const INCHANGE: u8 = 255; // une boule supplémentaire ne déplace jamais la principale
const K_PERCER: f64 = 292.0;
const K_FRANCHIT: f32 = 1250.0;

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Impact {
    pub distance: f64,
    pub vitesse: f32,
    pub vies: i32,
    pub trip: bool,
    pub perfore: bool,
    pub ruee: bool,
    pub cassable: bool,
    pub revient: bool,
    pub boss: bool,
    pub extra: bool,
    pub avance: bool,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Degat {
    pub vies: i32,
    pub perce: bool,
    pub brise: bool,
    pub touche: bool,
    pub etat: u8,
}

const _: () = assert!(core::mem::size_of::<Impact>() == 24);
const _: () = assert!(core::mem::size_of::<Degat>() == 8);
const _: () = assert!(core::mem::offset_of!(Impact, trip) == 16);
const _: () = assert!(core::mem::offset_of!(Degat, etat) == 7);
const _: () = assert!(core::mem::align_of::<Degat>() == 4);

// Les plans de contact incluent le rayon. Une égalité place la
// boule dans l’épaisseur, même en cas de changement de sens.
// Les plans de contact incluent le rayon. Une égalité place la
// boule dans l’épaisseur, même en cas de changement de sens.
#[unsafe(no_mangle)]
pub extern "C" fn trip_origine(
    z: f64,
    entree: f64,
    sortie: f64,
    avance: bool,
    ancien: u8,
    nouveau: bool,
) -> u8 {
    let etat = if z < entree {
        AVANT
    } else if z > sortie {
        APRES
    } else if avance {
        ALLER
    } else {
        RETOUR
    };
    let score = if nouveau && etat == APRES {
        FRANCHIE
    } else {
        ancien & FRANCHIE
    };
    etat | score
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_impact_obstacle(c: &Impact) -> Degat {
    // Près de la vitre, lors d’une ruée ou au retour à travers une
    // brique, le passage reste libre. Le boss impose toujours le rebond.
    let libre = c.trip
        && ((c.cassable && c.revient) || c.distance < K_PERCER || c.ruee || c.vitesse > K_FRANCHIT);
    let perce = (c.perfore || libre) && !c.boss;
    if perce {
        return Degat {
            vies: 0,
            perce: true,
            brise: true,
            touche: true,
            etat: if c.extra {
                INCHANGE
            } else if c.avance {
                APRES
            } else {
                AVANT
            },
        };
    }

    let touche = c.cassable && c.vies > 0;
    Degat {
        vies: c.vies - i32::from(touche),
        perce: false,
        brise: touche && c.vies == 1,
        touche,
        etat: INCHANGE,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn impact() -> Impact {
        Impact {
            distance: 1000.0,
            vitesse: 0.0,
            vies: 2,
            trip: false,
            perfore: false,
            ruee: false,
            cassable: true,
            revient: false,
            boss: false,
            extra: false,
            avance: true,
        }
    }

    #[test]
    fn origine_limites_exactes() {
        assert_eq!(trip_origine(60.0, 60.0, 240.0, true, 0, false), ALLER);
        assert_eq!(trip_origine(59.999, 60.0, 240.0, true, 0, false), AVANT);
        assert_eq!(trip_origine(240.0, 60.0, 240.0, true, 0, false), ALLER);
        assert_eq!(trip_origine(240.001, 60.0, 240.0, true, 0, false), APRES);
        assert_eq!(trip_origine(100.0, 60.0, 240.0, false, 0, false), RETOUR);
    }

    #[test]
    fn origine_franchie_et_nouveau() {
        assert_eq!(
            trip_origine(0.0, 60.0, 240.0, true, FRANCHIE, false),
            AVANT | FRANCHIE
        );
        assert_eq!(
            trip_origine(300.0, 60.0, 240.0, true, 0, true),
            APRES | FRANCHIE
        );
        assert_eq!(trip_origine(300.0, 60.0, 240.0, true, 0, false), APRES);
        assert_eq!(trip_origine(150.0, 60.0, 240.0, true, 0, true), ALLER);
        assert_eq!(
            trip_origine(300.0, 60.0, 240.0, false, FRANCHIE, false),
            APRES | FRANCHIE
        );
    }

    #[test]
    fn impact_perforation_limites() {
        let mut c = impact();
        c.trip = true;
        c.distance = K_PERCER;
        assert!(!trip_impact_obstacle(&c).perce);
        c.distance = K_PERCER - 0.001;
        let d = trip_impact_obstacle(&c);
        assert!(d.perce && d.brise && d.touche && d.vies == 0 && d.etat == APRES);
        c.distance = 1000.0;
        c.vitesse = K_FRANCHIT;
        assert!(!trip_impact_obstacle(&c).perce);
        c.vitesse = K_FRANCHIT + 0.01;
        assert!(trip_impact_obstacle(&c).perce);
    }

    #[test]
    fn impact_inversion_et_points() {
        let mut c = impact();
        c.trip = true;
        c.revient = true;
        assert!(trip_impact_obstacle(&c).perce);
        c.cassable = false;
        assert!(!trip_impact_obstacle(&c).perce);
        let mut c = impact();
        c.ruee = true;
        c.trip = true;
        assert!(trip_impact_obstacle(&c).perce);
        c.trip = false;
        assert!(!trip_impact_obstacle(&c).perce);
    }

    #[test]
    fn impact_extra_et_retour() {
        let mut c = impact();
        c.perfore = true;
        c.extra = true;
        let d = trip_impact_obstacle(&c);
        assert!(d.perce && d.etat == 255 && d.touche);
        c.extra = false;
        c.avance = false;
        assert_eq!(trip_impact_obstacle(&c).etat, AVANT);
    }

    #[test]
    fn impact_boss_prioritaire() {
        let mut c = impact();
        c.perfore = true;
        c.boss = true;
        let d = trip_impact_obstacle(&c);
        assert!(!d.perce && d.vies == 1 && !d.brise && d.touche);
        c.vies = 1;
        let d = trip_impact_obstacle(&c);
        assert!(d.brise && d.vies == 0 && d.touche);
    }

    #[test]
    fn impact_sans_degat() {
        let mut c = impact();
        c.vies = 0;
        let d = trip_impact_obstacle(&c);
        assert_eq!(
            d,
            Degat {
                vies: 0,
                perce: false,
                brise: false,
                touche: false,
                etat: 255
            }
        );
        c.vies = -1;
        assert_eq!(trip_impact_obstacle(&c).vies, -1);
        c.vies = 3;
        c.cassable = false;
        let d = trip_impact_obstacle(&c);
        assert_eq!(d.vies, 3);
        assert!(!d.touche);
    }
}
