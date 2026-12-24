//! Vision d'une capsule dans le volume du couloir (`win::volumeCapsule` de
//! `windows/Direct3D.hpp`) : dose, motif et profondeur des sas proches.
use ferro_rendu::V4;
use ricochey::effets::{Effets, relief_capsule};
use ricochey::scene::Scene;
use ricochey::types::GenreBonus;

/// Vision d'une capsule dans le volume du couloir (112 octets).
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct TranseVolume {
    /// Dose, âge, motif et nombre de sas.
    pub dose: V4,
    /// Profondeur des sas les plus proches de l'œil.
    pub sas: [f32; 16],
    pub reglages: V4,
    pub glyphes: V4,
}
const _: () = assert!(size_of::<TranseVolume>() == 112);

/// `std::lower_bound` de libc++ sur des paires, y compris devant des NaN.
#[expect(
    clippy::neg_cmp_op_on_partial_ord,
    reason = "L'ordre de std::pair, NaN compris"
)]
fn borne_inferieure(repere: &[(f32, f32)], valeur: (f32, f32)) -> usize {
    let avant = |a: (f32, f32), b: (f32, f32)| a.0 < b.0 || (!(b.0 < a.0) && a.1 < b.1);
    let (mut premier, mut longueur) = (0, repere.len());
    while longueur != 0 {
        let moitie = longueur / 2;
        if avant(repere[premier + moitie], valeur) {
            premier += moitie + 1;
            longueur -= moitie + 1;
        } else {
            longueur = moitie;
        }
    }
    premier
}
/// Constantes du volume pour l'image `plan` : nulles sans dose.
pub fn volume_capsule(
    plan: &Scene,
    effets: &Effets,
    confort: bool,
    teinte: bool,
    forte: bool,
    vert_dub: bool,
) -> TranseVolume {
    let mut volume = TranseVolume::default();
    let dose = effets.dose_capsule(confort);
    if dose <= 0.001 {
        return volume;
    }
    // Les seize sas les plus proches de l'œil, du plus près au plus loin.
    let mut repere = [(0f32, 0f32); 16];
    let mut compte = 0;
    for o in plan.objets.iter().filter(|o| o.porte >= 0) {
        let z = o.pose.centre.0[2];
        let valeur = ((z - plan.vue.oeil.0[2]).abs(), z);
        let rang = borne_inferieure(&repere[..compte], valeur);
        if rang == repere.len() {
            continue;
        }
        let fin = if compte == repere.len() {
            compte - 1
        } else {
            compte += 1;
            compte - 1
        };
        repere.copy_within(rang..fin, rang + 1);
        repere[rang] = valeur;
    }
    for (sas, r) in volume.sas.iter_mut().zip(&repere[..compte]) {
        *sas = r.1;
    }
    let genre = effets.capsule_son;
    let variante = if !vert_dub && genre == GenreBonus::Ganja {
        0
    } else {
        relief_capsule(genre, true) as i32
    };
    let motif = effets.motif as i32 + if teinte { 0 } else { 4 } + variante;
    volume.dose = V4([
        dose,
        effets.duree_vision * (1. - effets.arcade),
        motif as f32,
        compte as f32,
    ]);
    volume.reglages.0[0] = if forte { 1. } else { 0. };
    volume
}

#[cfg(test)]
mod tests {
    use super::*;
    use ricochey::scene::{Dessin, Forme, Pose};
    #[test]
    fn seize_sas_les_plus_proches() {
        let mut e = Effets::default();
        e.bonus(GenreBonus::Colle);
        e.arcade = 0.5;
        assert!(e.dose_capsule(false) > 0.001);
        let mut plan = Scene::default();
        for i in 0..20 {
            let centre = V4([0., 0., 1000. - 100. * i as f32, 2.]);
            let pose = Pose {
                centre,
                ..Default::default()
            };
            plan.objets.push(Dessin {
                pose,
                forme: Forme::Bloc,
                secteur: 0,
                porte: 0,
            });
        }
        let v = volume_capsule(&plan, &e, false, true, true, true);
        assert_eq!(
            (v.dose.0[3], v.sas[0], v.sas[1], v.sas[15]),
            (16., 0., -100., -800.)
        );
        assert!(v.sas.windows(2).all(|p| p[0].abs() <= p[1].abs()));
        assert_eq!(
            volume_capsule(&plan, &e, true, true, true, true),
            TranseVolume::default()
        );
    }
    #[test]
    fn borne_devant_un_nan() {
        let repere = [(1., 0.), (2., 0.), (4., 0.)];
        assert_eq!(borne_inferieure(&repere, (3., 0.)), 2);
        assert_eq!(borne_inferieure(&repere, (5., 0.)), 3);
        assert_eq!(borne_inferieure(&repere, (f32::NAN, 0.)), 0);
        assert_eq!(borne_inferieure(&[], (5., 0.)), 0);
        // Un NaN dans la table arrête la recherche à sa place, comme en C++.
        let repere = [(1., 0.), (2., 0.), (f32::NAN, 0.), (4., 0.)];
        assert_eq!(borne_inferieure(&repere, (5., 0.)), 2);
    }
}
