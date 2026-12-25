//! Baie d'observation orbitale (`BaieSpatiale.hpp`) : géométrie purement
//! visuelle hors volume de vol, sans consommation du RNG de jeu.
//!
//! Le palier B est identique sur les deux clients ; le correctif C ne touche
//! que le Mac et ancre les portiques moyens sur des rails externes. Le
//! paramètre `plateforme` choisit donc la version Mac (C) ou Windows (B).
//! Preuve : `controles/comparer-fin-rico-demo90.sh`.
use super::{Plateforme, Pt, pt};
use crate::nombres::{borner, max_std};

pub const RETRAIT_CIEL: f32 = 640.;
pub const RETRAIT_VITRE: f32 = 3.5;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Element {
    CielFond,
    Vitre,
    Meneau,
    Lisere,
    PyloneMilieu,
    EclatAnneau,
    BaliseLoin,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Objet {
    pub type_: Element,
    pub p: Pt,
    pub t: Pt,
    pub angles: Pt,
    pub nuance: f32,
    pub alpha: f32,
}
impl Default for Objet {
    fn default() -> Self {
        Self {
            type_: Element::Meneau,
            p: Pt::default(),
            t: Pt::default(),
            angles: Pt::default(),
            nuance: 0.,
            alpha: 1.,
        }
    }
}

/// Sélection LOD à hystérésis, contre le clignotement à la frontière.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct EtatLod {
    pub niveau: i32,
}
impl EtatLod {
    pub fn evaluer(&mut self, distance: f32, qualite_basse: bool) -> i32 {
        let seuil1_haut = if qualite_basse { 2050. } else { 3100. };
        let seuil1_bas = if qualite_basse { 1750. } else { 2750. };
        let seuil2_haut = if qualite_basse { 3500. } else { 5000. };
        let seuil2_bas = if qualite_basse { 3150. } else { 4550. };
        if self.niveau == 0 {
            if distance > seuil2_haut {
                self.niveau = 2;
            } else if distance > seuil1_haut {
                self.niveau = 1;
            }
        } else if self.niveau == 1 {
            if distance > seuil2_haut {
                self.niveau = 2;
            } else if distance < seuil1_bas {
                self.niveau = 0;
            }
        } else {
            if distance < seuil1_bas {
                self.niveau = 0;
            } else if distance < seuil2_bas {
                self.niveau = 1;
            }
        }
        self.niveau
    }
}

pub fn fondu_distance(distance: f32, debut: f32, fin: f32) -> f32 {
    if fin <= debut {
        return if distance < debut { 1. } else { 0. };
    }
    let u = borner((distance - debut) / (fin - debut), 0., 1.);
    1. - u * u * (3. - 2. * u)
}

pub const fn hachage(mut x: u32) -> u32 {
    x ^= x >> 16;
    x = x.wrapping_mul(0x7feb_352d);
    x ^= x >> 15;
    x = x.wrapping_mul(0x846c_a68b);
    x ^ (x >> 16)
}

#[allow(clippy::too_many_arguments)]
pub fn construire(
    w: f32,
    h: f32,
    base: f32,
    span: f32,
    oeil_z: f32,
    proche: f32,
    loin: f32,
    graine: u32,
    qualite_basse: bool,
    plateforme: Plateforme,
    mut ajouter: impl FnMut(Objet),
) {
    use Element::*;
    let ancre = plateforme == Plateforme::Mac;
    let mut place = |e: Element, p: Pt, t: Pt, ang: Pt, nuance: f32, alpha: f32| {
        if alpha <= 0.01 {
            return;
        }
        if p.z + t.z * 0.5 >= proche && p.z - t.z * 0.5 <= loin {
            ajouter(Objet {
                type_: e,
                p,
                t,
                angles: ang,
                nuance,
                alpha,
            });
        }
    };
    let milieu = base + span * 0.5;
    for s in [-1f32, 1.] {
        let x = |d: f32| s * (w + d);
        place(
            CielFond,
            pt(x(RETRAIT_CIEL), 0., milieu),
            pt(6., 2. * h + 260., span + 40.),
            Pt::default(),
            0.,
            1.,
        );
        place(
            CielFond,
            pt(x(RETRAIT_CIEL * 0.5), h + 128., milieu),
            pt(RETRAIT_CIEL + 12., 6., span + 40.),
            Pt::default(),
            0.,
            1.,
        );
        place(
            CielFond,
            pt(x(RETRAIT_CIEL * 0.5), -h - 128., milieu),
            pt(RETRAIT_CIEL + 12., 6., span + 40.),
            Pt::default(),
            0.,
            1.,
        );
        place(
            CielFond,
            pt(x(RETRAIT_CIEL * 0.5 + 4.), 0., base + span + 2.),
            pt(RETRAIT_CIEL - 4., 2. * h + 260., 6.),
            Pt::default(),
            0.,
            1.,
        );
        place(
            CielFond,
            pt(x(RETRAIT_CIEL * 0.5 + 4.), 0., base - 2.),
            pt(RETRAIT_CIEL - 4., 2. * h + 260., 6.),
            Pt::default(),
            0.,
            1.,
        );
        place(
            Vitre,
            pt(x(RETRAIT_VITRE), 0., milieu),
            pt(2., 2. * h - 16., span),
            Pt::default(),
            0.,
            1.,
        );
        for dessus in [-1f32, 1.] {
            place(
                Meneau,
                pt(x(15.), dessus * (h - 6.), milieu),
                pt(24., 12., span),
                Pt::default(),
                0.,
                1.,
            );
            place(
                Lisere,
                pt(x(29.), dessus * (h - 12.), milieu),
                pt(2.5, 3.6, span),
                Pt::default(),
                if dessus == 1. { 1. } else { 0. },
                1.,
            );
            if ancre && !qualite_basse {
                place(
                    Meneau,
                    pt(x(112.), dessus * (h + 14.), milieu),
                    pt(18., 12., span),
                    Pt::default(),
                    0.,
                    1.,
                );
            }
        }
        let pas_meneau = if qualite_basse { 1550. } else { 1120. };
        let nb_meneaux = borner((span / pas_meneau) as i32, 3, 12);
        for i in 0..=nb_meneaux {
            let z = base + i as f32 * (span / nb_meneaux as f32);
            if (z - oeil_z).abs() > 7800. {
                continue;
            }
            place(
                Meneau,
                pt(x(18.), 0., z),
                pt(22., 2. * h - 10., 14.),
                Pt::default(),
                0.,
                1.,
            );
        }
        let nb_pylones = if qualite_basse {
            borner((span / 2100.) as i32, 2, 5)
        } else if ancre {
            borner((span / 1450.) as i32, 4, 8)
        } else {
            borner((span / 1380.) as i32, 4, 9)
        };
        for i in 0..nb_pylones {
            let v = hachage(
                graine
                    .wrapping_add((i as u32).wrapping_mul(1931))
                    .wrapping_add(if s < 0. { 4127 } else { 9377 }),
            );
            let f0 = ((v & 255) as f32) / 255.;
            let f1 = (((v >> 8) & 255) as f32) / 255.;
            let f2 = (((v >> 16) & 255) as f32) / 255.;
            let z = if ancre {
                base + (i as f32 + 0.30 + 0.40 * f0) * (span / nb_pylones as f32)
            } else {
                base + (i as f32 + 0.28 + 0.44 * f0) * (span / nb_pylones as f32)
            };
            let dist = max_std(0., z - oeil_z);
            let portee = if qualite_basse { 4600. } else { 6600. };
            let alpha = fondu_distance(dist, portee * 0.72, portee);
            if alpha <= 0.02 {
                continue;
            }
            if ancre {
                let profondeur_x = 112. + 56. * f1;
                let hauteur_nervure = 2. * h + 44.;
                place(
                    PyloneMilieu,
                    pt(x(profondeur_x), 0., z),
                    pt(20. + 12. * f2, hauteur_nervure, 22. + 14. * f0),
                    Pt::default(),
                    f1,
                    alpha,
                );
                let alpha_detail = fondu_distance(
                    dist,
                    if qualite_basse { 1700. } else { 2900. },
                    if qualite_basse { 2500. } else { 4100. },
                );
                if alpha_detail > 0.05 {
                    for dessus in [-1f32, 1.] {
                        place(
                            PyloneMilieu,
                            pt(x(profondeur_x * 0.55), dessus * (h + 10.), z),
                            pt(profondeur_x * 0.90, 12., 16.),
                            Pt::default(),
                            f0,
                            alpha_detail,
                        );
                    }
                    place(
                        Lisere,
                        pt(x(profondeur_x - 11.), (f1 - 0.5) * h * 0.55, z),
                        pt(4., 28. + 16. * f2, 6.),
                        Pt::default(),
                        if i % 2 == 0 { 1. } else { 0. },
                        alpha_detail,
                    );
                }
                if !qualite_basse || i % 2 == 0 {
                    let rx = 280. + 245. * f2;
                    let ry = (f1 - 0.5) * h * 1.15;
                    let rz = z + (f0 - 0.5) * 420.;
                    let taille = 28. + 54. * f0;
                    place(
                        EclatAnneau,
                        pt(x(rx), ry, rz),
                        pt(
                            taille * (1.15 + 0.35 * f1),
                            taille * (0.65 + 0.45 * f2),
                            taille * (0.85 + 0.40 * f0),
                        ),
                        pt(f0 * 2.1, f1 * 3.1, f2 * 1.7),
                        f2,
                        alpha,
                    );
                }
            } else {
                let profondeur_x = 165. + 225. * f1;
                let inclinaison = (f2 - 0.5) * 0.42;
                place(
                    PyloneMilieu,
                    pt(x(profondeur_x), (f0 - 0.5) * h * 0.52, z),
                    pt(38. + 26. * f2, h * (1.25 + 0.55 * f1), 44. + 28. * f0),
                    pt(inclinaison * 0.5, 0., s * inclinaison),
                    f1,
                    alpha,
                );
                let alpha_detail = fondu_distance(
                    dist,
                    if qualite_basse { 1600. } else { 2700. },
                    if qualite_basse { 2400. } else { 3800. },
                );
                if alpha_detail > 0.05 {
                    place(
                        PyloneMilieu,
                        pt(x(profondeur_x - 18.), (f1 - 0.5) * h * 0.65, z + 36.),
                        pt(88. + 42. * f0, 14., 18.),
                        pt(0., s * 0.25, 0.),
                        f0,
                        alpha_detail,
                    );
                }
                if !qualite_basse || i % 2 == 0 {
                    let rx = 250. + 275. * f2;
                    let ry = (f1 - 0.5) * h * 1.15;
                    let rz = z + (f0 - 0.5) * 420.;
                    let taille = 34. + 62. * f0;
                    place(
                        EclatAnneau,
                        pt(x(rx), ry, rz),
                        pt(
                            taille * (1.1 + 0.4 * f1),
                            taille * (0.7 + 0.5 * f2),
                            taille * (0.85 + 0.45 * f0),
                        ),
                        pt(f0 * 2.1, f1 * 3.1, f2 * 1.7),
                        f2,
                        alpha,
                    );
                }
            }
        }
        if !qualite_basse {
            let nb_balises = borner((span / 2600.) as i32, 2, 4);
            for i in 0..nb_balises {
                let v = hachage(
                    graine ^ ((i as u32).wrapping_mul(7919) + if s < 0. { 113 } else { 541 }),
                );
                let f0 = ((v & 255) as f32) / 255.;
                let f1 = (((v >> 8) & 255) as f32) / 255.;
                let z = base + (i as f32 + 0.5) * (span / nb_balises as f32);
                let dist = max_std(0., z - oeil_z);
                let alpha = fondu_distance(dist, 5400., 7600.);
                if alpha <= 0.02 {
                    continue;
                }
                if ancre {
                    place(
                        BaliseLoin,
                        pt(x(470. + 115. * f0), (f1 - 0.5) * h * 1.25, z),
                        pt(24. + 14. * f1, 16. + 10. * f0, 220. + 110. * f1),
                        pt(0., s * 0.14, (f0 - 0.5) * 0.22),
                        f0,
                        alpha,
                    );
                } else {
                    place(
                        BaliseLoin,
                        pt(x(470. + 115. * f0), (f1 - 0.5) * h * 1.2, z),
                        pt(92. + 56. * f1, 24. + 18. * f0, 145. + 90. * f1),
                        pt(0., s * 0.18, (f0 - 0.5) * 0.35),
                        f0,
                        alpha,
                    );
                }
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn lod_a_hysteresis() {
        let mut e = EtatLod::default();
        assert_eq!(e.evaluer(3200., false), 1);
        assert_eq!(e.evaluer(2800., false), 1);
        assert_eq!(e.evaluer(2700., false), 0);
        assert_eq!(e.evaluer(5100., false), 2);
        assert_eq!(e.evaluer(4600., false), 2);
        assert_eq!(e.evaluer(4500., false), 1);
        assert_eq!(fondu_distance(5., 5., 5.), 0.);
        assert_eq!(fondu_distance(4., 5., 5.), 1.);
        assert_eq!(hachage(54), hachage(54));
    }
    #[test]
    fn objets_hors_du_couloir() {
        for plateforme in [Plateforme::Mac, Plateforme::Windows] {
            for basse in [false, true] {
                let mut n = 0;
                construire(
                    462.,
                    260.,
                    0.,
                    4350.,
                    0.,
                    0.,
                    11998.,
                    54,
                    basse,
                    plateforme,
                    |o| {
                        n += 1;
                        assert!(
                            o.p.x.abs() - o.t.x * 0.5 >= 462. || o.p.y.abs() - o.t.y * 0.5 >= 260.
                        );
                        assert!(o.alpha > 0.01);
                    },
                );
                assert!(n > 10);
            }
        }
    }
}
