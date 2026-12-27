//! Ouverture réelle des cloisons, envol et retour. Toutes les distances sont en centimètres.
const K_OUVERTURE: f32 = 5.0;
const K_OUVRE_PRES: f32 = 380.0;
const K_OUVRE_EN: f32 = 0.45;
const K_MURS_REVIENNENT: f32 = 1.1;

#[repr(C)]
#[derive(Copy, Clone, Debug)]
pub struct Echelle {
    pub trou: f32,
    pub obstacle: f32,
    pub fini: bool,
}

#[repr(C)]
#[derive(Copy, Clone, Debug)]
pub struct Figer {
    pub x: f32,
    pub y: f32,
    pub largeur: f32,
    pub hauteur: f32,
    pub monde_x: f32,
    pub monde_y: f32,
    pub triangle: bool,
}

#[repr(C)]
#[derive(Copy, Clone, Debug)]
pub struct Mur {
    pub cle: u64,
    pub age: f32,
    pub facteur: f32,
    pub but: f32,
    pub touche: bool,
}

#[repr(C)]
#[derive(Copy, Clone, Debug)]
pub struct Limites {
    pub profondeur: f64,
    pub seuil: f32,
}

const _: () = assert!(std::mem::size_of::<Echelle>() == 12);
const _: () = assert!(std::mem::offset_of!(Echelle, trou) == 0);
const _: () = assert!(std::mem::offset_of!(Echelle, obstacle) == 4);
const _: () = assert!(std::mem::offset_of!(Echelle, fini) == 8);

const _: () = assert!(std::mem::size_of::<Figer>() == 28);
const _: () = assert!(std::mem::offset_of!(Figer, x) == 0);
const _: () = assert!(std::mem::offset_of!(Figer, y) == 4);
const _: () = assert!(std::mem::offset_of!(Figer, largeur) == 8);
const _: () = assert!(std::mem::offset_of!(Figer, hauteur) == 12);
const _: () = assert!(std::mem::offset_of!(Figer, monde_x) == 16);
const _: () = assert!(std::mem::offset_of!(Figer, monde_y) == 20);
const _: () = assert!(std::mem::offset_of!(Figer, triangle) == 24);

const _: () = assert!(std::mem::size_of::<Mur>() == 24);
const _: () = assert!(std::mem::offset_of!(Mur, cle) == 0);
const _: () = assert!(std::mem::offset_of!(Mur, age) == 8);
const _: () = assert!(std::mem::offset_of!(Mur, facteur) == 12);
const _: () = assert!(std::mem::offset_of!(Mur, but) == 16);
const _: () = assert!(std::mem::offset_of!(Mur, touche) == 20);

const _: () = assert!(std::mem::size_of::<Limites>() == 16);
const _: () = assert!(std::mem::offset_of!(Limites, seuil) == 8);

#[unsafe(no_mangle)]
pub extern "C" fn trip_murs_envol(ouverture: &mut f32, dt: f32) -> Echelle {
    let k = K_OUVERTURE.powf(dt / 0.7);
    *ouverture *= k;
    let fini = *ouverture >= K_OUVERTURE;
    let s = f32::max(0.02, (K_OUVERTURE - *ouverture) / (K_OUVERTURE - 1.0));
    let r = s / f32::max(0.02, (K_OUVERTURE - *ouverture / k) / (K_OUVERTURE - 1.0));
    Echelle {
        trou: k,
        obstacle: r,
        fini,
    }
}

fn facteur_retour(age: f32) -> f32 {
    let u = age / K_MURS_REVIENNENT;
    let u = u.clamp(0.0, 1.0);
    1.0 + (K_OUVERTURE - 1.0) * (1.0 - u) * (1.0 - u)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_murs_retour(age: &mut f32, dt: f32) -> Echelle {
    if *age < 0.0 {
        return Echelle {
            trou: 1.0,
            obstacle: 1.0,
            fini: true,
        };
    }
    let avant = if *age > 0.0 {
        facteur_retour(*age)
    } else {
        1.0
    };
    *age += dt;
    let k = facteur_retour(*age) / avant;
    let r = f32::min(1.0, 0.04 + *age / K_MURS_REVIENNENT)
        / (if avant > 1.0 {
            f32::min(1.0, 0.04 + (*age - dt) / K_MURS_REVIENNENT)
        } else {
            1.0
        });
    let fini = *age >= K_MURS_REVIENNENT;
    if fini {
        *age = -1.0;
    }
    Echelle {
        trou: k,
        obstacle: r,
        fini,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_mur_figer(f: &mut Figer) -> f32 {
    let echelle_x = f.monde_x / 360.0;
    f.largeur = f32::max(1.0, f.largeur);
    f.hauteur = f32::max(1.0, f.hauteur);
    if echelle_x > 0.0 {
        f.x /= echelle_x;
    }
    let mut b = f32::max(
        f32::max(K_OUVERTURE, 2.6 * f.monde_x / f.largeur),
        2.6 * f.monde_y / f.hauteur,
    );
    if f.triangle {
        b *= 1.8;
    }
    b
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_mur_etape(mu: &mut Mur, distance: f32, dt: f32) -> f32 {
    if mu.age >= K_OUVRE_EN {
        return 1.0;
    }
    let ouverture = ((K_OUVRE_PRES - distance) / (K_OUVRE_PRES - 125.0)).clamp(0.0, 1.0);
    mu.age = f32::min(K_OUVRE_EN, f32::max(mu.age + dt, K_OUVRE_EN * ouverture));
    let u = mu.age / K_OUVRE_EN;
    let l = u * u * (3.0 - 2.0 * u);
    let cible = mu.but.powf(l);
    let k = cible / f32::max(1.0, mu.facteur);
    mu.facteur = cible;
    k
}

/// Sans bille libre, aucune cloison ne peut déjà se trouver derrière elle.
/// On ne transporte entre le moteur et Rust que les deux seuils du pas.
#[unsafe(no_mangle)]
pub extern "C" fn trip_murs_limites(profondeur: f64, vitesse: f32, libre: bool) -> Limites {
    // Garder le labyrinthe même pendant un sprint. Le dernier dégagement
    // est asservi à la distance restante à la vitre (125 cm).
    let seuil = (0.32 * vitesse).clamp(K_OUVRE_PRES, 475.0);
    Limites {
        profondeur: if libre { profondeur } else { f64::NEG_INFINITY },
        seuil,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn ouverture_au_sprint_et_sortie_avec_bille_libre() {
        let a = trip_murs_limites(550.0, 0.0, false);
        assert!(a.profondeur < 0.);
        assert_eq!(a.seuil, 380.);
        let b = trip_murs_limites(550., 1250., true);
        assert_eq!(b.profondeur, 550.);
        assert_eq!(b.seuil, 400.);
        let c = trip_murs_limites(551., 1250.0_f32.next_up(), true);
        assert!(c.seuil < 401.);
        assert_eq!(trip_murs_limites(550., 3200., true).seuil, 475.);
        assert!(c.profondeur > 550.);
    }
    #[test]
    fn acceleration_collee() {
        let mut mur = Mur {
            cle: 1,
            age: 0.0,
            facteur: 1.0,
            but: 5.0,
            touche: true,
        };
        let dt = 1.0 / 120.0;
        assert!(trip_mur_etape(&mut mur, 0.0, dt) > 1.0);
        assert_eq!(mur.age, K_OUVRE_EN);
        assert_eq!(trip_mur_etape(&mut mur, 0.0, dt), 1.0);
    }

    #[test]
    fn aller_puis_retour() {
        let dt = 1.0 / 120.0;
        let mut ouverture = 1.0;
        let mut fini = false;
        for _ in 0..1000 {
            let e = trip_murs_envol(&mut ouverture, dt);
            assert!(e.trou > 1.0);
            if e.fini {
                fini = true;
                break;
            }
        }
        assert!(fini);
        assert!(ouverture >= K_OUVERTURE);

        let mut age = 0.0;
        let mut dernier = Echelle {
            trou: 1.0,
            obstacle: 1.0,
            fini: false,
        };
        for _ in 0..1000 {
            dernier = trip_murs_retour(&mut age, dt);
            if dernier.fini {
                break;
            }
        }
        assert!(dernier.fini);
        assert_eq!(age, -1.0);
        let identite = trip_murs_retour(&mut age, dt);
        assert_eq!(identite.trou, 1.0);
        assert_eq!(identite.obstacle, 1.0);
        assert!(identite.fini);
    }

    #[test]
    fn figer_max_et_triangle() {
        let mut f = Figer {
            x: 720.0,
            y: 10.0,
            largeur: 0.0,
            hauteur: 100.0,
            monde_x: 360.0,
            monde_y: 100.0,
            triangle: false,
        };
        let b = trip_mur_figer(&mut f);
        assert_eq!(f.largeur, 1.0);
        assert_eq!(f.x, 720.0);
        assert_eq!(b, 2.6_f32 * 360.0);

        let mut f = Figer {
            x: 720.0,
            y: 10.0,
            largeur: 0.0,
            hauteur: 100.0,
            monde_x: 360.0,
            monde_y: 100.0,
            triangle: true,
        };
        assert_eq!(trip_mur_figer(&mut f), 2.6_f32 * 360.0 * 1.8);
    }
}
