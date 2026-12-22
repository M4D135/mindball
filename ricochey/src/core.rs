// Ricochey FERRO 0.1.9 build 54, trois difficultés.
// StepBallPhysics du moteur commun b7a946b / c2c764b.
// Conserver les arrondis f32 des constantes et du pas avant promotion en f64.

#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq)]
pub struct Ball {
    pub x: f64,
    pub y: f64,
    pub vx: f64,
    pub vy: f64,
    pub sx: f64,
    pub sy: f64,
    pub depth: f32,
    pub vz: f32,
}

/// Plafond longitudinal, section indexée à partir de zéro.
pub fn cap(stage: usize) -> f32 {
    cap_for(stage, 1)
}
pub fn cap_for(stage: usize, difficulty: i32) -> f32 {
    let nominal = match stage {
        0..=2 => 1300.0 + stage as f32 * 50.0,
        3..=7 => 1400.0 + (stage - 2) as f32 * 60.0,
        8..=19 => 1700.0 + (stage - 7) as f32 * 40.0,
        _ => 2180.0 + (stage - 19) as f32 * 15.0,
    };
    let scale = match difficulty {
        0 => 0.9,
        2 => 1.08,
        _ => 1.0,
    };
    (nominal * scale).clamp(1012.5, 2950.)
}

/// Vitesse de service, avec l'augmentation par dizaine de sections.
pub fn launch(stage: usize) -> f32 {
    launch_for(stage, 1)
}
pub fn launch_for(stage: usize, difficulty: i32) -> f32 {
    let base = match stage {
        0..=2 => 1120.0 + stage as f32 * 40.0,
        3..=7 => 1240.0 + (stage - 2) as f32 * 40.0,
        _ => (1500.0 + (stage - 7) as f32 * 20.0).min(1900.0),
    };
    let decade = (stage.saturating_add(1) as f32 / 10.0).floor();
    let scale = match difficulty {
        0 => 0.8,
        2 => 1.2,
        _ => 1.0,
    };
    (base * scale * (1.0 + 0.01 * decade)).min(cap_for(stage, difficulty))
}

impl Ball {
    /// Un pas à 120 Hz après les aimants, avant la raquette et les obstacles.
    /// speed est l'avance du joueur. Les demi-dimensions monde incluent le rayon.
    /// Retourne le masque X=1, Y=2, fond=4. Un coin vaut un seul choc mural.
    /// Si depth <= 0, l'appelant doit décider de la prise ou de la perte.
    pub fn step(&mut self, speed: f32, half_x: f64, half_y: f64) -> u8 {
        self.step_dt(speed, half_x, half_y, 1.0 / 120.0)
    }
    pub fn step_dt(&mut self, speed: f32, half_x: f64, half_y: f64, dt: f32) -> u8 {
        const EPS: f64 = 0.0001_f32 as f64;
        if self.sx.abs() <= EPS && self.sy.abs() <= EPS {
            self.sx = 0.0;
            self.sy = 0.0;
        } else {
            // Le moteur arrondit chaque limite en float après la division double.
            let side = |half: f64| (1300.0 / (half - 40.0).max(40.0)) as f32 as f64;
            let mx = side(half_x);
            let my = side(half_y);
            self.vx = (self.vx + self.sx * dt as f64).clamp(-mx, mx);
            self.vy = (self.vy + self.sy * dt as f64).clamp(-my, my);
            self.sx *= 0.965_f32 as f64;
            self.sy *= 0.965_f32 as f64;
        }
        let delta = ((0.52_f32 + speed * 0.00022) * dt) as f64;
        self.x += self.vx * delta;
        self.y += self.vy * delta;
        let mut hits = 0;
        const X: f64 = 0.92_f32 as f64;
        const Y: f64 = 0.78_f32 as f64;
        if self.x.abs() > X {
            self.x = self.x.clamp(-X, X);
            self.vx = -self.vx;
            hits |= 1;
        }
        if self.y.abs() > Y {
            self.y = self.y.clamp(-Y, Y);
            self.vy = -self.vy;
            hits |= 2;
        }
        self.depth += (self.vz - speed) * dt;
        if self.depth >= 3400.0 {
            self.depth = 3400.0;
            self.vz = -self.vz.abs();
            hits |= 4;
        }
        hits
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn rampes() {
        assert_eq!(
            [0, 2, 7, 19, 49, 159].map(cap),
            [1300., 1400., 1700., 2180., 2630., 2950.]
        );
        assert_eq!(
            [0, 2, 3, 7, 8, 49].map(launch),
            [1120., 1200., 1280., 1440., 1520., 1900. * 1.05]
        );
    }
    #[test]
    fn coin_et_fond() {
        let mut b = Ball {
            x: 0.919,
            y: -0.779,
            vx: 1.,
            vy: -1.,
            depth: 3399.,
            vz: 1300.,
            ..Ball::default()
        };
        assert_eq!(b.step(500., 564., 260.), 7);
        assert_eq!((b.vx, b.vy, b.vz, b.depth), (-1., 1., -1300., 3400.));
        assert_eq!(b.step(500., 564., 260.), 0);
    }
    #[test]
    fn plan_raquette_et_seuil_spin() {
        let mut b = Ball {
            vx: 5.,
            sx: 0.0001_f32 as f64,
            vz: -700.,
            ..Ball::default()
        };
        assert_eq!(b.step(500., 564., 260.), 0);
        assert_eq!((b.vx, b.sx, b.depth), (5., 0., -10.000001));
        b.sy = 0.0001_f64;
        b.step(0., 564., 260.);
        assert_eq!(b.vx, (1300.0_f64 / 524.) as f32 as f64);
        assert!(b.sy > 0.);
    }
}
