//! Après six échecs devant la même cloison, chaque choc rend la première
//! ouverture un peu plus accessible. Seule la traversée complète valide le tir.

#[repr(C)]
#[derive(Default, Copy, Clone, Debug, PartialEq)]
pub struct Patience {
    pub cle: u64,
    pub impacts: u32,
    pub fraction: f32,
    pub largeur: f32,
    pub hauteur: f32,
}

const _: () = {
    assert!(size_of::<Patience>() == 24);
    assert!(std::mem::offset_of!(Patience, impacts) == 8);
    assert!(std::mem::offset_of!(Patience, fraction) == 12);
    assert!(std::mem::offset_of!(Patience, largeur) == 16);
    assert!(std::mem::offset_of!(Patience, hauteur) == 20);
};

const SEUIL: u32 = 6;
const CRANS: u32 = 8;
const PAS: u32 = 66; // 0,55 seconde à 120 Hz par cran

#[unsafe(no_mangle)]
pub extern "C" fn trip_patience(
    p: &mut Patience,
    cle: u64,
    contact: bool,
    libre: bool,
    monde_x: f32,
    monde_y: f32,
    largeur: &mut f32,
    hauteur: &mut f32,
) {
    if cle == 0
        || [monde_x, monde_y, *largeur, *hauteur]
            .iter()
            .any(|v| !v.is_finite() || *v <= 0.)
    {
        *p = Patience::default();
        return;
    }
    if p.cle != cle {
        *p = Patience {
            cle,
            largeur: *largeur,
            hauteur: *hauteur,
            ..Patience::default()
        };
    }
    if contact {
        p.impacts = p.impacts.saturating_add(1);
    }
    if !libre || p.impacts <= SEUIL {
        return;
    }
    // Nombre entier de pas pour retrouver exactement la même géométrie
    // après une interruption. Les dimensions de référence ne dérivent pas.
    let but = (p.impacts - SEUIL).min(CRANS) * PAS;
    let avant = (p.fraction * (CRANS * PAS) as f32).round() as u32;
    let pas = avant.saturating_add(1).min(but);
    p.fraction = pas as f32 / (CRANS * PAS) as f32;
    let u = (pas % PAS) as f32 / PAS as f32;
    let k = ((pas / PAS) as f32 + u * u * (3. - 2. * u)) / CRANS as f32;
    let taille = |initiale: f32, demi: f32, limite: f32| {
        let cible = (limite * 2. * demi).min(2. * (demi - 38.));
        initiale + (cible - initiale).max(0.) * k
    };
    *largeur = taille(p.largeur, monde_x, 0.74);
    *hauteur = taille(p.hauteur, monde_y, 0.85);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn six_impacts_sans_effet_puis_un_cran_sur_soixante_six_pas_libres() {
        let mut p = Patience::default();
        let (mut w, mut h) = (317., 360.);
        for _ in 0..6 {
            trip_patience(&mut p, 42, true, true, 402., 260., &mut w, &mut h);
            assert_eq!((w, h, p.fraction), (317., 360., 0.));
        }
        trip_patience(&mut p, 42, true, false, 402., 260., &mut w, &mut h);
        assert_eq!((w, h, p.impacts), (317., 360., 7));
        for i in 1..=66 {
            let ancien = (w, h);
            trip_patience(&mut p, 42, false, true, 402., 260., &mut w, &mut h);
            assert!(w > ancien.0 && w - ancien.0 < 1.);
            assert!(h > ancien.1 && h - ancien.1 < 1.);
            assert_eq!(p.fraction, i as f32 / 528.);
            let fige = (w, h, p);
            trip_patience(&mut p, 42, false, false, 462., 260., &mut w, &mut h);
            assert_eq!((w, h, p), fige);
        }
        assert!((w - (317. + (0.74 * 804. - 317.) / 8.)).abs() < 0.001);
        assert!((h - (360. + (0.85 * 520. - 360.) / 8.)).abs() < 0.001);
    }

    #[test]
    fn saturation_meme_si_les_chocs_se_suivent_et_changement_de_cle() {
        let mut p = Patience::default();
        let (mut w, mut h) = (338., 365.);
        for _ in 0..20 {
            trip_patience(&mut p, 7, true, false, 462., 260., &mut w, &mut h);
        }
        assert_eq!((w, h, p.impacts), (338., 365., 20));
        for _ in 0..528 {
            trip_patience(&mut p, 7, false, true, 462., 260., &mut w, &mut h);
        }
        assert_eq!((w, h, p.fraction), (0.74 * 924., 442., 1.));
        let maximum = (w, h);
        for _ in 0..5000 {
            trip_patience(&mut p, 7, true, true, 462., 260., &mut w, &mut h);
        }
        assert_eq!((w, h), maximum);
        (w, h) = (535., 307.);
        trip_patience(&mut p, 8, true, true, 462., 260., &mut w, &mut h);
        assert_eq!((w, h, p.fraction, p.impacts), (535., 307., 0., 1));
    }

    #[test]
    fn bords_en_portrait_et_ouvertures_deja_larges() {
        for (initiale, cible) in [(100., 204.), (245., 245.)] {
            let mut p = Patience::default();
            let (mut w, mut h) = (initiale, 450.);
            for _ in 0..600 {
                trip_patience(&mut p, 3, true, true, 140., 260., &mut w, &mut h);
            }
            assert_eq!((w, h), (cible, 450.));
        }
    }

    #[test]
    fn aucun_mur_ou_dimensions_invalides() {
        let mut p = Patience::default();
        let (mut w, mut h) = (317., 360.);
        for (cle, x) in [(0, 402.), (5, f32::NAN), (5, f32::INFINITY), (5, 0.)] {
            trip_patience(&mut p, 5, true, true, 402., 260., &mut w, &mut h);
            trip_patience(&mut p, cle, true, true, x, 260., &mut w, &mut h);
            assert_eq!(p, Patience::default());
            assert_eq!((w, h), (317., 360.));
        }
    }
}
