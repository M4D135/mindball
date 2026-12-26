//! Allure du couloir, vitesse de la boule et commandes avant chaque pas.
use super::{DUB, ENFER, ENVOL, Etat, FIN_DE_NUIT, MONTEE, PENOMBRE, PRISME, RETOUR_AU_COULOIR};

const K_AVANCE: f32 = 380.0;
const K_AVANCE_VITE: f32 = 950.0;
const K_RUEE: f32 = 2400.0;
const K_REPREND: f32 = 2200.0;
const K_POUSSE: f32 = 6000.0;
const K_VOL_PRISME: f32 = 2400.0;
const K_VOL_PRISME_VU: f32 = 700.0;
const K_VOL_PRISME_CONFORT: f32 = 1000.0;
const K_VOL_DUB: f32 = 420.0;
const K_VOL_ENFER: f32 = 900.0;
const K_ETIRE_MIN: f32 = 0.30;
pub(super) const K_ETIRE_TENUE: f32 = 0.75;
pub(super) const K_ETIRE_REPRISE: f32 = 1.15;

// Lissage cubique borné.
fn lisse(x: f32) -> f32 {
    let x = x.clamp(0.0, 1.0);
    x * x * (3.0 - 2.0 * x)
}

// Étirement du temps après une prise.
fn etirer(age: f32) -> f32 {
    if !(0.0..K_ETIRE_TENUE + K_ETIRE_REPRISE).contains(&age) {
        return 1.0;
    }
    let u = (if age <= K_ETIRE_TENUE {
        1.0 - age / 0.12
    } else {
        (age - K_ETIRE_TENUE) / K_ETIRE_REPRISE
    })
    .clamp(0.0, 1.0);
    K_ETIRE_MIN + (1.0 - K_ETIRE_MIN) * u * u * (3.0 - 2.0 * u)
}

// Au décollage et au retour, limiter la vitesse tant que les cristaux sont visibles.
fn vol_prisme(e: &Etat, confort: bool) -> f32 {
    if confort {
        return K_VOL_PRISME_CONFORT;
    }
    if e.phase != ENVOL {
        return K_VOL_PRISME_VU;
    }
    K_VOL_PRISME_VU
        + (K_VOL_PRISME - K_VOL_PRISME_VU)
            * lisse((e.envol - 0.10) / 0.15)
            * (1.0 - lisse((e.envol - 0.50) / 0.14))
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_facteur_boule(e: &Etat) -> f32 {
    if e.phase == PENOMBRE {
        return 0.85;
    }
    if e.phase != MONTEE {
        return 1.0;
    }
    let n = e.niveau.clamp(0.0, 4.0);
    if e.genre == ENFER {
        return 0.92;
    }
    if e.genre == DUB {
        1.0 - 0.095 * n
    } else {
        1.0 + 0.02 * n
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_vitres(e: &Etat) -> i32 {
    if e.genre != PRISME || e.phase != MONTEE {
        return 1;
    }
    if e.niveau >= 3.0 { 4 } else { 2 }
}

#[repr(C)]
pub struct Conduite {
    pub prise: f32,
    pub vitesse_boule: f32,
    pub portage: f32,
    pub minimum: f32,
    pub suivi: f32,
    pub vitesse: f32,
    pub depart: f32,
    pub ruee: bool,
    pub occupe: bool,
    pub confort: bool,
    pub collee: bool,
    pub lancee: bool,
    pub avance: bool,
    pub pousse: bool,
    pub lancer: bool,
    pub allure: f32,
    pub rythme: f32,
    pub croisiere: f32,
    pub acceleration: f32,
    pub vitres: i32,
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_conduire(e: &Etat, c: &mut Conduite) {
    c.allure = c.depart;
    c.rythme = trip_facteur_boule(e);
    // Prise récente : temps étiré, sans descendre sous le portage.
    if c.prise >= 0.0 {
        let v = c.vitesse_boule;
        let lent = c.rythme * etirer(c.prise);
        c.rythme = if v > 1.0 {
            let plancher = (c.portage + c.minimum) / v;
            c.rythme.min(lent.max(plancher))
        } else {
            lent
        };
    }
    c.vitres = trip_vitres(e);
    let vite = c.avance || c.pousse;
    c.pousse = false; // Hors de son corps, le joueur n’a pas de vaisseau.
    if e.sortie < 1.0 || e.phase == FIN_DE_NUIT {
        // Ouverture et fin : la boule et le couloir attendent.
        c.avance = false;
        c.lancer = false;
        c.croisiere = 0.0;
        c.acceleration = K_REPREND;
        return;
    }
    if !c.lancee && !c.collee {
        c.lancee = true;
    }
    if e.phase == ENVOL || e.phase == RETOUR_AU_COULOIR {
        // Sommet emporté, puis pose en douceur au retour.
        let v = if e.genre == DUB {
            K_VOL_DUB
        } else if e.genre == ENFER {
            K_VOL_ENFER
        } else {
            vol_prisme(e, c.confort)
        };
        let r = if e.phase == RETOUR_AU_COULOIR {
            (1.0 - e.retour).clamp(0.0, 1.0)
        } else {
            1.0
        };
        c.croisiere = v * r * r;
        c.acceleration = K_REPREND;
        c.avance = false;
    } else {
        let mut allure = if !c.lancee {
            0.0
        } else if c.ruee {
            K_RUEE
        } else if vite {
            K_AVANCE_VITE
        } else {
            K_AVANCE
        };
        // Tir placé : le couloir défile plus vite.
        if c.lancee && !c.ruee && !vite && !c.occupe {
            let u = c.suivi;
            allure += (K_AVANCE_VITE - allure) * u * u * (3.0 - 2.0 * u);
        }
        if e.genre == DUB {
            allure *= 0.5 * (1.0 + trip_facteur_boule(e));
        }
        c.croisiere = allure;
        c.acceleration = if c.ruee && c.vitesse < allure {
            K_POUSSE
        } else {
            K_REPREND
        };
        c.avance = c.collee && vite;
    }
}

#[cfg(test)]
mod tests {
    use super::{
        Conduite, DUB, ENFER, ENVOL, Etat, FIN_DE_NUIT, MONTEE, PENOMBRE, PRISME,
        RETOUR_AU_COULOIR, trip_conduire, trip_facteur_boule, trip_vitres,
    };
    fn etat() -> Etat {
        Etat::default()
    }
    #[test]
    fn disposition() {
        assert_eq!(size_of::<Conduite>(), 56);
        assert_eq!(std::mem::offset_of!(Conduite, lancee), 32);
        assert_eq!(std::mem::offset_of!(Conduite, vitres), 52);
    }
    fn conduite() -> Conduite {
        Conduite {
            prise: -1.0,
            vitesse_boule: 0.0,
            portage: 0.0,
            minimum: 0.0,
            suivi: 0.0,
            vitesse: 0.0,
            depart: 380.0,
            ruee: false,
            occupe: false,
            confort: false,
            collee: false,
            lancee: false,
            avance: false,
            pousse: false,
            lancer: false,
            allure: 0.0,
            rythme: 0.0,
            croisiere: 0.0,
            acceleration: 0.0,
            vitres: 0,
        }
    }
    fn proche(x: f32, attendu: f32) {
        assert!((x - attendu).abs() < 1e-3, "{x} != {attendu}");
    }

    #[test]
    fn vitres_seuils() {
        let mut e = etat();
        e.genre = PRISME;
        e.phase = MONTEE;
        e.niveau = 2.99;
        assert_eq!(trip_vitres(&e), 2);
        e.niveau = 3.0;
        assert_eq!(trip_vitres(&e), 4);
        e.genre = DUB;
        assert_eq!(trip_vitres(&e), 1);
        e.genre = PRISME;
        e.phase = ENVOL;
        assert_eq!(trip_vitres(&e), 1);
    }

    #[test]
    fn facteur_boule_seuils() {
        let mut e = etat();
        e.phase = PENOMBRE;
        proche(trip_facteur_boule(&e), 0.85);
        e.phase = MONTEE;
        e.genre = DUB;
        e.niveau = 1.0;
        proche(trip_facteur_boule(&e), 0.905);
        e.niveau = 4.0;
        proche(trip_facteur_boule(&e), 0.62);
        e.genre = ENFER;
        proche(trip_facteur_boule(&e), 0.92);
        e.genre = PRISME;
        e.niveau = 2.0;
        proche(trip_facteur_boule(&e), 1.04);
        e.phase = ENVOL;
        proche(trip_facteur_boule(&e), 1.0);
    }

    #[test]
    fn suivi_interpole() {
        let mut e = etat();
        e.genre = PRISME;
        e.phase = MONTEE;
        let mut c = conduite();
        c.lancee = true;
        c.suivi = 0.5;
        trip_conduire(&e, &mut c);
        proche(c.croisiere, 665.0);
        c = conduite();
        c.lancee = true;
        c.suivi = 1.0;
        trip_conduire(&e, &mut c);
        proche(c.croisiere, 950.0);
        c = conduite();
        c.lancee = true;
        c.suivi = 1.0;
        c.occupe = true;
        trip_conduire(&e, &mut c);
        proche(c.croisiere, 380.0);
        c = conduite();
        c.lancee = true;
        c.suivi = 0.0;
        trip_conduire(&e, &mut c);
        proche(c.croisiere, 380.0);
    }

    #[test]
    fn envol_et_retour() {
        let mut e = etat();
        e.genre = DUB;
        e.phase = ENVOL;
        let mut c = conduite();
        c.lancee = true;
        c.avance = true;
        c.pousse = true;
        trip_conduire(&e, &mut c);
        proche(c.croisiere, 420.0);
        assert_eq!(c.acceleration, 2200.0);
        assert!(!c.avance && !c.pousse);
        e.genre = ENFER;
        c = conduite();
        trip_conduire(&e, &mut c);
        proche(c.croisiere, 900.0);
        e.genre = PRISME;
        e.envol = 0.40;
        c = conduite();
        trip_conduire(&e, &mut c);
        proche(c.croisiere, 2400.0);
        c = conduite();
        c.confort = true;
        trip_conduire(&e, &mut c);
        proche(c.croisiere, 1000.0);
        e.phase = RETOUR_AU_COULOIR;
        e.retour = 0.5;
        c = conduite();
        trip_conduire(&e, &mut c);
        proche(c.croisiere, 175.0);
    }

    #[test]
    fn hors_jeu_sortie_et_fin() {
        let mut e = etat();
        e.sortie = 0.5;
        let mut c = conduite();
        c.depart = 123.0;
        c.lancer = true;
        c.avance = true;
        c.pousse = true;
        trip_conduire(&e, &mut c);
        proche(c.allure, 123.0);
        proche(c.croisiere, 0.0);
        assert_eq!(c.acceleration, 2200.0);
        assert!(!c.avance && !c.lancer && !c.pousse && !c.lancee);
        proche(c.rythme, 1.0);
        assert_eq!(c.vitres, 1);
        e.sortie = 1.0;
        e.phase = FIN_DE_NUIT;
        c = conduite();
        c.lancer = true;
        trip_conduire(&e, &mut c);
        assert_eq!(c.croisiere, 0.0);
        assert!(!c.lancer);
    }

    #[test]
    fn depart_lancee_ruee_collee() {
        let mut e = etat();
        e.genre = PRISME;
        e.phase = MONTEE;
        let mut c = conduite();
        trip_conduire(&e, &mut c);
        assert!(c.lancee);
        proche(c.croisiere, 380.0);
        c = conduite();
        c.collee = true;
        trip_conduire(&e, &mut c);
        assert!(!c.lancee);
        proche(c.croisiere, 0.0);
        c = conduite();
        c.lancee = true;
        c.ruee = true;
        c.vitesse = 100.0;
        trip_conduire(&e, &mut c);
        proche(c.croisiere, 2400.0);
        assert_eq!(c.acceleration, 6000.0);
        c.vitesse = 2400.0;
        trip_conduire(&e, &mut c);
        assert_eq!(c.acceleration, 2200.0);
        c = conduite();
        c.lancee = true;
        c.avance = true;
        c.collee = true;
        trip_conduire(&e, &mut c);
        assert!(c.avance);
        proche(c.croisiere, 950.0);
        c.collee = false;
        trip_conduire(&e, &mut c);
        assert!(!c.avance);
        e.genre = DUB;
        e.niveau = 4.0;
        c = conduite();
        c.lancee = true;
        trip_conduire(&e, &mut c);
        proche(c.croisiere, 307.8);
    }

    #[test]
    fn prise_ralenti() {
        let mut e = etat();
        e.genre = PRISME;
        e.phase = MONTEE;
        e.niveau = 0.0;
        let mut c = conduite();
        c.prise = 0.12;
        c.vitesse_boule = 10.0;
        trip_conduire(&e, &mut c);
        proche(c.rythme, 0.30);
        c = conduite();
        c.prise = 0.12;
        c.vitesse_boule = 10.0;
        c.portage = 100.0;
        trip_conduire(&e, &mut c);
        proche(c.rythme, 1.0);
        c = conduite();
        c.prise = 0.12;
        c.vitesse_boule = 0.5;
        c.portage = 100.0;
        trip_conduire(&e, &mut c);
        proche(c.rythme, 0.30);
        c = conduite();
        c.prise = -1.0;
        c.vitesse_boule = 0.5;
        trip_conduire(&e, &mut c);
        proche(c.rythme, 1.0);
    }
}
