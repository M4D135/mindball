//! Gestes des clins d'œil. Les noms traduits et les récompenses restent dans le jeu.

const HAUT: i32 = 0;
const CODE: [i32; 10] = [HAUT, HAUT, 1, 1, 2, 3, 2, 3, 4, 5];

#[unsafe(no_mangle)]
pub extern "C" fn trip_code(position: &mut i32, touche: i32) -> bool {
    if CODE.get(*position as usize) == Some(&touche) {
        *position += 1;
        if *position == CODE.len() as i32 {
            *position = 0;
            return true;
        }
    } else {
        // Un troisième haut laisse les deux derniers hauts en tête du code.
        *position = if touche != HAUT {
            0
        } else if *position == 2 {
            2
        } else {
            1
        };
    }
    false
}

#[repr(C)]
pub struct Secousse {
    extreme: f32,
    depuis: f32,
    sens: i32,
    coups: i32,
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_secousse(s: &mut Secousse, x: f32, dt: f32) -> bool {
    s.depuis += dt;
    if s.sens == 0 {
        s.sens = 1;
        s.extreme = x;
        return false;
    }
    let retour = (s.extreme - x) * s.sens as f32;
    if retour < 0.0 {
        s.extreme = x;
    }
    if retour < 55.0 {
        return false;
    }
    s.coups = if s.depuis < 0.38 { s.coups + 1 } else { 1 };
    s.depuis = 0.0;
    s.sens = -s.sens;
    s.extreme = x;
    if s.coups < 6 {
        return false;
    }
    s.coups = 0;
    true
}

#[repr(C)]
pub struct Renvois {
    pub(crate) coeurs: i32,
    pub(crate) immobiles: i32,
    x: f32,
    y: f32,
}

impl Default for Renvois {
    fn default() -> Self {
        Self {
            coeurs: 0,
            immobiles: 0,
            x: 1.0e9,
            y: 1.0e9,
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_series(r: &mut Renvois, ex: f32, ey: f32, demi: f32, x: f32, y: f32) {
    r.coeurs = if ex.abs().max(ey.abs()) < 0.34 * demi {
        r.coeurs + 1
    } else {
        0
    };
    r.immobiles = if (x - r.x).hypot(y - r.y) < 4.0 {
        r.immobiles + 1
    } else {
        0
    };
    r.x = x;
    r.y = y;
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn code_recommence_sans_faux_declenchement() {
        let mut position = 0;
        for i in 0..CODE.len() {
            for &touche in &CODE[..i] {
                assert!(!trip_code(&mut position, touche));
            }
            assert!(!trip_code(&mut position, 6));
            assert_eq!(position, 0);
        }
        for _ in 0..3 {
            assert!(!trip_code(&mut position, HAUT));
            for (i, &touche) in CODE.iter().enumerate() {
                assert_eq!(trip_code(&mut position, touche), i == 9);
            }
        }
    }

    #[test]
    fn seuils_de_secousse_et_de_temps() {
        let mut s = Secousse {
            extreme: 0.0,
            depuis: 9.0,
            sens: 0,
            coups: 0,
        };
        assert!(!trip_secousse(&mut s, 0.0, 0.0));
        assert!(!trip_secousse(&mut s, -54.99, 0.01));
        assert_eq!(s.coups, 0);
        assert!(!trip_secousse(&mut s, -55.0, 0.01));
        assert!(!trip_secousse(&mut s, 0.0, 0.38));
        assert_eq!(s.coups, 1);
        for i in 1..=5 {
            let x = if i % 2 == 0 { 0.0 } else { -55.0 };
            assert_eq!(trip_secousse(&mut s, x, 0.37), i == 5);
        }
        assert_eq!(s.coups, 0);
    }

    #[test]
    fn seuils_de_precision_stricts() {
        let mut r = Renvois {
            coeurs: 0,
            immobiles: 0,
            x: 0.0,
            y: 0.0,
        };
        trip_series(&mut r, 33.99, -10.0, 100.0, 3.0, 0.0);
        assert_eq!((r.coeurs, r.immobiles), (1, 1));
        trip_series(&mut r, 10.0, -34.0, 100.0, 3.0, 4.0);
        assert_eq!((r.coeurs, r.immobiles), (0, 0));
    }
}
