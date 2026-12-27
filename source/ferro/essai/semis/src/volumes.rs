//! Contacts en trois dimensions dans le repère des modèles de Trip.
//! Une tangence seule laisse le passage libre. Les tests de la boule
//! tenue mesurent les distances en centimètres après la coupe en profondeur.
pub mod mobiles;

use std::sync::LazyLock;

#[repr(C)]
#[derive(Default, Copy, Clone)]
pub struct P {
    pub x: f64,
    pub y: f64,
    pub z: f64,
}

#[repr(C)]
#[derive(Default, Copy, Clone)]
pub struct Face {
    pub a: P,
    pub u: P,
    pub v: P,
}

const _: () = {
    use std::mem::{align_of, size_of};
    assert!(size_of::<P>() == 24 && align_of::<P>() == 8);
    assert!(size_of::<Face>() == 72);
};

// Numérotation de volume_obstacle::Forme, partagée avec les hôtes.
const BOITE: i32 = 0;
const PYRAMIDE: i32 = 1;
const CONE: i32 = 2;
const CYLINDRE: i32 = 3;
const SPHERE: i32 = 4;
const TRIANGLES: usize = 756;

#[derive(Copy, Clone)]
struct Bande {
    inverse_norme: f64,
    y: f64,
    limite: f64,
}

static NORMALES_CYLINDRE: LazyLock<[P; 48]> = LazyLock::new(|| {
    std::array::from_fn(|i| {
        let theta = (i as f64 + 0.5) * 2.0 * std::f64::consts::PI / 48.0;
        P {
            x: theta.cos(),
            y: theta.sin(),
            z: 0.0,
        }
    })
});

static AZIMUTS_SPHERE: LazyLock<[P; 96]> = LazyLock::new(|| {
    std::array::from_fn(|j| {
        let angle = (j as f64 + 0.5) * 2.0 * std::f64::consts::PI / 96.0;
        P {
            x: angle.cos(),
            y: 0.0,
            z: angle.sin(),
        }
    })
});

static BANDES_SPHERE: LazyLock<[Bande; 48]> = LazyLock::new(|| {
    std::array::from_fn(|k| {
        let a = (k as f64 / 48.0 - 0.5) * std::f64::consts::PI;
        let b = ((k + 1) as f64 / 48.0 - 0.5) * std::f64::consts::PI;
        let y0 = 0.5 * a.sin();
        let y1 = 0.5 * b.sin();
        let cos_secteur = (std::f64::consts::PI / 96.0).cos();
        let r0 = 0.5 * a.cos() * cos_secteur;
        let r1 = 0.5 * b.cos() * cos_secteur;
        let pente = (r1 - r0) / (y1 - y0);
        let i = 1.0 / f64::hypot(1.0, pente);
        Bande {
            inverse_norme: i,
            y: -pente * i,
            limite: (r0 - pente * y0) * i,
        }
    })
});

fn moins(a: P, b: P) -> P {
    P {
        x: a.x - b.x,
        y: a.y - b.y,
        z: a.z - b.z,
    }
}

fn plus(a: P, b: P) -> P {
    P {
        x: a.x + b.x,
        y: a.y + b.y,
        z: a.z + b.z,
    }
}

fn fois(p: P, k: f64) -> P {
    P {
        x: p.x * k,
        y: p.y * k,
        z: p.z * k,
    }
}

fn produit(a: P, b: P) -> f64 {
    a.x * b.x + a.y * b.y + a.z * b.z
}

fn croise(a: P, b: P) -> P {
    P {
        x: a.y * b.z - a.z * b.y,
        y: a.z * b.x - a.x * b.z,
        z: a.x * b.y - a.y * b.x,
    }
}

fn carre(p: P) -> f64 {
    produit(p, p)
}

// Les angles restent fixes pendant tout un trajet, même si le centre se
// déplace. Les six valeurs sont communes aux deux extrémités et aux essais
// intermédiaires. Garder l'ordre des opérations près des arêtes du maillage.
struct Rotation {
    cx: f64,
    sx: f64,
    cy: f64,
    sy: f64,
    cz: f64,
    sz: f64,
}

impl Rotation {
    fn nouvelle(angles: P) -> Self {
        const RAD: f64 = std::f64::consts::PI / 180.0;
        let ax = angles.x * RAD;
        let ay = angles.y * RAD;
        let az = angles.z * RAD;
        Self {
            cx: ax.cos(),
            sx: ax.sin(),
            cy: ay.cos(),
            sy: ay.sin(),
            cz: az.cos(),
            sz: az.sin(),
        }
    }

    // Inverse des rotations du rendu, puis normalisation suivant chaque axe.
    fn local(&self, p: P, centre: P, taille: P) -> P {
        let x = p.x - centre.x;
        let y = p.y - centre.y;
        let z = p.z - centre.z;
        let u = self.cz * x + self.sz * y;
        let v = -self.sz * x + self.cz * y;
        let w = self.sy * u + self.cy * z;
        P {
            x: (self.cy * u - self.sy * z) / taille.x,
            y: (self.cx * v + self.sx * w) / taille.y,
            z: (-self.sx * v + self.cx * w) / taille.z,
        }
    }
}

fn local_interne(p: P, centre: P, taille: P, angles: P) -> P {
    Rotation::nouvelle(angles).local(p, centre, taille)
}

fn demi_espace(bas: &mut f64, haut: &mut f64, a: P, b: P, n: P, d: f64) -> bool {
    let f = |p: P| n.x * p.x + n.y * p.y + n.z * p.z - d;
    let gauche = f(a);
    let droite = f(b);
    const EPS: f64 = 2e-6;
    let x = gauche + EPS;
    let y = droite + EPS;
    if x > 0.0 && y > 0.0 {
        return false;
    }
    if x <= 0.0 && y <= 0.0 {
        return true;
    }
    let t = x / (x - y);
    if x > 0.0 {
        *bas = f64::max(*bas, t);
    } else {
        *haut = f64::min(*haut, t);
    }
    *bas <= *haut
}

fn trip_volume_interne(forme: i32, a: P, b: P) -> bool {
    // Deux bornes rapides encadrent les 48 bandes et les 96 secteurs
    // de la sphère. Seule la couronne intermédiaire nécessite ses plans.
    let mut bas = 0.0f64;
    let mut haut = 1.0f64;
    if forme == SPHERE {
        let d = moins(b, a);
        let l2 = produit(d, d);
        let t = if l2 > 0.0 {
            (-produit(a, d) / l2).clamp(0.0, 1.0)
        } else {
            0.0
        };
        let q = P {
            x: a.x + t * d.x,
            y: a.y + t * d.y,
            z: a.z + t * d.z,
        };
        let r2 = produit(q, q);
        if r2 >= 0.25 {
            return false;
        }
        if r2 < 0.499 * 0.499 {
            return true;
        }
        for &bande in BANDES_SPHERE.iter() {
            for &direction in AZIMUTS_SPHERE.iter() {
                if !demi_espace(
                    &mut bas,
                    &mut haut,
                    a,
                    b,
                    P {
                        x: direction.x * bande.inverse_norme,
                        y: bande.y,
                        z: direction.z * bande.inverse_norme,
                    },
                    bande.limite,
                ) {
                    return false;
                }
            }
        }
        return true;
    }
    if !(BOITE..=CYLINDRE).contains(&forme) {
        return false;
    }
    for normale in [
        P {
            x: 1.0,
            y: 0.0,
            z: 0.0,
        },
        P {
            x: -1.0,
            y: 0.0,
            z: 0.0,
        },
        P {
            x: 0.0,
            y: 1.0,
            z: 0.0,
        },
        P {
            x: 0.0,
            y: -1.0,
            z: 0.0,
        },
        P {
            x: 0.0,
            y: 0.0,
            z: 1.0,
        },
        P {
            x: 0.0,
            y: 0.0,
            z: -1.0,
        },
    ] {
        if !demi_espace(&mut bas, &mut haut, a, b, normale, 0.5) {
            return false;
        }
    }
    if forme == BOITE {
        return true;
    }
    if forme == PYRAMIDE {
        for normale in [
            P {
                x: 1.0,
                y: 0.0,
                z: -0.5,
            },
            P {
                x: -1.0,
                y: 0.0,
                z: -0.5,
            },
            P {
                x: 0.0,
                y: 1.0,
                z: -0.5,
            },
            P {
                x: 0.0,
                y: -1.0,
                z: -0.5,
            },
        ] {
            if !demi_espace(&mut bas, &mut haut, a, b, normale, 0.25) {
                return false;
            }
        }
        return true;
    }
    let rayon = 0.5 * (std::f64::consts::PI / 48.0).cos();
    for &normale_initiale in NORMALES_CYLINDRE.iter() {
        let mut normale = normale_initiale;
        if forme == CONE {
            normale.z = -rayon;
        }
        let limite = if forme == CONE { rayon * 0.5 } else { rayon };
        if !demi_espace(&mut bas, &mut haut, a, b, normale, limite) {
            return false;
        }
    }
    true
}

fn intersection(o: P, direction: P, face: Face) -> f64 {
    const ERREUR: f64 = 1e-8;
    const ABSENT: f64 = f64::NAN;
    let h = croise(direction, face.v);
    let det = produit(face.u, h);
    if det.abs() < 1e-11 {
        return ABSENT;
    }
    let s = moins(o, face.a);
    let u = produit(s, h) / det;
    if !(-ERREUR..=1.0 + ERREUR).contains(&u) {
        return ABSENT;
    }
    let q = croise(s, face.u);
    let v = produit(direction, q) / det;
    if v >= -ERREUR && u + v <= 1.0 + ERREUR {
        produit(face.v, q) / det
    } else {
        ABSENT
    }
}

// Chaque triangle apporte au plus une intersection. Le tri est limité
// aux racines retenues, les arêtes communes ne sont comptées qu’une fois.
fn racines(
    o: P,
    d: P,
    minimum: f64,
    maximum: f64,
    faces: &[Face; TRIANGLES],
    out: &mut [f64; TRIANGLES],
) -> usize {
    let mut nombre = 0usize;
    for &face in faces.iter() {
        let t = intersection(o, d, face);
        if t > minimum && t < maximum {
            out[nombre] = t;
            nombre += 1;
        }
    }
    out[..nombre].sort_unstable_by(f64::total_cmp);
    let mut garde = 0usize;
    for lecture in 0..nombre {
        if garde == 0 || out[lecture] - out[garde - 1] >= 1e-7 {
            out[garde] = out[lecture];
            garde += 1;
        }
    }
    garde
}

fn dedans(p: P, faces: &[Face; TRIANGLES]) -> bool {
    const MARGE: f64 = 2e-6;
    // Le maillage est borné à ±0,5 sur les trois axes, vérifié à la
    // compilation. Comme pour les briques mobiles, élargir de 4 millionièmes.
    // Ce filtre exclut les points lointains sans décider des contacts de bord.
    const BORNE: f64 = 0.5 + 4e-6;
    if p.x.abs() > BORNE || p.y.abs() > BORNE || p.z.abs() > BORNE {
        return false;
    }
    // Les trois rayons doivent donner une parité impaire et non tangente.
    let mut tampon = [0.0f64; TRIANGLES];
    for d in [
        P {
            x: 3.17,
            y: 0.239,
            z: 0.647,
        },
        P {
            x: 0.281,
            y: 4.812,
            z: 0.975,
        },
        P {
            x: 0.581,
            y: 0.213,
            z: 3.737,
        },
    ] {
        let nombre = racines(p, d, -MARGE, 2.0, faces, &mut tampon);
        if nombre == 0 || tampon[0] < MARGE || nombre.is_multiple_of(2) {
            return false;
        }
    }
    true
}

fn coupe_brique_interne(a: P, b: P, faces: &[Face; TRIANGLES]) -> bool {
    if !trip_volume_interne(BOITE, a, b) {
        return false;
    }
    if dedans(a, faces) {
        return true;
    }
    let d = moins(b, a);
    if produit(d, d) < 1e-20 {
        return false;
    }
    if dedans(b, faces) {
        return true;
    }
    let mut tampon = [0.0f64; TRIANGLES];
    let nombre = racines(a, d, 0.0, 1.0, faces, &mut tampon);
    let mut gauche = 0.0;
    for droite in tampon[..nombre].iter().copied().chain([1.0]) {
        let t = (gauche + droite) * 0.5;
        if droite - gauche > 1e-7 && dedans(plus(a, fois(d, t)), faces) {
            return true;
        }
        gauche = droite;
    }
    false
}

fn point_segment(p: P, a: P, d: P) -> f64 {
    let w = moins(p, a);
    let t = if carre(d) > 0.0 {
        (produit(w, d) / carre(d)).clamp(0.0, 1.0)
    } else {
        0.0
    };
    carre(moins(w, fois(d, t)))
}

fn proche_arete(a: P, b: P, u: P, v: P, r2: f64) -> bool {
    let d = moins(b, a);
    let e = moins(v, u);
    if point_segment(a, u, e) < r2
        || point_segment(b, u, e) < r2
        || point_segment(u, a, d) < r2
        || point_segment(v, a, d) < r2
    {
        return true;
    }
    let n = croise(d, e);
    let w = moins(u, a);
    let k = carre(n);
    if k <= 0.0 {
        return false;
    }
    let s = produit(croise(w, e), n);
    let t = produit(croise(w, d), n);
    s > 0.0 && s < k && t > 0.0 && t < k && produit(w, n) * produit(w, n) < r2 * k
}

fn proche_face(a: P, b: P, face: Face, r2: f64) -> bool {
    let n = croise(face.u, face.v);
    let k = carre(n);
    let projection = |p: P| -> bool {
        let w = moins(p, face.a);
        if k <= 0.0 || produit(w, n) * produit(w, n) >= r2 * k {
            return false;
        }
        let s = produit(croise(w, face.v), n);
        let t = produit(croise(face.u, w), n);
        s >= 0.0 && t >= 0.0 && s + t <= k
    };
    if projection(a) || projection(b) {
        return true;
    }
    let t = intersection(a, moins(b, a), face);
    if (0.0..=1.0).contains(&t) {
        return true;
    }
    let u = plus(face.a, face.u);
    let v = plus(face.a, face.v);
    proche_arete(a, b, face.a, u, r2)
        || proche_arete(a, b, u, v, r2)
        || proche_arete(a, b, v, face.a, r2)
}

fn bille_tenue_interne(
    a_entree: P,
    b_entree: P,
    taille: P,
    rayon: f64,
    faces: &[Face; TRIANGLES],
) -> bool {
    let mut a = a_entree;
    let mut b = b_entree;
    if f64::max(a.z, b.z) < -0.5 || f64::min(a.z, b.z) > 0.5 {
        return false;
    }
    if a.z > b.z {
        std::mem::swap(&mut a, &mut b);
    }
    let d = moins(b, a);
    let depart = a;
    if a.z < -0.5 {
        a = plus(depart, fois(d, (-0.5 - depart.z) / d.z));
    }
    if b.z > 0.5 {
        b = plus(depart, fois(d, (0.5 - depart.z) / d.z));
    }
    let cm = |p: P| P {
        x: p.x * taille.x,
        y: p.y * taille.y,
        z: p.z * taille.z,
    };
    a = cm(a);
    b = cm(b);
    if f64::min(a.x, b.x) > taille.x * 0.5 + rayon
        || f64::max(a.x, b.x) < -taille.x * 0.5 - rayon
        || f64::min(a.y, b.y) > taille.y * 0.5 + rayon
        || f64::max(a.y, b.y) < -taille.y * 0.5 - rayon
    {
        return false;
    }
    // L’arrondi de la visée en simple précision laisse la tangence libre.
    let limite = rayon - 0.0001;
    for &f in faces.iter() {
        if proche_face(
            a,
            b,
            Face {
                a: cm(f.a),
                u: cm(f.u),
                v: cm(f.v),
            },
            limite * limite,
        ) {
            return true;
        }
    }
    false
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_local(p: P, centre: P, taille: P, angles: P) -> P {
    local_interne(p, centre, taille, angles)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_volume(forme: i32, a: P, b: P) -> bool {
    trip_volume_interne(forme, a, b)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_dans_brique(p: P, faces: &[Face; TRIANGLES]) -> bool {
    dedans(p, faces)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_coupe_brique(a: P, b: P, faces: &[Face; TRIANGLES]) -> bool {
    coupe_brique_interne(a, b, faces)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bille_tenue(
    a: P,
    b: P,
    taille: P,
    rayon: f64,
    faces: &[Face; TRIANGLES],
) -> bool {
    bille_tenue_interne(a, b, taille, rayon, faces)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn point(x: f64, y: f64, z: f64) -> P {
        P { x, y, z }
    }

    fn assert_proche(obtenu: f64, attendu: f64) {
        assert!(
            (obtenu - attendu).abs() < 1e-12,
            "obtenu={obtenu} attendu={attendu}"
        );
    }

    fn face_depuis(a: P, b: P, c: P) -> Face {
        Face {
            a,
            u: moins(b, a),
            v: moins(c, a),
        }
    }

    fn boite_756() -> [Face; TRIANGLES] {
        let sommets = [
            point(-0.5, -0.5, -0.5),
            point(0.5, -0.5, -0.5),
            point(0.5, 0.5, -0.5),
            point(-0.5, 0.5, -0.5),
            point(-0.5, -0.5, 0.5),
            point(0.5, -0.5, 0.5),
            point(0.5, 0.5, 0.5),
            point(-0.5, 0.5, 0.5),
        ];
        let quadrilateres: [(usize, usize, usize, usize); 6] = [
            (0, 1, 2, 3),
            (4, 5, 6, 7),
            (0, 3, 7, 4),
            (1, 5, 6, 2),
            (0, 1, 5, 4),
            (3, 2, 6, 7),
        ];
        let mut base = [Face::default(); 12];
        for (indice, &(premier, second, troisieme, quatrieme)) in quadrilateres.iter().enumerate() {
            base[indice * 2] = face_depuis(sommets[premier], sommets[second], sommets[troisieme]);
            base[indice * 2 + 1] =
                face_depuis(sommets[premier], sommets[troisieme], sommets[quatrieme]);
        }
        std::array::from_fn(|i| base[i % 12])
    }

    #[test]
    fn local_identite() {
        let r = trip_local(
            point(10.0, 20.0, 30.0),
            point(10.0, 20.0, 30.0),
            point(10.0, 20.0, 40.0),
            point(0.0, 0.0, 0.0),
        );
        assert_proche(r.x, 0.0);
        assert_proche(r.y, 0.0);
        assert_proche(r.z, 0.0);
    }

    #[test]
    fn local_decalage_centre() {
        let r = trip_local(
            point(15.0, 25.0, 35.0),
            point(10.0, 20.0, 30.0),
            point(10.0, 20.0, 40.0),
            point(0.0, 0.0, 0.0),
        );
        assert_proche(r.x, 0.5);
        assert_proche(r.y, 0.25);
        assert_proche(r.z, 0.125);
    }

    #[test]
    fn local_rotation_z_90() {
        let r = trip_local(
            point(10.0, 0.0, 0.0),
            point(0.0, 0.0, 0.0),
            point(10.0, 10.0, 10.0),
            point(0.0, 0.0, 90.0),
        );
        assert_proche(r.x, 0.0);
        assert_proche(r.y, -1.0);
        assert_proche(r.z, 0.0);
    }

    #[test]
    fn local_rotation_x_90() {
        let r = trip_local(
            point(0.0, 10.0, 0.0),
            point(0.0, 0.0, 0.0),
            point(10.0, 10.0, 10.0),
            point(90.0, 0.0, 0.0),
        );
        assert_proche(r.x, 0.0);
        assert_proche(r.y, 0.0);
        assert_proche(r.z, -1.0);
    }

    #[test]
    fn local_rotation_y_90() {
        let r = trip_local(
            point(0.0, 0.0, 10.0),
            point(0.0, 0.0, 0.0),
            point(10.0, 10.0, 10.0),
            point(0.0, 90.0, 0.0),
        );
        assert_proche(r.x, -1.0);
        assert_proche(r.y, 0.0);
        assert_proche(r.z, 0.0);
    }

    #[test]
    fn volume_boite_interieur_exterieur_traversee() {
        assert!(trip_volume(
            0,
            point(-0.25, -0.25, -0.25),
            point(0.25, 0.25, 0.25)
        ));
        assert!(!trip_volume(0, point(1.0, 0.0, 0.0), point(2.0, 0.0, 0.0)));
        assert!(trip_volume(0, point(-1.0, 0.0, 0.0), point(1.0, 0.0, 0.0)));
    }

    #[test]
    fn volume_boite_tangence_face() {
        assert!(!trip_volume(
            0,
            point(0.5, 0.0, -0.25),
            point(0.5, 0.0, 0.25)
        ));
        assert!(trip_volume(
            0,
            point(0.49, 0.0, -0.25),
            point(0.49, 0.0, 0.25)
        ));
    }

    #[test]
    fn volume_pyramide_apex_et_base() {
        assert!(trip_volume(
            1,
            point(0.0, 0.0, -0.45),
            point(0.0, 0.0, -0.4)
        ));
        assert!(trip_volume(1, point(0.4, 0.0, 0.4), point(0.4, 0.0, 0.45)));
    }

    #[test]
    fn volume_pyramide_dehors() {
        assert!(!trip_volume(
            1,
            point(0.4, 0.0, -0.4),
            point(0.45, 0.0, -0.4)
        ));
    }

    #[test]
    fn volume_cone_pointe_et_fond() {
        assert!(trip_volume(
            2,
            point(0.0, 0.0, -0.45),
            point(0.0, 0.0, -0.4)
        ));
        assert!(trip_volume(2, point(0.4, 0.0, 0.4), point(0.4, 0.0, 0.45)));
    }

    #[test]
    fn volume_cone_dehors_pres_pointe() {
        assert!(!trip_volume(
            2,
            point(0.2, 0.0, -0.4),
            point(0.25, 0.0, -0.4)
        ));
    }

    #[test]
    fn volume_cylindre_interieur_exterieur() {
        assert!(trip_volume(3, point(0.4, 0.0, 0.0), point(0.4, 0.0, 0.4)));
        assert!(!trip_volume(3, point(0.6, 0.0, 0.0), point(0.6, 0.0, 0.2)));
    }

    #[test]
    fn volume_cylindre_tangence() {
        assert!(!trip_volume(3, point(0.5, 0.0, 0.0), point(0.5, 0.0, 0.2)));
        assert!(trip_volume(3, point(0.49, 0.0, 0.0), point(0.49, 0.0, 0.2)));
    }

    #[test]
    fn volume_sphere_interieur_exterieur_traversee() {
        assert!(trip_volume(
            4,
            point(-0.25, 0.0, 0.0),
            point(0.25, 0.0, 0.0)
        ));
        assert!(!trip_volume(4, point(0.6, 0.0, 0.0), point(1.0, 0.0, 0.0)));
        assert!(trip_volume(4, point(-1.0, 0.0, 0.0), point(1.0, 0.0, 0.0)));
    }

    #[test]
    fn volume_sphere_tangence() {
        assert!(!trip_volume(4, point(0.5, -1.0, 0.0), point(0.5, 1.0, 0.0)));
    }

    #[test]
    fn volume_sphere_facette_direction_sommet() {
        assert!(trip_volume(
            4,
            point(0.4999, 0.0, 0.0),
            point(0.4999, 0.0, 0.0)
        ));
    }

    #[test]
    fn volume_sphere_facette_direction_milieu() {
        let angle = std::f64::consts::PI / 96.0;
        let p = point(angle.cos() * 0.4999, 0.0, angle.sin() * 0.4999);
        assert!(!trip_volume(4, p, p));
    }

    #[test]
    fn volume_forme_inconnue() {
        assert!(!trip_volume(5, point(0.0, 0.0, 0.0), point(0.0, 0.0, 0.0)));
        assert!(!trip_volume(-1, point(0.0, 0.0, 0.0), point(0.0, 0.0, 0.0)));
    }

    #[test]
    fn brique_dedans_centre_et_pres_bord() {
        let faces = boite_756();
        assert!(trip_dans_brique(point(0.0, 0.0, 0.0), &faces));
        assert!(trip_dans_brique(point(0.499, 0.0, 0.0), &faces));
        assert!(trip_dans_brique(point(-0.499, 0.0, 0.0), &faces));
    }

    #[test]
    fn brique_dedans_exterieur_et_bord() {
        let faces = boite_756();
        assert!(!trip_dans_brique(point(1.0, 0.0, 0.0), &faces));
        assert!(!trip_dans_brique(point(0.0, 0.0, 1.0), &faces));
        assert!(!trip_dans_brique(point(0.5, 0.0, 0.0), &faces));
    }

    #[test]
    fn brique_limites_sur_les_six_faces() {
        let faces = boite_756();
        for signe in [-1.0, 1.0] {
            for (r, interieur) in [
                (0.4999, true),
                (0.5, false),
                (0.500003, false),
                (0.500005, false),
            ] {
                let t = signe * r;
                for p in [point(t, 0.0, 0.0), point(0.0, t, 0.0), point(0.0, 0.0, t)] {
                    assert_eq!(trip_dans_brique(p, &faces), interieur);
                }
            }
        }
    }

    #[test]
    fn brique_coupe_travers() {
        let faces = boite_756();
        assert!(trip_coupe_brique(
            point(-1.0, 0.0, 0.0),
            point(1.0, 0.0, 0.0),
            &faces
        ));
    }

    #[test]
    fn brique_coupe_dehors_et_contact_face() {
        let faces = boite_756();
        assert!(!trip_coupe_brique(
            point(1.0, 0.0, 0.0),
            point(2.0, 0.0, 0.0),
            &faces
        ));
        assert!(!trip_coupe_brique(
            point(-1.0, 0.0, 0.0),
            point(-0.5, 0.0, 0.0),
            &faces
        ));
        assert!(!trip_coupe_brique(
            point(-1.0, 0.5, 0.0),
            point(1.0, 0.5, 0.0),
            &faces
        ));
    }

    #[test]
    fn brique_coupe_degenere() {
        let faces = boite_756();
        assert!(trip_coupe_brique(
            point(0.0, 0.0, 0.0),
            point(0.0, 0.0, 0.0),
            &faces
        ));
        assert!(!trip_coupe_brique(
            point(1.0, 0.0, 0.0),
            point(1.0, 0.0, 0.0),
            &faces
        ));
        assert!(!trip_coupe_brique(
            point(0.5, 0.0, 0.0),
            point(0.5, 0.0, 0.0),
            &faces
        ));
    }

    #[test]
    fn racines_dedoublonnees_63_repetitions() {
        let mut tampon = [0.0; TRIANGLES];
        let faces = boite_756();
        let nombre = racines(
            point(-1.0, 0.0, 0.0),
            point(1.0, 0.0, 0.0),
            -2e-6,
            2.0,
            &faces,
            &mut tampon,
        );
        assert_eq!(nombre, 2);
        assert_proche(tampon[0], 0.5);
        assert_proche(tampon[1], 1.5);
    }

    #[test]
    fn intersection_rayon_et_parallele() {
        let face = Face {
            a: point(-0.5, -0.5, -0.5),
            u: point(0.0, 1.0, 0.0),
            v: point(0.0, 0.0, 1.0),
        };
        assert_proche(
            intersection(point(-1.0, 0.0, 0.0), point(1.0, 0.0, 0.0), face),
            0.5,
        );
        assert!(intersection(point(-1.0, 0.0, 0.0), point(0.0, 1.0, 0.0), face).is_nan());
    }

    #[test]
    fn bille_tenue_traverse_face() {
        let faces = boite_756();
        assert!(trip_bille_tenue(
            point(-1.0, 0.0, 0.0),
            point(1.0, 0.0, 0.0),
            point(100.0, 100.0, 100.0),
            5.0,
            &faces
        ));
    }

    #[test]
    fn bille_tenue_loin_et_z_exterieur() {
        let faces = boite_756();
        assert!(!trip_bille_tenue(
            point(0.6, 0.0, 0.0),
            point(0.8, 0.0, 0.0),
            point(100.0, 100.0, 100.0),
            5.0,
            &faces
        ));
        assert!(!trip_bille_tenue(
            point(0.0, 0.0, -1.0),
            point(0.0, 0.0, -0.8),
            point(100.0, 100.0, 100.0),
            5.0,
            &faces
        ));
    }

    #[test]
    fn bille_tenue_tangence_rayon() {
        let faces = boite_756();
        assert!(!trip_bille_tenue(
            point(0.55, 0.0, 0.0),
            point(0.55, 0.2, 0.0),
            point(100.0, 100.0, 100.0),
            5.0,
            &faces
        ));
        assert!(trip_bille_tenue(
            point(0.54, 0.0, 0.0),
            point(0.54, 0.2, 0.0),
            point(100.0, 100.0, 100.0),
            5.0,
            &faces
        ));
    }

    #[test]
    fn bille_tenue_coupe_en_profondeur_et_point_sur_la_face() {
        let faces = boite_756();
        assert!(trip_bille_tenue(
            point(0.0, 0.0, -1.0),
            point(0.0, 0.0, 1.0),
            point(100.0, 100.0, 100.0),
            5.0,
            &faces
        ));
        assert!(trip_bille_tenue(
            point(0.0, 0.0, 0.5),
            point(0.0, 0.0, 0.5),
            point(100.0, 100.0, 100.0),
            5.0,
            &faces
        ));
    }
}
