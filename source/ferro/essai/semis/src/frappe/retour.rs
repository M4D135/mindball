//! Retour des boules au plan de la raquette, pour Trip.
use super::{Frappe, Reponse, trip_frappe};
use crate::bareme::trip_points_frappe;
use crate::commandes::Mouvement;
use crate::miroir::trip_miroir;
use crate::multiples::{trip_couvre, trip_position_boule, trip_position_vitre};
use crate::physique::{Vecteur, trip_renvoi_simple};
use crate::service::Bille;

#[repr(C)]
#[derive(Default, Clone, Copy, Debug, PartialEq)]
pub struct Contact {
    pub monde: Vecteur,
    pub demi: f32,
    pub plafond: f32,
    pub lancement: f32,
    pub angle: f32,
    pub renvois: i32,
    pub vitres: i32,
    pub prise: bool,
    pub permis: bool,
    pub actif: bool,
    pub filet: bool,
    pub chemin_libre: bool,
    pub ferro: bool,
}

#[repr(C)]
#[derive(Default, Clone, Copy, Debug, PartialEq)]
pub struct Resultat {
    pub force: f32,
    pub aux: i32,
    // 0, raté différé. 1, contact avec une vitre. 2, paroi ou filet.
    pub genre: u8,
    pub juste: bool,
    pub renvoi: bool,
    pub rebond: bool,
}

const _: () = {
    assert!(std::mem::size_of::<Contact>() == 48);
    assert!(std::mem::offset_of!(Contact, prise) == 40);
    assert!(std::mem::size_of::<Resultat>() == 12);
    assert!(std::mem::offset_of!(Resultat, genre) == 8);
};

fn renvoi_nu_interne(
    vitesse: &mut Vecteur,
    avance: &mut f32,
    effet: &mut Vecteur,
    profondeur: &mut f32,
    c: &Contact,
    centre: Vecteur,
    point: Vecteur,
) {
    let decalage = Vecteur {
        x: point.x - centre.x,
        y: point.y - centre.y,
    };
    trip_renvoi_simple(vitesse, avance, c.monde, decalage, c.plafond, c.lancement);
    *effet = Vecteur::default();
    *profondeur = 1.0;
}

fn renvoi_nu(b: &mut Bille, c: &Contact, centre: Vecteur, point: Vecteur) {
    renvoi_nu_interne(
        &mut b.vitesse,
        &mut b.avance,
        &mut b.effet,
        &mut b.profondeur,
        c,
        centre,
        point,
    );
}

fn renvoi_nu_extra(b: &mut Extra, c: &Contact, centre: Vecteur, point: Vecteur) {
    renvoi_nu_interne(
        &mut b.vitesse,
        &mut b.avance,
        &mut b.effet,
        &mut b.profondeur,
        c,
        centre,
        point,
    );
}

#[repr(C)]
#[derive(Copy, Clone, Default, PartialEq, Debug)]
pub struct Extra {
    pub position: Vecteur,
    pub vitesse: Vecteur,
    pub profondeur: f32,
    pub avance: f32,
    pub effet: Vecteur,
}

const _: () = {
    assert!(std::mem::size_of::<Extra>() == 56);
    assert!(std::mem::offset_of!(Extra, effet) == 40);
};

// Ordre des contacts au plan de la vitre. Les miroirs reçoivent l’angle de Prisme.
enum Vitre {
    Principale(Vecteur),
    Jumelle(Vecteur),
    Miroir(Vecteur),
}

fn vitre_couverte(position: Vecteur, m: &Mouvement, c: &Contact) -> Option<(Vecteur, Vitre)> {
    if !c.permis {
        return None;
    }
    let point = trip_position_boule(position, c.monde);
    let centre = trip_position_vitre(m.vitre, c.monde, c.demi);
    if trip_couvre(centre, point, c.demi) {
        return Some((point, Vitre::Principale(centre)));
    }
    if m.jumelle {
        let centre_jumelle = trip_position_vitre(m.vitre_jumelle, c.monde, c.demi);
        if trip_couvre(centre_jumelle, point, c.demi) {
            return Some((point, Vitre::Jumelle(centre_jumelle)));
        }
    }
    if c.actif && c.vitres >= 2 {
        let mut cx = centre.x;
        let mut cy = centre.y;
        if trip_miroir(c.vitres, point.x, point.y, c.demi + 40.0, &mut cx, &mut cy) {
            return Some((point, Vitre::Miroir(Vecteur { x: cx, y: cy })));
        }
    }
    None
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_retour(b: &mut Bille, m: &mut Mouvement, c: &Contact) -> Resultat {
    let mut r = Resultat::default();

    if c.prise {
        m.colle = 0.0;
        b.collee = true;
        b.duree = 0.0;
        b.profondeur = 1.0;
        b.avance = 0.0;
        b.vitesse = Vecteur::default();
        b.effet = Vecteur::default();
        r.force = 0.62;
        r.juste = true;
        r.genre = 1;
        return r;
    }

    if let Some((point, vitre)) = vitre_couverte(b.position, m, c) {
        match vitre {
            Vitre::Principale(centre) => {
                let frappe = Frappe {
                    monde: c.monde,
                    decalage: Vecteur {
                        x: point.x - centre.x,
                        y: point.y - centre.y,
                    },
                    mouvement: m.geste,
                    demi: c.demi,
                    vitesse: b.avance,
                    plafond: c.plafond,
                    lancement: c.lancement,
                    angle: c.angle,
                    renvois: c.renvois,
                };
                let mut reponse = Reponse::default();
                trip_frappe(&frappe, &mut reponse);
                b.profondeur = 1.0;
                b.avance = reponse.profondeur;
                b.vitesse = reponse.vitesse;
                b.effet = reponse.effet;
                r.juste = reponse.qualite == 2;
                trip_points_frappe(m, c.ferro, r.juste);
                r.aux = reponse.qualite;
                r.force = reponse.force;
                r.genre = 1;
                r.renvoi = true;
                r.rebond = true;
                return r;
            }
            Vitre::Jumelle(centre_jumelle) => {
                renvoi_nu(b, c, centre_jumelle, point);
                r.force = 0.45;
                r.genre = 1;
                return r;
            }
            Vitre::Miroir(miroir) => {
                renvoi_nu(b, c, miroir, point);
                let angle = f64::from(c.angle);
                b.vitesse.x *= angle;
                b.vitesse.y *= angle;
                r.force = 0.45;
                r.genre = 1;
                r.renvoi = true;
                r.rebond = true;
                return r;
            }
        }
    }

    if c.actif && (c.filet || !c.chemin_libre) {
        b.profondeur = 1.0;
        b.avance = b.avance.abs();
        r.force = 0.6;
        r.aux = if c.chemin_libre { 5 } else { 4 };
        r.genre = 2;
        r.rebond = true;
        return r;
    }

    r
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_retour_extra(b: &mut Extra, m: &Mouvement, c: &Contact) -> bool {
    let Some((point, vitre)) = vitre_couverte(b.position, m, c) else {
        return false;
    };
    match vitre {
        Vitre::Principale(centre) | Vitre::Jumelle(centre) => {
            renvoi_nu_extra(b, c, centre, point);
            true
        }
        Vitre::Miroir(miroir) => {
            renvoi_nu_extra(b, c, miroir, point);
            let angle = f64::from(c.angle);
            b.vitesse.x *= angle;
            b.vitesse.y *= angle;
            true
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn monde() -> Vecteur {
        Vecteur { x: 800.0, y: 600.0 }
    }
    fn base() -> (Bille, Mouvement, Contact) {
        let b = Bille {
            avance: -100.,
            profondeur: 0.5,
            differee: true,
            avance_tenue: true,
            ..Bille::default()
        };
        let m = Mouvement {
            colle: 1.,
            ..Mouvement::default()
        };
        let c = Contact {
            monde: monde(),
            demi: 60.0,
            plafond: 3000.0,
            lancement: 500.0,
            angle: 1.0,
            renvois: 0,
            vitres: 1,
            prise: false,
            permis: true,
            actif: true,
            filet: false,
            chemin_libre: true,
            ferro: false,
        };
        (b, m, c)
    }

    #[test]
    fn prise_prime_sur_non_permis_et_conserve() {
        let (mut b, mut m, mut c) = base();
        let avant = b.position;
        c.prise = true;
        c.permis = false;
        let r = trip_retour(&mut b, &mut m, &c);
        assert_eq!(
            (r.genre, r.juste, r.renvoi, r.rebond),
            (1, true, false, false)
        );
        assert_eq!(r.force, 0.62);
        assert_eq!(b.position, avant);
        assert!(b.collee && b.differee && b.avance_tenue);
        assert_eq!(m.colle, 0.0);
        assert_eq!((b.profondeur, b.avance), (1.0, 0.0));
    }

    #[test]
    fn demi_vitre_couvre_a_la_borne() {
        let (mut b, mut m, c) = base();
        // Demi 60 + rayon 40 : un point à 100 cm monde est couvert.
        b.position = Vecteur {
            x: 100.0 / 760.0,
            y: 0.0,
        };
        let r = trip_retour(&mut b, &mut m, &c);
        assert_eq!(r.genre, 1);
        assert!(r.renvoi && r.rebond && r.juste);
        assert_eq!(r.aux, 2);
        // Juste hors borne : raté, aucun champ modifié.
        let (mut b2, mut m2, mut c2) = base();
        b2.position.x = (100.0_f64 / 760.0).next_up();
        let avant = b2;
        c2.chemin_libre = true;
        let r2 = trip_retour(&mut b2, &mut m2, &c2);
        assert_eq!(r2, Resultat::default());
        assert_eq!(b2, avant);
    }

    #[test]
    fn jumelle_nue_sans_increment() {
        let (mut b, mut m, c) = base();
        m.jumelle = true;
        m.vitre_jumelle = Vecteur::default();
        // La vitre principale est hors portée, la jumelle au centre.
        m.vitre = Vecteur { x: 1.0, y: 0.0 };
        let r = trip_retour(&mut b, &mut m, &c);
        assert_eq!((r.genre, r.renvoi, r.rebond), (1, false, false));
        assert_eq!(r.force, 0.45);
        assert_eq!((b.profondeur, b.effet), (1.0, Vecteur::default()));
        assert_eq!(m.colle, 1.0);
    }

    #[test]
    fn paroi_independante_de_permis() {
        let (mut b, mut m, mut c) = base();
        c.permis = false;
        c.filet = false;
        c.chemin_libre = false;
        let r = trip_retour(&mut b, &mut m, &c);
        assert_eq!((r.genre, r.aux, r.renvoi, r.rebond), (2, 4, false, true));
        assert_eq!((b.profondeur, b.avance), (1.0, 100.0));
        let (mut b2, mut m2, mut c2) = base();
        c2.permis = false;
        c2.filet = true;
        c2.chemin_libre = true;
        assert_eq!(trip_retour(&mut b2, &mut m2, &c2).aux, 5);
    }

    #[test]
    fn le_centre_prime_sur_jumelle_et_miroirs() {
        let (mut b, mut m, mut c) = base();
        m.jumelle = true;
        c.vitres = 4;
        let r = trip_retour(&mut b, &mut m, &c);
        assert!(r.renvoi && r.rebond && !r.juste);
        assert_eq!((r.genre, r.aux), (1, 1));
        assert_eq!(m.colle, 1.);
    }

    #[test]
    fn miroir_apres_la_jumelle_avant_le_filet() {
        let (mut b, mut m, mut c) = base();
        c.vitres = 2;
        c.angle = 0.5;
        c.filet = true;
        m.vitre.x = 0.5;
        m.jumelle = true;
        m.vitre_jumelle.x = -0.5;
        b.position.x = -340. / 760.;
        let mut b2 = b;
        let avant = m;
        let j = trip_retour(&mut b, &mut m, &c);
        assert_eq!(j.genre, 1);
        assert!(!j.renvoi && !j.rebond);
        assert_eq!(avant, m);
        m.jumelle = false;
        let r = trip_retour(&mut b2, &mut m, &c);
        assert_eq!(r.genre, 1);
        assert!(r.renvoi && r.rebond);
        assert_ne!(b.vitesse.x, 0.);
        assert_eq!(b.vitesse.x * 0.5, b2.vitesse.x);
        assert_eq!(b.avance, b2.avance);
        assert_eq!(m.colle, 1.);
    }

    fn extra(x: f64) -> Extra {
        Extra {
            position: Vecteur { x, y: 0. },
            vitesse: Vecteur { x: 0.2, y: -0.9 },
            avance: -1030.,
            profondeur: -3.,
            effet: Vecteur { x: -0.1, y: 0.2 },
        }
    }

    #[test]
    fn la_colle_et_la_frappe_ne_s_appliquent_pas_aux_extras() {
        let (_, mut m, mut c) = base();
        m.geste = Vecteur { x: -0.4, y: 0.3 };
        c.prise = true;
        let mut b = extra(0.06);
        let mut temoin = b;
        trip_renvoi_simple(
            &mut temoin.vitesse,
            &mut temoin.avance,
            c.monde,
            Vecteur {
                x: 0.06 * 760.,
                y: 0.,
            },
            c.plafond,
            c.lancement,
        );
        temoin.effet = Vecteur::default();
        temoin.profondeur = 1.;
        assert!(trip_retour_extra(&mut b, &m, &c));
        assert_eq!(b, temoin);
        assert_eq!(m.colle, 1.);
    }

    #[test]
    fn le_filet_ne_sauve_pas_une_extra_et_un_obstacle_peut_la_bloquer() {
        let (_, m, mut c) = base();
        c.filet = true;
        c.chemin_libre = false;
        for (x, permis) in [(0.8, true), (0., false)] {
            c.permis = permis;
            let mut b = extra(x);
            let ancien = b;
            assert!(!trip_retour_extra(&mut b, &m, &c));
            assert_eq!(b, ancien);
        }
    }

    #[test]
    fn le_bonus_jumelle_passe_avant_le_miroir_pour_une_extra() {
        let (_, mut m, mut c) = base();
        m.vitre.x = 0.5;
        m.vitre_jumelle.x = -0.5;
        c.vitres = 2;
        c.angle = 0.625;
        let mut reflet = extra(-0.44);
        let mut bonus = reflet;
        assert!(trip_retour_extra(&mut reflet, &m, &c));
        m.jumelle = true;
        assert!(trip_retour_extra(&mut bonus, &m, &c));
        assert_ne!(bonus.vitesse.x, 0.);
        assert_eq!(reflet.vitesse.x, bonus.vitesse.x * f64::from(c.angle));
        assert_eq!(reflet.avance, bonus.avance);
        assert_eq!(m.colle, 1.);
    }
}
