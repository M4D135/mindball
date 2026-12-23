//! Figures tracées dans un sas pendant une vision : œil de la réalité bleue
//! (`OeilSas.hpp`), ramure de la rouge (`RamureSas.hpp`) et projection au sol
//! (`IllusionSol.hpp`). Les deux dernières n'existent que sur Mac.
//!
//! Chaque figure tient avec marge dans l'ouverture réelle du sas, même si elle
//! glisse ou tourne ; sinon rien n'est tracé.
use super::{Camera, Dessin, Plateforme, PorteActive, Pose, Scene, Surface, v4};
use crate::decors::vitrail::Collecte;
use crate::effets::{Effets, lisse};
use crate::nombres::{borner, min_std};
use crate::portes;
use crate::types::{GenreBonus, Trou, V};
use ferro_rendu::V4;
use std::f32::consts::PI;
use std::f64::consts::PI as PI64;

/// Nombre de traits de l'œil.
pub const MAXIMUM: usize = 20;
const LIGNE: f32 = Surface::Ligne as i32 as f32;

/// Sas à une ouverture le plus proche, entre deux distances de l'œil.
fn sas<'a>(
    s: &'a Scene,
    loin: f32,
    convient: impl Fn(&PorteActive) -> bool,
) -> Option<(&'a Dessin, &'a PorteActive, &'a Trou)> {
    let oeil = s.vue.oeil.0[2];
    let mut choisi: Option<(&Dessin, &PorteActive, &Trou)> = None;
    for o in &s.objets {
        let Some(porte) = usize::try_from(o.porte).ok().and_then(|i| s.portes.get(i)) else {
            continue;
        };
        let z = o.pose.centre.0[2];
        let d = z - oeil;
        if let [trou] = &porte.trous[..]
            && convient(porte)
            && d >= 450.
            && d <= loin
            && choisi.is_none_or(|(c, ..)| c.pose.centre.0[2] > z)
        {
            choisi = Some((o, porte, trou));
        }
    }
    choisi
}
/// Vrai si le point sort du couloir ou de l'ouverture, à `marge` près.
fn hors_du_sas(porte: &PorteActive, h: &Trou, p: V, marge: f32) -> bool {
    p.x.abs() > f64::from(porte.largeur - 10.)
        || p.y.abs() > f64::from(porte.hauteur - 10.)
        || !portes::admet(h.into(), p, marge)
}
/// Point de l'ouverture, donné dans son repère propre.
fn relatif(h: &Trou, x: f32, y: f32) -> V {
    V::new(h.x.into(), h.y.into()) + V::new(x.into(), y.into()).tourne(h.rotation.into())
}

pub fn oeil_actif(e: &Effets, confort: bool) -> bool {
    e.capsule_son == GenreBonus::RealiteBleue && e.dose_capsule(confort) > 0.05
}
/// Œil de la réalité bleue : deux paupières de huit traits et une pupille en
/// quatre éclats, ou rien. Le client Windows compte Y dans l'autre sens.
pub fn oeil(s: &Scene, e: &Effets, confort: bool, plateforme: Plateforme) -> Vec<Pose> {
    let mut traits = Vec::new();
    if !oeil_actif(e, confort) {
        return traits;
    }
    let Some((dessin, porte, h)) = sas(s, 2100., |_| true) else {
        return traits;
    };
    let z = dessin.pose.centre.0[2];
    let d = z - s.vue.oeil.0[2];
    let age = (1. - e.arcade) * e.duree_vision;
    let enveloppe = e.dose_capsule(confort)
        * lisse((d - 450.) / 220.)
        * lisse((2100. - d) / 470.)
        * (0.92 + 0.08 * (age * 2.35).sin());
    let amplitude = 0.22 * enveloppe * dessin.pose.teinte.0[3];
    if amplitude < 0.003 {
        return traits;
    }
    let largeur = min_std(103., h.largeur * 0.23);
    let demi_hauteur = min_std(27., h.hauteur * 0.085);
    let hauteur = min_std(70., h.hauteur * 0.19);
    if largeur < 43. || demi_hauteur < 11. || porte.epaisseur < 40. {
        return traits;
    }
    for x in [-largeur, 0., largeur] {
        for y in [hauteur - demi_hauteur, hauteur + demi_hauteur] {
            if hors_du_sas(porte, h, relatif(h, x, y), 9.) {
                return traits;
            }
        }
    }
    let sens = match plateforme {
        Plateforme::Mac => -1.,
        Plateforme::Windows => 1.,
    };
    // Bleu ardoise et vert minéral, sans lueur blanche.
    let mut tracer = |a: V, b: V, profondeur: f32, force: f32, epaisseur: f32| {
        let delta = b - a;
        let angle = sens * delta.y.atan2(delta.x) * (180. / PI64);
        traits.push(Pose {
            centre: v4(
                ((a.x + b.x) * 0.5) as f32,
                (sens * (a.y + b.y) * 0.5) as f32,
                z + profondeur,
                LIGNE,
            ),
            taille: v4(delta.norme() as f32 + 0.7, epaisseur, 2.4, 0.),
            angles: v4(0., 0., angle as f32, 0.),
            teinte: v4(0.19, 0.43, 0.48, amplitude * force),
            ..Pose::default()
        });
    };
    for k in 0..8 {
        let (u, v) = (k as f32 / 8., (k + 1) as f32 / 8.);
        let (x, x2) = (-largeur + 2. * largeur * u, -largeur + 2. * largeur * v);
        let (arc, arc2) = ((PI * u).sin(), (PI * v).sin());
        let phase = (arc + arc2) * 0.5;
        let retrait = porte.epaisseur * (0.23 + 0.28 * phase);
        tracer(
            relatif(h, x, hauteur + arc * demi_hauteur),
            relatif(h, x2, hauteur + arc2 * demi_hauteur),
            retrait,
            1.,
            2.9,
        );
        tracer(
            relatif(h, x, hauteur - arc * demi_hauteur * 0.77),
            relatif(h, x2, hauteur - arc2 * demi_hauteur * 0.77),
            retrait + 7.,
            0.66,
            2.1,
        );
    }
    let j = demi_hauteur * 0.46;
    let iris = [
        relatif(h, -j * 0.69, hauteur),
        relatif(h, 0., hauteur + j),
        relatif(h, j * 0.69, hauteur),
        relatif(h, 0., hauteur - j),
    ];
    for i in 0..4 {
        tracer(iris[i], iris[(i + 1) % 4], porte.epaisseur * 0.71, 0.72, 2.);
    }
    traits
}

/// Nœuds de la ramure, en fractions du côté de l'ouverture et de l'épaisseur
/// du sas : tronc, paires de branches et croisillon, vers l'épaule gauche.
const NOEUDS: [[f32; 3]; 10] = [
    [-0.21, -0.21, 0.31],
    [-0.21, -0.09, 0.38],
    [-0.35, -0.05, 0.24],
    [-0.08, -0.015, 0.58],
    [-0.22, 0.035, 0.46],
    [-0.36, 0.105, 0.36],
    [-0.08, 0.116, 0.64],
    [-0.225, 0.147, 0.60],
    [-0.285, 0.210, 0.67],
    [-0.17, 0.244, 0.74],
];
#[rustfmt::skip]
const LIENS: [[usize; 2]; 15] = [
    [0, 1], [1, 2], [1, 3], [1, 4], [2, 5], [3, 6], [2, 4], [3, 4], [4, 5], [4, 6], [4, 7], [5, 7], [6, 7],
    [7, 8], [7, 9],
];
/// Ramure de la réalité rouge, dans la deuxième porte d'une section : quinze
/// filaments de lumière à des profondeurs inégales, ou rien.
pub fn ramure(s: &Scene, e: &Effets, confort: bool) -> Vec<Pose> {
    let mut poses = Vec::new();
    if e.capsule_son != GenreBonus::RealiteRouge || e.dose_capsule(confort) <= 0.05 {
        return poses;
    }
    let Some((dessin, p, h)) = sas(s, 2200., |porte| porte.cle % 1000 == 1) else {
        return poses;
    };
    let z = dessin.pose.centre.0[2];
    let d = z - s.vue.oeil.0[2];
    let dose = e.dose_capsule(confort)
        * lisse((d - 450.) / 225.)
        * lisse((2200. - d) / 550.)
        * dessin.pose.teinte.0[3];
    if dose < 0.015 || h.largeur < 240. || h.hauteur < 220. || p.epaisseur < 40. {
        return poses;
    }
    let cote = min_std(min_std(h.largeur, h.hauteur), 440.);
    let xy = |[x, y, _]: [f32; 3]| relatif(h, x * cote, y * cote);
    for [a, b] in LIENS {
        let (q, r) = (xy(NOEUDS[a]), xy(NOEUDS[b]));
        let milieu = (q + r) * 0.5;
        if [q, r, milieu]
            .into_iter()
            .any(|x| hors_du_sas(p, h, x, 10.))
        {
            return Vec::new();
        }
        let v = r - q;
        let (za, zb) = (NOEUDS[a][2], NOEUDS[b][2]);
        let dz = (zb - za) * p.epaisseur;
        let l = v.norme().hypot(f64::from(dz)) as f32;
        let maitre = a == 0 || a == 4;
        let tangage = -f64::from(dz).atan2(v.norme()) * (180. / PI64);
        let lacet = -v.y.atan2(v.x) * (180. / PI64);
        poses.push(Pose {
            centre: v4(
                milieu.x as f32,
                -milieu.y as f32,
                z + (za + zb) * p.epaisseur * 0.5,
                LIGNE,
            ),
            taille: v4(l + 0.75, if maitre { 2.45 } else { 1.55 }, 1.9, 0.),
            angles: v4(0., tangage as f32, lacet as f32, 0.),
            teinte: v4(0.62, 0.35, 0.18, dose * if maitre { 0.235 } else { 0.157 }),
            ..Pose::default()
        });
    }
    poses
}

/// Projection sur les dalles pendant une vision, sans objet dans la partie.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Illusion {
    Aucune,
    Poursuite,
    Effacement,
}
pub fn illusion(genre: GenreBonus) -> Illusion {
    match genre {
        GenreBonus::Lent => Illusion::Poursuite,
        GenreBonus::Perce => Illusion::Effacement,
        _ => Illusion::Aucune,
    }
}
/// Réglages de la projection au sol : profondeur, dose, âge de la vision en
/// secondes et famille, ou zéro quand rien n'est projeté.
#[allow(clippy::manual_range_contains)]
pub fn illusion_sol(c: &Collecte, f: &Effets, vue: &Camera, confort: bool, secondes: f32) -> V4 {
    let famille = illusion(c.genre);
    let dose = c.dose(f.capsule_son, f.dose_capsule(confort), confort);
    let base = c.base + 610.;
    let distance = base - vue.oeil.0[2];
    if famille == Illusion::Aucune
        || dose <= 0.001
        || secondes >= 2.80
        || distance < 315.
        || distance > 1720.
    {
        return V4::default();
    }
    v4(base, dose, borner(secondes, 0., 30.), famille as i32 as f32)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::effets::Effets;

    /// Une scène réduite à un sas, vu de `distance`.
    fn scene(distance: f32, trou: Trou, cle: i32) -> Scene {
        let mut s = Scene::default();
        s.objets.push(Dessin {
            pose: Pose {
                centre: v4(0., 0., distance, Surface::Porte as i32 as f32),
                teinte: v4(1., 1., 1., 1.),
                ..Pose::default()
            },
            forme: super::super::Forme::Bloc,
            secteur: 0,
            porte: 0,
        });
        s.portes.push(PorteActive {
            cle,
            largeur: 462.,
            hauteur: 260.,
            epaisseur: 220.,
            trous: vec![trou],
        });
        s
    }
    fn vision(genre: GenreBonus) -> Effets {
        let mut e = Effets::default();
        e.bonus(genre);
        e.avancer(2., false);
        e
    }
    fn large() -> Trou {
        Trou {
            largeur: 500.,
            hauteur: 400.,
            ..Trou::default()
        }
    }
    #[test]
    fn oeil_dans_un_sas_assez_grand() {
        let e = vision(GenreBonus::RealiteBleue);
        let s = scene(1000., large(), 0);
        let mac = oeil(&s, &e, false, Plateforme::Mac);
        let win = oeil(&s, &e, false, Plateforme::Windows);
        assert_eq!((mac.len(), win.len()), (MAXIMUM, MAXIMUM));
        for (a, b) in mac.iter().zip(&win) {
            assert_eq!(a.centre.0[1], -b.centre.0[1]);
            assert_eq!(a.angles.0[2], -b.angles.0[2]);
            assert!(a.teinte.0[3] > 0.003 && a.teinte.0[3] <= 0.22);
        }
        assert!(oeil(&s, &e, true, Plateforme::Mac).is_empty());
        assert!(oeil(&scene(300., large(), 0), &e, false, Plateforme::Mac).is_empty());
        let etroit = Trou {
            largeur: 150.,
            ..large()
        };
        assert!(oeil(&scene(1000., etroit, 0), &e, false, Plateforme::Mac).is_empty());
        let rouge = vision(GenreBonus::RealiteRouge);
        assert!(oeil(&s, &rouge, false, Plateforme::Mac).is_empty());
    }
    #[test]
    fn ramure_dans_la_deuxieme_porte() {
        let e = vision(GenreBonus::RealiteRouge);
        assert_eq!(
            ramure(&scene(1000., large(), 1001), &e, false).len(),
            LIENS.len()
        );
        assert!(ramure(&scene(1000., large(), 1000), &e, false).is_empty());
        let pointe = Trou {
            forme: "triangle".into(),
            largeur: 250.,
            hauteur: 230.,
            ..Trou::default()
        };
        assert!(ramure(&scene(1000., pointe, 1), &e, false).is_empty());
    }
    #[test]
    fn projection_au_sol() {
        let e = vision(GenreBonus::Lent);
        let c = Collecte {
            active: true,
            base: 400.,
            genre: GenreBonus::Lent,
            ..Collecte::default()
        };
        let vue = Camera::default();
        let p = illusion_sol(&c, &e, &vue, false, 1.5);
        assert_eq!((p.0[0], p.0[2], p.0[3]), (1010., 1.5, 1.));
        assert!(p.0[1] > 0.9);
        assert_eq!(illusion_sol(&c, &e, &vue, true, 1.5), V4::default());
        assert_eq!(illusion_sol(&c, &e, &vue, false, 2.8), V4::default());
        assert_eq!(illusion(GenreBonus::Perce), Illusion::Effacement);
    }
}
