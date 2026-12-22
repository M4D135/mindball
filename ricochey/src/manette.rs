//! Réponse des sticks de RicocheyGamepadControls.cpp. FVector2D est en
//! double précision, mais la courbe et le filtre travaillent en simple.
#[repr(C)]
#[derive(Clone, Copy, Default, PartialEq, Debug)]
pub struct Stick {
    pub x: f64,
    pub y: f64,
}
impl Stick {
    pub const ZONE_MORTE: f32 = 0.14;
    pub const SEUIL: f32 = 0.06;
    pub const GAIN: f32 = 1.12;

    fn carre(self) -> f64 {
        self.x * self.x + self.y * self.y
    }

    fn limiter(self) -> Self {
        let q = self.carre();
        if q <= 1. {
            return self;
        }
        let k = 1. / q.sqrt();
        Self {
            x: self.x * k,
            y: self.y * k,
        }
    }

    pub fn intention(self) -> bool {
        self.carre() >= f64::from(Self::SEUIL * Self::SEUIL)
    }
    pub fn courbe(self) -> Self {
        let v = self.limiter();
        let m = v.carre().sqrt() as f32;
        if m <= Self::ZONE_MORTE {
            return Self::default();
        }
        let linear = ((m - Self::ZONE_MORTE) / (1. - Self::ZONE_MORTE)).clamp(0., 1.);
        let lisse = linear * linear * (3. - 2. * linear);
        let reponse = f64::from(linear + (lisse - linear) * 0.62);
        // Respecter l'ordre de la division puis de la multiplication.
        Self {
            x: v.x / f64::from(m) * reponse,
            y: v.y / f64::from(m) * reponse,
        }
    }

    pub fn suivre(self, cible: Self, dt: f32) -> Self {
        let au_repos = cible.x.abs() <= 0.001 && cible.y.abs() <= 0.001;
        let vitesse = if au_repos { 32. } else { 24. };
        let alpha = f64::from(1. - (-vitesse * dt.clamp(0., 0.1)).exp());
        let v = Self {
            x: self.x + (cible.x - self.x) * alpha,
            y: self.y + (cible.y - self.y) * alpha,
        };
        if au_repos && v.carre() < 0.000004 {
            Self::default()
        } else {
            v.limiter()
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn ricochey_stick_intention(brut: Stick) -> bool {
    brut.intention()
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_stick_courbe(brut: Stick) -> Stick {
    brut.courbe()
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_stick_suivre(actuel: Stick, cible: Stick, dt: f32) -> Stick {
    actuel.suivre(cible, dt)
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn intention_avant_deplacement() {
        let v = Stick { x: 0.1, y: 0. };
        assert!(v.intention());
        assert_eq!(v.courbe(), Stick::default());
        let v = Stick { x: 0.1, y: 0.1 }.courbe();
        assert!(v.x > 0.);
        assert_eq!(v.x, v.y);
    }
    #[test]
    fn diagonale_et_relachement() {
        let v = Stick { x: 1., y: -1. }.courbe();
        assert_eq!(v.x, -v.y);
        assert!((v.carre() - 1.).abs() < 1e-14);
        let zero = Stick::default();
        assert_eq!(zero.suivre(v, -1.), zero);
        assert_eq!(zero.suivre(v, 1.), zero.suivre(v, 0.1));
        let mut courant = v;
        for _ in 0..15 {
            courant = courant.suivre(zero, 1. / 60.);
        }
        assert_eq!(courant, zero);
    }
}
