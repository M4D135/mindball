// Actes des rencontres : coups, projectiles, fin et transitions.
use super::{Cible, NB_CIBLES, vive};

const K_ARRIVEE: f32 = 1.7;
const K_GAGNE: f32 = 2.0;
const K_PERDU: f32 = 1.6;

const PHASE_RIEN: i32 = 0;
const PHASE_ARRIVE: i32 = 1;
pub(super) const JOUE: i32 = 2;
const PHASE_GAGNE: i32 = 3;
const PHASE_PERDU: i32 = 4;
const PHASE_FINI: i32 = 5;

const SORTE_TOUCHE: i32 = 1;
pub(super) const SORTE_DUR: i32 = 2;
pub(super) const SORTE_CASSE: i32 = 3;
pub(super) const SORTE_PRISE: i32 = 4;
const SORTE_PARE: i32 = 5;
pub(super) const SORTE_BLESSE: i32 = 6;
const SORTE_GAGNE: i32 = 8;
const SORTE_PERDU: i32 = 9;
const SORTE_FINI: i32 = 10;

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Etat {
    pub phase: i32,
    pub temps: f32,
    pub depuis: f32,
    pub reste: f32,
    pub blessures: i32,
    pub points: i32,
    pub suite: i32,
    pub force: i32,
    pub aide: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Vitre {
    pub x: f32,
    pub y: f32,
    pub demi: f32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Action {
    pub indice: i32,
    pub cible: i32,
}

fn lisse(x: f32) -> f32 {
    let x = x.clamp(0.0, 1.0);
    x * x * (3.0 - 2.0 * x)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_rencontre_finir(
    e: &mut Etat,
    cibles: &mut [Cible; NB_CIBLES],
    gagne: bool,
) -> i32 {
    if e.phase != JOUE {
        return -1;
    }
    e.phase = if gagne { PHASE_GAGNE } else { PHASE_PERDU };
    e.depuis = 0.0;
    for c in cibles.iter_mut() {
        if vive(c) && !c.cadeau && (gagne || c.danger || c.renvoyee) {
            c.mort = 0.0;
        }
    }
    if gagne { SORTE_GAGNE } else { SORTE_PERDU }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_rencontre_frapper(e: &mut Etat, c: &mut Cible, force: i32) -> i32 {
    c.choc = 0.0;
    if c.dure {
        e.points += c.points;
        return SORTE_DUR;
    }
    e.suite += 1;
    c.vies -= force;
    let morte = c.vies <= 0;
    if morte {
        c.vies = 0;
        c.mort = 0.0;
    }
    e.points += c.points;
    if morte {
        if c.solide { SORTE_CASSE } else { SORTE_PRISE }
    } else {
        SORTE_TOUCHE
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_rencontre_projectile(
    e: &mut Etat,
    cibles: &mut [Cible; NB_CIBLES],
    v: &Vitre,
    debut: u32,
    action: &mut Action,
) -> i32 {
    for indice in debut as usize..NB_CIBLES {
        let c = &cibles[indice];
        // Seuls ces trois genres peuvent franchir la vitre ou toucher une cible.
        if !(c.danger | c.cadeau | c.renvoyee) || !vive(c) {
            continue;
        }
        if (c.danger || c.cadeau) && c.z <= 0.0 {
            let dessus = (c.x - v.x).abs() <= v.demi + 0.7 * c.lx
                && (c.y - v.y).abs() <= v.demi + 0.7 * c.ly;
            if c.cadeau {
                if dessus {
                    e.points += c.points;
                    cibles[indice].mort = 0.0;
                    action.indice = indice as i32;
                    action.cible = -1;
                    return SORTE_PRISE;
                } else if c.z < -260.0 {
                    cibles[indice].genre = 0;
                }
            } else if dessus {
                let mut but: Option<usize> = None;
                let mut pres = 1_000_000_000.0f32;
                for (j, k) in cibles.iter().enumerate() {
                    if vive(k) && k.compte {
                        let distance = (k.x - c.x).hypot(k.y - c.y);
                        if distance < pres {
                            pres = distance;
                            but = Some(j);
                        }
                    }
                }
                e.suite += 1;
                let c = &mut cibles[indice];
                c.danger = false;
                c.renvoyee = true;
                c.z = 1.0;
                c.vz = 1050.0;
                c.age = 0.0;
                let (vx, vy) = if let Some(j) = but {
                    let k = &cibles[j];
                    let u = k.z / 1050.0;
                    ((k.x - cibles[indice].x) / u, (k.y - cibles[indice].y) / u)
                } else {
                    (0.0, 0.0)
                };
                cibles[indice].vx = vx;
                cibles[indice].vy = vy;
                action.indice = indice as i32;
                action.cible = -1;
                return SORTE_PARE;
            } else {
                e.suite = 0;
                e.blessures += 1;
                cibles[indice].mort = 0.0;
                action.indice = indice as i32;
                action.cible = -1;
                return SORTE_BLESSE;
            }
        } else if c.renvoyee {
            // Le rappel de la fiche doit voir le projectile encore vivant.
            // L'hôte lui applique le coup, puis reprend à l'indice suivant.
            for (j, k) in cibles.iter().enumerate() {
                if j != indice
                    && vive(k)
                    && !k.danger
                    && !k.renvoyee
                    && !k.cadeau
                    && (k.compte || (k.solide && !k.decor && !k.dure))
                    && (k.x - c.x).abs() < k.lx + c.lx
                    && (k.y - c.y).abs() < k.ly + c.ly
                    && (k.z - c.z).abs() < k.lz + c.lz + 20.0
                {
                    action.indice = indice as i32;
                    action.cible = j as i32;
                    return -2;
                }
            }
            if c.z > 1100.0 {
                cibles[indice].genre = 0;
            }
        }
    }
    -1
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_rencontre_transition(
    e: &mut Etat,
    cibles: &mut [Cible; NB_CIBLES],
    but: i32,
    limite_blessures: i32,
    dt: f32,
) -> i32 {
    let gagne = e.phase == JOUE
        && if but > 0 {
            e.points >= but
        } else {
            !cibles.iter().any(|c| c.compte && vive(c))
        };
    transition(e, cibles, gagne, limite_blessures, dt)
}

pub(super) fn transition(
    e: &mut Etat,
    cibles: &mut [Cible; NB_CIBLES],
    gagne: bool,
    limite_blessures: i32,
    dt: f32,
) -> i32 {
    if e.phase == PHASE_ARRIVE && e.depuis >= K_ARRIVEE {
        e.phase = JOUE;
        e.depuis = 0.0;
        return -1;
    } else if e.phase == JOUE {
        e.reste -= dt;
        if gagne {
            return trip_rencontre_finir(e, cibles, true);
        }
        if e.blessures >= limite_blessures + e.aide || e.reste <= 0.0 {
            return trip_rencontre_finir(e, cibles, false);
        }
        return -1;
    } else if (e.phase == PHASE_GAGNE && e.depuis >= K_GAGNE)
        || (e.phase == PHASE_PERDU && e.depuis >= K_PERDU)
    {
        e.phase = PHASE_FINI;
        return SORTE_FINI;
    }
    -1
}

#[repr(i32)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Service {
    Libre,
    DernierTir,
    Retenu,
}

/// Même décision à la lecture des commandes et après le pas de physique.
/// Le résultat peut tomber en plein tir. Une fois la bille revenue, même
/// un clic répété ne doit plus réarmer le délai de départ du rival.
#[unsafe(no_mangle)]
pub extern "C" fn trip_arene_service(phase: i32, choix: f32, a_la_vitre: bool) -> Service {
    if choix >= 0.0 || phase == PHASE_ARRIVE {
        Service::Retenu
    } else if matches!(phase, PHASE_GAGNE | PHASE_PERDU) {
        if a_la_vitre {
            Service::Retenu
        } else {
            Service::DernierTir
        }
    } else {
        Service::Libre
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_rencontre_venue(e: &Etat) -> f32 {
    if e.phase == PHASE_ARRIVE {
        return lisse(e.depuis / K_ARRIVEE);
    }
    if e.phase == PHASE_PERDU {
        return 1.0 - lisse(e.depuis / K_PERDU);
    }
    if e.phase != PHASE_RIEN && e.phase != PHASE_FINI {
        1.0
    } else {
        0.0
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_rencontre_aider(e: &mut Etat, aide: i32) {
    let aide = aide.clamp(0, 3);
    e.aide = aide;
    e.reste += 6.0 * aide as f32;
}

#[cfg(test)]
mod tests {
    use super::*;

    fn etat(phase: i32) -> Etat {
        Etat {
            phase,
            ..Etat::default()
        }
    }

    #[test]
    fn dernier_tir_puis_service_verrouille_jusqua_la_sortie() {
        for phase in [PHASE_GAGNE, PHASE_PERDU] {
            assert_eq!(trip_arene_service(phase, -1., false), Service::DernierTir);
            assert_eq!(trip_arene_service(phase, -1., true), Service::Retenu);
        }
        for contact in [false, true] {
            for phase in [PHASE_RIEN, JOUE, PHASE_FINI] {
                assert_eq!(trip_arene_service(phase, -1., contact), Service::Libre);
                assert_eq!(trip_arene_service(phase, 0., contact), Service::Retenu);
            }
            assert_eq!(
                trip_arene_service(PHASE_ARRIVE, -1., contact),
                Service::Retenu
            );
        }
    }

    fn cible(x: f32, y: f32, z: f32) -> Cible {
        Cible {
            genre: 1,
            x,
            y,
            z,
            ..Cible::default()
        }
    }

    fn vitre() -> Vitre {
        Vitre {
            x: 0.0,
            y: 0.0,
            demi: 10.0,
        }
    }

    #[test]
    fn frapper_dure_ne_compte_pas() {
        let mut e = etat(JOUE);
        e.points = 5;
        e.suite = 3;
        let mut c = cible(0.0, 0.0, 100.0);
        c.dure = true;
        c.vies = 2;
        c.points = 15;
        c.choc = 4.0;
        assert_eq!(trip_rencontre_frapper(&mut e, &mut c, 1), 2);
        assert_eq!(e.points, 20);
        assert_eq!(e.suite, 3);
        assert_eq!(c.vies, 2);
        assert_eq!(c.mort, -1.0);
        assert_eq!(c.choc, 0.0);
    }

    #[test]
    fn frapper_touche_casse_et_prise() {
        let mut e = etat(JOUE);
        let mut c = cible(0.0, 0.0, 100.0);
        c.vies = 3;
        assert_eq!(trip_rencontre_frapper(&mut e, &mut c, 1), 1);
        assert_eq!(c.vies, 2);
        assert_eq!(e.suite, 1);
        c.vies = 1;
        assert_eq!(trip_rencontre_frapper(&mut e, &mut c, 1), 3);
        assert_eq!(c.vies, 0);
        assert_eq!(c.mort, 0.0);
        let mut p = cible(0.0, 0.0, 100.0);
        p.solide = false;
        assert_eq!(trip_rencontre_frapper(&mut e, &mut p, 1), 4);
        assert_eq!(p.mort, 0.0);
    }

    #[test]
    fn frapper_surforce_plafonne_a_zero() {
        let mut e = etat(JOUE);
        let mut c = cible(0.0, 0.0, 100.0);
        c.vies = 2;
        assert_eq!(trip_rencontre_frapper(&mut e, &mut c, 5), 3);
        assert_eq!(c.vies, 0);
        assert_eq!(c.mort, 0.0);
    }

    #[test]
    fn aider_borne_et_ajoute_avec_l_aide_bornee() {
        let mut e = etat(JOUE);
        e.reste = 10.0;
        trip_rencontre_aider(&mut e, 5);
        assert_eq!(e.aide, 3);
        assert_eq!(e.reste, 28.0);
        trip_rencontre_aider(&mut e, -1);
        assert_eq!(e.aide, 0);
        assert_eq!(e.reste, 28.0);
        trip_rencontre_aider(&mut e, 2);
        assert_eq!(e.aide, 2);
        assert_eq!(e.reste, 40.0);
    }

    #[test]
    fn venue_arrivee_perdu_et_actif() {
        let mut e = etat(1);
        e.depuis = 0.0;
        assert_eq!(trip_rencontre_venue(&e), 0.0);
        e.depuis = 0.85;
        assert!((trip_rencontre_venue(&e) - 0.5).abs() < 1e-6);
        e.depuis = 3.4;
        assert_eq!(trip_rencontre_venue(&e), 1.0);
        let mut e = etat(4);
        e.depuis = 0.0;
        assert_eq!(trip_rencontre_venue(&e), 1.0);
        e.depuis = 0.8;
        assert!((trip_rencontre_venue(&e) - 0.5).abs() < 1e-6);
        e.depuis = 1.6;
        assert_eq!(trip_rencontre_venue(&e), 0.0);
        assert_eq!(trip_rencontre_venue(&etat(2)), 1.0);
        assert_eq!(trip_rencontre_venue(&etat(3)), 1.0);
        assert_eq!(trip_rencontre_venue(&etat(0)), 0.0);
        assert_eq!(trip_rencontre_venue(&etat(5)), 0.0);
    }

    #[test]
    fn finir_gagne_tue_sauf_cadeaux() {
        let mut e = etat(JOUE);
        e.depuis = 1.2;
        let mut cibles = [Cible::default(); NB_CIBLES];
        cibles[0] = cible(0.0, 0.0, 100.0);
        let mut cadeau = cible(0.0, 0.0, 100.0);
        cadeau.cadeau = true;
        cibles[1] = cadeau;
        let mut morte = cible(0.0, 0.0, 100.0);
        morte.mort = 0.5;
        cibles[2] = morte;
        assert_eq!(trip_rencontre_finir(&mut e, &mut cibles, true), 8);
        assert_eq!(e.phase, 3);
        assert_eq!(e.depuis, 0.0);
        assert_eq!(cibles[0].mort, 0.0);
        assert_eq!(cibles[1].mort, -1.0);
        assert_eq!(cibles[2].mort, 0.5);
    }

    #[test]
    fn finir_perdu_ne_tue_que_danger_et_renvoyee() {
        let mut e = etat(JOUE);
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut danger = cible(0.0, 0.0, 100.0);
        danger.danger = true;
        cibles[0] = danger;
        let mut renvoyee = cible(0.0, 0.0, 100.0);
        renvoyee.renvoyee = true;
        cibles[1] = renvoyee;
        let mut compte = cible(0.0, 0.0, 100.0);
        compte.compte = true;
        cibles[2] = compte;
        let mut cadeau = cible(0.0, 0.0, 100.0);
        cadeau.cadeau = true;
        cadeau.danger = true;
        cibles[3] = cadeau;
        assert_eq!(trip_rencontre_finir(&mut e, &mut cibles, false), 9);
        assert_eq!(e.phase, 4);
        assert_eq!(cibles[0].mort, 0.0);
        assert_eq!(cibles[1].mort, 0.0);
        assert_eq!(cibles[2].mort, -1.0);
        assert_eq!(cibles[3].mort, -1.0);
    }

    #[test]
    fn finir_hors_joue_ne_fait_rien() {
        let mut e = etat(1);
        e.depuis = 1.2;
        let mut cibles = [Cible::default(); NB_CIBLES];
        cibles[0] = cible(0.0, 0.0, 100.0);
        assert_eq!(trip_rencontre_finir(&mut e, &mut cibles, true), -1);
        assert_eq!(e.phase, 1);
        assert_eq!(e.depuis, 1.2);
        assert_eq!(cibles[0].mort, -1.0);
    }

    #[test]
    fn transition_arrivee_limite_incluse() {
        let mut e = etat(1);
        e.depuis = 1.69;
        let mut cibles = [Cible::default(); NB_CIBLES];
        assert_eq!(
            trip_rencontre_transition(&mut e, &mut cibles, 0, 1, 0.1),
            -1
        );
        assert_eq!(e.phase, 1);
        e.depuis = 1.7;
        assert_eq!(
            trip_rencontre_transition(&mut e, &mut cibles, 0, 1, 0.1),
            -1
        );
        assert_eq!(e.phase, 2);
        assert_eq!(e.depuis, 0.0);
    }

    #[test]
    fn transition_victoire_prime_sur_echec_simultane() {
        let mut e = etat(JOUE);
        e.points = 100;
        e.blessures = 9;
        e.reste = 5.0;
        let mut cibles = [Cible::default(); NB_CIBLES];
        assert_eq!(
            trip_rencontre_transition(&mut e, &mut cibles, 100, 1, 0.1),
            8
        );
        assert_eq!(e.phase, 3);
        assert!((e.reste - 4.9).abs() < 1e-6);
        let mut e = etat(JOUE);
        e.blessures = 5;
        e.reste = 10.0;
        assert_eq!(trip_rencontre_transition(&mut e, &mut cibles, 0, 1, 0.1), 8);
    }

    #[test]
    fn transition_echec_blessures_et_reste_inclusifs() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut compte = cible(0.0, 0.0, 100.0);
        compte.compte = true;
        cibles[0] = compte;
        let mut e = etat(JOUE);
        e.blessures = 2;
        e.aide = 1;
        e.reste = 10.0;
        assert_eq!(trip_rencontre_transition(&mut e, &mut cibles, 0, 1, 0.1), 9);
        assert_eq!(e.phase, 4);
        let mut e = etat(JOUE);
        e.reste = 0.1;
        assert_eq!(
            trip_rencontre_transition(&mut e, &mut cibles, 0, 10, 0.1),
            9
        );
        assert_eq!(e.reste, 0.0);
        let mut e = etat(JOUE);
        e.reste = 10.0;
        assert_eq!(
            trip_rencontre_transition(&mut e, &mut cibles, 0, 10, 0.1),
            -1
        );
        assert!((e.reste - 9.9).abs() < 1e-6);
    }

    #[test]
    fn transition_fin_limites_incluses() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut e = etat(3);
        e.depuis = 1.99;
        assert_eq!(
            trip_rencontre_transition(&mut e, &mut cibles, 0, 1, 0.1),
            -1
        );
        e.depuis = 2.0;
        assert_eq!(
            trip_rencontre_transition(&mut e, &mut cibles, 0, 1, 0.1),
            10
        );
        assert_eq!(e.phase, 5);
        let mut e = etat(4);
        e.depuis = 1.6;
        assert_eq!(
            trip_rencontre_transition(&mut e, &mut cibles, 0, 1, 0.1),
            10
        );
        assert_eq!(e.phase, 5);
    }

    #[test]
    fn projectile_cadeau_dessus_inclusif() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut c = cible(10.0, 0.0, 0.0);
        c.cadeau = true;
        c.lx = 0.0;
        c.ly = 0.0;
        c.points = 7;
        cibles[0] = c;
        let mut e = etat(JOUE);
        e.points = 3;
        let mut action = Action::default();
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            4
        );
        assert_eq!(e.points, 10);
        assert_eq!(cibles[0].mort, 0.0);
        assert_eq!(action.indice, 0);
        assert_eq!(action.cible, -1);
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut c = cible(46.0, 0.0, 0.0);
        c.cadeau = true;
        cibles[0] = c;
        let mut e = etat(JOUE);
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            -1
        );
        assert_eq!(cibles[0].mort, -1.0);
    }

    #[test]
    fn projectile_cadeau_limite_moins_260_stricte() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut c = cible(1000.0, 0.0, -260.0);
        c.cadeau = true;
        cibles[0] = c;
        let mut e = etat(JOUE);
        let mut action = Action::default();
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            -1
        );
        assert_eq!(cibles[0].genre, 1);
        cibles[0].z = -261.0;
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            -1
        );
        assert_eq!(cibles[0].genre, 0);
    }

    #[test]
    fn projectile_cadeau_prime_sur_danger() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut c = cible(0.0, 0.0, 0.0);
        c.cadeau = true;
        c.danger = true;
        cibles[0] = c;
        let mut e = etat(JOUE);
        let mut action = Action::default();
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            4
        );
        assert!(cibles[0].danger);
        assert!(!cibles[0].renvoyee);
    }

    #[test]
    fn projectile_pare_vers_le_plus_proche() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut danger = cible(0.0, 0.0, 0.0);
        danger.danger = true;
        danger.age = 5.0;
        cibles[0] = danger;
        let mut proche = cible(3.0, 4.0, 200.0);
        proche.compte = true;
        cibles[1] = proche;
        let mut loin = cible(10.0, 0.0, 200.0);
        loin.compte = true;
        cibles[2] = loin;
        let mut e = etat(JOUE);
        let mut action = Action::default();
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            5
        );
        assert_eq!(e.suite, 1);
        assert!(!cibles[0].danger);
        assert!(cibles[0].renvoyee);
        assert_eq!(cibles[0].z, 1.0);
        assert_eq!(cibles[0].vz, 1050.0);
        assert_eq!(cibles[0].age, 0.0);
        assert!((cibles[0].vx - 15.75).abs() < 1e-4);
        assert!((cibles[0].vy - 21.0).abs() < 1e-4);
        assert_eq!(action.indice, 0);
        assert_eq!(action.cible, -1);
    }

    #[test]
    fn projectile_pare_ex_aequo_premier_et_sans_but() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut danger = cible(0.0, 0.0, 0.0);
        danger.danger = true;
        cibles[0] = danger;
        let mut un = cible(3.0, 4.0, 200.0);
        un.compte = true;
        cibles[1] = un;
        let mut deux = cible(-3.0, 4.0, 200.0);
        deux.compte = true;
        cibles[2] = deux;
        let mut e = etat(JOUE);
        let mut action = Action::default();
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            5
        );
        assert!((cibles[0].vx - 15.75).abs() < 1e-4);
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut danger = cible(0.0, 0.0, 0.0);
        danger.danger = true;
        cibles[0] = danger;
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            5
        );
        assert_eq!(cibles[0].vx, 0.0);
        assert_eq!(cibles[0].vy, 0.0);
    }

    #[test]
    fn projectile_blesse_et_z_positif_ignore() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut danger = cible(100.0, 0.0, 0.0);
        danger.danger = true;
        cibles[0] = danger;
        let mut e = etat(JOUE);
        e.suite = 4;
        let mut action = Action::default();
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            6
        );
        assert_eq!(e.suite, 0);
        assert_eq!(e.blessures, 1);
        assert_eq!(cibles[0].mort, 0.0);
        assert_eq!(action.indice, 0);
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut danger = cible(0.0, 0.0, 0.1);
        danger.danger = true;
        cibles[0] = danger;
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            -1
        );
        assert_eq!(cibles[0].mort, -1.0);
    }

    #[test]
    fn projectile_renvoyee_renvoi_sans_modifier() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut renvoyee = cible(0.0, 0.0, 100.0);
        renvoyee.renvoyee = true;
        cibles[0] = renvoyee;
        let mut k = cible(10.0, 0.0, 100.0);
        k.vies = 2;
        cibles[1] = k;
        let mut e = etat(JOUE);
        let mut action = Action::default();
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            -2
        );
        assert_eq!(action.indice, 0);
        assert_eq!(action.cible, 1);
        assert_eq!(cibles[0].mort, -1.0);
        assert_eq!(cibles[1].vies, 2);
        assert!(!cibles[1].dure);
    }

    #[test]
    fn projectile_renvoyee_bornes_strictes() {
        let mut e = etat(JOUE);
        let mut action = Action::default();
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut renvoyee = cible(0.0, 0.0, 100.0);
        renvoyee.renvoyee = true;
        cibles[0] = renvoyee;
        cibles[1] = cible(100.0, 0.0, 100.0);
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            -1
        );
        cibles[1] = cible(0.0, 0.0, 220.0);
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            -1
        );
    }

    #[test]
    fn projectile_renvoyee_dure_exclue_sauf_compte() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut renvoyee = cible(0.0, 0.0, 100.0);
        renvoyee.renvoyee = true;
        cibles[0] = renvoyee;
        let mut k = cible(10.0, 0.0, 100.0);
        k.dure = true;
        cibles[1] = k;
        let mut e = etat(JOUE);
        let mut action = Action::default();
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            -1
        );
        cibles[1].compte = true;
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            -2
        );
        assert_eq!(action.cible, 1);
    }

    #[test]
    fn projectile_renvoyee_loin_limite_stricte() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut renvoyee = cible(0.0, 0.0, 1100.0);
        renvoyee.renvoyee = true;
        cibles[0] = renvoyee;
        let mut e = etat(JOUE);
        let mut action = Action::default();
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            -1
        );
        assert_eq!(cibles[0].genre, 1);
        cibles[0].z = 1100.1;
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            -1
        );
        assert_eq!(cibles[0].genre, 0);
    }

    #[test]
    fn projectile_silencieux_avant_evenement() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut cadeau = cible(1000.0, 0.0, -300.0);
        cadeau.cadeau = true;
        cibles[0] = cadeau;
        let mut danger = cible(100.0, 0.0, 0.0);
        danger.danger = true;
        cibles[1] = danger;
        let mut e = etat(JOUE);
        let mut action = Action::default();
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            6
        );
        assert_eq!(action.indice, 1);
        assert_eq!(cibles[0].genre, 0);
        assert_eq!(cibles[1].mort, 0.0);
    }

    #[test]
    fn projectile_debut_ignore_les_precedents() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        for cible_libre in &mut cibles[..2] {
            let mut danger = cible(100.0, 0.0, 0.0);
            danger.danger = true;
            *cible_libre = danger;
        }
        let mut e = etat(JOUE);
        let mut action = Action::default();
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 1, &mut action),
            6
        );
        assert_eq!(action.indice, 1);
        assert_eq!(cibles[0].mort, -1.0);
        assert_eq!(cibles[1].mort, 0.0);
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 56, &mut action),
            -1
        );
    }

    #[test]
    fn projectile_renvoi_ne_traite_pas_les_suivants() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut renvoyee = cible(0.0, 0.0, 100.0);
        renvoyee.renvoyee = true;
        cibles[0] = renvoyee;
        cibles[1] = cible(10.0, 0.0, 100.0);
        let mut cadeau = cible(1000.0, 0.0, -300.0);
        cadeau.cadeau = true;
        cibles[2] = cadeau;
        let mut e = etat(JOUE);
        let mut action = Action::default();
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            -2
        );
        assert_eq!(cibles[2].genre, 1);
        cibles[0].mort = 0.0;
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 1, &mut action),
            -1
        );
        assert_eq!(cibles[2].genre, 0);
    }

    #[test]
    fn projectile_cadeau_avant_danger_et_morte_ignoree() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut cadeau = cible(0.0, 0.0, 0.0);
        cadeau.cadeau = true;
        cibles[0] = cadeau;
        let mut danger = cible(100.0, 0.0, 0.0);
        danger.danger = true;
        cibles[1] = danger;
        let mut e = etat(JOUE);
        let mut action = Action::default();
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            4
        );
        assert_eq!(cibles[1].mort, -1.0);
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut morte = cible(100.0, 0.0, 0.0);
        morte.danger = true;
        morte.mort = 0.0;
        cibles[0] = morte;
        assert_eq!(
            trip_rencontre_projectile(&mut e, &mut cibles, &vitre(), 0, &mut action),
            -1
        );
    }
}
