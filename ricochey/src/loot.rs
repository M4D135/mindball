//! Capsules en vol : placement et prise (`LootEnVol.hpp`, `LootRaquette.hpp`).
use crate::infini::Tirage;
use crate::nombres::{borner, hypot3, lerp_std, max_std, min_std};
use crate::types::{Bonus, Section};
pub use crate::volumes::P;

const fn point(x: f64, y: f64, z: f64) -> P {
    P { x, y, z }
}

/// Rayon d'une capsule, le même pour la bille et la raquette.
pub const RAYON_OBJET: f64 = 16.;

/// Part du trajet `a`-`b` où une sphère touche `objet`. Infini sans contact.
pub fn premier_contact(a: P, b: P, objet: P, rayon: f64) -> f64 {
    let d = point(b.x - a.x, b.y - a.y, b.z - a.z);
    let q = point(a.x - objet.x, a.y - objet.y, a.z - objet.z);
    let aa = d.x * d.x + d.y * d.y + d.z * d.z;
    let bb = q.x * d.x + q.y * d.y + q.z * d.z;
    let cc = q.x * q.x + q.y * q.y + q.z * q.z - rayon * rayon;
    if cc <= 0. {
        return 0.;
    }
    let discriminant = bb * bb - aa * cc;
    if aa <= 0. || discriminant < 0. {
        return f64::INFINITY;
    }
    let t = (-bb - discriminant.sqrt()) / aa;
    if (0. ..=1.).contains(&t) {
        t
    } else {
        f64::INFINITY
    }
}

/// Position au milieu d'une tranche entièrement dégagée, quelles que soient
/// les phases. L'encombrement d'une caisse est celui de sa diagonale.
pub fn emplacement_libre(s: &Section, p: P) -> bool {
    const MARGE: f64 = 68.;
    if p.x.abs() > 165. || p.y.abs() > 165. || p.z < 180. || p.z > f64::from(s.longueur) - 180. {
        return false;
    }
    let devant_porte = s.portes.iter().any(|g| {
        // Le fond de la porte s'additionne en f32, la marge en f64.
        let fond = g.z + borner(g.epaisseur, 40., 700.);
        p.z > f64::from(g.z) - MARGE && p.z < f64::from(fond) + MARGE
    });
    !devant_porte
        && !s.obstacles.iter().any(|o| {
            let r = 0.5 * f64::from(hypot3(o.largeur, o.hauteur, o.profondeur));
            (p.z - (f64::from(o.z) + f64::from(o.profondeur) * 0.5)).abs() < r + MARGE
        })
}

/// Déplace chaque bonus vers une place libre et retire ceux qui n'en trouvent
/// pas en 128 essais, les 80 premiers près de la place prévue.
pub fn placer(s: &mut Section, graine: u64, section: u64) {
    let sel = section.wrapping_mul(0x38f3_dffe_2619_06f3);
    let mut hasard = Tirage(graine ^ sel.wrapping_add(0xc605_d3ff_ff09_a421));
    let mut i = 0;
    while let Some(prevu) = s.bonus.get(i).map(|b| b.z) {
        let place = (0..128).find_map(|essai| {
            let (debut, fin) = if essai < 80 {
                (
                    max_std(220., prevu - 400.),
                    min_std(s.longueur - 220., prevu + 65.),
                )
            } else {
                (220., s.longueur - 220.)
            };
            let z = hasard.reel(debut, fin);
            let (x, y) = (hasard.reel(-105., 105.), hasard.reel(-95., 95.));
            let p = point(x.into(), y.into(), z.into());
            let occupe = |a: &Bonus| {
                let ecart = |p: f64, a: f32| p - f64::from(a);
                hypot3(ecart(p.x, a.x), ecart(p.y, a.y), ecart(p.z, a.z)) < 128.
            };
            let libre = emplacement_libre(s, p) && !s.bonus[..i].iter().any(occupe);
            libre.then_some((x, y, z))
        });
        if let Some(place) = place {
            let b = &mut s.bonus[i];
            (b.x, b.y, b.z) = place;
            i += 1;
        } else {
            s.bonus.remove(i);
        }
    }
}

/// Placement de l'Infini : une capsule nouvelle dans la deuxième section de
/// chaque groupe de six, si elle n'a pas de ravitaillement.
pub fn placer_infini(s: &mut Section, graine: u64, section: u64) {
    if section % 6 == 1 && s.bonus.is_empty() {
        const GENRES: [&str; 3] = ["fog", "ganja", "shield"];
        let sel = section.wrapping_mul(0x157e_7e9b_cac8_5a61);
        let mut hasard = Tirage(graine ^ sel.wrapping_add(0xcf8b_b52d_160e_f3e9));
        let genre = GENRES[hasard.entier(GENRES.len() as u32)];
        s.bonus.push(Bonus {
            id: format!("derive-capsule-{genre}").into(),
            genre: genre.into(),
            z: 935.,
            ..Bonus::default()
        });
    }
    placer(s, graine, section);
}

/// Point du trajet `a`-`b`, exact aux deux bouts.
pub fn position(a: P, b: P, t: f64) -> P {
    point(
        lerp_std(a.x, b.x, t),
        lerp_std(a.y, b.y, t),
        lerp_std(a.z, b.z, t),
    )
}
/// Point d'une boîte le plus proche de l'objet.
pub fn proche(centre: P, objet: P, demi: P) -> P {
    point(
        borner(objet.x, centre.x - demi.x, centre.x + demi.x),
        borner(objet.y, centre.y - demi.y, centre.y + demi.y),
        borner(objet.z, centre.z - demi.z, centre.z + demi.z),
    )
}

/// Part du trajet où la raquette, un pavé plein, touche la capsule. Les coins
/// restent arrondis. Infini sans contact.
pub fn contact_raquette(a: P, b: P, objet: P, demi: P) -> f64 {
    const R2: f64 = RAYON_OBJET * RAYON_OBJET;
    const TOLERANCE: f64 = 1e-10;
    let d2 = |t: f64| {
        let q = proche(position(a, b, t), objet, demi);
        let (x, y, z) = (q.x - objet.x, q.y - objet.y, q.z - objet.z);
        x * x + y * y + z * z
    };
    if d2(0.) <= R2 {
        return 0.;
    }
    let trop_loin = |a: f64, b: f64, c: f64, h: f64| {
        c < min_std(a, b) - h - RAYON_OBJET || c > max_std(a, b) + h + RAYON_OBJET
    };
    if trop_loin(a.x, b.x, objet.x, demi.x)
        || trop_loin(a.y, b.y, objet.y, demi.y)
        || trop_loin(a.z, b.z, objet.z, demi.z)
    {
        return f64::INFINITY;
    }
    // La distance est convexe : son minimum par tiers, puis l'entrée par moitiés.
    let (mut lo, mut hi) = (0., 1.);
    for _ in 0..32 {
        let (x, y) = (lerp_std(lo, hi, 1. / 3.), lerp_std(lo, hi, 2. / 3.));
        if d2(x) <= d2(y) {
            hi = y;
        } else {
            lo = x;
        }
    }
    let milieu = (lo + hi) * 0.5;
    let f = if d2(1.) < d2(milieu) { 1. } else { milieu };
    if d2(f) > R2 + TOLERANCE {
        return f64::INFINITY;
    }
    (lo, hi) = (0., f);
    for _ in 0..36 {
        let milieu = (lo + hi) * 0.5;
        if d2(milieu) <= R2 + TOLERANCE {
            hi = milieu;
        } else {
            lo = milieu;
        }
    }
    hi
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::infini::{Plateforme, secteur};
    const NUL: P = point(0., 0., 0.);
    #[test]
    fn prise_par_la_bille() {
        let (a, b) = (NUL, point(0., 0., 300.));
        let t = premier_contact(a, b, point(0., 0., 150.), 56.);
        assert!((t - 94. / 300.).abs() < 1e-5);
        assert!(premier_contact(a, b, point(57., 0., 150.), 56.).is_infinite());
    }
    #[test]
    fn prise_par_la_raquette() {
        let demi = point(105., 105., 0.3);
        let bout = point(300., 0., 0.);
        let t = contact_raquette(point(-300., 0., 0.), bout, NUL, demi);
        assert!((t - 179. / 600.).abs() < 1e-6);
        let immobile = |x, y| contact_raquette(NUL, NUL, point(x, y, 0.), demi);
        assert_eq!(immobile(120.99, 0.), 0.);
        assert!(immobile(121.01, 0.).is_infinite());
        assert!(immobile(117., 117.).is_infinite());
    }
    #[test]
    fn placements_surs() {
        let mut genres = [0; 3];
        for graine in 0..128 {
            for k in 0..36 {
                let ancien = secteur(k, graine, Plateforme::Mac);
                let mut s = ancien.clone();
                placer_infini(&mut s, graine, k);
                assert!(s.bonus.len() <= usize::from(k % 3 == 0 || k % 6 == 1));
                for b in &s.bonus {
                    let p = point(b.x.into(), b.y.into(), b.z.into());
                    assert!(emplacement_libre(&s, p));
                    if let Some(i) = ["fog", "ganja", "shield"]
                        .iter()
                        .position(|g| *g == b.genre)
                    {
                        genres[i] += 1;
                    }
                }
            }
        }
        assert!(genres.iter().all(|n| *n > 200), "{genres:?}");
    }
}
