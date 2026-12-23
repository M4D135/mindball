//! Choix d'une partie de Voyage avec capsules (`VoyageLootUI.hpp`). L'état
//! annoncé au menu est celui de [`Lecture`] : `etat`, `section` et `choix`.
use super::Partie;
use crate::depot::Lecture;
use crate::reprise::Point;

/// Fichier de reprise du client.
pub trait Depot {
    fn lire(&self) -> Lecture;
    fn sauver(&self, p: &Point) -> bool;
    /// Remplace une partie terminée, si le disque porte bien celle-là.
    fn renouveler(&self, termine: &Point, neuf: &Point) -> bool;
}
#[cfg(target_os = "macos")]
impl Depot for crate::depot_mac::Profil {
    fn lire(&self) -> Lecture {
        self.lire_v3()
    }
    fn sauver(&self, p: &Point) -> bool {
        self.sauver_v3(p)
    }
    fn renouveler(&self, termine: &Point, neuf: &Point) -> bool {
        self.renouveler_v3(termine, neuf)
    }
}

/// Reprendre une partie d'essai ne donne pas les commandes au pilote.
pub const fn pilotage_auto(demo: bool, essai: bool, manette: bool, interactif: bool) -> bool {
    demo || essai && !manette && !interactif
}

fn neuve(modele: &Partie, graine: u64) -> Option<(Partie, Point)> {
    let mut essai = Partie::new(true, modele.plateforme());
    let prete = essai.demarrer_voyage_loot(true, false, graine);
    let point = *essai.point_voyage_loot().filter(|_| prete)?;
    Some((essai, point))
}

/// Reprend la partie du disque ou en crée une. Refusé si le sas annoncé au
/// joueur n'est plus celui du disque ; `cible` reste alors intacte.
pub fn lancer(depot: &impl Depot, cible: &mut Partie, annonce: i32, graine: u64) -> bool {
    let lecture = depot.lire();
    let choix = lecture.choix();
    if choix < -1 || annonce != choix {
        return false;
    }
    if let Some(p) = &lecture.point {
        let mut essai = Partie::new(true, cible.plateforme());
        if !essai.reprendre_voyage_loot(p) {
            return false;
        }
        *cible = essai;
        return true;
    }
    match neuve(cible, graine) {
        Some((essai, p)) if depot.sauver(&p) => {
            *cible = essai;
            true
        }
        _ => false,
    }
}

/// Remplace la partie terminée `attendu`. Sans confirmation, le disque n'est
/// même pas lu.
pub fn recommencer(
    depot: &impl Depot,
    cible: &mut Partie,
    attendu: &Point,
    confirme: bool,
    graine: u64,
) -> bool {
    if !confirme {
        return false;
    }
    match neuve(cible, graine) {
        Some((essai, p)) if depot.renouveler(attendu, &p) => {
            *cible = essai;
            true
        }
        _ => false,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::infini::Plateforme;
    use crate::reprise::SECTIONS;
    use std::cell::RefCell;

    struct Memoire(RefCell<Lecture>);
    impl Memoire {
        fn poser(&self, p: &Point) -> bool {
            let texte = p.encoder().unwrap();
            *self.0.borrow_mut() = Lecture::decoder(texte.as_bytes());
            true
        }
    }
    impl Depot for Memoire {
        fn lire(&self) -> Lecture {
            *self.0.borrow()
        }
        fn sauver(&self, p: &Point) -> bool {
            self.poser(p)
        }
        fn renouveler(&self, termine: &Point, neuf: &Point) -> bool {
            self.lire().point.as_ref() == Some(termine) && self.poser(neuf)
        }
    }

    #[test]
    fn creer_reprendre_recommencer() {
        let d = Memoire(RefCell::new(Lecture::ABSENTE));
        let mut p = Partie::new(false, Plateforme::Mac);
        assert!(!lancer(&d, &mut p, 0, 7) && !p.arcade());
        assert!(lancer(&d, &mut p, -1, 7) && p.ferro());
        let mut point = d.lire().point.unwrap();
        assert_eq!(p.point_voyage_loot(), Some(&point));
        point.reprise.section = 12;
        d.poser(&point);
        assert!(!lancer(&d, &mut p, 11, 7));
        assert!(lancer(&d, &mut p, 12, 7));
        assert_eq!(p.sauvegarde_voyage().section, 12);
        point.reprise.section = SECTIONS;
        d.poser(&point);
        assert!(!lancer(&d, &mut p, -2, 7));
        assert!(!recommencer(&d, &mut p, &point, false, 8));
        assert!(recommencer(&d, &mut p, &point, true, 8));
        assert_eq!(d.lire().choix(), 0);
    }
    #[test]
    fn mains_du_joueur() {
        assert!(pilotage_auto(true, false, true, true));
        assert!(pilotage_auto(false, true, false, false));
        assert!(!pilotage_auto(false, true, false, true));
    }
}
