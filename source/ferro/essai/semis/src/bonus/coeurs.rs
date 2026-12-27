//! Renvois plein centre. L’hôte garde les annonces et les découvertes du carnet.
use super::{Etat, Loot, actif, trip_bonus_payer, trip_bonus_renvoi};
use crate::secrets::{Renvois, trip_series};

#[repr(C)]
pub struct Contact {
    pub bx: f32,
    pub by: f32,
    pub x: f32,
    pub y: f32,
    pub demi: f32,
    pub vitres: i32,
}

#[repr(C)]
pub struct Suite {
    pub rang: i32,
    pub signal: i32,
    pub feu: bool,
    pub main_dor: bool,
    pub zen: bool,
}

const _: () = {
    assert!(core::mem::size_of::<Contact>() == 24);
    assert!(core::mem::size_of::<Suite>() == 12);
};

// En cas d’égalité on garde la première vitre. L’immobilité du joueur
// se mesure toujours sur sa propre vitre, même si une jumelle renvoie.
fn ecart(c: &Contact) -> (f32, f32) {
    let mut rx = c.bx - c.x;
    let mut ry = c.by - c.y;
    if c.vitres > 1 {
        let mut meilleur = rx.hypot(ry);
        for i in 1..c.vitres.min(4) {
            let dx = c.bx - if i == 2 { c.x } else { -c.x };
            let dy = c.by - if i == 1 { c.y } else { -c.y };
            let distance = dx.hypot(dy);
            if distance < meilleur {
                meilleur = distance;
                rx = dx;
                ry = dy;
            }
        }
    }
    (rx, ry)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_plein_coeur(b: &mut Etat, r: &mut Renvois, c: &Contact) -> Suite {
    trip_bonus_renvoi(b);
    if actif(b, Loot::ArcEnCiel as i32) {
        trip_bonus_payer(b, 2);
    }
    let (rx, ry) = ecart(c);
    trip_series(r, rx, ry, c.demi, c.x, c.y);
    let rang = r.coeurs;
    let feu = rang != 0 && rang % 5 == 0;
    let mut signal = 0;
    if rang != 0 {
        trip_bonus_payer(b, if rang > 2 { 2 } else { 1 });
        signal = 26 + 32 * ((rang - 1) % 5);
        if feu {
            let duree = &mut b.loots[Loot::Feu as usize];
            *duree = duree.max(8.0);
        }
    }
    Suite {
        rang,
        signal,
        feu,
        main_dor: rang == 10,
        zen: r.immobiles >= 6,
    }
}

#[cfg(test)]
mod tests {
    use super::{Contact, trip_plein_coeur};
    use crate::bonus::{Etat, Loot};
    use crate::secrets::Renvois;

    fn contact(bx: f32, by: f32, x: f32, y: f32, demi: f32, vitres: i32) -> Contact {
        Contact {
            bx,
            by,
            x,
            y,
            demi,
            vitres,
        }
    }

    #[test]
    fn seuil_coeur_strict() {
        let mut b = Etat::default();
        let mut r = Renvois::default();
        let suite = trip_plein_coeur(
            &mut b,
            &mut r,
            &contact(0.34 * 100.0, 0.0, 0.0, 0.0, 100.0, 1),
        );
        assert_eq!(suite.rang, 0);
        assert_eq!(suite.signal, 0);
        assert_eq!(b.eclats, 0);
        let suite = trip_plein_coeur(&mut b, &mut r, &contact(33.0, 0.0, 0.0, 0.0, 100.0, 1));
        assert_eq!(suite.rang, 1);
        assert_eq!(suite.signal, 26);
        assert_eq!(b.eclats, 1);
    }

    #[test]
    fn jumelles_et_egalite() {
        let mut b = Etat::default();
        let mut r = Renvois::default();
        // La boule passe de vitre en vitre sans déplacement du joueur.
        for (i, (x, y)) in [(80., 60.), (-80., 60.), (80., -60.), (-80., -60.)]
            .into_iter()
            .enumerate()
        {
            let suite = trip_plein_coeur(&mut b, &mut r, &contact(x, y, 80., 60., 20., 4));
            assert_eq!(suite.rang, i as i32 + 1);
            assert_eq!(r.immobiles, i as i32);
        }
        let entre = contact(0., 0., 80., 60., 20., 4);
        assert_eq!(super::ecart(&entre), (-80., -60.));
        assert_eq!(
            super::ecart(&contact(-80., -60., 80., 60., 20., 99)),
            (0., 0.)
        );
    }

    #[test]
    fn immobilite_stricte_et_zen_sans_coeur() {
        let mut b = Etat::default();
        let mut r = Renvois::default();
        // La première position sert de référence.
        let _ = trip_plein_coeur(&mut b, &mut r, &contact(500.0, 0.0, 0.0, 0.0, 20.0, 1));
        r.immobiles = 5;
        let suite = trip_plein_coeur(&mut b, &mut r, &contact(500.0, 0.0, 4.0, 0.0, 20.0, 1));
        assert_eq!(r.immobiles, 0);
        assert!(!suite.zen);
        assert_eq!(suite.signal, 0);
        r.immobiles = 5;
        let suite = trip_plein_coeur(&mut b, &mut r, &contact(500.0, 0.0, 7.9, 0.0, 20.0, 1));
        assert_eq!(r.immobiles, 6);
        assert!(suite.zen);
        assert_eq!(suite.signal, 0);
    }

    #[test]
    fn paiements_arc_en_ciel_et_coeurs() {
        let mut b = Etat::default();
        b.loots[Loot::ArcEnCiel as usize] = 12.0;
        let mut r = Renvois::default();
        // Sans cœur, seule la prime ArcEnCiel est due.
        let suite = trip_plein_coeur(&mut b, &mut r, &contact(500.0, 0.0, 0.0, 0.0, 20.0, 1));
        assert_eq!(suite.signal, 0);
        assert_eq!(b.eclats, 2);
        // Le troisième cœur rapporte deux éclats en plus de la prime.
        r.coeurs = 2;
        let suite = trip_plein_coeur(&mut b, &mut r, &contact(0.0, 0.0, 0.0, 0.0, 20.0, 1));
        assert_eq!(suite.rang, 3);
        assert_eq!(suite.signal, 90);
        assert_eq!(b.eclats, 6);
    }

    #[test]
    fn recompenses_de_serie() {
        let mut b = Etat::default();
        let mut r = Renvois::default();
        let c = contact(0., 0., 0., 0., 20., 1);
        for i in 1..=15 {
            if i == 10 {
                b.loots[Loot::Feu as usize] = 10.;
            }
            let suite = trip_plein_coeur(&mut b, &mut r, &c);
            assert_eq!(suite.rang, i);
            assert_eq!(suite.feu, matches!(i, 5 | 10 | 15));
            assert_eq!(suite.main_dor, i == 10);
            assert_eq!(suite.zen, i >= 7);
            assert_eq!(
                b.loots[Loot::Feu as usize],
                match i {
                    1..=4 => 0.,
                    5..=9 => 8.,
                    _ => 10.,
                }
            );
            if suite.feu {
                assert_eq!(suite.signal, 154);
            }
        }
    }
}
