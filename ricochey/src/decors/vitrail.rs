//! Prismes autour du sas pendant une vision (`VitrailVortex.hpp`), client Mac
//! seulement.
use super::{Pose, Pt, Sommet, pt, sommet};
use crate::nombres::sinus_cosinus;
use crate::types::{GenreBonus, Trou};
use ferro_rendu::V4;
use std::f32::consts::PI;

/// Matière lue par les nuanceurs.
pub const SURFACE: i32 = 16;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Famille {
    Aucune,
    Oeil,
    Pyramide,
    Piliers,
    Frequence,
}
/// Famille du bonus ramassé, d'après le motif de sa vision (`profilCapsule`).
pub fn vision(genre: GenreBonus) -> Famille {
    use GenreBonus::*;
    match genre {
        Vie | Grande | Petite | Bouclier | Autre => Famille::Oeil,
        Double | Perce | RealiteRouge => Famille::Pyramide,
        Colle | Multi | Jumelle | RealiteBleue => Famille::Piliers,
        Brouillard | Lent | Rapide | Ganja => Famille::Frequence,
    }
}

/// Dernière prise. L'origine est attachée au tunnel, jamais à la caméra.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Collecte {
    pub active: bool,
    pub tick: u64,
    pub tick_collecte: u64,
    pub index: i32,
    pub base: f32,
    pub span: f32,
    pub genre: GenreBonus,
}
impl Default for Collecte {
    fn default() -> Self {
        Self {
            active: false,
            tick: 0,
            tick_collecte: 0,
            index: 0,
            base: 0.,
            span: 0.,
            genre: GenreBonus::Autre,
        }
    }
}
/// Ce que la collecte lit de la partie à chaque pas.
#[derive(Clone, Copy, Debug)]
pub struct Instant {
    pub tick: i64,
    pub section: i32,
    pub trajet: f64,
    /// Longueur de la section courante.
    pub span: f32,
}
impl Collecte {
    /// `prises` : genres des événements `PowerUp` du pas, dans l'ordre.
    pub fn avancer(&mut self, a: Instant, prises: impl IntoIterator<Item = GenreBonus>) {
        // L'original compare un compteur signé à un compteur non signé.
        let tick = a.tick as u64;
        if tick < self.tick || (a.section != self.index && a.section != self.index.wrapping_add(1))
        {
            self.active = false;
        }
        if self.active && a.section != self.index {
            self.base -= self.span;
        }
        (self.index, self.span, self.tick) = (a.section, a.span, tick);
        for genre in prises {
            self.active = true;
            self.tick_collecte = tick;
            self.base = a.trajet as f32;
            self.genre = genre;
        }
    }
    /// `son` et `dose_capsule` viennent des effets : genre de la vision en
    /// cours et sa dose hors Confort.
    pub fn dose(&self, son: GenreBonus, dose_capsule: f32, confort: bool) -> f32 {
        if !self.active || confort || son != self.genre {
            0.
        } else {
            dose_capsule
        }
    }
}

fn normale(d: Pt) -> Pt {
    let l = d.norme();
    if l > 1e-7 {
        pt(d.x / l, d.y / l, d.z / l)
    } else {
        pt(1., 0., 0.)
    }
}
/// Éclat fermé le long du contour, hors du disque unité.
fn eclat(
    m: &mut Vec<Sommet>,
    famille: f32,
    t: f32,
    longueur: f32,
    relief: f32,
    ecart: f32,
    code: f32,
) {
    let p = |u: f32, r: f32, z: f32| {
        let (s, c) = sinus_cosinus(u);
        pt(r * c, r * s, z)
    };
    let a = p(t - longueur, 1.067, -1.7);
    let b = p(t + longueur, 1.067, -1.7);
    let c = p(t, 1.070 + relief * 0.55, ecart);
    let d = p(t + 0.027, 1.075 + relief, ecart * 0.68);
    for (triangle, insert) in [
        ([a, c, b], code),
        ([a, b, d], 1.),
        ([a, d, c], code),
        ([b, c, d], 0.),
    ] {
        let [a, b, c] = triangle;
        let n = normale((b - a).croix(c - a));
        m.extend(triangle.map(|p| sommet(p, 10. * famille + insert, n, 0.49)));
    }
}
/// Éclats d'une famille. L'ouverture du sas reste vide.
pub fn maillage(famille: Famille) -> Vec<Sommet> {
    let mut m = Vec::new();
    let mut segment = |angle, longueur, elevation, z, code| {
        eclat(
            &mut m,
            famille as i32 as f32,
            angle,
            longueur,
            elevation,
            z,
            code,
        );
    };
    match famille {
        Famille::Aucune => {}
        Famille::Oeil => {
            for a in [0.42f32, 0.66, 0.90, 2.28, 2.52, 2.76] {
                segment(a, 0.103, 0.106, -65. - 18. * a.sin(), 2.);
            }
            for a in [3.58, 3.83, 4.08, 5.33, 5.58, 5.83] {
                segment(a, 0.095, 0.074, -34., 0.);
            }
        }
        Famille::Pyramide => {
            for a in [
                PI * 0.5,
                PI * 0.5 - 0.25,
                PI * 0.5 + 0.25,
                PI * 1.17,
                PI * 1.83,
            ] {
                let (elevation, z) = if a == PI * 0.5 {
                    (0.32, -113.)
                } else {
                    (0.155, -68.)
                };
                segment(a, 0.115, elevation, z, 2.);
            }
        }
        Famille::Piliers => {
            for sens in [-1., 1.] {
                for a in [-0.43f32, -0.215, 0., 0.215, 0.43] {
                    let (elevation, z, code) = if a.abs() > 0.31 {
                        (0.20, -88., 3.)
                    } else {
                        (0.127, -61., 2.)
                    };
                    segment(
                        if sens < 0. { PI - a } else { a },
                        0.096,
                        elevation,
                        z,
                        code,
                    );
                }
            }
        }
        Famille::Frequence => {
            for i in 0..9u8 {
                let x = f32::from(i);
                let pulse = (x * 0.56).sin();
                let code = if i % 3 == 0 { 3. } else { 0. };
                segment(
                    PI * 0.2 + x * 0.28,
                    0.087,
                    0.08 + 0.065 * pulse,
                    -43. - 35. * pulse,
                    code,
                );
            }
        }
    }
    m
}

/// Sas choisi pour porter les prismes.
#[derive(Clone, Copy, Debug)]
pub struct Appui<'a> {
    pub trou: &'a Trou,
    pub z: f32,
}
/// Porte ronde à ouverture unique la plus proche, entre 260 et 1750 devant
/// l'œil. `objets` donne chaque pose et le rang de sa porte (négatif sans
/// porte), `trous` les ouvertures d'une porte.
pub fn appui<'a, 'b>(
    objets: impl IntoIterator<Item = (&'b Pose, i32)>,
    trous: impl Fn(usize) -> Option<&'a [Trou]>,
    oeil_z: f32,
    base: f32,
) -> Option<Appui<'a>> {
    let mut choisi: Option<Appui> = None;
    for (pose, porte) in objets {
        let z = pose.centre.0[2];
        if pose.ouvertures[0][1].0[3] < 0.5
            || z < base
            || z - oeil_z < 260.
            || z - oeil_z > 1750.
            || pose.taille.0[3] != base
        {
            continue;
        }
        let Some([trou]) = usize::try_from(porte).ok().and_then(&trous) else {
            continue;
        };
        if trou.forme == "round" && choisi.is_none_or(|c| z < c.z) {
            choisi = Some(Appui { trou, z });
        }
    }
    choisi
}
pub fn montage(appui: Appui, famille: Famille, dose: f32) -> Pose {
    let h = appui.trou;
    Pose {
        centre: V4([h.x, -h.y, appui.z, SURFACE as f32]),
        taille: V4([h.largeur * 0.5, h.hauteur * 0.5, 1., appui.z]),
        angles: V4([0., 0., -h.rotation, 0.]),
        teinte: V4([1.; 4]),
        matiere: V4([famille as i32 as f32, 0.49 * dose, 1., 0.]),
        ..Default::default()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn collecte_suivie_au_raccord() {
        let mut c = Collecte::default();
        let mut a = Instant {
            tick: 10,
            section: 0,
            trajet: 900.,
            span: 1000.,
        };
        c.avancer(a, [GenreBonus::Bouclier]);
        assert_eq!((c.active, c.base), (true, 900.));
        (a.tick, a.section) = (11, 1);
        c.avancer(a, []);
        assert_eq!((c.active, c.base), (true, -100.));
        assert_eq!(c.dose(GenreBonus::Bouclier, 1., false), 1.);
        assert_eq!(c.dose(GenreBonus::Bouclier, 1., true), 0.);
        a.section = 3;
        c.avancer(a, []);
        assert!(!c.active);
        assert!(maillage(Famille::Aucune).is_empty());
    }
}
