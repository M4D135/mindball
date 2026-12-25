//! Salles Syncope de l'Infini (`SyncopeInfini.hpp`) : trois sections de suite,
//! composées à la main, dans certains blocs de 32.
use crate::infini::{melanger, part};
use crate::types::*;

/// Position du premier secteur du triptyque dans le bloc, ou -1. Le
/// tirage brut, sans décalage : le décalage du bloc suivant s'en sert.
pub fn position(bloc: u64, graine: u64) -> i32 {
    let hasard = melanger(graine ^ (bloc + 1).wrapping_mul(0x7d80_bfb5_0b26_a969));
    if hasard & 3 == 0 {
        return -1;
    }
    let (premier, places) = if bloc == 0 { (16, 2) } else { (0, 4) };
    (premier + 8 * ((hasard >> 4) % places)) as i32
}

/// Rang de la salle, 0 à 2. Aucune avant la section 16, ni sur les ascenseurs
/// et les doubles guillotines (3 et 7 modulo 8).
pub fn salle(index: u64, graine: u64) -> Option<usize> {
    if index < 16 {
        return None;
    }
    let bloc = index / 32;
    let mut debut = position(bloc, graine);
    if debut < 0 {
        return None;
    }
    // Si les deux triptyques se suivent à huit secteurs d'écart, décaler
    // le second d'un seul cran. La position 24 reste toujours inchangée.
    if debut == 0 && bloc > 0 && position(bloc - 1, graine) == 24 {
        debut = 8;
    }
    let rang = (index % 32) as i32 - debut;
    (0..3).contains(&rang).then_some(rang as usize)
}

struct Salle {
    nom: &'static str,
    forme: &'static str,
    axe: &'static str,
    couleur: &'static str,
    largeur: [f32; 3],
    hauteur: [f32; 3],
    z: [f32; 3],
    impulsion: f32,
    periode: f32,
    longueur: f32,
}
const SALLES: [Salle; 3] = [
    Salle {
        nom: "BALANCE",
        forme: "rect",
        axe: "x",
        couleur: "e4a462",
        largeur: [750., 660., 718.],
        hauteur: [465., 414., 439.],
        z: [1300., 2500., 4620.],
        impulsion: 25.,
        periode: 4.,
        longueur: 6260.,
    },
    Salle {
        nom: "SEQUENCEUR",
        forme: "round",
        axe: "y",
        couleur: "9cf9ff",
        largeur: [710., 634., 696.],
        hauteur: [460., 422., 451.],
        z: [1300., 2280., 3260.],
        impulsion: 18.,
        periode: 3.2,
        longueur: 5550.,
    },
    Salle {
        nom: "ECHAPPEE",
        forme: "losange",
        axe: "x",
        couleur: "ffabed",
        largeur: [710., 782., 820.],
        hauteur: [464., 493., 514.],
        z: [1300., 2740., 4900.],
        impulsion: 16.,
        periode: 4.8,
        longueur: 6950.,
    },
];

/// Remplace portes et obstacles d'une section. Le thème, sauf les décors, et
/// le ravitaillement restent ceux de la section d'origine. Au-delà de la
/// troisième salle, la section revient telle quelle.
pub fn construire(mut s: Section, salle: usize, index: u64, graine: u64) -> Section {
    let Some(a) = SALLES.get(salle) else {
        return s;
    };
    let sel = index.wrapping_mul(0x85e8_79f6_aed2_67ad);
    let variation = melanger(graine ^ sel.wrapping_add(0xe37a_6f04_01e5_6979));
    let nuance = part(12., variation);
    let inverse = (graine ^ index) & 1 == 1;
    let sens = if inverse { -1. } else { 1. };
    s.nom = format!("DERIVE {} / {}", index.wrapping_add(1), a.nom).into();
    s.longueur = a.longueur + nuance * 11.;
    s.theme.galerie_abyssale = false;
    s.theme.atelier_magnetique = false;
    s.theme.arcade_fantome = false;
    s.obstacles.clear();
    s.portes = (0..3)
        .map(|k| {
            let rang = k as f32;
            let signe = if k == 1 { -sens } else { sens };
            let mut t = Trou {
                forme: a.forme.into(),
                largeur: a.largeur[k] + nuance * 2.,
                hauteur: a.hauteur[k] + nuance,
                ..Trou::default()
            };
            match salle {
                0 => t.x = signe * if k == 1 { 28. } else { 15. },
                1 => t.y = signe * 12.,
                _ => {}
            }
            if k != 0 || salle == 1 {
                t.mode = "slider".into();
                t.axe = a.axe.into();
                t.amplitude = a.impulsion;
                t.periode = a.periode + nuance * 0.035;
                // Pi arrondi à six décimales par l'original.
                #[allow(clippy::approx_constant)]
                let demi_tour = if inverse { 3.141593 } else { 0. };
                t.phase = 0.71 * rang + 0.11 * nuance + demi_tour;
            }
            Porte {
                id: format!("syncope-{salle}-porte-{k}").into(),
                couleur: a.couleur.into(),
                z: a.z[k] + nuance * (3. + rang),
                epaisseur: 95. + 12. * rang,
                trous: vec![t],
                ..Porte::default()
            }
        })
        .collect();

    // Groupes hors de l'axe : étagés, puis en paires alternées, puis en peigne.
    let (distance, ecart) = [(530., 95.), (480., 72.), (810., 155.)][salle];
    for (k, porte) in s.portes.iter().enumerate() {
        for p in 0..if salle == 1 { 2 } else { 4 } {
            let (cote, paire, rang) = (p % 2, (p / 2) as f32, k as f32);
            let recul = if salle == 1 && p == 1 { ecart } else { 0. };
            let forme = match (salle, k % 2, cote, p / 2) {
                (0, _, _, 0) => "box",
                (0, ..) => "cylinder",
                (1, 0, ..) => "cylinder",
                (1, ..) => "sphere",
                (_, _, 0, _) => "pyramid",
                _ => "cone",
            };
            let haut = if salle == 1 { k == 1 } else { p >= 2 };
            let signe = if haut { 1. } else { -1. };
            let travers = if cote == 1 { -sens } else { sens };
            let mut o = Obstacle {
                id: format!("syncope-{salle}-cargo-{k}-{p}").into(),
                forme: forme.into(),
                couleur: a.couleur.into(),
                z: porte.z + distance + ecart * paire + recul,
                x: travers * (222. + paire * 24. + nuance),
                y: signe * (55. + 12. * rang),
                largeur: 78. + 8. * paire,
                hauteur: 100. + 8. * rang,
                profondeur: 72. + 9. * paire,
                cassable: true,
                vies: if salle == 2 { 2 } else { 1 },
                ..Obstacle::default()
            };
            if salle != 0 {
                o.mode = "move_x".into();
                o.amplitude = 12. + 4. * paire;
                o.vitesse = if salle == 1 { 1.8 } else { 1.15 };
                o.phase = 0.61 * p as f32 + 0.23 * rang;
            }
            s.obstacles.push(o);
        }
    }
    s
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::infini::{Plateforme, secteur, secteur_ordinaire};
    #[test]
    fn triptyques() {
        let mut suites = 0;
        for graine in 0..50 {
            for i in 0..96 {
                let rang = salle(i, graine);
                let jeu = secteur(i, graine, Plateforme::Mac);
                let temoin = secteur_ordinaire(i, graine, Plateforme::Mac);
                let Some(rang) = rang else {
                    assert_eq!(jeu, temoin);
                    continue;
                };
                assert!(i >= 16 && i % 8 == rang as u64);
                if rang == 0 {
                    suites += 1;
                    assert_eq!(salle(i + 1, graine), Some(1));
                    assert_eq!(salle(i + 2, graine), Some(2));
                }
                assert_eq!((jeu.portes.len(), &jeu.bonus), (3, &temoin.bonus));
                assert_eq!(jeu.theme.teinte, temoin.theme.teinte);
                assert!(!jeu.theme.galerie_abyssale);
            }
        }
        assert!(suites > 60);
        let s = Section::default();
        assert_eq!(construire(s.clone(), 3, 16, 0), s);
    }
}
