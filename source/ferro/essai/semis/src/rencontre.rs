//! Physique des rencontres et déroulement du pas de simulation.
//! Les positions sont en centimètres, avec Y orienté vers le bas.
//! La fiche du gardien applique les effets entre chaque prise.

pub mod arene;
pub mod programme;
pub mod recompenses;
pub mod sorties;

pub(crate) const NB_CIBLES: usize = 56;
const K_COTE_X: f32 = 520.0;
const K_COTE_Y: f32 = 340.0;
const K_GUIDE: f32 = 300.0;
const K_PORTEE_GUIDE: f32 = 95.0;

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Boule {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub vx: f32,
    pub vy: f32,
    pub vz: f32,
    pub la: bool,
    pub feu: bool,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Cible {
    pub genre: i32,
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub vx: f32,
    pub vy: f32,
    pub vz: f32,
    pub lx: f32,
    pub ly: f32,
    pub lz: f32,
    pub ronde: bool,
    pub solide: bool,
    pub dure: bool,
    pub compte: bool,
    pub danger: bool,
    pub renvoyee: bool,
    pub decor: bool,
    pub cadeau: bool,
    pub cachee: bool,
    pub vies: i32,
    pub toutes: i32,
    pub points: i32,
    pub pousse: f32,
    pub age: f32,
    pub choc: f32,
    pub mort: f32,
    pub finit: f32,
    pub tour: f32,
    pub marge: f32,
    pub a: f32,
    pub b: f32,
    pub c: f32,
    pub d: f32,
    pub reste: i32,
    pub compteur: f32,
}

impl Default for Cible {
    fn default() -> Self {
        Self {
            genre: 0,
            x: 0.0,
            y: 0.0,
            z: 0.0,
            vx: 0.0,
            vy: 0.0,
            vz: 0.0,
            lx: 50.0,
            ly: 50.0,
            lz: 50.0,
            ronde: false,
            solide: true,
            dure: false,
            compte: false,
            danger: false,
            renvoyee: false,
            decor: false,
            cadeau: false,
            cachee: false,
            vies: 1,
            toutes: 1,
            points: 10,
            pousse: 0.0,
            age: 0.0,
            choc: 9.0,
            mort: -1.0,
            finit: 0.7,
            tour: 0.0,
            marge: 14.0,
            a: 0.0,
            b: 0.0,
            c: 0.0,
            d: 0.0,
            reste: 0,
            compteur: 0.0,
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Contact {
    pub indice: i32,
    pub t: f32,
    pub n: [f32; 3],
}

impl Default for Contact {
    fn default() -> Self {
        Self {
            indice: -1,
            t: 2.0,
            n: [0.0, 0.0, 0.0],
        }
    }
}

const _: () = {
    use std::mem::offset_of;
    assert!(size_of::<Cible>() == 116 && align_of::<Cible>() == 4);
    assert!(offset_of!(Cible, ronde) == 40 && offset_of!(Cible, vies) == 52);
    assert!(offset_of!(Cible, mort) == 76 && offset_of!(Cible, compteur) == 112);
    assert!(size_of::<Boule>() == 28 && offset_of!(Boule, la) == 24);
    assert!(size_of::<Contact>() == 20 && offset_of!(Contact, n) == 8);
};

pub(crate) fn vive(c: &Cible) -> bool {
    c.genre != 0 && c.mort < 0.0
}

// detail::entree : entrée dans boîte ou ellipsoïde grossi du rayon.
// Renvoie 0 à 1, ou 2 si jamais. n reçoit la normale.
fn entree(c: &Cible, r: f32, p: &[f32; 3], q: &[f32; 3], n: &mut [f32; 3]) -> f32 {
    let l = [c.lx + r, c.ly + r, c.lz + r];
    if c.ronde {
        let mut a = 0.0f32;
        let mut b = 0.0f32;
        let mut k = -1.0f32;
        for i in 0..3 {
            let o = p[i] / l[i];
            let d = (q[i] - p[i]) / l[i];
            a += d * d;
            b += o * d;
            k += o * o;
        }
        if k <= 0.0 || a < 1e-9 || b >= 0.0 {
            return 2.0;
        }
        let e = b * b - a * k;
        if e < 0.0 {
            return 2.0;
        }
        let t = (-b - e.sqrt()) / a;
        if !(0.0..=1.0).contains(&t) {
            return 2.0;
        }
        let mut m = 0.0f32;
        for i in 0..3 {
            n[i] = (p[i] + (q[i] - p[i]) * t) / (l[i] * l[i]);
            m += n[i] * n[i];
        }
        m = m.max(1e-12).sqrt();
        for composante in n {
            *composante /= m;
        }
        return t;
    }
    let mut t0 = 0.0f32;
    let mut t1 = 1.0f32;
    let mut axe = -1i32;
    let mut signe = 0.0f32;
    for i in 0..3 {
        let d = q[i] - p[i];
        if d.abs() < 1e-6 {
            if p[i].abs() >= l[i] {
                return 2.0;
            }
            continue;
        }
        let mut a = (-l[i] - p[i]) / d;
        let mut b = (l[i] - p[i]) / d;
        if a > b {
            std::mem::swap(&mut a, &mut b);
        }
        if a > t0 {
            t0 = a;
            axe = i as i32;
            signe = if d > 0.0 { -1.0 } else { 1.0 };
        }
        t1 = t1.min(b);
        if t0 > t1 {
            return 2.0;
        }
    }
    if axe < 0 {
        return 2.0; // départ déjà du dedans
    }
    n[0] = 0.0;
    n[1] = 0.0;
    n[2] = 0.0;
    n[axe as usize] = signe;
    t0
}

fn trip_cibles_avancer(cibles: &mut [Cible; NB_CIBLES], joue: bool, dt: f32) {
    // Boucle initiale seulement : âge, mort et positions avant le pas de fiche.
    for c in cibles.iter_mut() {
        if c.genre != 0 {
            c.age += dt;
            c.choc += dt;
            if c.mort >= 0.0 {
                c.mort += dt;
                if c.mort > c.finit && !(c.compte && joue) {
                    c.genre = 0;
                }
            } else {
                c.x += c.vx * dt;
                c.y += c.vy * dt;
                c.z += c.vz * dt;
            }
        }
    }
}

fn trip_cibles_chercher(
    cibles: &[Cible; NB_CIBLES],
    p: &Boule,
    q: &Boule,
    rayon: f32,
    debut: u32,
    contact: &mut Contact,
) -> i32 {
    // L'appelant garantit joue && p.la && q.la ; le contact n'est jamais remis à zéro.
    if debut == 0 {
        let saut = (q.x - p.x).abs() + (q.y - p.y).abs() + (q.z - p.z).abs() > 160.0;
        if saut {
            return -1;
        }
    }
    for (indice, c) in cibles.iter().enumerate().skip(debut as usize) {
        if c.genre == 0 {
            continue;
        }
        // Les deux extrémités sont du même côté du volume. Conserver
        // un centimètre de marge pour les contacts rasants et leurs arrondis.
        let z0 = p.z - c.z;
        let z1 = q.z - c.z;
        let marge = c.lz + rayon + 1.0;
        if (z0 < -marge && z1 < -marge) || (z0 > marge && z1 > marge) {
            continue;
        }
        if !vive(c) || c.cadeau || c.danger || c.renvoyee || c.decor {
            continue;
        }
        let a = [p.x - c.x, p.y - c.y, z0];
        let e = [q.x - c.x, q.y - c.y, z1];
        if !c.solide {
            // Prise au passage avant le rebond. La fiche peut modifier les cibles.
            if e[0].abs() < c.lx + rayon
                && e[1].abs() < c.ly + rayon
                && e[2].abs() < c.lz + rayon
                && c.choc > 0.3
            {
                return indice as i32;
            }
            continue;
        }
        let mut k = [0.0f32; 3];
        let u = entree(c, rayon, &a, &e, &mut k);
        if u < contact.t {
            contact.indice = indice as i32;
            contact.t = u;
            contact.n = k;
        }
    }
    // Seules les prises interrompent le parcours. La cible solide reste
    // dans contact et ne sera frappée qu'une fois, après la dernière prise.
    -1
}

fn trip_cible_rebond(
    c: &Cible,
    p: &Boule,
    q: &mut Boule,
    rayon: f32,
    force: i32,
    contact: &Contact,
) -> i32 {
    // L'appelant garantit une cible et t <= 1.
    let t = contact.t;
    let n = contact.n;
    let allure = q.vz.abs();
    let traverse = q.feu && !c.dure && c.vies <= 3 * force;
    if !traverse {
        q.x = p.x + (q.x - p.x) * t + n[0] * 0.5;
        q.y = p.y + (q.y - p.y) * t + n[1] * 0.5;
        q.z = p.z + (q.z - p.z) * t + n[2] * 0.5;
        if n[2].abs() > 0.3 {
            // De face : retour, puis écart latéral depuis la nouvelle position.
            q.vz = if n[2] < 0.0 { -allure } else { allure };
            q.vx = 0.75 * q.vx + (q.x - c.x) / (c.lx + rayon) * 210.0;
            q.vy = 0.75 * q.vy + (q.y - c.y) / (c.ly + rayon) * 140.0;
        } else if n[0].abs() >= n[1].abs() {
            q.vx = q.vx.abs().max(120.0).copysign(n[0]);
        } else {
            q.vy = q.vy.abs().max(90.0).copysign(n[1]);
        }
        if c.pousse > 0.0 {
            let dx = q.x - c.x;
            let dy = q.y - c.y;
            let l = 1.0f32.max(dx.hypot(dy));
            q.vx += dx / l * c.pousse;
            q.vy += dy / l * c.pousse;
        }
    }
    if q.feu { 3 * force } else { force }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_cibles_guider(
    cibles: &[Cible; NB_CIBLES],
    q: &mut Boule,
    aide: i32,
    dt: f32,
) {
    // L'appelant garantit joue && p.la && q.la.
    if q.vz > 0.0 {
        let mut vise = None;
        let mut mieux = K_PORTEE_GUIDE * (1.0 + 0.30 * aide as f32);
        let guide = K_GUIDE * (1.0 + 0.45 * aide as f32);
        for c in cibles {
            if c.compte && c.z > q.z + 60.0 && vive(c) && !c.dure && !c.decor {
                let u = (c.z - q.z) / q.vz;
                // La distance ne peut pas être inférieure à l’un des écarts.
                let dx = ((c.x - q.x - q.vx * u).abs() - 0.5 * c.lx).max(0.0);
                if dx >= mieux {
                    continue;
                }
                let dy = ((c.y - q.y - q.vy * u).abs() - 0.5 * c.ly).max(0.0);
                if dy >= mieux {
                    continue;
                }
                let e = dx.hypot(dy);
                if e < mieux {
                    mieux = e;
                    vise = Some(c);
                    // La première cible centrée gagne aussi en cas d’égalité.
                    if e == 0.0 {
                        break;
                    }
                }
            }
        }
        if let Some(c) = vise {
            let u = (c.z - q.z) / q.vz;
            let ex = c.x - q.x - q.vx * u;
            let ey = c.y - q.y - q.vy * u;
            let l = 1.0f32.max(ex.hypot(ey));
            q.vx += ex / l * guide * dt;
            q.vy += ey / l * guide * dt;
        }
    }
    q.vx = q.vx.clamp(-K_COTE_X, K_COTE_X);
    q.vy = q.vy.clamp(-K_COTE_Y, K_COTE_Y);
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Dit {
    sorte: i32,
    x: f32,
    y: f32,
    z: f32,
    genre: i32,
    a: f32,
    suite: i32,
}

mod actes;
pub(crate) mod butin;
mod cycle;
mod denouement;
mod defi;
mod gardiens;
mod salles;

// Un effet de prise peut changer la trajectoire ou les autres cibles.
// Conserver la première collision solide jusqu'à la fin des prises, puis
// laisser la fiche du gardien agir avant d'appliquer le guidage.
#[repr(C)]
pub struct Trajet {
    contact: Contact,
    debut: u32,
    cible: i32,
}
const APRES_REBOND: u32 = NB_CIBLES as u32 + 1;
const _: () = {
    use std::mem::offset_of;
    assert!(size_of::<Trajet>() == 28 && offset_of!(Trajet, debut) == 20);
    assert!(size_of::<actes::Etat>() == 36 && align_of::<actes::Etat>() == 4);
    assert!(offset_of!(actes::Etat, temps) == 4 && offset_of!(actes::Etat, blessures) == 16);
    assert!(offset_of!(actes::Etat, suite) == 24 && offset_of!(actes::Etat, aide) == 32);
    assert!(size_of::<actes::Vitre>() == 12 && offset_of!(actes::Vitre, demi) == 8);
    assert!(size_of::<actes::Action>() == 8 && offset_of!(actes::Action, cible) == 4);
};

#[unsafe(no_mangle)]
pub extern "C" fn trip_rencontre_ouvrir(
    e: &mut actes::Etat,
    cibles: &mut [Cible; NB_CIBLES],
    dt: f32,
) {
    e.temps += dt;
    e.depuis += dt;
    trip_cibles_avancer(cibles, e.phase == actes::JOUE, dt);
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_rencontre_boule(
    e: &mut actes::Etat,
    cibles: &mut [Cible; NB_CIBLES],
    p: &Boule,
    q: &mut Boule,
    rayon: f32,
    dt: f32,
    trajet: &mut Trajet,
) -> i32 {
    if trajet.debut < APRES_REBOND {
        let prise = trip_cibles_chercher(cibles, p, q, rayon, trajet.debut, &mut trajet.contact);
        if prise >= 0 {
            trajet.debut = prise as u32 + 1;
            trajet.cible = prise;
            let force = e.force;
            return actes::trip_rencontre_frapper(e, &mut cibles[prise as usize], force);
        }
        let indice = trajet.contact.indice;
        if indice >= 0 {
            let cible = &mut cibles[indice as usize];
            trajet.debut = APRES_REBOND;
            trajet.cible = indice;
            let force = trip_cible_rebond(cible, p, q, rayon, e.force, &trajet.contact);
            return actes::trip_rencontre_frapper(e, cible, force);
        }
    }
    trip_cibles_guider(cibles, q, e.aide, dt);
    -1
}

#[cfg(test)]
mod tests {
    use super::*;

    fn cible(x: f32, y: f32, z: f32) -> Cible {
        Cible {
            genre: 1,
            x,
            y,
            z,
            ..Cible::default()
        }
    }

    fn boule(x: f32, y: f32, z: f32) -> Boule {
        Boule {
            x,
            y,
            z,
            la: true,
            ..Boule::default()
        }
    }

    #[test]
    fn boite_face() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        cibles[0] = cible(0.0, 0.0, 200.0);
        let mut p = boule(0.0, 0.0, 100.0);
        let mut q = boule(0.0, 0.0, 200.0);
        p.vz = 500.0;
        q.vz = 500.0;
        let mut contact = Contact::default();
        assert_eq!(
            trip_cibles_chercher(&cibles, &p, &q, 40.0, 0, &mut contact),
            -1
        );
        assert_eq!(contact.indice, 0);
        assert!((contact.t - 0.10).abs() < 1e-6);
        assert_eq!(contact.n, [0.0, 0.0, -1.0]);
        let degats = trip_cible_rebond(&cibles[0], &p, &mut q, 40.0, 1, &contact);
        assert_eq!(degats, 1);
        assert!((q.z - 109.5).abs() < 1e-6);
        assert_eq!(q.vz, -500.0);
        assert_eq!(q.vx, 0.0);
        assert_eq!(q.vy, 0.0);
    }

    #[test]
    fn sphere_ellipsoide() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut c = cible(0.0, 0.0, 200.0);
        c.ronde = true;
        c.lx = 30.0;
        c.ly = 60.0;
        cibles[0] = c;
        let p = boule(0.0, 0.0, 100.0);
        let q = boule(0.0, 0.0, 200.0);
        let mut contact = Contact::default();
        assert_eq!(
            trip_cibles_chercher(&cibles, &p, &q, 0.0, 0, &mut contact),
            -1
        );
        assert!((contact.t - 0.50).abs() < 1e-6);
        assert_eq!(contact.n, [0.0, 0.0, -1.0]);
    }

    #[test]
    fn pas_de_contact_elliptique_si_le_trajet_est_indefini() {
        let mut c = cible(0.0, 0.0, 0.0);
        c.ronde = true;
        let mut n = [0.0; 3];
        assert_eq!(
            entree(&c, 0.0, &[f32::NAN, 0.0, 0.0], &[0.0; 3], &mut n),
            2.0
        );
        assert_eq!(n, [0.0; 3]);
    }

    #[test]
    fn depart_interieur() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        cibles[0] = cible(0.0, 0.0, 200.0);
        let p = boule(0.0, 0.0, 200.0);
        let q = boule(0.0, 0.0, 300.0);
        let mut contact = Contact::default();
        assert_eq!(
            trip_cibles_chercher(&cibles, &p, &q, 40.0, 0, &mut contact),
            -1
        );
        assert_eq!(contact.indice, -1);
        assert_eq!(contact.t, 2.0);
        let mut cibles2 = [Cible::default(); NB_CIBLES];
        let mut c = cible(0.0, 0.0, 200.0);
        c.ronde = true;
        cibles2[0] = c;
        let mut contact2 = Contact::default();
        assert_eq!(
            trip_cibles_chercher(&cibles2, &p, &q, 40.0, 0, &mut contact2),
            -1
        );
    }

    #[test]
    fn priorite_et_etat_entre_appels() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        cibles[0] = cible(0.0, 0.0, 260.0); // solide lointain : t = 0.70
        let mut prise = cible(0.0, 0.0, 200.0);
        prise.solide = false;
        cibles[1] = prise;
        cibles[2] = cible(0.0, 0.0, 210.0); // solide proche : t = 0.20
        let p = boule(0.0, 0.0, 100.0);
        let q = boule(0.0, 0.0, 200.0);
        let mut contact = Contact::default();
        // La non-solide interrompt aussitôt, le solide lointain reste dans contact.
        assert_eq!(
            trip_cibles_chercher(&cibles, &p, &q, 40.0, 0, &mut contact),
            1
        );
        assert_eq!(contact.indice, 0);
        assert!((contact.t - 0.70).abs() < 1e-6);
        // Le C++ frappe la prise, puis rappelle depuis indice + 1.
        cibles[1].genre = 0;
        assert_eq!(
            trip_cibles_chercher(&cibles, &p, &q, 40.0, 2, &mut contact),
            -1
        );
        assert_eq!(contact.indice, 2);
        assert!((contact.t - 0.20).abs() < 1e-6);
        assert_eq!(contact.n, [0.0, 0.0, -1.0]);
    }

    #[test]
    fn derniere_prise_et_contacts_ex_aequo() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        cibles[4] = cible(0., 0., 170.);
        cibles[19] = cibles[4];
        cibles[55] = cible(0., 0., 130.);
        cibles[55].solide = false;
        let p = boule(0., 0., 0.);
        let q = boule(0., 0., 160.);
        let mut contact = Contact::default();
        assert_eq!(
            trip_cibles_chercher(&cibles, &p, &q, 40., 0, &mut contact),
            55
        );
        assert_eq!(contact.indice, 4);
        assert_eq!(contact.t, 0.5);
        assert_eq!(
            trip_cibles_chercher(&cibles, &p, &q, 40., 56, &mut contact),
            -1
        );
        assert_eq!(contact.indice, 4);
    }

    #[test]
    fn saut_ne_se_verifie_que_depart_zero() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        cibles[1] = cible(100.0, 0.0, 0.0);
        let p = boule(0.0, 0.0, 0.0);
        let q = boule(200.0, 0.0, 0.0);
        let mut contact = Contact::default();
        assert_eq!(
            trip_cibles_chercher(&cibles, &p, &q, 40.0, 0, &mut contact),
            -1
        );
        assert_eq!(contact.indice, -1);
        let mut contact2 = Contact::default();
        assert_eq!(
            trip_cibles_chercher(&cibles, &p, &q, 40.0, 1, &mut contact2),
            -1
        );
        assert_eq!(contact2.indice, 1);
        assert!((contact2.t - 0.05).abs() < 1e-6);
        assert_eq!(contact2.n, [-1.0, 0.0, 0.0]);
    }

    #[test]
    fn traverse_ne_deplace_pas_la_boule() {
        let mut c = cible(0.0, 0.0, 200.0);
        c.vies = 3;
        let mut p = boule(0.0, 0.0, 100.0);
        p.vx = 10.0;
        p.vy = 20.0;
        p.vz = 500.0;
        let mut q = boule(0.0, 0.0, 200.0);
        q.vx = 10.0;
        q.vy = 20.0;
        q.vz = 500.0;
        q.feu = true;
        let contact = Contact {
            indice: 0,
            t: 0.1,
            n: [0.0, 0.0, -1.0],
        };
        assert_eq!(trip_cible_rebond(&c, &p, &mut q, 40.0, 1, &contact), 3);
        assert_eq!(q.z, 200.0);
        assert_eq!(q.vz, 500.0);
        assert_eq!(q.vx, 10.0);
        // Au-delà de 3 * force : rebond normal, dégâts toujours triplés.
        c.vies = 4;
        assert_eq!(trip_cible_rebond(&c, &p, &mut q, 40.0, 1, &contact), 3);
        assert!((q.z - 109.5).abs() < 1e-6);
        assert_eq!(q.vz, -500.0);
        assert!((q.vx - 7.5).abs() < 1e-6);
        assert!((q.vy - 15.0).abs() < 1e-6);
    }

    #[test]
    fn cote_et_pousse() {
        let mut c = cible(0.0, 0.0, 200.0);
        c.pousse = 100.0;
        let p = boule(100.0, 0.0, 200.0);
        let mut q = boule(0.0, 0.0, 200.0);
        q.vx = 10.0;
        q.vy = 20.0;
        let contact = Contact {
            indice: 0,
            t: 0.1,
            n: [1.0, 0.0, 0.0],
        };
        assert_eq!(trip_cible_rebond(&c, &p, &mut q, 40.0, 1, &contact), 1);
        assert!((q.x - 90.5).abs() < 1e-6);
        assert_eq!(q.vx, 220.0); // 120 par le côté, puis +100 par la pousse
        assert_eq!(q.vy, 20.0);
    }

    #[test]
    fn aide_accroche_et_plafonne() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut c = cible(100.0, 0.0, 500.0);
        c.compte = true;
        cibles[0] = c;
        let mut q = boule(0.0, 0.0, 0.0);
        q.vz = 1000.0;
        trip_cibles_guider(&cibles, &mut q, 0, 0.1);
        assert!((q.vx - 30.0).abs() < 1e-4);
        let mut q3 = boule(0.0, 0.0, 0.0);
        q3.vz = 1000.0;
        trip_cibles_guider(&cibles, &mut q3, 3, 0.1);
        assert!((q3.vx - 70.5).abs() < 1e-4);
        let mut qc = boule(0.0, 0.0, 0.0);
        qc.vx = 600.0;
        qc.vy = -400.0;
        trip_cibles_guider(&cibles, &mut qc, 0, 0.1);
        assert_eq!(qc.vx, 520.0);
        assert_eq!(qc.vy, -340.0);
    }

    #[test]
    fn avancer_age_mort_et_position() {
        let mut cibles = [Cible::default(); NB_CIBLES];
        let mut morte = cible(10.0, 0.0, 0.0);
        morte.mort = 0.8;
        morte.finit = 0.7;
        morte.vx = 100.0;
        cibles[0] = morte;
        let mut vivante = cible(0.0, 0.0, 0.0);
        vivante.mort = -1.0;
        vivante.vx = 10.0;
        cibles[1] = vivante;
        let mut gardien = cible(0.0, 0.0, 0.0);
        gardien.mort = 0.8;
        gardien.finit = 0.7;
        gardien.compte = true;
        cibles[2] = gardien;
        trip_cibles_avancer(&mut cibles, true, 0.1);
        assert_eq!(cibles[0].genre, 0);
        assert!((cibles[0].mort - 0.9).abs() < 1e-6);
        assert_eq!(cibles[0].x, 10.0);
        assert!((cibles[1].x - 1.0).abs() < 1e-6);
        assert_eq!(cibles[2].genre, 1); // compte && joue : conservée
        trip_cibles_avancer(&mut cibles, false, 0.1);
        assert_eq!(cibles[2].genre, 0);
    }
}
