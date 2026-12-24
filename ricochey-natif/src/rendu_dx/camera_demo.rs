//! Caméra extérieure de la démonstration (`windows/CameraDemo.hpp`).
//!
//! Le Y local garde le signe du tunnel. Ce contrat de rendu ne reçoit ni
//! commande du joueur, ni état de la partie.
use ferro_rendu::V4;
use ricochey::nombres::{max_std, sinus_cosinus};

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Point {
    pub x: f32,
    pub y: f32,
    pub z: f32,
}
/// Repère de la caméra, tel que le lit le nuanceur (48 octets). `droite.w`
/// vaut 1 quand le repère sert.
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Base {
    pub droite: V4,
    pub verticale: V4,
    pub avant: V4,
}
const _: () = assert!(size_of::<Base>() == 48);
impl Default for Base {
    fn default() -> Self {
        Self {
            droite: V4([1., 0., 0., 0.]),
            verticale: V4([0., 1., 0., 0.]),
            avant: V4([0., 0., 1., 0.]),
        }
    }
}
/// Plan de caméra : sans effet tant que sa base n'est pas active.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Plan {
    pub oeil: Point,
    pub base: Base,
    pub focale: f32,
}

fn moins(a: Point, b: Point) -> Point {
    Point {
        x: a.x - b.x,
        y: a.y - b.y,
        z: a.z - b.z,
    }
}
fn scalaire(a: Point, b: Point) -> f32 {
    a.x * b.x + a.y * b.y + a.z * b.z
}
fn croix(a: Point, b: Point) -> Point {
    Point {
        x: a.y * b.z - a.z * b.y,
        y: a.z * b.x - a.x * b.z,
        z: a.x * b.y - a.y * b.x,
    }
}
fn axe(a: Point, w: f32) -> V4 {
    V4([a.x, a.y, a.z, w])
}
fn xyz(a: V4) -> Point {
    Point {
        x: a.0[0],
        y: a.0[1],
        z: a.0[2],
    }
}
fn fini(p: Point) -> bool {
    p.x.is_finite() && p.y.is_finite() && p.z.is_finite()
}
pub fn unitaire(p: Point) -> Point {
    let n = scalaire(p, p).sqrt();
    if !n.is_finite() || n < 0.001 {
        return Point::default();
    }
    Point {
        x: p.x / n,
        y: p.y / n,
        z: p.z / n,
    }
}
pub fn active(b: &Base) -> bool {
    b.droite.0[3] > 0.5
}
/// Regarde `cible` depuis `oeil`, dans un couloir de demi-dimensions `demi`.
/// Plan inactif si l'œil sort du couloir ou si la visée s'écarte trop de l'axe.
pub fn visee(
    oeil: Point,
    cible: Point,
    demi: Point,
    support: bool,
    silhouette: bool,
    confort: bool,
    avant_min: f32,
) -> Plan {
    if !support
        || !silhouette
        || confort
        || !fini(oeil)
        || !fini(cible)
        || !fini(demi)
        || oeil.x.abs() + 40. >= demi.x
        || oeil.y.abs() + 40. >= demi.y
    {
        return Plan::default();
    }
    let avant = unitaire(moins(cible, oeil));
    // Refuser les segments dégénérés ou non couverts.
    if scalaire(avant, avant) < 0.99 || avant.z < avant_min {
        return Plan::default();
    }
    let droite = unitaire(croix(
        Point {
            x: 0.,
            y: 1.,
            z: 0.,
        },
        avant,
    ));
    let verticale = croix(avant, droite);
    // Identité : route originale, y compris le miroir courant.
    if avant.x == 0. && avant.y == 0. && avant.z == 1. {
        return Plan::default();
    }
    Plan {
        oeil,
        base: Base {
            droite: axe(droite, 1.),
            verticale: axe(verticale, 0.),
            avant: axe(avant, 0.),
        },
        focale: 0.,
    }
}
/// Repère de la réalisation (cm, radians), signé comme le pilote Metal : +Y
/// monde descend à l'écran par la négation dans le clip.
#[allow(clippy::too_many_arguments, reason = "Les arguments de l'original")]
pub fn orienter(
    oeil: Point,
    lacet: f32,
    tangage: f32,
    focale: f32,
    demi: Point,
    support: bool,
    silhouette: bool,
    confort: bool,
    visee_controlee: bool,
) -> Plan {
    if !lacet.is_finite() || !tangage.is_finite() || !focale.is_finite() || focale <= 0. {
        return Plan::default();
    }
    let ((sl, cl), (st, ct)) = (sinus_cosinus(lacet), sinus_cosinus(tangage));
    let avant = Point {
        x: sl * ct,
        y: st,
        z: cl * ct,
    };
    let cible = Point {
        x: oeil.x + 800. * avant.x,
        y: oeil.y + 800. * avant.y,
        z: oeil.z + 800. * avant.z,
    };
    let avant_min = if visee_controlee { -0.55 } else { 0.70 };
    let mut p = visee(oeil, cible, demi, support, silhouette, confort, avant_min);
    if active(&p.base) {
        p.focale = focale;
    }
    p
}
/// Sonde d'atelier : caméra fixe.
pub fn fixe(
    ancre: Point,
    cible: Point,
    demi: Point,
    support: bool,
    silhouette: bool,
    confort: bool,
) -> Plan {
    visee(ancre, cible, demi, support, silhouette, confort, 0.70)
}
/// Sonde d'atelier : caméra qui suit un point.
pub fn poursuite(
    suivi: Point,
    demi: Point,
    support: bool,
    silhouette: bool,
    confort: bool,
) -> Plan {
    let oeil = Point {
        x: suivi.x + 120.,
        y: suivi.y - 70.,
        z: suivi.z - 480.,
    };
    visee(oeil, suivi, demi, support, silhouette, confort, 0.70)
}
/// Copie de la projection du nuanceur.
#[allow(clippy::too_many_arguments, reason = "Les arguments de l'original")]
pub fn clip(
    q: Point,
    oeil: Point,
    largeur: f32,
    hauteur: f32,
    demi_h: f32,
    mut focale: f32,
    miroir: bool,
    hauteur_miroir: f32,
    confort: bool,
    plan: &Plan,
) -> [f32; 4] {
    let (mut x, mut z) = (q.x - oeil.x, q.z - oeil.z);
    let mut y = (if miroir {
        2. * hauteur_miroir - q.y
    } else {
        q.y
    }) - oeil.y;
    if active(&plan.base) && !miroir && !confort {
        let d = moins(q, plan.oeil);
        x = scalaire(d, xyz(plan.base.droite));
        y = scalaire(d, xyz(plan.base.verticale));
        z = scalaire(d, xyz(plan.base.avant));
        if plan.focale > 0. {
            focale = plan.focale;
        }
    }
    let aspect = largeur / fmax(hauteur, 1.);
    [
        x * focale / fmax(demi_h * aspect, 1.),
        -y * focale / fmax(demi_h, 1.),
        (z - 2.) * (12000. / 11998.),
        z,
    ]
}
/// `std::fmax` : le nombre l'emporte sur un NaN.
fn fmax(a: f32, b: f32) -> f32 {
    if a.is_nan() {
        b
    } else if b.is_nan() {
        a
    } else {
        max_std(a, b)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    const DEMI: Point = Point {
        x: 420.,
        y: 260.,
        z: 0.,
    };
    #[test]
    fn visee_de_face_reste_inactive() {
        let oeil = Point {
            x: 0.,
            y: 0.,
            z: 100.,
        };
        let p = fixe(oeil, Point { z: 900., ..oeil }, DEMI, true, true, false);
        assert!(!active(&p.base));
        let p = fixe(
            oeil,
            Point {
                x: 60.,
                y: -30.,
                z: 900.,
            },
            DEMI,
            true,
            true,
            false,
        );
        assert!(active(&p.base));
        assert!(!active(
            &fixe(
                oeil,
                Point {
                    x: 60.,
                    y: -30.,
                    z: 900.
                },
                DEMI,
                true,
                true,
                true
            )
            .base
        ));
    }
    #[test]
    fn oeil_hors_du_couloir() {
        let cible = Point {
            x: 0.,
            y: 0.,
            z: 900.,
        };
        let p = fixe(
            Point {
                x: 381.,
                y: 0.,
                z: 0.,
            },
            cible,
            DEMI,
            true,
            true,
            false,
        );
        assert!(!active(&p.base));
        let p = orienter(
            Point::default(),
            0.3,
            0.1,
            f32::NAN,
            DEMI,
            true,
            true,
            false,
            true,
        );
        assert_eq!(p, Plan::default());
    }
}
