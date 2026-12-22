//! RICOCHEY C1. Les profondeurs absolues et les vitesses dans le plan
//! restent en f64. Les seuils de jeu et les impulsions sont calculés en f32.
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Rebond {
    pub vx: f64,
    pub vy: f64,
    pub profondeur: f32,
    pub vitesse: f32,
    pub points: i32,
}
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Impact {
    pub centre: f64,
    pub distance: f64,
    pub vitesse: f32,
    pub plafond: f32,
    pub vers_fond: bool,
    pub bumper: bool,
    pub ferro: bool,
}
impl Impact {
    fn resultat(self) -> Rebond {
        Rebond {
            vx: 0.,
            vy: 0.,
            profondeur: ((self.centre - self.distance) as f32).clamp(0., 3400.),
            vitesse: self.vitesse.abs(),
            points: 0,
        }
    }
    fn choc(self, extra: bool) -> Rebond {
        let mut r = self.resultat();
        if extra {
            r.vitesse = r.vitesse.max(1120.);
        }
        if self.bumper {
            r.vitesse = (r.vitesse * 1.12 + 150.).min(self.plafond);
            r.points = if self.ferro { 3 } else { 50 };
        } else if !extra {
            r.vitesse = if self.vers_fond {
                r.vitesse.min(self.plafond)
            } else {
                ricochey_proximite(r.vitesse, self.plafond, self.centre - self.distance)
            };
        }
        if !self.vers_fond {
            r.vitesse = -r.vitesse;
        }
        r
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_proximite(vitesse: f32, plafond: f32, distance: f64) -> f32 {
    let avant = distance as f32;
    if avant <= 0. {
        return vitesse.min(plafond);
    }
    let facteur = (1. - avant / 950.).max(0.);
    (vitesse * (1. + 0.32 * facteur)).min(plafond)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_obstacle(impact: Impact, extra: bool) -> Rebond {
    impact.choc(extra)
}

#[repr(C)]
pub struct Porte {
    pub vx: f64,
    pub vy: f64,
    pub demi_x: f64,
    pub demi_y: f64,
    pub rebonds: i32,
    pub renvois: i32,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_impact_porte(impact: Impact, p: Porte) -> Rebond {
    let mut r = impact.resultat();
    r.vx = p.vx;
    r.vy = p.vy;
    let v = r.vitesse.max(1120.);
    r.vitesse = if impact.vers_fond { v } else { -v };
    if !impact.vers_fond && r.profondeur < 60. {
        let pousser = |val: f64, demi: f64, n: i32, force: f32| {
            let echelle = (demi as f32 - 40.).max(40.);
            let borne = (1300. / echelle) as f64;
            let coup = if n % 2 == 0 { force } else { -force } / echelle;
            (val + coup as f64).clamp(-borne, borne)
        };
        r.vx = pousser(r.vx, p.demi_x, p.rebonds, 320.);
        r.vy = pousser(r.vy, p.demi_y, p.renvois, 192.);
    }
    r
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Score {
    pub points: i32,
    pub combo: i32,
    pub duree: f32,
    pub multiplicateur: f32,
    pub report: f32,
}
impl Score {
    fn gain(&mut self, points: i32) {
        self.points += if self.multiplicateur > 0. {
            points * 2
        } else {
            points
        };
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_distance(mut s: Score, ferro: bool, cm: f64, dt: f32) -> Score {
    s.report += if ferro { cm / 100. } else { cm } as f32;
    if s.report >= 1. {
        let gain = s.report.floor() as i32;
        s.report -= gain as f32;
        s.points += gain;
    }
    if s.combo > 0 {
        s.duree -= dt;
        if s.duree <= 0. {
            s.combo = 0;
            s.duree = 0.;
        }
    }
    s.multiplicateur = (s.multiplicateur - dt).max(0.);
    s
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_points(mut s: Score, ferro: bool, action: u8) -> Score {
    let points = match action {
        0 => {
            s.combo += 1;
            s.duree = 3.;
            if ferro {
                20 + s.combo.min(5) * 3
            } else {
                100 + s.combo * 25
            }
        }
        1 => {
            if ferro {
                6
            } else {
                75
            }
        }
        2 => {
            if ferro {
                12
            } else {
                100
            }
        }
        3 => {
            if ferro {
                10
            } else {
                150
            }
        }
        4 => {
            if ferro {
                2 * s.combo.min(3)
            } else {
                50 * s.combo.min(20)
            }
        }
        5 => {
            if ferro {
                6
            } else {
                120
            }
        }
        _ => 0,
    };
    s.gain(points);
    s
}
#[repr(C)]
pub struct Passage {
    pub bonus: i32,
    pub report: f32,
    pub vies: i32,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_passage(ferro: bool, temps: f32, stage: i32, mut vies: i32) -> Passage {
    let secondes = (temps.floor() as i32).max(0);
    let bonus = if ferro {
        secondes.min(25) * 2
    } else {
        secondes * 100
    };
    let report = (temps * 0.35).floor().clamp(0., 12.);
    let fini = stage + 1;
    if fini % 4 == 0 && vies < 5 {
        vies = (vies
            + if fini <= 10 {
                2
            } else if fini <= 20 {
                1
            } else {
                0
            })
        .min(5);
    }
    Passage {
        bonus,
        report,
        vies,
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn vitesse_de_retour() {
        let i = Impact {
            centre: 350.,
            distance: 100.,
            vitesse: 605.,
            plafond: 1350.,
            vers_fond: false,
            bumper: false,
            ferro: true,
        };
        assert_eq!(i.choc(true).vitesse, -1120.);
        assert!(i.choc(false).vitesse > -1120.);
        let fort = Impact { bumper: true, ..i }.choc(true);
        assert_eq!((fort.vitesse, fort.points), (-1350., 3));
        assert_eq!(ricochey_proximite(605., 1350., 0.), 605.);
    }
    #[test]
    fn report_et_vies() {
        let p = ricochey_passage(true, 49.8, 7, 3);
        assert_eq!((p.bonus, p.report, p.vies), (50, 12., 5));
        let p = ricochey_passage(false, 10.8, 11, 3);
        assert_eq!((p.bonus, p.report, p.vies), (1000, 3., 4));
        assert_eq!(ricochey_passage(false, 1., 23, 1).vies, 1);
    }
}
