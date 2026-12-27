//! Mémoire spatiale de la bille : recalage, vieillissement,
//! enregistrement et extraction des huit points 3D.
//! La projection dans la caméra est faite dans le même appel.

const _: () = assert!(core::mem::size_of::<EchBille>() == 24);
const _: () = assert!(core::mem::offset_of!(EchBille, valide) == 20);

const AGES: [f32; 8] = [0.06, 0.13, 0.20, 0.28, 0.36, 0.44, 0.52, 0.62];
const AGE_LIMITE: f32 = 0.80;
const SAUT_LIMITE: f32 = 900.0;
const DECALAGE_LIMITE: f32 = 1.0;
const ECART_AGE_MIN: f32 = 1e-4;
const TOLERANCE_AGE: f32 = 0.10;

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct EchBille {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub r: f32,
    pub age: f32,
    pub valide: bool,
}

#[derive(Default)]
pub(super) struct Entree {
    pub boule: [f32; 4],
    pub dt: f32,
    pub chemin: f32,
    pub neuf: bool,
    pub maj: bool,
}

pub(super) fn avancer(
    piste: &mut [EchBille; 48],
    tete: &mut i32,
    entree: &Entree,
    points: &mut [EchBille; 8],
) {
    if entree.neuf {
        piste.fill(EchBille::default());
        *tete = 0;
    }
    // Recalage : `chemin` est déjà le delta dChemin.
    if !entree.neuf && entree.chemin.abs() > DECALAGE_LIMITE {
        for echantillon in piste.iter_mut() {
            if echantillon.valide {
                echantillon.z -= entree.chemin;
            }
        }
    }

    if entree.maj {
        for echantillon in piste.iter_mut() {
            if echantillon.valide {
                echantillon.age += entree.dt;
                if echantillon.age > AGE_LIMITE {
                    echantillon.valide = false;
                }
            }
        }
        if entree.boule[3] > 0.0 {
            let precedent = piste[*tete as usize];
            if precedent.valide && (entree.boule[2] - precedent.z).abs() > SAUT_LIMITE {
                piste.fill(EchBille::default());
            }
            *tete = (*tete + 1) % 48;
            piste[*tete as usize] = EchBille {
                x: entree.boule[0],
                y: entree.boule[1],
                z: entree.boule[2],
                r: entree.boule[3],
                age: 0.0,
                valide: true,
            };
        }
    }

    let mut index = *tete as usize;
    let mut reste = piste.len();
    let mut a = None;
    let mut b = suivant(piste, &mut index, &mut reste);
    for (point, age) in points.iter_mut().zip(AGES) {
        while b.is_some_and(|p| p.age < age) {
            a = b;
            b = suivant(piste, &mut index, &mut reste);
        }
        if b.is_some_and(|p| p.age == age) {
            a = b;
        }
        *point = match (a, b) {
            (Some(p), Some(q)) if q.age > p.age + ECART_AGE_MIN => {
                let t = (age - p.age) / (q.age - p.age);
                EchBille {
                    x: lerp(p.x, q.x, t),
                    y: lerp(p.y, q.y, t),
                    z: lerp(p.z, q.z, t),
                    r: lerp(p.r, q.r, t),
                    age,
                    valide: true,
                }
            }
            _ => a
                .or(b)
                .filter(|p| (p.age - age).abs() <= TOLERANCE_AGE)
                .copied()
                .unwrap_or_default(),
        };
    }
}

// Avance d'un cran dans le sens croissant des âges, en arrière dans
// le tableau. En cas d'égalité d'âge, garde le plus petit indice
// physique de la série rencontrée.
fn suivant<'a>(
    piste: &'a [EchBille; 48],
    index: &mut usize,
    reste: &mut usize,
) -> Option<&'a EchBille> {
    if *reste == 0 || !piste[*index].valide {
        return None;
    }
    let mut p = *index;
    loop {
        if *index < p {
            p = *index;
        }
        if *index == 0 {
            *index = 48;
        }
        *index -= 1;
        *reste -= 1;
        if *reste == 0 || !piste[*index].valide || piste[*index].age != piste[p].age {
            break;
        }
    }
    Some(&piste[p])
}

// Même ordre de calcul que std::lerp, y compris au passage de zéro.
pub(super) fn lerp(a: f32, b: f32, t: f32) -> f32 {
    if (a <= 0. && b >= 0.) || (a >= 0. && b <= 0.) {
        return t * b + (1. - t) * a;
    }
    if t == 1. {
        return b;
    }
    let x = a + t * (b - a);
    if (t > 1.) == (b > a) {
        x.max(b)
    } else {
        x.min(b)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn point(x: f32, age: f32) -> EchBille {
        EchBille {
            x,
            y: x + 2.,
            z: 100.,
            r: 4.,
            age,
            valide: true,
        }
    }
    #[test]
    fn doublons_y_compris_le_tour_complet() {
        for n in [3, 48] {
            let mut piste = [EchBille::default(); 48];
            let mut tete = 1;
            for k in 0..n {
                let j = (49 - k) % 48;
                piste[j] = point(j as f32, 0.06);
            }
            let mut points = [point(-1., 0.); 8];
            avancer(&mut piste, &mut tete, &Entree::default(), &mut points);
            assert_eq!(points[..2], [point(0., 0.06); 2]);
            assert_eq!(points[2..], [EchBille::default(); 6]);
        }
    }
    #[test]
    fn chaque_age_se_retrouve_apres_un_tour_et_une_pause() {
        let mut piste = [EchBille::default(); 48];
        let mut tete = 17;
        let mut points = [EchBille::default(); 8];
        for i in 0..60 {
            let e = Entree {
                boule: [i as f32, 0., 100., 4.],
                dt: 0.02,
                neuf: i == 0,
                maj: true,
                chemin: 0.,
            };
            avancer(&mut piste, &mut tete, &e, &mut points);
        }
        let avant = points;
        avancer(&mut piste, &mut tete, &Entree::default(), &mut points);
        assert_eq!(tete, 12);
        assert_eq!(points, avant);
        for (p, age) in points.iter().zip(AGES) {
            assert!(p.valide);
            assert!((p.x - (59. - age / 0.02)).abs() < 1e-4);
            assert!((p.age - age).abs() < 1e-5);
        }
    }
    #[test]
    fn vieillissement_et_franchissement_de_section() {
        let mut piste = [EchBille::default(); 48];
        let mut tete = 47;
        let mut points = [EchBille::default(); 8];
        piste[47] = point(1., 0.70);
        let mut e = Entree {
            chemin: 1.,
            dt: 0.10,
            maj: true,
            ..Entree::default()
        };
        avancer(&mut piste, &mut tete, &e, &mut points);
        assert!(piste[47].valide);
        assert_eq!(piste[47].z, 100.);
        e.maj = false;
        e.chemin = 80.;
        avancer(&mut piste, &mut tete, &e, &mut points);
        assert_eq!(piste[47].z, 20.);
        e.maj = true;
        e.chemin = 0.;
        avancer(&mut piste, &mut tete, &e, &mut points);
        assert!(!piste[47].valide);
    }
    #[test]
    fn une_teleportation_ne_laisse_pas_de_trace() {
        for z in [1000., 1001.] {
            let mut piste = [EchBille::default(); 48];
            let mut tete = 47;
            let mut points = [EchBille::default(); 8];
            piste[47] = point(-2., 0.2);
            let e = Entree {
                boule: [2., 4., z, 4.],
                maj: true,
                ..Entree::default()
            };
            avancer(&mut piste, &mut tete, &e, &mut points);
            assert_eq!(tete, 0);
            assert_eq!(piste[47].valide, z == 1000.);
            assert_eq!(points[2].valide, z == 1000.);
            assert!(points[0].valide);
            if z == 1000. {
                assert!((points[0].x - 0.8).abs() < 1e-6);
            } else {
                assert_eq!(points[0].x, 2.);
            }
        }
    }
    #[test]
    fn interpolation_autour_de_zero() {
        assert_eq!(lerp(4., 0., 0.9), 4. * (1. - 0.9_f32));
        assert_eq!(lerp(-8., 8., 0.25), -4.);
        assert_eq!(lerp(1e20, 1., 1.), 1.);
    }
}
