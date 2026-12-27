//! Cadeaux flottants. La première case libre reçoit l'objet, sans réutiliser
//! une case dont l'animation de disparition est encore visible.
use super::{CHARME, CHOIX_TOMBE, COTE_CHARME, ECLAT, trip_butin_choisir};
use crate::rencontre::{Cible, Dit, NB_CIBLES, actes, programme::PositionJeton, vive};
use crate::{bonus, progression};

type Plateau = [Cible; NB_CIBLES];
const JETON: i32 = 44;

fn cadeau(genre: i32, x: f32, y: f32, taille: f32, vz: f32, finit: f32) -> Cible {
    Cible {
        genre,
        x,
        y,
        z: 1500.,
        lx: taille,
        ly: taille,
        lz: taille,
        cadeau: true,
        ronde: true,
        solide: false,
        vz,
        finit,
        ..Cible::default()
    }
}

fn placer(cibles: &mut Plateau, objet: Cible) -> bool {
    if let Some(place) = cibles.iter_mut().find(|c| c.genre == 0) {
        *place = objet;
        true
    } else {
        false
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_butin_jeton(cibles: &mut Plateau, pos: PositionJeton) -> bool {
    placer(cibles, cadeau(JETON, pos.x, pos.y, 50., -400., 0.5))
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_butin_offrir(
    b: &mut bonus::Etat,
    cibles: &mut Plateau,
    connus: u32,
    offre: &mut [i32; 2],
    choix: &mut f32,
) {
    *offre = bonus::trip_bonus_proposer(b, connus).choix;
    *choix = 0.;
    for (&id, x) in offre.iter().zip([-COTE_CHARME, COTE_CHARME]) {
        if !placer(cibles, cadeau(CHARME + id, x, 0., 58., -900., 0.6)) {
            break;
        }
    }
}

fn indice_charme(dits: &[Dit], offre: &[i32; 2], x: f32) -> Option<usize> {
    let mut prises = 0;
    for d in dits {
        if d.sorte == actes::SORTE_PRISE
            && (CHARME..CHARME + bonus::K_CHARMES as i32).contains(&d.genre)
        {
            prises |= 1u32 << (d.genre - CHARME);
        }
    }
    let id = trip_butin_choisir(offre, prises, x);
    if id < 0 {
        return None;
    }
    // Une seule occurrence, même si deux prises du même charme se suivent.
    dits.iter()
        .position(|d| d.sorte == actes::SORTE_PRISE && d.genre == CHARME + id)
}

/// # Safety
/// Pour n > 0, dits désigne les n événements contigus et initialisés de ce pas.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_butin_indice(
    dits: *const Dit,
    n: usize,
    offre: &[i32; 2],
    x: f32,
) -> usize {
    if n == 0 {
        return 0;
    }
    let dits = unsafe { std::slice::from_raw_parts(dits, n) };
    indice_charme(dits, offre, x).unwrap_or(n)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_butin_garder(
    b: &mut bonus::Etat,
    cibles: &mut Plateau,
    e: &mut progression::Etat,
    offre: &mut [i32; 2],
    choix: &mut f32,
    id: i32,
) {
    bonus::trip_bonus_choisir(b, id);
    for c in cibles {
        if vive(c) && (CHARME..ECLAT).contains(&c.genre) {
            c.mort = 0.;
        }
    }
    *offre = [-1, -1];
    *choix = -1.;
    e.gardien = progression::VAINCU;
}

// Même sans place sur le plateau, ne jamais bloquer la progression.
// À l'échéance, le premier charme est choisi avant de déplacer le butin.
#[unsafe(no_mangle)]
pub extern "C" fn trip_butin_delai(
    b: &mut bonus::Etat,
    cibles: &mut Plateau,
    e: &mut progression::Etat,
    offre: &mut [i32; 2],
    choix: &mut f32,
    dt: f32,
) -> i32 {
    if *choix >= 0. {
        *choix += dt;
        if *choix > CHOIX_TOMBE + 8. {
            let id = offre[0];
            trip_butin_garder(b, cibles, e, offre, choix, id);
            return id;
        }
    }
    -1
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_butin_envol(
    cibles: &mut Plateau,
    indice: &mut i32,
    attente: &mut f32,
    envol: f32,
    dt: f32,
) {
    if !(envol > 0.10 && envol < 0.66) {
        return;
    }
    *attente -= dt;
    if *attente > 0. {
        return;
    }
    let i = *indice;
    *indice += 1;
    let k = i / 9;
    let u = (i % 9) as f32 / 8.;
    let f = (k * 37 % 11) as f32 / 11.;
    let signe = if k & 1 != 0 { -1. } else { 1. };
    let x = signe * (230. * (1.2 + 2.6 * u + 6. * f).sin());
    let y = (120. - 60. * f) * (2.1 * u + 4. * f).cos();
    placer(
        cibles,
        Cible {
            z: 1250.,
            a: u,
            marge: 9.,
            ..cadeau(ECLAT, x, y, 17., -720., 0.3)
        },
    );
    *attente = if i % 9 == 8 { 0.75 } else { 0.13 };
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn le_choix_ignore_les_doublons_et_les_autres_objets() {
        let pris = |genre| Dit {
            sorte: actes::SORTE_PRISE,
            genre,
            ..Default::default()
        };
        let v = [
            pris(JETON),
            pris(CHARME + 1),
            pris(ECLAT),
            pris(CHARME + 2),
            pris(CHARME + 1),
        ];
        assert_eq!(indice_charme(&v, &[1, 2], 0.), Some(1));
        assert_eq!(indice_charme(&v, &[1, 2], 1.), Some(3));
        assert_eq!(indice_charme(&v, &[2, 3], -1.), Some(3));
        assert_eq!(indice_charme(&v, &[-1, 3], -1.), None);
        assert_eq!(
            indice_charme(
                &[Dit {
                    genre: CHARME + 1,
                    ..Default::default()
                }],
                &[1, 2],
                0.
            ),
            None
        );
    }

    #[test]
    fn plateau_sature_delai_strict_et_un_seul_charme() {
        let plein = cadeau(JETON, 90., 0., 50., -400., 0.5);
        let mut c = [plein; NB_CIBLES];
        let mut b = bonus::Etat::default();
        let mut e = progression::Etat {
            gardien: 2,
            ..Default::default()
        };
        let mut choix = -1.;
        let mut offre = [-1; 2];
        trip_butin_offrir(&mut b, &mut c, 0, &mut offre, &mut choix);
        let [a, d] = offre;
        assert!(a >= 0 && d >= 0 && a != d);
        assert_eq!(
            trip_butin_delai(&mut b, &mut c, &mut e, &mut offre, &mut choix, 22.),
            -1
        );
        assert_eq!((choix, e.gardien), (22., 2));
        assert_eq!(
            trip_butin_delai(&mut b, &mut c, &mut e, &mut offre, &mut choix, 1. / 120.),
            a
        );
        assert_eq!(
            trip_butin_delai(&mut b, &mut c, &mut e, &mut offre, &mut choix, 24.),
            -1
        );
        assert_eq!(b.charmes[a as usize], 1);
        assert_eq!(b.charmes[d as usize], 0);
        assert_eq!(
            (offre, choix, e.gardien),
            ([-1; 2], -1., progression::VAINCU)
        );
        assert_eq!(c, [plein; NB_CIBLES]);
    }

    #[test]
    fn place_des_charmes_et_disparitions_en_cours() {
        let mut c = [Cible::default(); NB_CIBLES];
        let mut b = bonus::Etat::default();
        let mut e = progression::Etat::default();
        let mut choix = -1.;
        let mut offre = [-1; 2];
        c[0] = Cible {
            genre: CHARME,
            mort: 0.2,
            ..Cible::default()
        };
        c[2].genre = ECLAT;
        trip_butin_offrir(&mut b, &mut c, 0, &mut offre, &mut choix);
        assert_eq!((c[1].x, c[3].x), (-215., 215.));
        assert_eq!([c[1].genre, c[3].genre], offre.map(|id| id + CHARME));
        assert!(c[1].cadeau && c[1].ronde && !c[1].solide);
        let id = offre[1];
        trip_butin_garder(&mut b, &mut c, &mut e, &mut offre, &mut choix, id);
        assert_eq!(b.charmes[id as usize], 1);
        assert_eq!(
            (c[0].mort, c[1].mort, c[2].mort, c[3].mort),
            (0.2, 0., -1., 0.)
        );
    }

    #[test]
    fn envol_par_series_de_neuf_et_pause_hors_fenetre() {
        let mut c = [Cible::default(); NB_CIBLES];
        let (mut i, mut t) = (0, 0.);
        for a in [0.1, 0.66] {
            trip_butin_envol(&mut c, &mut i, &mut t, a, 1.);
        }
        assert_eq!((i, t), (0, 0.));
        for n in 0..9 {
            trip_butin_envol(&mut c, &mut i, &mut t, 0.4, 0.13);
            assert_eq!(c[n].a, n as f32 / 8.);
            assert_eq!((c[n].genre, c[n].z, c[n].marge), (ECLAT, 1250., 9.));
        }
        assert_eq!((i, t), (9, 0.75));
        trip_butin_envol(&mut c, &mut i, &mut t, 0.2, 0.5);
        assert_eq!((i, t), (9, 0.25));
    }
}
