//! Points de renvoi sur les vitres et historique des deux derniers pas de la boule.
//! Axes de l’affichage, distances en cm, pas de 1/120 seconde.
use super::{Fantome, trip_fantome};

const DT: f32 = 1.0 / 120.0;

#[repr(C)]
#[derive(Default, Debug, Clone, Copy, PartialEq)]
pub struct Appui {
    pub x: f32,
    pub y: f32,
    pub jumelle: bool,
}

#[repr(C)]
#[derive(Default, Debug, Clone, Copy, PartialEq)]
pub struct Trace {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub vol: bool,
}

#[repr(C)]
#[derive(Default, Debug, Clone, Copy, PartialEq)]
pub struct Tour {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub age: f32,
}

#[repr(C)]
#[derive(Default, Debug, Clone, Copy, PartialEq)]
pub struct Pas {
    pub trace: Trace,
    pub profondeur: f32,
    pub vitesse: f32,
    pub mesurer: bool,
    pub mur: bool,
    pub solide: bool,
}

#[repr(C)]
#[derive(Default, Debug, Clone, Copy, PartialEq)]
pub struct Mesure {
    pub vitesse: f32,
    pub mur: bool,
    pub obstacle: bool,
}

const _: () = {
    assert!(core::mem::size_of::<Appui>() == 12);
    assert!(core::mem::offset_of!(Appui, x) == 0);
    assert!(core::mem::offset_of!(Appui, y) == 4);
    assert!(core::mem::offset_of!(Appui, jumelle) == 8);
    assert!(core::mem::size_of::<Trace>() == 16);
    assert!(core::mem::offset_of!(Trace, x) == 0);
    assert!(core::mem::offset_of!(Trace, y) == 4);
    assert!(core::mem::offset_of!(Trace, z) == 8);
    assert!(core::mem::offset_of!(Trace, vol) == 12);
    assert!(core::mem::size_of::<Tour>() == 16);
    assert!(core::mem::offset_of!(Tour, x) == 0);
    assert!(core::mem::offset_of!(Tour, y) == 4);
    assert!(core::mem::offset_of!(Tour, z) == 8);
    assert!(core::mem::offset_of!(Tour, age) == 12);
    assert!(core::mem::size_of::<Pas>() == 28);
    assert!(core::mem::offset_of!(Pas, trace) == 0);
    assert!(core::mem::offset_of!(Pas, profondeur) == 16);
    assert!(core::mem::offset_of!(Pas, vitesse) == 20);
    assert!(core::mem::offset_of!(Pas, mesurer) == 24);
    assert!(core::mem::offset_of!(Pas, mur) == 25);
    assert!(core::mem::offset_of!(Pas, solide) == 26);
    assert!(core::mem::size_of::<Mesure>() == 8);
    assert!(core::mem::offset_of!(Mesure, vitesse) == 0);
    assert!(core::mem::offset_of!(Mesure, mur) == 4);
    assert!(core::mem::offset_of!(Mesure, obstacle) == 5);
};

#[unsafe(no_mangle)]
pub extern "C" fn trip_appui(x: f32, y: f32, vx: f32, vy: f32, portee: f32) -> Appui {
    let mut rx = x - vx;
    let mut ry = y - vy;
    let jumelle = rx.abs().max(ry.abs()) > portee;
    if jumelle {
        // En cas d’égalité on garde le premier point, vitre principale comprise.
        for (jx, jy) in [(-vx, vy), (vx, -vy), (-vx, -vy)] {
            if (x - jx).hypot(y - jy) < rx.hypot(ry) {
                rx = x - jx;
                ry = y - jy;
            }
        }
    }
    Appui {
        x: (rx / portee).clamp(-1.0, 1.0),
        y: (ry / portee).clamp(-1.0, 1.0),
        jumelle,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_perte(f: &mut Fantome, traces: &[Trace; 2], x: f32, y: f32, plan: f32) {
    if traces[0].vol && traces[1].vol {
        let a = traces[1];
        let b = traces[0];
        *f = Fantome {
            x,
            y,
            z: plan,
            vx: (b.x - a.x) / DT,
            vy: (b.y - a.y) / DT,
            vz: (-200.0_f32).min((b.z - a.z) / DT),
            reste: 0.9,
        };
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_suivre(
    f: &mut Fantome,
    traces: &mut [Trace; 2],
    tour: &mut Tour,
    p: &Pas,
) -> Mesure {
    trip_fantome(f, DT);

    let trace = p.trace;
    let vol = trace.vol;

    let mut vitesse = 0.0;
    if vol && p.mesurer && traces[0].vol {
        let v = (trace.z - traces[0].z).abs() / DT;
        if v > 50.0 && v < 4000.0 {
            vitesse = v;
        }
    }

    if tour.age >= 0.0 {
        tour.age = if tour.age > 3.0 { -1.0 } else { tour.age + DT };
    }
    if vol
        && traces[0].vol
        && traces[1].vol
        && trace.z < traces[0].z - 1.0
        && traces[0].z > traces[1].z
        && p.profondeur > 200.0
    {
        *tour = Tour {
            x: traces[0].x,
            y: traces[0].y,
            z: traces[0].z,
            age: 0.0,
        };
    }

    // Une brique traversée ne compte que si la boule repart dans l’autre sens.
    let avant = if traces[0].vol && traces[1].vol {
        traces[0].z - traces[1].z
    } else {
        0.0
    };
    let mur = p.mur;
    let obstacle = p.solide && avant * p.vitesse < 0.0;

    traces[1] = traces[0];
    traces[0] = trace;

    Mesure {
        vitesse,
        mur,
        obstacle,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn trace(x: f32, y: f32, z: f32, vol: bool) -> Trace {
        Trace { x, y, z, vol }
    }

    fn pas(
        trace: Trace,
        profondeur: f32,
        vitesse: f32,
        mesurer: bool,
        mur: bool,
        solide: bool,
    ) -> Pas {
        Pas {
            trace,
            profondeur,
            vitesse,
            mesurer,
            mur,
            solide,
        }
    }

    #[test]
    fn appui_centre_et_borne() {
        let a = trip_appui(10.0, -10.0, 10.0, -10.0, 5.0);
        assert_eq!(
            a,
            Appui {
                x: 0.0,
                y: 0.0,
                jumelle: false
            }
        );
        let b = trip_appui(15.0, -10.0, 10.0, -10.0, 5.0);
        assert_eq!(
            b,
            Appui {
                x: 1.0,
                y: 0.0,
                jumelle: false
            }
        );
    }

    #[test]
    fn appui_sur_chacune_des_jumelles() {
        for (x, y) in [(-12., 20.), (12., -20.), (-12., -20.)] {
            let a = trip_appui(x + 1.0, y - 2.0, 12., 20., 5.);
            assert_eq!(
                a,
                Appui {
                    x: 0.2,
                    y: -0.4,
                    jumelle: true
                }
            );
        }
    }

    #[test]
    fn appui_jumelle_egalite_hypot_ne_remplace_pas() {
        // rx=(6,0), jumelle i=1 (0,8): hypot(6,-8)=10 > 6; i=2 (0,-8) meme; i=3 (-0,-8) meme.
        // Aucun remplacement, normalisation avec rx initial.
        let a = trip_appui(6.0, 0.0, 0.0, 8.0, 5.0);
        assert!(a.jumelle);
        assert_eq!(a.x, 1.0); // 6/5 borne
        assert_eq!(a.y, -1.0); // -8/5 borne
    }

    #[test]
    fn perte_sans_deux_vols_inchange() {
        let mut f = Fantome {
            x: 1.0,
            y: 2.0,
            z: 3.0,
            vx: 4.0,
            vy: 5.0,
            vz: 6.0,
            reste: 7.0,
        };
        let avant = f;
        trip_perte(
            &mut f,
            &[trace(0.0, 0.0, 0.0, true), trace(0.0, 0.0, 0.0, false)],
            9.0,
            9.0,
            9.0,
        );
        assert_eq!(f, avant);
    }

    #[test]
    fn perte_deux_vols_vz_plancher() {
        let mut f = Fantome::default();
        let traces = [
            trace(120.0, 60.0, 12000.0, true),
            trace(0.0, 0.0, 0.0, true),
        ];
        trip_perte(&mut f, &traces, 1.0, 2.0, 3.0);
        assert_eq!(f.x, 1.0);
        assert_eq!(f.y, 2.0);
        assert_eq!(f.z, 3.0);
        assert_eq!(f.vx, 120.0 / DT);
        assert_eq!(f.vy, 60.0 / DT);
        assert_eq!(f.vz, -200.0);
        assert_eq!(f.reste, 0.9);
    }

    #[test]
    fn suivre_mesure_hors_intervalle_et_age() {
        let mut f = Fantome {
            x: 0.0,
            y: 0.0,
            z: 0.0,
            vx: 120.0,
            vy: 0.0,
            vz: 0.0,
            reste: 1.0,
        };
        let mut traces = [trace(0.0, 0.0, 0.0, true), trace(0.0, 0.0, 0.0, true)];
        let mut tour = Tour {
            x: 0.0,
            y: 0.0,
            z: 0.0,
            age: 3.0,
        };
        // delta z = 1 -> v = 120, dans l'intervalle.
        let m = trip_suivre(
            &mut f,
            &mut traces,
            &mut tour,
            &pas(trace(0.0, 0.0, 1.0, true), 0.0, 1.0, true, false, false),
        );
        assert_eq!(m.vitesse, 1.0 / DT);
        assert_eq!(tour.age, 3.0 + DT);
        assert_eq!(f.x, 120.0 * DT);
        assert_eq!(traces[1].z, 0.0);
        assert_eq!(traces[0].z, 1.0);
        // delta z = 0.001 -> v = 0.12 hors intervalle bas.
        let m = trip_suivre(
            &mut f,
            &mut traces,
            &mut tour,
            &pas(trace(0.0, 0.0, 1.001, true), 0.0, 1.0, true, false, false),
        );
        assert_eq!(m.vitesse, 0.0);
        assert_eq!(tour.age, -1.0);
    }

    #[test]
    fn suivre_age_expire_et_tour_et_obstacle() {
        let mut f = Fantome::default();
        let mut traces = [trace(7.0, 8.0, 300.0, true), trace(0.0, 0.0, 200.0, true)];
        let mut tour = Tour {
            x: 0.0,
            y: 0.0,
            z: 0.0,
            age: 3.5,
        };
        let m = trip_suivre(
            &mut f,
            &mut traces,
            &mut tour,
            &pas(trace(0.0, 0.0, 298.0, true), 201.0, -1.0, false, true, true),
        );
        assert_eq!(
            tour,
            Tour {
                x: 7.0,
                y: 8.0,
                z: 300.0,
                age: 0.0
            }
        );
        assert_eq!(
            m,
            Mesure {
                vitesse: 0.0,
                mur: true,
                obstacle: true
            }
        ); // avant=100, vitesse -1 produit <0
        assert_eq!(traces[1].z, 300.0);
        assert_eq!(traces[0].z, 298.0);
    }

    #[test]
    fn suivre_hors_vol_fantome_avance_sans_mesure() {
        let mut f = Fantome {
            x: 0.0,
            y: 0.0,
            z: 0.0,
            vx: 120.0,
            vy: 0.0,
            vz: 0.0,
            reste: 1.0,
        };
        let mut traces = [trace(0.0, 0.0, 100.0, true), trace(0.0, 0.0, 90.0, true)];
        let mut tour = Tour {
            x: 0.0,
            y: 0.0,
            z: 0.0,
            age: -1.0,
        };
        let m = trip_suivre(
            &mut f,
            &mut traces,
            &mut tour,
            &pas(trace(0.0, 0.0, 50.0, false), 300.0, 1.0, true, false, true),
        );
        assert_eq!(f.x, 120.0 * DT);
        assert_eq!(m.vitesse, 0.0);
        assert!(!m.obstacle);
        assert_eq!(tour.age, -1.0);
    }
}
