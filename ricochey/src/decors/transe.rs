//! Arches et volute des sas du conte (`TranseConte.hpp`).
use super::{Camera, FER, Pose, Pt, Sommet, pt, sommet};
use crate::nombres::{borner, max_std, sinus_cosinus};
use crate::types::Trou;
use ferro_rendu::V4;
use std::f32::consts::PI;

fn unitaire(p: Pt) -> Pt {
    p * (1. / max_std(p.norme(), 0.0001))
}
/// Tube à huit pans autour de `ligne`, plus fin aux deux bouts.
fn tube(m: &mut Vec<Sommet>, troncons: u8, rayon: f32, ligne: impl Fn(f32) -> Pt) {
    const PANS: u8 = 8;
    let point = |i: u8, j: u8| {
        let u = f32::from(i) / f32::from(troncons);
        let t = f32::from(j) * 2. * PI / f32::from(PANS);
        let c = ligne(u);
        let a = ligne(u + 0.001) - ligne(u - 0.001);
        let lateral = unitaire(pt(a.y, -a.x, 0.));
        let (sin, cos) = sinus_cosinus(t);
        let n = lateral * cos + pt(0., 0., sin);
        let p = c + n * (rayon * (0.70 + 0.30 * (PI * u).sin()));
        sommet(p, u, n, 1.)
    };
    for i in 0..troncons {
        for j in 0..PANS {
            let (a, b, c, d) = (
                point(i, j),
                point(i + 1, j),
                point(i + 1, j + 1),
                point(i, j + 1),
            );
            m.extend([a, b, c, a, c, d]);
        }
    }
}
/// Deux arches asymétriques et une volute. Rien n'entre dans l'ouverture.
pub fn maillage(rond: bool) -> Vec<Sommet> {
    let choix = |a, b| if rond { a } else { b };
    let arc = |u: f32, ecart: f32| {
        let t = -1.83 + 3.46 * u;
        let (sin, cos) = sinus_cosinus(t);
        let (x, y) = (sin, -cos);
        // La norme infinie dégage aussi les coins d'une ouverture droite.
        let degagement = if rond {
            1.
        } else {
            1. / max_std(x.abs(), y.abs())
        };
        let galbe = degagement + ecart + choix(0.048, 0.104) * (3.1 * t - 0.4).sin();
        pt(
            x * galbe,
            y * galbe - choix(0.019, 0.073) * (1. - u),
            -0.18 - 0.64 * u * u + 0.63 * (PI * u).sin(),
        )
    };
    let mut m = Vec::new();
    tube(&mut m, 34, choix(0.059, 0.073), |u| {
        arc(u, choix(0.24, 0.31))
    });
    tube(&mut m, 32, choix(0.039, 0.041), |u| {
        arc(u, choix(0.35, 0.49))
    });
    tube(&mut m, 30, 0.047, |u| {
        let (t, r) = (0.55 + 8.45 * u, 0.215 - 0.171 * u);
        let (sin, cos) = sinus_cosinus(t);
        pt(
            1.405 + r * cos,
            -0.27 + r * 1.12 * sin,
            -0.57 + 1.06 * u + 0.24 * cos,
        )
    });
    m
}
/// Pose autour de l'unique ouverture d'une porte : `objet` donne profondeur et
/// fondu. Pose vide si le sas ne s'y prête pas.
#[expect(
    clippy::manual_range_contains,
    reason = "Un NaN passe, comme dans l'original"
)]
pub fn montage(objet: &Pose, trous: &[Trou], vue: &Camera, dose: f32) -> Pose {
    let vide = Pose::default();
    let [h] = trous else { return vide };
    if dose <= 0.001 {
        return vide;
    }
    let (sin, cos) = sinus_cosinus(h.rotation * (PI / 180.));
    let (s, c) = (sin.abs(), cos.abs());
    let rond = h.forme == "round";
    let (rx, ry) = if rond {
        (0.5 * h.largeur, 0.5 * h.hauteur)
    } else {
        (
            0.5 * (h.largeur * c + h.hauteur * s),
            0.5 * (h.largeur * s + h.hauteur * c),
        )
    };
    if rx < 32. || ry < 40. {
        return vide;
    }
    let z = objet.centre.0[2];
    let avant = z - vue.oeil.0[2];
    if avant < 290. || avant > 4700. {
        return vide;
    }
    let entree = borner((avant - 290.) / 145., 0., 1.);
    let fin = 1. - borner((avant - 3650.) / 1050., 0., 1.);
    let opacite = 0.82 * dose * entree * entree * fin * fin * objet.teinte.0[3];
    Pose {
        centre: V4([h.x, h.y, z - 14., FER]),
        taille: V4([rx, ry, 30., z]),
        angles: V4([0., 0., if rond { h.rotation } else { 0. }, 0.]),
        teinte: V4([0.92, 0.33, 0.71, opacite]),
        matiere: V4([0., 0., 0., -31.]),
        ..vide
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn pose_autour_du_sas() {
        let trou = Trou {
            rotation: 22.,
            x: 20.,
            y: 16.,
            largeur: 390.,
            hauteur: 260.,
            ..Default::default()
        };
        let objet = Pose {
            centre: V4([0., 0., 1000., 0.]),
            teinte: V4([0., 0., 0., 1.]),
            ..Default::default()
        };
        let vue = Camera::default();
        let trous = [trou.clone(), trou];
        let p = montage(&objet, &trous[..1], &vue, 1.);
        assert_eq!((p.centre.0[0], p.centre.0[1]), (20., 16.));
        assert!(p.teinte.0[3] > 0.75 && p.taille.0[0] > 195. && p.taille.0[1] > 130.);
        assert_eq!(montage(&objet, &trous[..1], &vue, 0.).teinte.0[3], 0.);
        assert_eq!(montage(&objet, &trous, &vue, 1.).teinte.0[3], 0.);
    }
}
