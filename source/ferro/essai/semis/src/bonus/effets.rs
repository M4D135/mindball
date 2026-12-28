use super::{Etat, FILET, Reglages, actif, reglages};

// Le côté de la vitre détermine ensuite la course de la raquette.
#[derive(Debug, Clone, Copy, PartialEq)]
#[repr(C)]
pub struct Commandes {
    pub dt: f32,
    pub vitre: f32,
    pub envers: f32,
    pub x: f32,
    pub y: f32,
    pub robot: bool,
    pub filet: bool,
}

// Positions normalisées et cible en cm. La simulation garde les vitesses en double précision.
#[derive(Debug, Clone, Copy, PartialEq)]
#[repr(C)]
pub struct Vol {
    pub vx: f64,
    pub vy: f64,
    pub dt: f32,
    pub rythme: f32,
    pub croisiere: f32,
    pub portage: f32,
    pub minimum: f32,
    pub profondeur: f32,
    pub vitesse: f32,
    pub colle: f32,
    pub perce: f32,
    pub largeur: f32,
    pub hauteur: f32,
    pub x: f32,
    pub y: f32,
    pub cible_x: f32,
    pub cible_y: f32,
    pub nuits: i32,
    pub envol: bool,
    pub retenue: bool,
}

const _: () = {
    assert!(size_of::<Commandes>() == 24 && std::mem::offset_of!(Commandes, robot) == 20);
    assert!(
        size_of::<Vol>() == 88
            && std::mem::offset_of!(Vol, nuits) == 76
            && std::mem::offset_of!(Vol, retenue) == 81
    );
};

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_commandes(b: &Etat, r: &mut Reglages, c: &mut Commandes) {
    *r = reglages(b);
    let dt = c.dt;
    c.vitre += (r.vitre - c.vitre) * (1.0 - (-dt / 0.12).exp());
    let cible = if r.envers && !c.robot { 1.0 } else { 0.0 };
    c.envers += (cible - c.envers).clamp(-dt / 0.35, dt / 0.35);
    let sens = 1.0 - 2.0 * c.envers * c.envers * (3.0 - 2.0 * c.envers);
    c.x *= sens;
    c.y *= sens;
    c.filet = actif(b, FILET);
}

// En jeu seulement, après mise à jour des dimensions de la vitre.
#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_vol(r: &Reglages, v: &mut Vol) {
    let relative = v.vitesse * v.rythme - v.portage;
    let mut rythme = r.rythme;
    if r.oeil_lent && relative < 0.0 && v.profondeur < 420.0 {
        rythme *= 1.0 - 0.28 * ((420.0 - v.profondeur) / 180.0).clamp(0.0, 1.0);
    }
    v.rythme *= rythme * crate::nuit::trip_nuit_bonus(v.nuits);
    if v.croisiere > 0.0 && !v.envol {
        v.croisiere *= r.avance;
    }
    if v.retenue {
        return;
    }
    // Même si les ralentis se cumulent, la boule doit quitter la vitre.
    if v.vitesse > 1.0 {
        v.rythme = v.rythme.max((v.portage + v.minimum) / v.vitesse);
    }
    if r.colle {
        v.colle = 0.1;
    }
    if r.feu {
        v.perce = v.perce.max(0.1);
    }
    if r.gravite > 0.0 {
        v.vy -= (560.0 * r.gravite * v.dt / v.hauteur) as f64;
    }
    if r.attraction > 0.0 && relative < 0.0 {
        let reste = (v.profondeur / (-relative).max(200.0)).max(0.12);
        let ax = (v.cible_x - v.x * v.largeur) / reste - (v.vx as f32) * v.largeur;
        let ay = (v.cible_y - v.y * v.hauteur) / reste - (v.vy as f32) * v.hauteur;
        v.vx += (ax.clamp(-420.0, 420.0) * r.attraction * v.dt / v.largeur) as f64;
        v.vy += (ay.clamp(-420.0, 420.0) * r.attraction * v.dt / v.hauteur) as f64;
    }
}

#[cfg(test)]
mod tests {
    use super::super::{ENVERS, GRANDE_VITRE};
    use super::*;

    fn commandes_base() -> Commandes {
        Commandes {
            dt: 0.12,
            vitre: 1.0,
            envers: 0.0,
            x: 1.0,
            y: 1.0,
            robot: false,
            filet: false,
        }
    }

    fn vol_base() -> Vol {
        Vol {
            vx: 0.0,
            vy: 0.0,
            dt: 0.1,
            rythme: 1.0,
            croisiere: 0.0,
            portage: 0.0,
            minimum: 0.0,
            profondeur: 300.0,
            vitesse: 0.0,
            colle: 0.0,
            perce: 0.0,
            largeur: 100.0,
            hauteur: 100.0,
            x: 0.0,
            y: 0.0,
            cible_x: 0.0,
            cible_y: 0.0,
            nuits: 0,
            envol: false,
            retenue: false,
        }
    }

    fn reglages_base() -> Reglages {
        reglages(&Etat::default())
    }

    #[test]
    fn vitre_suivie_et_filet() {
        let mut b = Etat::default();
        b.charmes[GRANDE_VITRE as usize] = 1;
        b.loots[FILET as usize] = 1.0;
        let mut r = reglages_base();
        let mut c = commandes_base();
        trip_bonus_commandes(&b, &mut r, &mut c);
        let cible = 1.13f32;
        let attendu = 1.0f32 + (cible - 1.0f32) * (1.0f32 - (-0.12f32 / 0.12f32).exp());
        assert_eq!(c.vitre, attendu);
        assert_eq!(r.vitre, cible);
        assert!(c.filet);
    }

    #[test]
    fn envers_clamp_inversion_et_robot() {
        let mut b = Etat::default();
        b.loots[ENVERS as usize] = 1.0;
        let mut r = reglages_base();
        // Pas borné à dt/0.35.
        let mut c = commandes_base();
        c.dt = 0.035;
        trip_bonus_commandes(&b, &mut r, &mut c);
        assert_eq!(c.envers, 0.035f32 / 0.35f32);
        // Pas saturé : sens = -1.
        let mut c = commandes_base();
        c.dt = 0.35;
        c.x = 2.0;
        c.y = -3.0;
        trip_bonus_commandes(&b, &mut r, &mut c);
        assert_eq!((c.envers, c.x, c.y), (1.0, -2.0, 3.0));
        // Robot : cible 0, pas d'inversion.
        let mut c = commandes_base();
        c.dt = 0.35;
        c.robot = true;
        c.x = 2.0;
        c.y = -3.0;
        trip_bonus_commandes(&b, &mut r, &mut c);
        assert_eq!((c.envers, c.x, c.y), (0.0, 2.0, -3.0));
    }

    #[test]
    fn vitesse_minimale_retenue_et_limite_un() {
        let mut r = reglages_base();
        r.rythme = 0.1;
        r.colle = true;
        r.feu = true;
        r.avance = 2.0;
        let mut v = vol_base();
        v.vitesse = 2.0;
        v.portage = 10.0;
        v.minimum = 6.0;
        trip_bonus_vol(&r, &mut v);
        assert_eq!(v.rythme, 8.0);
        assert_eq!((v.colle, v.perce), (0.1, 0.1));
        // Retenue : croisière déjà faite, suite bloquée.
        let mut v = vol_base();
        v.retenue = true;
        v.vitesse = 2.0;
        v.portage = 10.0;
        v.minimum = 6.0;
        v.croisiere = 3.0;
        trip_bonus_vol(&r, &mut v);
        assert_eq!(v.croisiere, 6.0);
        assert_eq!(v.rythme, 0.1);
        assert_eq!((v.colle, v.perce), (0.0, 0.0));
        // Vitesse = 1 : pas de plancher.
        let r = reglages_base();
        let mut v = vol_base();
        v.vitesse = 1.0;
        v.portage = 10.0;
        v.minimum = 100.0;
        trip_bonus_vol(&r, &mut v);
        assert_eq!(v.rythme, 1.0);
    }

    #[test]
    fn colle_feu_et_envol() {
        let mut r = reglages_base();
        r.colle = true;
        r.feu = true;
        r.avance = 2.0;
        let mut v = vol_base();
        v.perce = 0.2;
        v.croisiere = 3.0;
        trip_bonus_vol(&r, &mut v);
        assert_eq!((v.colle, v.perce, v.croisiere), (0.1, 0.2, 6.0));
        let mut v = vol_base();
        v.envol = true;
        v.croisiere = 3.0;
        trip_bonus_vol(&r, &mut v);
        assert_eq!(v.croisiere, 3.0);
    }

    #[test]
    fn oeil_lent_freine_en_arrivant() {
        let mut lent = reglages_base();
        lent.oeil_lent = true;
        let mut v = vol_base();
        v.vitesse = -5.0;
        v.profondeur = 330.0;
        trip_bonus_vol(&lent, &mut v);
        let rythme_lent = v.rythme;
        let mut v = vol_base();
        v.vitesse = -5.0;
        v.profondeur = 330.0;
        trip_bonus_vol(&reglages_base(), &mut v);
        assert_eq!(rythme_lent, 0.86);
        assert_eq!(v.rythme, 1.0);
    }

    #[test]
    fn gravite_en_double() {
        let mut r = reglages_base();
        r.gravite = 1.0;
        let mut v = vol_base();
        v.dt = 0.25;
        v.hauteur = 100.0;
        v.vy = 2.0;
        trip_bonus_vol(&r, &mut v);
        let attendu = 2.0f64 - (1.4f32) as f64;
        assert_eq!(v.vy, attendu);
    }

    #[test]
    fn attraction_avec_conversions_float() {
        let mut r = reglages_base();
        r.attraction = 1.0;
        let mut v = vol_base();
        v.vitesse = -10.0;
        v.rythme = 1.0;
        v.portage = 0.0;
        v.profondeur = 200.0;
        v.vx = 0.5;
        v.vy = 0.0;
        v.dt = 0.1;
        v.largeur = 100.0;
        v.hauteur = 100.0;
        v.cible_x = 100.0;
        v.cible_y = 0.0;
        trip_bonus_vol(&r, &mut v);
        // reste = 1, ax = 100 - 50 = 50.
        let attendu = 0.5f64 + (50.0f32 * 0.1f32 / 100.0f32) as f64;
        assert_eq!(v.vx, attendu);
        assert_eq!(v.vy, 0.0);
    }
}
