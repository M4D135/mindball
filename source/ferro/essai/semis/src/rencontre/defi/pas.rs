//! Une garde pour toutes les boules, puis la transition après le dernier impact.
use super::super::{trip_rencontre_ouvrir, vive};
use super::*;

#[repr(C)]
pub struct Pas {
    cadre: Cadre,
    vitre: Vitre,
    tirage: u32,
    blessures: i32,
    nb: i32,
}

const _: () = {
    use std::mem::offset_of;

    assert!(size_of::<Pas>() == 48);
    assert!(offset_of!(Pas, cadre) == 0);
    assert!(offset_of!(Pas, vitre) == 24);
    assert!(offset_of!(Pas, tirage) == 36);
    assert!(offset_of!(Pas, blessures) == 40);
    assert!(offset_of!(Pas, nb) == 44);
};

#[unsafe(no_mangle)]
pub extern "C" fn trip_defi_pas(
    e: &mut Etat,
    c: &mut [Cible; NB_CIBLES],
    p: &mut [f32; 8],
    m: &Pas,
    avant: &mut [Boule; 6],
    boules: &mut [Boule; 6],
    impacts: &mut [[f32; 2]; NB_CIBLES],
    dits: &mut [Dit; NB_CIBLES],
) -> i32 {
    trip_rencontre_ouvrir(e, c, m.cadre.dt);
    let nb = m.nb.clamp(0, 6) as usize;
    let mut ecrits = 0usize;
    if e.phase == actes::JOUE {
        trip_defi_garde(
            c,
            p,
            &m.cadre,
            e.depuis + ((m.tirage % 4096) as f32 * 0.001),
            boules,
            m.nb,
        );
        for i in 0..nb {
            let signal = trip_defi_contact(e, c, &m.cadre, &m.vitre, &avant[i], &mut boules[i]);
            if signal < 0 {
                continue;
            }
            // Position de rebond : garde avant FACE, plastron après.
            let indice = if boules[i].z < FACE { GARDE } else { FOND };
            let piece = &c[indice];
            impacts[indice] = [boules[i].x - piece.x, boules[i].y - piece.y];
            dits[ecrits] = Dit {
                sorte: signal,
                x: boules[i].x,
                y: boules[i].y,
                z: boules[i].z,
                genre: piece.genre,
                a: piece.a,
                suite: e.suite,
            };
            ecrits += 1;
        }
    }
    avant[..nb].copy_from_slice(&boules[..nb]);
    for a in &mut avant[nb..] {
        a.la = false;
    }
    let gagne = !vive(&c[FOND]);
    // Le duel se joue aux points. Les phases d'arrivée et de sortie
    // gardent leur horloge, la durée de la fiche ne décide pas du match.
    let objectif = c[FOND].toutes;
    let fin = actes::transition(e, c, gagne, objectif, 0.);
    if fin >= 0 {
        dits[ecrits] = Dit {
            sorte: fin,
            ..Dit::default()
        };
        ecrits += 1;
    }
    ecrits as i32
}

#[cfg(test)]
mod tests {
    use super::*;
    struct Jeu {
        m: Pas,
        e: Etat,
        c: [Cible; NB_CIBLES],
        p: [f32; 8],
        avant: [Boule; 6],
        b: [Boule; 6],
        impacts: [[f32; 2]; NB_CIBLES],
        dits: [Dit; NB_CIBLES],
    }
    impl Jeu {
        fn nouveau(nb: i32) -> Self {
            let m = Pas {
                cadre: Cadre {
                    id: 1,
                    rang: 0,
                    mx: 462.,
                    my: 260.,
                    rayon: 40.,
                    dt: 0.01,
                },
                vitre: Vitre {
                    demi: 82.,
                    ..Vitre::default()
                },
                tirage: u32::MAX,
                blessures: 3,
                nb,
            };
            let mut c = [Cible::default(); NB_CIBLES];
            trip_defi_monter(&mut c, &m.cadre);
            let balle = Boule {
                vz: 1000.,
                la: true,
                feu: true,
                z: 900.,
                ..Boule::default()
            };
            Self {
                m,
                c,
                e: Etat {
                    phase: actes::JOUE,
                    reste: 10.,
                    force: 1,
                    ..Etat::default()
                },
                p: [0.; 8],
                avant: [Boule { z: 890., ..balle }; 6],
                b: [balle; 6],
                impacts: [[0.; 2]; NB_CIBLES],
                dits: [Dit::default(); NB_CIBLES],
            }
        }
        fn pas(&mut self) -> i32 {
            trip_defi_pas(
                &mut self.e,
                &mut self.c,
                &mut self.p,
                &self.m,
                &mut self.avant,
                &mut self.b,
                &mut self.impacts,
                &mut self.dits,
            )
        }
    }

    #[test]
    fn la_garde_est_solide_jusqu_au_bord() {
        let mut j = Jeu::nouveau(1);
        j.c[GARDE].x = 0.0;
        j.c[GARDE].y = 0.0;
        j.c[GARDE].b = 0.0;
        j.c[GARDE].c = 0.0;
        j.c[GARDE].lx = 78.0;
        j.c[GARDE].ly = 56.0;
        let avant = Boule {
            x: 110.0,
            y: 0.0,
            z: 775.0,
            vz: 1000.0,
            la: true,
            ..Boule::default()
        };
        let mut b = Boule {
            x: 110.0,
            y: 0.0,
            z: 785.0,
            vz: 1000.0,
            la: true,
            ..Boule::default()
        };
        let signal = trip_defi_contact(&mut j.e, &mut j.c, &j.m.cadre, &j.m.vitre, &avant, &mut b);
        assert_eq!(signal, actes::SORTE_DUR);
        assert!(b.vz < 0.0);
        assert!(b.z <= 780.0);
    }

    #[test]
    fn aucune_boule_ou_boule_encore_loin() {
        for n in [-1, 0, 1] {
            let mut j = Jeu::nouveau(n);
            j.b[0].z = 760.;
            assert_eq!(j.pas(), 0);
            assert_eq!(j.c[FOND].vies, 6);
            assert!(j.avant[n.max(0) as usize..].iter().all(|b| !b.la));
        }
    }

    #[test]
    fn six_coups_distincts_puis_une_seule_victoire() {
        for n in [6, 7] {
            let mut j = Jeu::nouveau(n);
            for (i, b) in j.b.iter_mut().enumerate() {
                b.x = 20. * i as f32;
            }
            j.dits[7].sorte = 123;
            assert_eq!(j.pas(), 7);
            for i in 0..6 {
                let d = j.dits[i];
                assert_eq!(d.sorte, if i == 5 { actes::SORTE_CASSE } else { 1 });
                assert_eq!(d.suite, i as i32 + 1);
                assert_eq!((d.genre, d.x), (PLAQUE, j.b[i].x));
                assert_eq!(j.b[i].vz, -1000.);
            }
            assert_eq!(j.avant, j.b);
            assert_eq!(j.impacts[FOND], [100., 0.]);
            assert_eq!(
                j.dits[6],
                Dit {
                    sorte: 8,
                    ..Dit::default()
                }
            );
            assert_eq!(j.dits[7].sorte, 123);
            assert_eq!(j.e.phase, 3);
            assert_eq!(j.pas(), 0);
        }
    }

    #[test]
    fn la_garde_renvoie_sans_perdre_de_vie() {
        let mut j = Jeu::nouveau(1);
        j.avant[0].z = 775.;
        j.b[0].z = 785.;
        j.b[0].feu = false;
        assert_eq!(j.pas(), 1);
        assert_eq!(j.dits[0].sorte, actes::SORTE_DUR);
        assert_eq!(j.dits[0].genre, RAQUETTE);
        assert_eq!(j.c[FOND].vies, 6);
        assert_eq!(j.b[0].vz, -1000.);
        assert_eq!(j.c[GARDE].choc, 0.);
        assert_eq!(
            j.impacts[GARDE],
            [j.b[0].x - j.c[GARDE].x, j.b[0].y - j.c[GARDE].y]
        );
    }

    #[test]
    fn feu_rebondit_et_marque_sur_la_garde() {
        let mut j = Jeu::nouveau(1);
        j.avant[0].z = 775.;
        j.b[0].z = 785.;
        j.b[0].feu = true;
        assert_eq!(j.pas(), 1);
        assert_eq!(j.dits[0].sorte, 1);
        assert_eq!(j.dits[0].genre, RAQUETTE);
        assert_eq!(j.c[FOND].vies, 5);
        assert!(j.b[0].vz < 0.);
    }

    #[test]
    fn garde_rate_frappe_le_plastron_et_renvoie() {
        let mut j = Jeu::nouveau(1);
        j.avant[0].x = 300.;
        j.b[0].x = 300.;
        j.b[0].feu = false;
        assert_eq!(j.pas(), 1);
        assert_eq!(j.dits[0].genre, PLAQUE);
        assert_eq!(j.c[FOND].vies, 5);
        assert!(j.b[0].vz < 0.);
    }

    #[test]
    fn seuls_les_points_decident_du_duel() {
        let mut j = Jeu::nouveau(0);
        j.e.reste = 0.01;
        for _ in 0..240 {
            assert_eq!(j.pas(), 0);
        }
        assert_eq!(j.e.phase, actes::JOUE);
        j.e.blessures = j.c[FOND].toutes;
        assert_eq!(j.pas(), 1);
        assert_eq!(j.dits[0].sorte, 9);
    }

    #[test]
    fn demo_peut_finir_par_points() {
        let mut j = Jeu::nouveau(1);
        for _ in 0..6 {
            j.avant[0].z = 890.;
            j.b[0].z = 900.;
            j.b[0].vz = 1000.;
            j.b[0].feu = false;
            j.pas();
        }
        assert_eq!(j.c[FOND].vies, 0);
        assert_eq!(j.e.phase, 3);
    }

    #[test]
    fn aucun_contact_pendant_les_transitions() {
        for (phase, depuis, fin) in [(1, 1.699, 2), (3, 2., 5), (4, 1.6, 5), (5, 0., 5)] {
            let mut j = Jeu::nouveau(1);
            j.e.phase = phase;
            j.e.depuis = depuis;
            let n = j.pas();
            assert_eq!(j.e.phase, fin);
            assert_eq!(n, i32::from(phase == 3 || phase == 4));
            if n > 0 {
                assert_eq!(j.dits[0].sorte, 10);
            }
            assert_eq!(j.c[FOND].vies, 6);
            assert_eq!(j.b[0].vz, 1000.);
            assert_eq!(j.b[0], j.avant[0]);
        }
    }
}
