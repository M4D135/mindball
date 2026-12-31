//! Déplacement, attentes et choix des produits au contact de la vitre.
use super::{Etat, hors_jeu};

const K_VITESSE_OBJET: f32 = 560.0;
const K_DEPART_OBJET: f32 = 1750.0;
pub(crate) const K_RAYON_OBJET: f32 = 40.0;
const K_GARDE_OBJET: f32 = 420.0;
const K_PRIORITE_BOULE: f32 = 1.8;
const K_PAUSE_OBJETS: f32 = 2.5;
const K_CHOIX_VOL: f32 = 0.20;
const K_DEPART_VOL: f32 = 2600.0;
const K_VITESSE_VOL: f32 = 650.0;
const K_ECART_BOULE: f32 = 95.0;

#[repr(C)]
#[derive(Copy, Clone, Debug, PartialEq)]
pub struct Objet {
    pub genre: i32,
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub vitesse: f32,
    pub age: f32,
    pub passe: bool,
    pub ex: f32,
    pub ey: f32,
    pub dx: f32,
    pub dy: f32,
    pub variante: i32,
    pub cote: f32,
}

impl Default for Objet {
    fn default() -> Self {
        Self {
            genre: super::AUCUN,
            x: 0.0,
            y: 0.0,
            z: 0.0,
            vitesse: K_VITESSE_OBJET,
            age: 0.0,
            passe: false,
            ex: 0.0,
            ey: 0.0,
            dx: 0.0,
            dy: 0.0,
            variante: -1,
            cote: 0.0,
        }
    }
}

#[repr(C)]
#[derive(Copy, Clone, Default)]
pub struct Course {
    pub dt: f32,
    pub plan: f32,
    pub devant: f32,
    pub largeur: f32,
    pub vitesse: f32,
    pub vx: f32,
    pub vy: f32,
    pub demi: f32,
    pub bx: f32,
    pub by: f32,
    pub profondeur: f32,
    pub relative: f32,
    pub focale: f32,
    pub pose: f32,
    pub attente: f32,
    pub prise: f32,
    pub choix: i32,
    pub embranchement: i32,
    pub bloque: bool,
    pub service: bool,
    pub abri: bool,
    pub occupe: bool,
    pub lancee: bool,
    pub choix_vol: bool,
}

const _: () = {
    use std::mem::{offset_of, size_of};
    assert!(size_of::<Objet>() == 52);
    assert!(offset_of!(Objet, genre) == 0);
    assert!(offset_of!(Objet, x) == 4);
    assert!(offset_of!(Objet, y) == 8);
    assert!(offset_of!(Objet, z) == 12);
    assert!(offset_of!(Objet, vitesse) == 16);
    assert!(offset_of!(Objet, age) == 20);
    assert!(offset_of!(Objet, passe) == 24);
    assert!(offset_of!(Objet, ex) == 28);
    assert!(offset_of!(Objet, ey) == 32);
    assert!(offset_of!(Objet, dx) == 36);
    assert!(offset_of!(Objet, dy) == 40);
    assert!(offset_of!(Objet, variante) == 44);
    assert!(offset_of!(Objet, cote) == 48);
    assert!(size_of::<Course>() == 80);
    assert!(offset_of!(Course, dt) == 0);
    assert!(offset_of!(Course, plan) == 4);
    assert!(offset_of!(Course, devant) == 8);
    assert!(offset_of!(Course, largeur) == 12);
    assert!(offset_of!(Course, vitesse) == 16);
    assert!(offset_of!(Course, vx) == 20);
    assert!(offset_of!(Course, vy) == 24);
    assert!(offset_of!(Course, demi) == 28);
    assert!(offset_of!(Course, bx) == 32);
    assert!(offset_of!(Course, by) == 36);
    assert!(offset_of!(Course, profondeur) == 40);
    assert!(offset_of!(Course, relative) == 44);
    assert!(offset_of!(Course, focale) == 48);
    assert!(offset_of!(Course, pose) == 52);
    assert!(offset_of!(Course, attente) == 56);
    assert!(offset_of!(Course, prise) == 60);
    assert!(offset_of!(Course, choix) == 64);
    assert!(offset_of!(Course, embranchement) == 68);
    assert!(offset_of!(Course, bloque) == 72);
    assert!(offset_of!(Course, service) == 73);
    assert!(offset_of!(Course, abri) == 74);
    assert!(offset_of!(Course, occupe) == 75);
    assert!(offset_of!(Course, lancee) == 76);
    assert!(offset_of!(Course, choix_vol) == 77);
};

fn aucun_objet(objets: &[Objet; 2]) -> bool {
    objets[0].genre == super::AUCUN && objets[1].genre == super::AUCUN
}

// Même si la grande vitre touche les deux produits, le centre reste neutre.
fn attrape(o: &Objet, vx: f32, vy: f32, demi: f32) -> bool {
    if o.cote != 0.0 && vx * 1.0f32.copysign(o.cote) < f32::min(62.0, 0.25 * o.cote.abs()) {
        return false;
    }
    (o.x - vx).abs() <= demi + K_RAYON_OBJET && (o.y - vy).abs() <= demi + K_RAYON_OBJET
}

fn poser_objet(o: &mut Objet, num: u32, x: f32, y: f32, e: &Etat, devant: f32, vol: bool) {
    if num == 0 {
        return;
    }
    o.genre = num as i32;
    o.variante = super::trip_lieuVoulu(e, o.genre);
    o.cote = x;
    o.x = x;
    o.y = y;
    o.z = devant + if vol { K_DEPART_VOL } else { K_DEPART_OBJET };
    o.vitesse = if vol { K_VITESSE_VOL } else { K_VITESSE_OBJET };
}

fn proposer_produits(
    e: &Etat,
    c: &mut Course,
    objets: &mut [Objet; 2],
    pret: extern "C" fn(i32, i32) -> bool,
    vol: bool,
) -> bool {
    let mut masque: u32 = 0;
    for g in [super::PRISME, super::DUB, super::ENFER] {
        let lieu = super::trip_lieuVoulu(e, g);
        if pret(g, lieu) {
            masque |= 1u32 << (g as u32);
        }
    }
    let p = crate::prises::trip_propositions(c.choix as u32, e.genre as u32, masque);
    if p.gauche == 0 && p.droite == 0 {
        return false;
    }
    let axe = if vol && fin_sur_trone(e) {
        (0.62 * c.largeur).clamp(215.0, 315.0)
    } else {
        (0.54 * c.largeur).clamp(172.0, 261.0)
    };
    let hauteur = if vol {
        0.0
    } else {
        const TABLEAU_HAUTEUR: [f32; 4] = [0.0, 66.0, -64.0, 32.0];
        TABLEAU_HAUTEUR[((c.choix as u32) % 4) as usize]
    };
    *objets = [Objet::default(); 2];
    poser_objet(&mut objets[0], p.gauche, -axe, hauteur, e, c.devant, vol);
    poser_objet(&mut objets[1], p.droite, axe, -hauteur, e, c.devant, vol);
    c.choix = c.choix.wrapping_add(1);
    true
}

// Vu depuis la caméra, le produit s’écarte de la boule puis revient
// sur son axe. Son décalage d’origine est déjà compris dans x et y.
fn degager_la_boule(o: &mut Objet, c: &Course) {
    let mut cx = 0.0f32;
    let mut cy = 0.0f32;
    let oeil = c.devant - c.focale;
    let zb = c.devant + c.profondeur;
    if !c.service && !c.abri && zb > o.z && o.z - c.plan < 1500.0 && o.z > oeil + 50.0 {
        let k = (o.z - oeil) / (zb - oeil);
        let bx = c.bx * k;
        let by = c.by * k;
        let x0 = o.x - o.ex;
        let y0 = o.y - o.ey;
        let mut dx = x0 - bx;
        let mut dy = y0 - by;
        let d = dx.hypot(dy);
        if d < K_ECART_BOULE {
            if d < 1.0 {
                dx = if x0 < 0.0 { -1.0 } else { 1.0 };
                dy = 0.0;
            } else {
                dx /= d;
                dy /= d;
            }
            cx = dx * (K_ECART_BOULE - d);
            cy = dy * (K_ECART_BOULE - d);
        }
    }
    let ax = (cx - o.ex).clamp(-260.0 * c.dt, 260.0 * c.dt);
    let ay = (cy - o.ey).clamp(-260.0 * c.dt, 260.0 * c.dt);
    o.ex += ax;
    o.ey += ay;
    o.x += ax;
    o.y += ay;
}

fn fin_sur_trone(e: &Etat) -> bool {
    e.genre == super::ENFER && matches!(e.variante, 0 | 1)
}

pub(crate) fn seuil_choix_vol(e: &Etat) -> f32 {
    if fin_sur_trone(e) { 0.52 } else { K_CHOIX_VOL }
}

/// Le détour ne consulte que les sections du niveau et la géométrie.
/// Le chargement des décors intervient lors de la proposition, jamais
/// pour substituer une destination au moment de la prise.
#[unsafe(no_mangle)]
pub extern "C" fn trip_objets(
    e: &mut Etat,
    c: &mut Course,
    objets: &mut [Objet; 2],
    contexte: *const std::ffi::c_void,
    detour: extern "C" fn(*const std::ffi::c_void, &mut Objet),
    pret: extern "C" fn(i32, i32) -> bool,
) -> bool {
    let en_vol = e.phase == super::ENVOL;
    if e.phase == super::RETOUR_AU_COULOIR || hors_jeu(e) {
        *objets = [Objet::default(); 2];
    }
    if en_vol && !super::trip_derniere(e) && e.envol >= seuil_choix_vol(e) && !c.choix_vol {
        if !aucun_objet(objets) {
            c.choix_vol = true;
        } else {
            let duree = super::duree_envol(e.genre);
            if e.envol * duree + K_DEPART_VOL / K_VITESSE_VOL < duree {
                c.choix_vol = proposer_produits(e, c, objets, pret, true);
            }
        }
    }
    let boule_arrive = !c.bloque
        && !c.service
        && !c.abri
        && c.relative < 0.0
        && c.profondeur < -c.relative * K_PRIORITE_BOULE;
    let mut pris = false;
    for o in objets.iter_mut() {
        if o.genre == super::AUCUN {
            continue;
        }
        let suite = o.z + (c.vitesse - o.vitesse) * c.dt;
        let autre = !en_vol && e.genre != super::AUCUN && e.phase != super::MONTEE;
        let garde = c.plan + K_GARDE_OBJET;
        let tenu = f32::min(o.z + c.vitesse * c.dt, garde);
        o.z = if o.passe {
            suite
        } else if autre {
            f32::max(suite, garde)
        } else if boule_arrive {
            f32::max(suite, tenu)
        } else {
            suite
        };
        o.age += c.dt;
        if !o.passe && !en_vol {
            degager_la_boule(o, c);
            detour(contexte, o);
            if o.cote != 0.0 && o.z - c.plan < 300.0 {
                let f = ((o.z - c.plan) / 300.0).clamp(0.0, 1.0);
                let x = o.cote + (o.x - o.cote) * f;
                let delta = x - o.x;
                o.dx += delta;
                o.x = x;
            }
        }
        if !o.passe && o.z <= c.plan {
            if !pris
                && !c.occupe
                && attrape(o, c.vx, c.vy, c.demi)
                && super::trip_prendre(e, o.genre, o.x, o.y, c.plan, o.variante)
            {
                pris = true;
                continue;
            }
            o.passe = true;
        }
        if o.z < c.devant - 900.0 {
            *o = Objet::default();
            c.attente = K_PAUSE_OBJETS;
        }
    }
    if pris {
        *objets = [Objet::default(); 2];
        c.attente = K_PAUSE_OBJETS;
        if !en_vol {
            c.prise = 0.0;
        }
    } else if c.prise >= 0.0 {
        c.prise += c.dt;
        if c.prise >= super::conduite::K_ETIRE_TENUE + super::conduite::K_ETIRE_REPRISE
            || en_vol
            || e.phase == super::RETOUR_AU_COULOIR
            || hors_jeu(e)
        {
            c.prise = -1.0;
        }
    }
    if aucun_objet(objets) {
        let phase_pret =
            (e.phase == super::SOBRE || e.phase == super::PENOMBRE) && e.genre == super::AUCUN;
        let libre = c.lancee && !hors_jeu(e) && !c.abri && !c.occupe && c.pose < 0.0;
        if libre && phase_pret {
            c.attente -= c.dt;
            if c.attente <= 0.0 && !proposer_produits(e, c, objets, pret, false) {
                c.attente = 0.25;
            }
        } else if !phase_pret {
            c.attente = f32::max(c.attente, 4.0);
            if libre
                && e.phase == super::MONTEE
                && e.avant == super::AUCUN
                && e.palier == 2.0
                && e.palierDepuis >= 4.0
                && e.gardien != super::VAINCU
                && c.embranchement != e.voyages
                && proposer_produits(e, c, objets, pret, false)
            {
                c.embranchement = e.voyages;
            }
        }
    }
    pris
}

#[cfg(test)]
mod tests {
    use super::super::Etat;
    use super::{
        Course, K_CHOIX_VOL, Objet, attrape, proposer_produits, seuil_choix_vol, trip_objets,
    };

    fn etat() -> Etat {
        Etat::default()
    }

    fn course() -> Course {
        Course::default()
    }

    fn pas(
        e: &mut Etat,
        c: &mut Course,
        objets: &mut [Objet; 2],
        pret: extern "C" fn(i32, i32) -> bool,
    ) -> bool {
        trip_objets(e, c, objets, std::ptr::null(), detour_rien, pret)
    }
    fn close(a: f32, b: f32) -> bool {
        (a - b).abs() <= 1e-4
    }

    fn objet(genre: i32, x: f32, y: f32, z: f32, variante: i32) -> Objet {
        Objet {
            genre,
            x,
            y,
            z,
            variante,
            ..Objet::default()
        }
    }

    extern "C" fn pret_toujours(_g: i32, _lieu: i32) -> bool {
        true
    }

    extern "C" fn pret_jamais(_g: i32, _lieu: i32) -> bool {
        false
    }

    extern "C" fn pret_prisme(g: i32, _lieu: i32) -> bool {
        g == 1
    }

    extern "C" fn detour_rien(_contexte: *const std::ffi::c_void, _o: &mut Objet) {}

    extern "C" fn detour_plus(_contexte: *const std::ffi::c_void, o: &mut Objet) {
        o.x += 5.0;
        o.dx += 5.0;
    }

    #[test]
    fn objet_par_defaut() {
        let o = Objet::default();
        assert_eq!(o.genre, 0);
        assert_eq!(o.x, 0.0);
        assert_eq!(o.y, 0.0);
        assert_eq!(o.z, 0.0);
        assert!(close(o.vitesse, 560.0));
        assert_eq!(o.age, 0.0);
        assert!(!o.passe);
        assert_eq!(o.ex, 0.0);
        assert_eq!(o.ey, 0.0);
        assert_eq!(o.dx, 0.0);
        assert_eq!(o.dy, 0.0);
        assert_eq!(o.variante, -1);
        assert_eq!(o.cote, 0.0);
    }

    #[test]
    fn course_par_defaut_et_tailles() {
        let c = Course::default();
        assert_eq!(c.dt, 0.0);
        assert_eq!(c.choix, 0);
        assert_eq!(c.embranchement, 0);
        assert!(!c.lancee);
        assert!(!c.choix_vol);
        assert_eq!(std::mem::size_of::<Objet>(), 52);
        assert_eq!(std::mem::size_of::<Course>(), 80);
    }

    #[test]
    fn attrape_contact_et_cote() {
        let mut o = objet(1, 0.0, 0.0, 0.0, 0);
        assert!(attrape(&o, 0.0, 0.0, 10.0));
        assert!(attrape(&o, 50.0, 50.0, 10.0));
        assert!(!attrape(&o, 50.0001, 0.0, 10.0));
        assert!(!attrape(&o, 0.0, 51.0, 10.0));
        o.x = 100.0;
        o.cote = 100.0;
        assert!(!attrape(&o, 10.0, 0.0, 100.0));
        assert!(!attrape(&o, 24.9, 0.0, 100.0));
        assert!(attrape(&o, 25.0, 0.0, 100.0));
        o.x = -100.0;
        o.cote = -100.0;
        assert!(!attrape(&o, -10.0, 0.0, 100.0));
        assert!(attrape(&o, -30.0, 0.0, 100.0));
        o.x = 10.0;
        o.cote = 10.0;
        assert!(!attrape(&o, 0.0, 0.0, 100.0));
        assert!(attrape(&o, 3.0, 0.0, 100.0));
    }

    #[test]
    fn proposer_sans_pret_ne_change_rien() {
        let e = etat();
        let mut c = course();
        c.devant = 10.0;
        c.largeur = 400.0;
        let sentinelle = Objet {
            genre: 9,
            x: 123.0,
            y: -45.0,
            z: 678.0,
            vitesse: 12.0,
            age: 3.0,
            passe: true,
            ex: 1.0,
            ey: 2.0,
            dx: 3.0,
            dy: 4.0,
            variante: 7,
            cote: 9.0,
        };
        let mut objets = [sentinelle, Objet::default()];
        assert!(!proposer_produits(
            &e,
            &mut c,
            &mut objets,
            pret_jamais,
            false
        ));
        assert_eq!(objets[0], sentinelle);
        assert_eq!(c.choix, 0);
    }

    #[test]
    fn proposer_un_seul_cote() {
        let e = etat();
        let mut c = course();
        c.devant = 0.0;
        c.largeur = 400.0;
        let sentinelle = objet(9, 1.0, 2.0, 3.0, 7);
        let mut objets = [sentinelle, sentinelle];
        assert!(proposer_produits(
            &e,
            &mut c,
            &mut objets,
            pret_prisme,
            false
        ));
        assert_eq!(objets[0].genre, 1);
        assert!(close(objets[0].x, -216.0));
        assert!(close(objets[0].cote, -216.0));
        assert_eq!(objets[0].y, 0.0);
        assert!(close(objets[0].z, 1750.0));
        assert!(close(objets[0].vitesse, 560.0));
        assert_eq!(objets[0].variante, 0);
        assert_eq!(objets[1], Objet::default());
        assert_eq!(c.choix, 1);
    }

    #[test]
    fn proposer_vol() {
        let e = etat();
        let mut c = course();
        c.devant = 100.0;
        c.largeur = 1000.0;
        let mut objets = [Objet::default(); 2];
        assert!(proposer_produits(
            &e,
            &mut c,
            &mut objets,
            pret_toujours,
            true
        ));
        assert_eq!(objets[0].genre, 2);
        assert!(close(objets[0].x, -261.0));
        assert_eq!(objets[0].y, 0.0);
        assert!(close(objets[0].z, 2700.0));
        assert!(close(objets[0].vitesse, 650.0));
        assert_eq!(objets[0].variante, 2);
        assert_eq!(objets[1].genre, 1);
        assert!(close(objets[1].x, 261.0));
        assert!(close(objets[1].z, 2700.0));
        assert!(close(objets[1].vitesse, 650.0));
        assert_eq!(objets[1].variante, 0);
        assert_eq!(c.choix, 1);
    }

    #[test]
    fn proposer_axe_et_hauteur() {
        let e = etat();
        let mut c = course();
        c.choix = 1;
        c.devant = 0.0;
        c.largeur = 100.0;
        let mut objets = [Objet::default(); 2];
        assert!(proposer_produits(
            &e,
            &mut c,
            &mut objets,
            pret_toujours,
            false
        ));
        assert_eq!(objets[0].genre, 1);
        assert!(close(objets[0].x, -172.0));
        assert_eq!(objets[0].y, 66.0);
        assert!(close(objets[0].z, 1750.0));
        assert_eq!(objets[1].genre, 3);
        assert!(close(objets[1].x, 172.0));
        assert_eq!(objets[1].y, -66.0);
        assert_eq!(objets[1].variante, 2);
        assert_eq!(c.choix, 2);
    }

    #[test]
    fn objet_avance_et_age() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.vitesse = 0.0;
        c.service = true;
        c.prise = -1.0;
        let mut objets = [objet(1, 0.0, 0.0, 1000.0, 0), Objet::default()];
        let pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert!(!pris);
        assert!(close(objets[0].z, 944.0));
        assert!(close(objets[0].age, 0.1));
        assert_eq!(objets[0].genre, 1);
    }

    #[test]
    fn objet_passe_avance_sans_garde_ni_detour() {
        let mut e = etat();
        e.genre = 2;
        e.phase = super::super::SOBRE;
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.vitesse = 0.0;
        c.service = true;
        c.prise = -1.0;
        let mut o = objet(1, 0.0, 0.0, 1000.0, 0);
        o.passe = true;
        let mut objets = [o, Objet::default()];
        let pris = trip_objets(
            &mut e,
            &mut c,
            &mut objets,
            std::ptr::null(),
            detour_plus,
            pret_jamais,
        );
        assert!(!pris);
        assert!(close(objets[0].z, 944.0));
        assert!(close(objets[0].age, 0.1));
        assert_eq!(objets[0].x, 0.0);
        assert_eq!(objets[0].dx, 0.0);
    }

    #[test]
    fn objet_garde_autre() {
        let mut e = etat();
        e.genre = 2;
        e.phase = super::super::SOBRE;
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.vitesse = 0.0;
        c.service = true;
        c.prise = -1.0;
        let mut objets = [objet(1, 0.0, 0.0, 100.0, 0), Objet::default()];
        let pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert!(!pris);
        assert!(close(objets[0].z, 420.0));
    }

    #[test]
    fn boule_arrive_tient_objet() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.focale = 0.0;
        c.vitesse = 0.0;
        c.relative = -10.0;
        c.profondeur = -10.0;
        c.prise = -1.0;
        let mut objets = [objet(1, 0.0, 0.0, 300.0, 0), Objet::default()];
        let pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert!(!pris);
        assert!(close(objets[0].z, 300.0));
    }

    #[test]
    fn ecart_boule_centre() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.focale = 0.0;
        c.profondeur = 1000.0;
        c.vitesse = 560.0;
        c.prise = -1.0;
        let mut objets = [objet(1, 0.0, 0.0, 500.0, 0), Objet::default()];
        let pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert!(!pris);
        assert!(close(objets[0].ex, 26.0));
        assert!(close(objets[0].x, 26.0));
        assert_eq!(objets[0].ey, 0.0);
        assert_eq!(objets[0].y, 0.0);
    }

    #[test]
    fn ecart_boule_decale() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.focale = 0.0;
        c.profondeur = 1000.0;
        c.vitesse = 560.0;
        c.bx = 100.0;
        c.by = 0.0;
        c.prise = -1.0;
        let mut objets = [objet(1, 0.0, 0.0, 500.0, 0), Objet::default()];
        let _pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert!(close(objets[0].ex, -26.0));
        assert!(close(objets[0].x, -26.0));
    }

    #[test]
    fn ecart_retourne_sans_boule() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.focale = 0.0;
        c.profondeur = -10.0;
        c.vitesse = 560.0;
        c.prise = -1.0;
        let mut o = objet(1, 10.0, -5.0, 500.0, 0);
        o.ex = 10.0;
        o.ey = -5.0;
        let mut objets = [o, Objet::default()];
        let _pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert_eq!(objets[0].ex, 0.0);
        assert_eq!(objets[0].ey, 0.0);
        assert_eq!(objets[0].x, 0.0);
        assert_eq!(objets[0].y, 0.0);
    }

    #[test]
    fn detour_appelle_hors_vol() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.vitesse = 560.0;
        c.service = true;
        c.prise = -1.0;
        let mut objets = [objet(1, 0.0, 0.0, 500.0, 0), Objet::default()];
        let _pris = trip_objets(
            &mut e,
            &mut c,
            &mut objets,
            std::ptr::null(),
            detour_plus,
            pret_jamais,
        );
        assert_eq!(objets[0].x, 5.0);
        assert_eq!(objets[0].dx, 5.0);
    }

    #[test]
    fn detour_pas_en_vol() {
        let mut e = etat();
        e.phase = super::super::ENVOL;
        e.envol = -1.0;
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.vitesse = 560.0;
        c.prise = -1.0;
        let mut objets = [objet(1, 0.0, 0.0, 500.0, 0), Objet::default()];
        let _pris = trip_objets(
            &mut e,
            &mut c,
            &mut objets,
            std::ptr::null(),
            detour_plus,
            pret_jamais,
        );
        assert_eq!(objets[0].x, 0.0);
        assert_eq!(objets[0].dx, 0.0);
        assert!(close(objets[0].z, 500.0));
    }

    #[test]
    fn cote_reprend_apres_300() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.vitesse = 560.0;
        c.service = true;
        c.prise = -1.0;
        let mut o = objet(1, 0.0, 0.0, 150.0, 0);
        o.cote = 100.0;
        let mut objets = [o, Objet::default()];
        let _pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert!(close(objets[0].x, 50.0));
        assert!(close(objets[0].dx, 50.0));
    }

    #[test]
    fn cote_inchange_au_dela_de_300() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.vitesse = 560.0;
        c.service = true;
        c.prise = -1.0;
        let mut o = objet(1, 0.0, 0.0, 300.0, 0);
        o.cote = 100.0;
        let mut objets = [o, Objet::default()];
        let _pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert_eq!(objets[0].x, 0.0);
        assert_eq!(objets[0].dx, 0.0);
    }

    #[test]
    fn capture_par_contact() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.vitesse = 0.0;
        c.service = true;
        c.vx = 0.0;
        c.vy = 0.0;
        c.demi = 10.0;
        c.prise = -1.0;
        let mut objets = [objet(1, 0.0, 0.0, 10.0, 0), Objet::default()];
        let pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert!(pris);
        assert_eq!(objets, [Objet::default(), Objet::default()]);
        assert_eq!(c.prise, 0.0);
        assert_eq!(c.attente, 4.0);
        assert_eq!(e.genre, 1);
        assert_eq!(e.phase, super::super::MONTEE);
    }

    #[test]
    fn capture_seulement_par_contact() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.vitesse = 560.0;
        c.service = true;
        c.vx = 0.0;
        c.vy = 0.0;
        c.demi = 10.0;
        c.prise = -1.0;
        let mut objets = [objet(1, 0.0, 0.0, 100.0, 0), Objet::default()];
        let pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert!(!pris);
        assert!(!objets[0].passe);
        assert!(close(objets[0].z, 100.0));
    }

    #[test]
    fn capture_cote_atteint() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.vitesse = 560.0;
        c.service = true;
        c.vx = 25.0;
        c.vy = 0.0;
        c.demi = 100.0;
        c.prise = -1.0;
        let mut o = objet(1, 100.0, 0.0, 0.0, 0);
        o.cote = 100.0;
        let mut objets = [o, Objet::default()];
        assert!(trip_objets(
            &mut e,
            &mut c,
            &mut objets,
            std::ptr::null(),
            detour_rien,
            pret_jamais
        ));
        let mut e2 = etat();
        let mut c2 = course();
        c2.dt = 0.1;
        c2.plan = 0.0;
        c2.devant = 0.0;
        c2.vitesse = 560.0;
        c2.service = true;
        c2.vx = 10.0;
        c2.vy = 0.0;
        c2.demi = 100.0;
        c2.prise = -1.0;
        let mut o2 = objet(1, 100.0, 0.0, 0.0, 0);
        o2.cote = 100.0;
        let mut objets2 = [o2, Objet::default()];
        assert!(!trip_objets(
            &mut e2,
            &mut c2,
            &mut objets2,
            std::ptr::null(),
            detour_rien,
            pret_jamais
        ));
        assert!(objets2[0].passe);
        assert_eq!(objets2[0].genre, 1);
    }

    #[test]
    fn capture_echouee_marque_passe() {
        let mut e = etat();
        e.phase = super::super::MONTEE;
        e.genre = 1;
        e.variante = 0;
        e.avant = 1;
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.vitesse = 560.0;
        c.service = true;
        c.vx = 0.0;
        c.vy = 0.0;
        c.demi = 10.0;
        c.prise = -1.0;
        let mut objets = [objet(2, 0.0, 0.0, 0.0, 0), Objet::default()];
        let pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert!(!pris);
        assert!(objets[0].passe);
        assert_eq!(objets[0].genre, 2);
    }

    #[test]
    fn expiration_meme_pas() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.vitesse = 0.0;
        c.service = true;
        c.vx = 1000.0;
        c.vy = 0.0;
        c.demi = 10.0;
        c.prise = -1.0;
        let mut objets = [objet(1, 0.0, 0.0, -1000.0, 0), Objet::default()];
        let pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert!(!pris);
        assert_eq!(objets[0], Objet::default());
        assert!(close(c.attente, 2.5));
    }

    #[test]
    fn vol_objet_existant_fige_choix() {
        let mut e = etat();
        e.phase = super::super::ENVOL;
        e.envol = 0.9;
        e.genre = 1;
        e.aube = 0;
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.vitesse = 560.0;
        c.service = true;
        c.prise = -1.0;
        let mut objets = [objet(1, 0.0, 0.0, 500.0, 0), Objet::default()];
        let pris = pas(&mut e, &mut c, &mut objets, pret_toujours);
        assert!(!pris);
        assert!(c.choix_vol);
        assert_eq!(c.choix, 0);
        assert_eq!(objets[0].genre, 1);
        assert!(close(objets[0].age, 0.1));
    }

    #[test]
    fn vol_derniere_aucun_choix() {
        let mut e = etat();
        e.phase = super::super::ENVOL;
        e.envol = 0.9;
        e.aube = 1;
        e.voyages = 0;
        let mut c = course();
        c.dt = 0.1;
        c.prise = -1.0;
        let mut objets = [Objet::default(); 2];
        let pris = pas(&mut e, &mut c, &mut objets, pret_toujours);
        assert!(!pris);
        assert!(!c.choix_vol);
        assert_eq!(c.choix, 0);
    }

    #[test]
    fn vol_capture_ne_reinitialise_pas_prise() {
        let mut e = etat();
        e.phase = super::super::ENVOL;
        e.genre = 1;
        e.envol = 0.9;
        e.aube = 0;
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.vitesse = 560.0;
        c.service = true;
        c.vx = 0.0;
        c.vy = 0.0;
        c.demi = 10.0;
        c.prise = -5.0;
        let mut objets = [objet(2, 0.0, 0.0, 0.0, 1), Objet::default()];
        let pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert!(pris);
        assert_eq!(c.prise, -5.0);
        assert_eq!(objets, [Objet::default(), Objet::default()]);
    }

    #[test]
    fn prise_s_incremente() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.01;
        c.prise = 0.0;
        let mut objets = [Objet::default(); 2];
        let pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert!(!pris);
        assert!(close(c.prise, 0.01));
    }

    #[test]
    fn prise_expire_apres_longue_attente() {
        let mut e = etat();
        let mut c = course();
        c.dt = 1000.0;
        c.prise = 0.0;
        let mut objets = [Objet::default(); 2];
        let _pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert_eq!(c.prise, -1.0);
    }

    #[test]
    fn prise_en_vol_expire() {
        let mut e = etat();
        e.phase = super::super::ENVOL;
        e.envol = -1.0;
        let mut c = course();
        c.dt = 0.01;
        c.prise = 0.0;
        let mut objets = [Objet::default(); 2];
        let _pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert_eq!(c.prise, -1.0);
    }

    #[test]
    fn proposition_libre_pret() {
        let mut e = etat();
        e.phase = super::super::SOBRE;
        e.genre = 0;
        let mut c = course();
        c.dt = 0.2;
        c.devant = 0.0;
        c.largeur = 400.0;
        c.lancee = true;
        c.pose = -1.0;
        c.attente = 0.1;
        c.prise = -1.0;
        let mut objets = [Objet::default(); 2];
        let pris = pas(&mut e, &mut c, &mut objets, pret_toujours);
        assert!(!pris);
        assert_eq!(objets[0].genre, 2);
        assert_eq!(objets[1].genre, 1);
        assert_eq!(c.choix, 1);
        assert!(close(c.attente, -0.1));
    }

    #[test]
    fn proposition_libre_pret_echouee() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.2;
        c.lancee = true;
        c.pose = -1.0;
        c.attente = 0.1;
        c.prise = -1.0;
        let mut objets = [Objet::default(); 2];
        let _pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert_eq!(objets, [Objet::default(), Objet::default()]);
        assert_eq!(c.choix, 0);
        assert_eq!(c.attente, 0.25);
    }

    #[test]
    fn proposition_attente_superieure_ne_demande_pas() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.1;
        c.lancee = true;
        c.pose = -1.0;
        c.attente = 10.0;
        c.prise = -1.0;
        let mut objets = [Objet::default(); 2];
        let _pris = pas(&mut e, &mut c, &mut objets, pret_toujours);
        assert_eq!(objets, [Objet::default(), Objet::default()]);
        assert_eq!(c.choix, 0);
        assert!(close(c.attente, 9.9));
    }

    #[test]
    fn hors_pret_attente_minimum() {
        let mut e = etat();
        e.phase = super::super::MONTEE;
        e.genre = 1;
        e.palier = 0.0;
        let mut c = course();
        c.dt = 0.1;
        c.lancee = true;
        c.pose = -1.0;
        c.attente = 1.0;
        c.prise = -1.0;
        let mut objets = [Objet::default(); 2];
        let _pris = pas(&mut e, &mut c, &mut objets, pret_toujours);
        assert_eq!(c.attente, 4.0);
        assert_eq!(objets, [Objet::default(), Objet::default()]);
    }

    fn alternative_base() -> (Etat, Course) {
        let mut e = etat();
        e.phase = super::super::MONTEE;
        e.genre = 1;
        e.avant = 0;
        e.palier = 2.0;
        e.palierDepuis = 5.0;
        e.gardien = 0;
        e.voyages = 5;
        let mut c = course();
        c.dt = 0.1;
        c.devant = 0.0;
        c.largeur = 400.0;
        c.lancee = true;
        c.pose = -1.0;
        c.attente = 1.0;
        c.prise = -1.0;
        c.embranchement = 0;
        (e, c)
    }

    #[test]
    fn alternative_succes() {
        let (mut e, mut c) = alternative_base();
        let mut objets = [Objet::default(); 2];
        let pris = pas(&mut e, &mut c, &mut objets, pret_toujours);
        assert!(!pris);
        assert_eq!(c.embranchement, 5);
        assert_eq!(objets[0].genre, 2);
        assert_eq!(objets[1].genre, 3);
        assert_eq!(c.attente, 4.0);
    }

    #[test]
    fn alternative_refusee_gardien_vaincu() {
        let (mut e, mut c) = alternative_base();
        e.gardien = super::super::VAINCU;
        let mut objets = [Objet::default(); 2];
        let _pris = pas(&mut e, &mut c, &mut objets, pret_toujours);
        assert_eq!(c.embranchement, 0);
        assert_eq!(objets, [Objet::default(), Objet::default()]);
        assert_eq!(c.attente, 4.0);
    }

    #[test]
    fn alternative_refusee_palier_depuis() {
        let (mut e, mut c) = alternative_base();
        e.palierDepuis = 3.9;
        let mut objets = [Objet::default(); 2];
        let _pris = pas(&mut e, &mut c, &mut objets, pret_toujours);
        assert_eq!(c.embranchement, 0);
        assert_eq!(objets, [Objet::default(), Objet::default()]);
    }

    #[test]
    fn alternative_refusee_deja_embranchement() {
        let (mut e, mut c) = alternative_base();
        c.embranchement = 5;
        let mut objets = [Objet::default(); 2];
        let _pris = pas(&mut e, &mut c, &mut objets, pret_toujours);
        assert_eq!(c.embranchement, 5);
        assert_eq!(objets, [Objet::default(), Objet::default()]);
    }

    #[test]
    fn retour_efface_objets() {
        let mut e = etat();
        e.phase = super::super::RETOUR_AU_COULOIR;
        let mut c = course();
        c.dt = 0.1;
        c.prise = -1.0;
        let mut objets = [objet(1, 0.0, 0.0, 500.0, 0), Objet::default()];
        let _pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert_eq!(objets, [Objet::default(), Objet::default()]);
    }

    #[test]
    fn hors_jeu_sortie_efface_objets() {
        let mut e = etat();
        e.sortie = 0.5;
        let mut c = course();
        c.dt = 0.1;
        c.prise = -1.0;
        c.attente = 1.5;
        let mut objets = [objet(1, 0.0, 0.0, 500.0, 0), Objet::default()];
        let _pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert_eq!(objets, [Objet::default(), Objet::default()]);
        assert_eq!(c.attente, 1.5);
    }

    #[test]
    fn genre_aucun_ignore() {
        let mut e = etat();
        let mut c = course();
        c.dt = 0.1;
        c.plan = 0.0;
        c.devant = 0.0;
        c.prise = -1.0;
        c.attente = 7.0;
        let o = Objet {
            z: 10.0,
            age: 5.0,
            ..Objet::default()
        };
        let mut objets = [o, Objet::default()];
        let pris = pas(&mut e, &mut c, &mut objets, pret_jamais);
        assert!(!pris);
        assert_eq!(objets[0].z, 10.0);
        assert_eq!(objets[0].age, 5.0);
        assert_eq!(c.attente, 7.0);
    }
    #[test]
    fn le_choix_des_deux_trones_est_accessible_en_fin_de_vol_a_120_hz() {
        for variante in [0, 1] {
            for cote in [0, 1] {
                let mut e = etat();
                e.phase = super::super::ENVOL;
                e.genre = super::super::ENFER;
                e.variante = variante;
                e.aube = 0;
                e.sortie = 1.0;
                e.voyages = 1;
                let mut c = course();
                c.dt = 1.0 / 120.0;
                c.largeur = 390.0;
                c.plan = 0.0;
                c.devant = 0.0;
                c.vitesse = 0.0;
                c.service = true;
                c.demi = 82.0;
                let mut objets = [Objet::default(); 2];
                let mut contact = None;
                for i in 0..1080 {
                    let u = i as f32 / 1080.0;
                    e.envol = u;
                    if pas(&mut e, &mut c, &mut objets, pret_toujours) {
                        contact = Some(u);
                        break;
                    }
                    assert_eq!(c.choix_vol, u >= 0.52);
                    if c.choix_vol {
                        assert_ne!(objets[cote].genre, super::super::AUCUN);
                        c.vx = objets[cote].x;
                        c.vy = objets[cote].y;
                        assert!(c.vx.abs() <= c.largeur - c.demi);
                    }
                }
                assert!((0.96..0.97).contains(&contact.expect("prise avant la fin du vol")));
            }
        }
        let mut autre = etat();
        for (genre, variante) in [
            (super::super::PRISME, 0),
            (super::super::DUB, 1),
            (super::super::ENFER, 2),
        ] {
            autre.genre = genre;
            autre.variante = variante;
            assert_eq!(seuil_choix_vol(&autre), K_CHOIX_VOL);
        }
    }
}
