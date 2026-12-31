//! Ce que la vitre peut ramasser et les priorités du pilote des essais.

mod cadeaux;

use super::actes::Vitre;
use super::{Cible, NB_CIBLES, vive};
const CYCLE_COMPLET: i32 = -2;
const CHARME: i32 = 21;
const ECLAT: i32 = 40;
pub(crate) const COTE_CHARME: f32 = 215.0;
pub(crate) const ATTENTE_CHARME: f32 = 150.0;
const CHOIX_TOMBE: f32 = 14.0;

#[repr(C)]
pub struct PasButin {
    pub vitre: Vitre,
    pub dt: f32,
    pub choix: f32,
    pub premier: i32,
    pub but: i32,
    pub blessures: i32,
    pub boule_arrive: bool,
    pub plus_rien: bool,
    pub attire: bool,
}

// Une case occupée, même en fin d'animation, exige le cycle complet.
fn preparer(cibles: &mut [Cible; NB_CIBLES], p: &PasButin) -> bool {
    let PasButin {
        vitre: v,
        dt,
        choix,
        premier,
        boule_arrive,
        plus_rien,
        attire,
        ..
    } = *p;
    let mut genre_present = false;
    // Les cadeaux prennent la première place libre. Vérifier la queue
    // du tableau à chaque pas, car une animation peut encore l'occuper.
    let mut fin = cibles.len();
    while fin >= 4
        && cibles[fin - 4..fin]
            .iter()
            .fold(0, |genres, c| genres | c.genre)
            == 0
    {
        fin -= 4;
    }
    for c in &mut cibles[..fin] {
        if !vive(c) {
            genre_present |= c.genre != 0;
            continue;
        }
        if plus_rien {
            c.genre = 0;
            continue;
        }
        let ex = v.x - c.x;
        let ey = v.y - c.y;
        if (CHARME..ECLAT).contains(&c.genre) {
            let vise = ex.abs() < v.demi + 30.0 && ey.abs() < v.demi + 60.0 && !boule_arrive;
            let tard = choix > CHOIX_TOMBE;
            c.b += ((if vise { 1.0 } else { 0.0 }) - c.b).clamp(-dt / 0.2, dt / 0.2);
            if tard && c.genre == CHARME + premier {
                let k = 1.0f32.min(5.0 * dt);
                c.x += ex * k;
                c.y += ey * k;
            } else {
                c.y = 10.0 * (c.age * 1.9 + c.x).sin();
            }
            c.vz = if c.z > ATTENTE_CHARME + 4.0 {
                -((c.z - ATTENTE_CHARME) * 2.6).clamp(60.0, 900.0)
            } else if vise || tard {
                -420.0
            } else {
                ((ATTENTE_CHARME - c.z) * 4.0).clamp(-60.0, 60.0)
            };
        } else if attire || c.genre == ECLAT {
            let k = 1.0f32
                .min((if attire { 3.2 } else { 1.1 }) * dt * (1.0 - c.z / 900.0).clamp(0.0, 1.0));
            c.x += ex * k;
            c.y += ey * k;
        }
        genre_present = true;
    }
    genre_present
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_butin_avancer(
    cibles: &mut [Cible; NB_CIBLES],
    v: &Vitre,
    dt: f32,
    choix: f32,
    premier: i32,
    boule_arrive: bool,
    plus_rien: bool,
    attire: bool,
) {
    preparer(
        cibles,
        &PasButin {
            vitre: *v,
            dt,
            choix,
            premier,
            boule_arrive,
            plus_rien,
            attire,
            but: 0,
            blessures: 0,
        },
    );
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_butin_pas(
    e: &mut super::actes::Etat,
    cibles: &mut [Cible; NB_CIBLES],
    p: &PasButin,
) -> i32 {
    let genre_present = preparer(cibles, p);
    e.reste = 1e9;
    if genre_present || e.phase != super::actes::JOUE {
        return CYCLE_COMPLET;
    }
    e.temps += p.dt;
    e.depuis += p.dt;
    super::actes::trip_rencontre_transition(e, cibles, p.but, p.blessures, p.dt)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_butin_piloter(
    boss: &[Cible; NB_CIBLES],
    butin: &[Cible; NB_CIBLES],
    actif: bool,
    choix: f32,
    venus: i32,
    t_boule: f32,
    position: &mut [f32; 2],
) -> bool {
    // Garder le temps de revenir pour la boule. Le premier danger
    // interceptable a priorité, même si un cadeau arrive avant lui.
    let regarder = |cibles: &[Cible; NB_CIBLES], danger: bool, position: &mut [f32; 2]| {
        let mut mieux = 0.8f32.min(t_boule - 0.14);
        let mut trouve = false;
        for c in cibles {
            let utile = if danger { c.danger } else { c.cadeau };
            if utile && vive(c) && c.vz < 0.0 && c.z > 0.0 {
                let u = c.z / -c.vz;
                if u < mieux {
                    mieux = u;
                    *position = [c.x + c.vx * u, c.y + c.vy * u];
                    trouve = true;
                }
            }
        }
        trouve
    };
    if actif && regarder(boss, true, position) {
        return true;
    }
    if choix >= 0.0 {
        if t_boule > 0.45 {
            *position = [
                if venus % 2 != 0 {
                    COTE_CHARME
                } else {
                    -COTE_CHARME
                },
                0.0,
            ];
            return true;
        }
        return false;
    }
    regarder(butin, false, position)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_butin_choisir(offre: &[i32; 2], prises: u32, x: f32) -> i32 {
    // offre[0] : gauche, offre[1] : droite
    let limite = crate::bonus::K_CHARMES as i32;
    let valide = |id: i32| id >= 0 && id < limite && (prises & (1u32 << id)) != 0;
    let prefere = usize::from(x > 0.0);
    if valide(offre[prefere]) {
        offre[prefere]
    } else if valide(offre[1 - prefere]) {
        offre[1 - prefere]
    } else {
        -1
    }
}

#[cfg(test)]
mod tests {
    use super::super::actes::Vitre;
    use super::{
        CHARME, Cible, ECLAT, NB_CIBLES, trip_butin_avancer, trip_butin_choisir, trip_butin_piloter,
    };
    fn cible(genre: i32) -> Cible {
        Cible {
            genre,
            ..Cible::default()
        }
    }

    #[test]
    fn choisir_cote_vise() {
        assert_eq!(trip_butin_choisir(&[3, 7], (1 << 3) | (1 << 7), 1.0), 7);
        assert_eq!(trip_butin_choisir(&[3, 7], (1 << 3) | (1 << 7), -1.0), 3);
        assert_eq!(trip_butin_choisir(&[3, 7], (1 << 3) | (1 << 7), 0.0), 3);
        assert_eq!(trip_butin_choisir(&[7, 3], (1 << 3) | (1 << 7), 1.0), 3);
    }

    #[test]
    fn choisir_limites() {
        assert_eq!(trip_butin_choisir(&[12, 2], 1 << 2, 5.0), 2);
        assert_eq!(trip_butin_choisir(&[12, 13], 0b111, 5.0), -1);
        assert_eq!(trip_butin_choisir(&[-1, 4], 1 << 4, -5.0), 4);
        assert_eq!(trip_butin_choisir(&[3, 7], 1 << 3, 5.0), 3);
        assert_eq!(trip_butin_choisir(&[3, 7], 0, -1.0), -1);
        assert_eq!(trip_butin_choisir(&[11, 0], (1 << 11) | (1 << 0), 0.0), 11);
    }

    #[test]
    fn piloter_danger_prioritaire() {
        let mut boss = [cible(0); NB_CIBLES];
        boss[0] = Cible {
            danger: true,
            z: 5.0,
            vz: -10.0,
            x: 10.0,
            y: 0.0,
            vx: 2.0,
            vy: 3.0,
            ..cible(1)
        };
        let mut butin = [cible(0); NB_CIBLES];
        butin[0] = Cible {
            cadeau: true,
            z: 1.0,
            vz: -10.0,
            x: 99.0,
            y: 99.0,
            ..cible(1)
        };
        let mut pos = [0.0, 0.0];
        assert!(trip_butin_piloter(
            &boss, &butin, true, -1.0, 0, 0.8, &mut pos
        ));
        assert_eq!(pos, [11.0, 1.5]);
    }

    #[test]
    fn piloter_choix_et_intact() {
        let vide = [cible(0); NB_CIBLES];
        let mut pos = [9.0, 8.0];
        assert!(trip_butin_piloter(
            &vide, &vide, false, 0.0, 1, 0.5, &mut pos
        ));
        assert_eq!(pos, [215.0, 0.0]);
        assert!(!trip_butin_piloter(
            &vide, &vide, false, 0.0, 2, 0.45, &mut pos
        ));
        assert_eq!(pos, [215.0, 0.0]);
        assert!(trip_butin_piloter(
            &vide, &vide, false, 0.0, 2, 0.46, &mut pos
        ));
        assert_eq!(pos, [-215.0, 0.0]);
    }

    #[test]
    fn piloter_butin_limites() {
        let vide = [cible(0); NB_CIBLES];
        let mut butin = [cible(0); NB_CIBLES];
        butin[0] = Cible {
            cadeau: true,
            z: 1.0,
            vz: 0.0,
            ..cible(1)
        };
        let mut pos = [3.0, 4.0];
        assert!(!trip_butin_piloter(
            &vide, &butin, false, -1.0, 0, 0.8, &mut pos
        ));
        assert_eq!(pos, [3.0, 4.0]);
        butin[0] = Cible {
            cadeau: true,
            z: 10.0,
            vz: -10.0,
            x: 7.0,
            y: 8.0,
            ..cible(1)
        };
        assert!(!trip_butin_piloter(
            &vide, &butin, false, -1.0, 0, 0.8, &mut pos
        ));
        butin[0] = Cible {
            cadeau: true,
            z: 5.0,
            vz: -10.0,
            x: 7.0,
            y: 8.0,
            vx: 2.0,
            vy: 0.0,
            ..cible(1)
        };
        assert!(trip_butin_piloter(
            &vide, &butin, false, -1.0, 0, 0.8, &mut pos
        ));
        assert_eq!(pos, [8.0, 8.0]);
    }

    #[test]
    fn avancer_charme_vz_et_plus_rien() {
        let mut cibles = [cible(0); NB_CIBLES];
        cibles[0] = Cible {
            z: 200.0,
            ..cible(CHARME)
        };
        let v = Vitre {
            x: 0.0,
            y: 0.0,
            demi: 10.0,
        };
        trip_butin_avancer(&mut cibles, &v, 0.1, -1.0, 0, false, false, false);
        assert_eq!(cibles[0].vz, -130.0);
        assert_eq!(cibles[0].b, 0.5);
        trip_butin_avancer(&mut cibles, &v, 0.1, -1.0, 0, false, true, false);
        assert_eq!(cibles[0].genre, 0);
    }

    #[test]
    fn avancer_charme_loin() {
        let mut cibles = [cible(0); NB_CIBLES];
        cibles[0] = Cible {
            z: 100.0,
            b: 1.0,
            ..cible(CHARME)
        };
        let v = Vitre {
            x: 1000.0,
            y: 0.0,
            demi: 10.0,
        };
        trip_butin_avancer(&mut cibles, &v, 0.1, -1.0, 0, true, false, false);
        assert_eq!(cibles[0].b, 0.5);
        assert_eq!(cibles[0].vz, 60.0);
    }

    #[test]
    fn avancer_tard_premier() {
        let mut cibles = [cible(0); NB_CIBLES];
        cibles[0] = Cible {
            x: 0.0,
            y: 0.0,
            z: 150.0,
            ..cible(CHARME + 2)
        };
        cibles[1] = Cible {
            x: 0.0,
            y: 0.0,
            z: 150.0,
            ..cible(CHARME + 1)
        };
        let v = Vitre {
            x: 10.0,
            y: 20.0,
            demi: 10.0,
        };
        trip_butin_avancer(&mut cibles, &v, 0.1, 15.0, 2, false, false, false);
        assert_eq!((cibles[0].x, cibles[0].y), (5.0, 10.0));
        assert_eq!(cibles[1].x, 0.0);
        assert_eq!(cibles[0].vz, -420.0);
        assert_eq!(cibles[1].vz, -420.0);
    }

    #[test]
    fn avancer_eclat_attire() {
        let mut cibles = [cible(0); NB_CIBLES];
        cibles[0] = Cible {
            x: 0.0,
            y: 0.0,
            z: 0.0,
            ..cible(ECLAT)
        };
        cibles[1] = Cible {
            x: 0.0,
            y: 0.0,
            z: 900.0,
            ..cible(1)
        };
        let v = Vitre {
            x: 10.0,
            y: 20.0,
            demi: 10.0,
        };
        trip_butin_avancer(&mut cibles, &v, 1.0, -1.0, 0, false, false, false);
        assert_eq!((cibles[0].x, cibles[0].y), (10.0, 20.0));
        assert_eq!((cibles[1].x, cibles[1].y), (0.0, 0.0));
        trip_butin_avancer(&mut cibles, &v, 1.0, -1.0, 0, false, false, true);
        assert_eq!(cibles[1].x, 0.0);
        cibles[1].z = 0.0;
        trip_butin_avancer(&mut cibles, &v, 1.0, -1.0, 0, false, false, true);
        assert_eq!((cibles[1].x, cibles[1].y), (10.0, 20.0));
    }
}

#[cfg(test)]
mod tests_pas_butin {
    use super::super::actes::{Etat, JOUE, Vitre};
    use super::{Cible, NB_CIBLES, PasButin};

    fn cible(genre: i32) -> Cible {
        Cible {
            genre,
            ..Cible::default()
        }
    }

    fn pas() -> PasButin {
        PasButin {
            vitre: Vitre {
                x: 0.0,
                y: 0.0,
                demi: 10.0,
            },
            dt: 0.5,
            choix: -1.0,
            premier: 0,
            but: 100,
            blessures: 3,
            boule_arrive: false,
            plus_rien: false,
            attire: false,
        }
    }

    #[test]
    fn une_case_peut_reapparaitre_a_toute_position() {
        let p = pas();
        let mut cibles = [cible(0); NB_CIBLES];
        for i in 0..NB_CIBLES {
            assert!(!super::preparer(&mut cibles, &p));
            cibles[i] = Cible {
                z: 200.0,
                ..cible(super::CHARME)
            };
            assert!(super::preparer(&mut cibles, &p));
            assert_eq!(cibles[i].vz, -130.0);
            cibles[i].genre = 0;
        }
    }

    #[test]
    fn deux_charmes_separes_par_des_cases_vides() {
        let mut cibles = [cible(0); NB_CIBLES];
        for i in [0, NB_CIBLES - 1] {
            cibles[i] = Cible {
                z: 200.0,
                ..cible(super::CHARME)
            };
        }
        assert!(super::preparer(&mut cibles, &pas()));
        assert_eq!(cibles[0].vz, -130.0);
        assert_eq!(cibles[NB_CIBLES - 1].vz, -130.0);
    }

    #[test]
    fn seule_une_animation_terminale_impose_encore_le_cycle() {
        let mut p = pas();
        p.plus_rien = true;
        for mort in [0.0, 0.1] {
            let mut cibles = [cible(0); NB_CIBLES];
            let fin = NB_CIBLES - 1;
            cibles[0] = cible(1);
            cibles[fin] = Cible { mort, ..cible(2) };
            assert!(super::preparer(&mut cibles, &p));
            assert_eq!(cibles[0].genre, 0);
            assert_eq!(cibles[fin].genre, 2);
            cibles[fin].genre = 0;
            assert!(!super::preparer(&mut cibles, &p));
        }
    }

    #[test]
    fn pas_vide_chronos_et_reste() {
        assert_eq!(core::mem::size_of::<PasButin>(), 36);
        assert_eq!(core::mem::offset_of!(PasButin, boule_arrive), 32);
        let mut e = Etat {
            phase: JOUE,
            temps: 10.0,
            depuis: 2.0,
            reste: 5.0,
            points: 0,
            ..Etat::default()
        };
        let mut cibles = [cible(0); NB_CIBLES];
        let p = pas();
        assert_eq!(super::trip_butin_pas(&mut e, &mut cibles, &p), -1);
        assert_eq!(e.temps, 10.5);
        assert_eq!(e.depuis, 2.5);
        assert_eq!(e.reste, 1e9 - 0.5);
    }

    #[test]
    fn derniere_cible_effacee() {
        let mut e = Etat {
            phase: JOUE,
            temps: 1.0,
            depuis: 1.0,
            reste: 5.0,
            points: 0,
            ..Etat::default()
        };
        let mut cibles = [cible(0); NB_CIBLES];
        cibles[0] = cible(1);
        let mut p = pas();
        p.plus_rien = true;
        assert_eq!(super::trip_butin_pas(&mut e, &mut cibles, &p), -1);
        assert_eq!(cibles[0].genre, 0);
        assert_eq!(e.temps, 1.5);
        assert_eq!(e.depuis, 1.5);
        assert_eq!(e.reste, 1e9 - 0.5);
    }

    #[test]
    fn animation_de_fin_conservee() {
        let mut e = Etat {
            phase: JOUE,
            temps: 3.0,
            depuis: 4.0,
            reste: 5.0,
            ..Etat::default()
        };
        let mut cibles = [cible(0); NB_CIBLES];
        cibles[0] = Cible {
            mort: 0.1,
            ..cible(1)
        };
        let mut p = pas();
        p.plus_rien = true;
        assert_eq!(super::trip_butin_pas(&mut e, &mut cibles, &p), -2);
        assert_eq!(cibles[0].genre, 1);
        assert_eq!(e.reste, 1e9);
        assert_eq!(e.temps, 3.0);
        assert_eq!(e.depuis, 4.0);
    }

    #[test]
    fn cycle_normal_avant_le_debut() {
        let mut e = Etat {
            phase: 1,
            temps: 3.0,
            depuis: 4.0,
            reste: 5.0,
            ..Etat::default()
        };
        let mut cibles = [cible(0); NB_CIBLES];
        let p = pas();
        assert_eq!(super::trip_butin_pas(&mut e, &mut cibles, &p), -2);
        assert_eq!(e.reste, 1e9);
        assert_eq!(e.temps, 3.0);
        assert_eq!(e.depuis, 4.0);
    }
}
