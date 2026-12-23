//! Règles communes des sauvegardes sur disque. Les deux clients écrivent les
//! mêmes fichiers, mais n'acceptent pas les mêmes successions de points :
//! les décisions propres à chacun se trouvent ici, sans accès au disque.
use crate::{
    reprise::{Point, Reprise, SECTIONS},
    route_voyage::EtatV3,
};
pub mod win32;

pub const PROFIL: &str = "Profil.plist";
pub const SCORES: &str = "Scores-FERRO2.txt";
pub const VOYAGE_V1: &str = "Voyage-Prisme.sauve";
pub const VOYAGE_V2: &str = "Voyage-Prisme-FERRO2.sauve";
pub const VOYAGE_V3: &str = "Voyage-Prisme-Loot3.sauve";
/// Plan de collecte de toute nouvelle partie (`voyage::loot::revision`).
pub const PLAN: u32 = 2;

pub fn archive(graine: u64) -> String {
    format!("Voyage-Prisme-Loot3-Archive-{graine:016x}.sauve")
}
pub fn terminee(r: &Reprise) -> bool {
    r.section == SECTIONS
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Lecture {
    pub etat: EtatV3,
    pub point: Option<Point>,
}
impl Lecture {
    pub const ABSENTE: Self = Self {
        etat: EtatV3::Absent,
        point: None,
    };
    pub const INVALIDE: Self = Self {
        etat: EtatV3::Invalide,
        point: None,
    };
    pub fn decoder(octets: &[u8]) -> Self {
        let Some(p) = std::str::from_utf8(octets).ok().and_then(Point::decoder) else {
            return Self::INVALIDE;
        };
        Self {
            etat: if terminee(&p.reprise) {
                EtatV3::Termine
            } else {
                EtatV3::Actif
            },
            point: Some(p),
        }
    }
    /// Sas annoncé au joueur, -1 sans partie en cours (VoyageLootUI.hpp).
    pub fn section(&self) -> i32 {
        match (self.etat, self.point) {
            (EtatV3::Actif, Some(p)) => p.reprise.section,
            _ => -1,
        }
    }
    /// `choix` de VoyageLootUI.hpp : -1 sans partie, -2 si elle est terminée
    /// ou illisible.
    pub fn choix(&self) -> i32 {
        match self.etat {
            EtatV3::Absent | EtatV3::Actif => self.section(),
            EtatV3::Termine | EtatV3::Invalide => -2,
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Suite {
    Refuser,
    /// Le point est déjà sur disque.
    Garder,
    Creer,
    Remplacer,
}
/// Mac : le client ne fournit pas le point précédent. Un même sas peut être
/// réécrit, une partie terminée ne l'est jamais.
pub fn suite_mac(ancien: &Lecture, p: &Point) -> Suite {
    match (ancien.etat, ancien.point) {
        (EtatV3::Invalide, _) => Suite::Refuser,
        (_, None) if p.plan == PLAN => Suite::Creer,
        (_, None) => Suite::Refuser,
        (_, Some(a))
            if a.graine != p.graine
                || a.plan != p.plan
                || a.reprise.section > p.reprise.section
                || a.reprise.tick > p.reprise.tick =>
        {
            Suite::Refuser
        }
        (EtatV3::Termine, Some(a)) if a == *p => Suite::Garder,
        (EtatV3::Termine, _) => Suite::Refuser,
        _ => Suite::Remplacer,
    }
}
/// Windows : le disque doit porter exactement le point attendu, le sas et le
/// temps avancent strictement et une création part du début.
pub fn suite_windows(actuel: &Lecture, p: &Point, attendu: Option<&Point>) -> Suite {
    if matches!(actuel.etat, EtatV3::Invalide | EtatV3::Termine) || actuel.point.as_ref() != attendu
    {
        return Suite::Refuser;
    }
    let accepte = match attendu {
        Some(a) => {
            a.graine == p.graine
                && a.plan == p.plan
                && p.reprise.section > a.reprise.section
                && p.reprise.tick > a.reprise.tick
        }
        None => depart(p),
    };
    match (accepte, attendu) {
        (false, _) => Suite::Refuser,
        (true, None) => Suite::Creer,
        (true, Some(_)) => Suite::Remplacer,
    }
}
fn depart(p: &Point) -> bool {
    p.plan == PLAN
        && p.reprise
            == Reprise {
                bareme: 2,
                ..Default::default()
            }
}
/// Une partie terminée laisse la place à un départ d'une autre graine.
pub fn renouvelable(termine: &Point, neuf: &Point) -> bool {
    terminee(&termine.reprise) && termine.graine != neuf.graine && depart(neuf)
}

#[cfg(test)]
mod tests {
    use super::*;
    fn point(section: i32, tick: i64) -> Point {
        let mut p = Point::nouvelle(true, false, 0x0123_4567_89ab_cdef).unwrap();
        (p.reprise.section, p.reprise.tick) = (section, tick);
        p
    }
    fn lu(p: &Point) -> Lecture {
        Lecture::decoder(p.encoder().unwrap().as_bytes())
    }
    #[test]
    fn quatre_etats_distincts() {
        assert_eq!(lu(&point(5, 9)).etat, EtatV3::Actif);
        assert_eq!(lu(&point(5, 9)).section(), 5);
        assert_eq!(lu(&point(SECTIONS, 9)).etat, EtatV3::Termine);
        assert_eq!(lu(&point(SECTIONS, 9)).section(), -1);
        assert_eq!(
            [lu(&point(5, 9)), lu(&point(SECTIONS, 9)), Lecture::ABSENTE].map(|l| l.choix()),
            [5, -2, -1]
        );
        assert_eq!(Lecture::decoder(b"\xff"), Lecture::INVALIDE);
        assert_eq!(
            archive(point(0, 0).graine),
            "Voyage-Prisme-Loot3-Archive-0123456789abcdef.sauve"
        );
    }
    #[test]
    fn les_deux_clients_n_acceptent_pas_les_memes_suites() {
        let (a, b, fin) = (point(5, 9), point(6, 10), point(SECTIONS, 20));
        assert_eq!(suite_mac(&lu(&a), &a), Suite::Remplacer);
        assert_eq!(suite_windows(&lu(&a), &a, Some(&a)), Suite::Refuser);
        assert_eq!(suite_mac(&Lecture::ABSENTE, &a), Suite::Creer);
        assert_eq!(suite_windows(&Lecture::ABSENTE, &a, None), Suite::Refuser);
        assert_eq!(suite_windows(&lu(&a), &b, Some(&a)), Suite::Remplacer);
        assert_eq!(suite_windows(&lu(&b), &b, Some(&a)), Suite::Refuser);
        // Une partie terminée n'est jamais réécrite.
        assert_eq!(suite_mac(&lu(&fin), &fin), Suite::Garder);
        assert_eq!(suite_windows(&lu(&fin), &fin, Some(&fin)), Suite::Refuser);
        let mut neuf = point(0, 0);
        assert!(!renouvelable(&fin, &neuf));
        neuf.graine = 1;
        assert!(renouvelable(&fin, &neuf) && !renouvelable(&a, &neuf));
    }
}
