//! Franchissement d’une porte mobile et section de la boule à la relance.
//! Les positions restent en double précision jusqu’au repère de l’ouverture.
use super::{Ouverture, trip_admet, trip_coin, trip_ouverture};

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Trou {
    pub source: Ouverture,
    pub forme: i32,
    pub arrondi: bool,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Corde {
    pub a: [f64; 2],
    pub b: [f64; 2],
    pub tick0: f64,
    pub debut: f64,
    pub fin: f64,
    pub lo: f64,
    pub hi: f64,
    pub monde: [f32; 2],
    pub rayon: f32,
    pub collee: bool,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Sortie {
    pub xy: [f64; 2],
    pub z: f64,
    pub devant: f64,
    pub epaisseur: f32,
    pub rayon: f32,
    pub monde: [f32; 2],
    pub temps: f32,
}

const _: () = {
    use std::mem::{offset_of, size_of};
    assert!(size_of::<Trou>() == 64 && offset_of!(Trou, arrondi) == 60);
    assert!(size_of::<Corde>() == 88 && offset_of!(Corde, collee) == 84);
    assert!(size_of::<Sortie>() == 56 && offset_of!(Sortie, temps) == 48);
};

#[cfg(test)]
impl Trou {
    pub(crate) fn exemple(x: f32, amplitude: f32) -> Self {
        Self {
            source: Ouverture {
                x,
                amplitude,
                largeur: 200.,
                hauteur: 200.,
                axe: super::HORIZONTAL,
                mode: super::GLISSIERE,
                periode: 4.,
                ..Ouverture::default()
            },
            ..Self::default()
        }
    }
}

const PAS_TEMPS: f64 = 1.0 / 120.0;

/// Convertit un pointeur et un nombre en tranche de trous.
///
/// # Safety
///
/// Si `n` est différent de zéro, `trous` doit pointer sur `n` valeurs
/// `Trou` valides, alignées et lisibles pendant la durée `'a`. Si `n`
/// vaut zéro, `trous` peut être nul.
pub(crate) unsafe fn tranche_trous<'a>(trous: *const Trou, n: usize) -> &'a [Trou] {
    if n == 0 {
        return &[];
    }
    // SAFETY: l’appelant garantit la validité, l’alignement et la durée
    // de vie demandés dans la documentation de cette fonction.
    unsafe { std::slice::from_raw_parts(trous, n) }
}

// Même ordre de calcul que std::lerp pour les fractions d’un pas.
fn interpoler(a: f64, b: f64, t: f64) -> f64 {
    if (a <= 0.0 && b >= 0.0) || (a >= 0.0 && b <= 0.0) {
        t * b + (1.0 - t) * a
    } else if t == 1.0 {
        b
    } else {
        let x = a + t * (b - a);
        if (t > 1.0) == (b > a) {
            b.max(x)
        } else {
            b.min(x)
        }
    }
}

fn instant(c: &Corde, fraction: f64) -> f32 {
    ((c.tick0 + interpoler(c.debut, c.fin, fraction)) * PAS_TEMPS) as f32
}

fn coin(trou: &Trou, ouverture: &Ouverture) -> f32 {
    if trou.forme == 0 && trou.arrondi {
        trip_coin(ouverture.largeur, ouverture.hauteur)
    } else {
        0.0
    }
}

pub(crate) fn position(trou: &Trou, monde: [f32; 2], temps: f32) -> Ouverture {
    let mut o = trou.source;
    trip_ouverture(&mut o, monde[0], monde[1], temps);
    o
}

pub(crate) fn admet_position(trou: &Trou, o: &Ouverture, point: [f64; 2], rayon: f32) -> bool {
    trip_admet(
        trou.forme,
        o.largeur,
        o.hauteur,
        coin(trou, o),
        o.rotation,
        (point[0] - f64::from(o.x)) as f32,
        (point[1] - f64::from(o.y)) as f32,
        rayon,
    )
}

pub(crate) fn admet(trou: &Trou, point: [f64; 2], monde: [f32; 2], temps: f32, rayon: f32) -> bool {
    admet_position(trou, &position(trou, monde, temps), point, rayon)
}

fn admet_corde(c: &Corde, trou: &Trou, fraction: f64) -> bool {
    let point = [
        c.a[0] + (c.b[0] - c.a[0]) * fraction,
        c.a[1] + (c.b[1] - c.a[1]) * fraction,
    ];
    admet(trou, point, c.monde, instant(c, fraction), c.rayon)
}

// Trois points dans une même ouverture suffisent. Pour changer
// d’ouverture il faut un chevauchement réel, vérifié par subdivision.
fn lie(c: &Corde, trous: &[Trou], debut: f64, fin: f64, niveau: u32) -> bool {
    let milieu = (debut + fin) * 0.5;
    let mut avant = false;
    let mut pendant = false;
    let mut apres = false;
    for trou in trous {
        let aa = admet_corde(c, trou, debut);
        let bb = admet_corde(c, trou, milieu);
        let cc = admet_corde(c, trou, fin);
        if aa && bb && cc {
            return true;
        }
        avant |= aa;
        pendant |= bb;
        apres |= cc;
    }
    if niveau == 6 || !avant || !pendant || !apres {
        return false;
    }
    lie(c, trous, debut, milieu, niveau + 1) && lie(c, trous, milieu, fin, niveau + 1)
}

/// Vérifie si une corde passe dans une porte.
///
/// # Safety
///
/// Si `n` est différent de zéro, `trous` doit pointer sur `n` valeurs
/// `Trou` valides, alignées et lisibles pendant l’appel. Si `n` vaut
/// zéro, `trous` peut être nul.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_corde(c: &Corde, trous: *const Trou, n: usize) -> bool {
    let trous = unsafe { tranche_trous(trous, n) };
    if c.collee {
        lie(c, trous, c.lo, c.hi, 0)
    } else {
        let fractions = [
            c.lo,
            interpoler(c.lo, c.hi, 0.25),
            (c.lo + c.hi) * 0.5,
            interpoler(c.lo, c.hi, 0.75),
            c.hi,
        ];
        fractions
            .into_iter()
            .all(|fraction| trous.iter().any(|trou| admet_corde(c, trou, fraction)))
    }
}

/// Vérifie si la sphère de sortie passe dans une porte.
///
/// # Safety
///
/// Si `n` est différent de zéro, `trous` doit pointer sur `n` valeurs
/// `Trou` valides, alignées et lisibles pendant l’appel. Si `n` vaut
/// zéro, `trous` peut être nul.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_sortie(s: &Sortie, trous: *const Trou, n: usize) -> bool {
    let derriere = s.devant + f64::from(s.epaisseur.clamp(40.0, 700.0));
    let distance = (s.devant - s.z).max(s.z - derriere).max(0.0);
    if distance >= f64::from(s.rayon) {
        return true;
    }
    let section = (f64::from(s.rayon * s.rayon) - distance * distance).sqrt() as f32;
    let trous = unsafe { tranche_trous(trous, n) };
    trous
        .iter()
        .any(|trou| admet(trou, s.xy, s.monde, s.temps, section))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn pointeur(trous: &[Trou]) -> *const Trou {
        if trous.is_empty() {
            std::ptr::null()
        } else {
            trous.as_ptr()
        }
    }

    fn passe(c: &Corde, trous: &[Trou]) -> bool {
        // SAFETY: la tranche couvre tout l’appel. Le pointeur nul teste le cas vide.
        unsafe { trip_corde(c, pointeur(trous), trous.len()) }
    }

    fn libre(s: &Sortie, trous: &[Trou]) -> bool {
        // SAFETY: même garantie pour les sections de sphère.
        unsafe { trip_sortie(s, pointeur(trous), trous.len()) }
    }

    fn ouverture(largeur: f32, hauteur: f32) -> Ouverture {
        Ouverture {
            largeur,
            hauteur,
            ..Ouverture::default()
        }
    }

    fn trou(forme: i32, largeur: f32, hauteur: f32) -> Trou {
        Trou {
            source: ouverture(largeur, hauteur),
            forme,
            arrondi: false,
        }
    }

    fn trou_y(forme: i32, largeur: f32, hauteur: f32, y: f32) -> Trou {
        let mut valeur = trou(forme, largeur, hauteur);
        valeur.source.y = y;
        valeur
    }

    fn corde_point(x: f64, y: f64, rayon: f32, collee: bool) -> Corde {
        Corde {
            a: [x, y],
            b: [x, y],
            tick0: 0.0,
            debut: 0.0,
            fin: 0.0,
            lo: 0.0,
            hi: 1.0,
            monde: [800.0, 600.0],
            rayon,
            collee,
        }
    }

    fn corde_segment(a: [f64; 2], b: [f64; 2], collee: bool) -> Corde {
        let mut valeur = corde_point(a[0], a[1], 0.0, collee);
        valeur.b = b;
        valeur
    }

    fn sortie_point(xy: [f64; 2], z: f64, devant: f64, epaisseur: f32, rayon: f32) -> Sortie {
        Sortie {
            xy,
            z,
            devant,
            epaisseur,
            rayon,
            monde: [800.0, 600.0],
            temps: 0.0,
        }
    }

    #[test]
    fn corde_statique_dans_trou() {
        let trous = [trou(0, 100.0, 100.0)];
        let corde = corde_segment([-10.0, 0.0], [10.0, 0.0], false);
        assert!(passe(&corde, &trous));
    }

    #[test]
    fn corde_non_collee_animation_intermediaire() {
        let mut valeur = trou(0, 100.0, 100.0);
        valeur.source.mode = 1;
        valeur.source.periode = 1.0 / 120.0;
        let trous = [valeur];
        let mut corde = corde_point(10.0, 0.0, 0.0, false);
        corde.fin = 1.0;
        assert!(!passe(&corde, &trous));
    }

    #[test]
    fn corde_marge_rayon() {
        let trous = [trou(0, 100.0, 100.0)];
        assert!(passe(&corde_point(40.0, 0.0, 10.0, false), &trous));
        assert!(!passe(&corde_point(41.0, 0.0, 10.0, false), &trous));
    }

    #[test]
    fn corde_collee_chevauchement() {
        let trous = [trou_y(0, 100.0, 80.0, -20.0), trou_y(0, 100.0, 80.0, 20.0)];
        let corde = corde_segment([0.0, -50.0], [0.0, 50.0], true);
        assert!(passe(&corde, &trous));
    }

    #[test]
    fn corde_collee_sans_chevauchement() {
        let trous = [trou_y(0, 100.0, 20.0, -50.0), trou_y(0, 100.0, 20.0, 50.0)];
        let corde = corde_segment([0.0, -50.0], [0.0, 50.0], true);
        assert!(!passe(&corde, &trous));
    }

    #[test]
    fn corde_collee_profondeur_six() {
        let trous: [Trou; 128] = std::array::from_fn(|indice| {
            let mut valeur = trou(0, 10.0, 1.9);
            valeur.source.y = indice as f32 + 0.5;
            valeur
        });
        let corde = corde_segment([0.0, 0.0], [0.0, 128.0], true);
        assert!(!passe(&corde, &trous));
    }

    #[test]
    fn corde_forme_rond() {
        let trous = [trou(1, 100.0, 60.0)];
        assert!(passe(&corde_point(30.0, 0.0, 0.0, false), &trous));
        assert!(!passe(&corde_point(0.0, 31.0, 0.0, false), &trous));
        assert!(passe(&corde_point(40.0, 0.0, 10.0, false), &trous));
        assert!(!passe(&corde_point(41.0, 0.0, 10.0, false), &trous));
    }

    #[test]
    fn corde_forme_triangle() {
        let trous = [trou(2, 100.0, 60.0)];
        assert!(passe(&corde_point(0.0, 0.0, 0.0, false), &trous));
        assert!(!passe(&corde_point(50.0, 0.0, 0.0, false), &trous));
        assert!(!passe(&corde_point(0.0, 31.0, 0.0, false), &trous));
    }

    #[test]
    fn corde_forme_losange() {
        let trous = [trou(3, 100.0, 60.0)];
        assert!(passe(&corde_point(50.0, 0.0, 0.0, false), &trous));
        assert!(!passe(&corde_point(50.0, 0.0, 10.0, false), &trous));
        assert!(passe(&corde_point(25.0, 15.0, 0.0, false), &trous));
        assert!(!passe(&corde_point(26.0, 15.0, 0.0, false), &trous));
    }

    #[test]
    fn corde_rotation_rectangle() {
        let mut valeur = trou(0, 100.0, 20.0);
        valeur.source.rotation = 90.0;
        let trous = [valeur];
        assert!(passe(&corde_point(0.0, 40.0, 0.0, false), &trous));
        assert!(!passe(&corde_point(40.0, 0.0, 0.0, false), &trous));
        assert!(!passe(&corde_point(0.0, 51.0, 0.0, false), &trous));
    }

    #[test]
    fn corde_arrondi_coin() {
        let corde = corde_point(50.0, 50.0, 0.0, false);
        let net = [trou(0, 100.0, 100.0)];
        let mut arrondi = trou(0, 100.0, 100.0);
        arrondi.arrondi = true;
        let arrondi = [arrondi];
        assert!(passe(&corde, &net));
        assert!(!passe(&corde, &arrondi));
    }

    #[test]
    fn corde_animation_iris_instant() {
        let mut ouverte = trou(0, 100.0, 100.0);
        ouverte.source.mode = 1;
        ouverte.source.periode = 2.0;
        ouverte.source.phase = std::f32::consts::FRAC_PI_2;
        let mut reduite = trou(0, 100.0, 100.0);
        reduite.source.mode = 1;
        reduite.source.periode = 2.0;
        let corde = corde_point(40.0, 0.0, 0.0, false);
        assert!(passe(&corde, &[ouverte]));
        assert!(!passe(&corde, &[reduite]));
    }

    #[test]
    fn corde_collee_rayon_zero_bord() {
        let trous = [trou(0, 100.0, 100.0)];
        assert!(passe(&corde_point(50.0, 0.0, 0.0, true), &trous));
        assert!(!passe(&corde_point(50.0, 0.0, 10.0, false), &trous));
    }

    #[test]
    fn sortie_tangence_face() {
        assert!(libre(
            &sortie_point([0.0, 0.0], 50.0, 100.0, 100.0, 50.0),
            &[]
        ));
        assert!(libre(
            &sortie_point([0.0, 0.0], 49.0, 100.0, 100.0, 50.0),
            &[]
        ));
        assert!(libre(
            &sortie_point([0.0, 0.0], 250.0, 100.0, 100.0, 50.0),
            &[]
        ));
    }

    #[test]
    fn sortie_section_limite() {
        let trous = [trou(0, 100.0, 100.0)];
        assert!(libre(
            &sortie_point([46.0, 0.0], 97.0, 100.0, 100.0, 5.0),
            &trous
        ));
        assert!(!libre(
            &sortie_point([47.0, 0.0], 97.0, 100.0, 100.0, 5.0),
            &trous
        ));
    }

    #[test]
    fn sortie_epaisseur_bornee() {
        assert!(libre(
            &sortie_point([0.0, 0.0], 800.0, 0.0, 1000.0, 50.0),
            &[]
        ));
        assert!(!libre(
            &sortie_point([0.0, 0.0], 50.0, 0.0, 10.0, 20.0),
            &[]
        ));
    }

    #[test]
    fn sortie_animation_iris() {
        let mut ouverte = trou(0, 100.0, 100.0);
        ouverte.source.mode = 1;
        ouverte.source.periode = 2.0;
        ouverte.source.phase = std::f32::consts::FRAC_PI_2;
        let mut reduite = trou(0, 100.0, 100.0);
        reduite.source.mode = 1;
        reduite.source.periode = 2.0;
        let sortie = sortie_point([40.0, 0.0], 50.0, 0.0, 100.0, 10.0);
        assert!(libre(&sortie, &[ouverte]));
        assert!(!libre(&sortie, &[reduite]));
    }

    #[test]
    fn corde_et_sortie_sans_trou() {
        assert!(!passe(&corde_point(0.0, 0.0, 0.0, false), &[]));
        assert!(!passe(&corde_point(0.0, 0.0, 0.0, true), &[]));
        assert!(!libre(
            &sortie_point([0.0, 0.0], 50.0, 0.0, 100.0, 10.0),
            &[]
        ));
        assert!(libre(
            &sortie_point([0.0, 0.0], 200.0, 0.0, 100.0, 10.0),
            &[]
        ));
    }
}
