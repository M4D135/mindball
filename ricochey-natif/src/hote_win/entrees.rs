//! Manette et cadence (`Manette.hpp`, `HorlogePas.hpp`).
use super::systeme::{EtatManette, Systeme};
use ricochey::manette::Stick;
use ricochey::nombres::{borner, max_std, min_std};

/// `XUSER_MAX_COUNT` : aussi la source d'une manette absente.
pub const MANETTES: u32 = 4;
/// `XINPUT_GAMEPAD_*`.
pub mod bouton {
    pub const HAUT: u16 = 0x0001;
    pub const BAS: u16 = 0x0002;
    pub const GAUCHE: u16 = 0x0004;
    pub const DROITE: u16 = 0x0008;
    pub const START: u16 = 0x0010;
    pub const EPAULE_GAUCHE: u16 = 0x0100;
    pub const EPAULE_DROITE: u16 = 0x0200;
    pub const A: u16 = 0x1000;
    pub const B: u16 = 0x2000;
    pub const X: u16 = 0x4000;
    pub const Y: u16 = 0x8000;
}

/// Pas de jeu à 120 Hz dus au temps écoulé, un dixième de seconde au plus.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct HorlogePas {
    attente: f64,
}
impl HorlogePas {
    pub const PAS: f64 = 1. / 120.;
    pub fn reinitialiser(&mut self) {
        self.attente = 0.;
    }
    pub fn ajouter(&mut self, secondes: f64) {
        self.attente = min_std(0.10, self.attente + max_std(0., secondes));
    }
    pub fn prelever(&mut self) -> bool {
        if self.attente < Self::PAS {
            return false;
        }
        self.attente -= Self::PAS;
        true
    }
}

/// La première manette branchée. Sans manette, les prises ne sont sondées
/// que quatre fois par seconde.
pub struct XInput<S: Systeme> {
    systeme: S,
    bibliotheque: Option<S::XInput>,
    indice: u32,
    sonder: u64,
}
impl<S: Systeme> XInput<S> {
    pub fn ouvrir(systeme: &S) -> Self {
        let bibliotheque = ["xinput1_4.dll", "xinput9_1_0.dll"]
            .iter()
            .find_map(|dll| systeme.charger_xinput(dll));
        Self {
            systeme: systeme.clone(),
            bibliotheque,
            indice: MANETTES,
            sonder: 0,
        }
    }
    pub fn supportee(&self) -> bool {
        self.bibliotheque.is_some()
    }
    pub fn branchee(&self) -> bool {
        self.indice < MANETTES
    }
    /// État et rang de la manette, `MANETTES` sans manette.
    pub fn echantillon(&mut self) -> (EtatManette, u32) {
        let absente = (EtatManette::default(), MANETTES);
        let (s, Some(x)) = (&self.systeme, &self.bibliotheque) else {
            return absente;
        };
        if self.indice < MANETTES {
            if let Some(etat) = s.lire_xinput(x, self.indice) {
                return (etat, self.indice);
            }
            self.indice = MANETTES;
            self.sonder = s.tic().wrapping_add(125);
        }
        let maintenant = s.tic();
        if maintenant < self.sonder {
            return absente;
        }
        self.sonder = maintenant.wrapping_add(250);
        for rang in 0..MANETTES {
            if let Some(etat) = s.lire_xinput(x, rang) {
                self.indice = rang;
                return (etat, rang);
            }
        }
        absente
    }
}
impl<S: Systeme> Drop for XInput<S> {
    fn drop(&mut self) {
        if let Some(x) = self.bibliotheque.take() {
            self.systeme.liberer_xinput(x);
        }
    }
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
struct EntreePad {
    axe: Stick,
    confirme: bool,
    retour: bool,
    menu: bool,
    avance: bool,
    turbo: bool,
    titre: bool,
}
impl EntreePad {
    fn lire(p: &EtatManette) -> Self {
        let axe = |v: i16| {
            let x = f32::from(v) / if v < 0 { 32768. } else { 32767. };
            if x.abs() > 0.05 {
                ((x.abs() - 0.05) / 0.95).copysign(x)
            } else {
                0.
            }
        };
        let b = |masque| p.boutons & masque != 0;
        let croix = |masque| f32::from(u8::from(b(masque)));
        let somme = |a, c, plus, moins| {
            let v = axe(a) + axe(c) + croix(plus) - croix(moins);
            f64::from(borner(v, -1., 1.))
        };
        Self {
            axe: Stick {
                x: somme(p.gauche[0], p.droite[0], bouton::DROITE, bouton::GAUCHE),
                y: somme(p.gauche[1], p.droite[1], bouton::HAUT, bouton::BAS),
            },
            confirme: b(bouton::A),
            retour: b(bouton::B),
            menu: b(bouton::START),
            avance: b(bouton::EPAULE_DROITE) || p.gachette_droite >= 128,
            turbo: b(bouton::X) || b(bouton::EPAULE_GAUCHE) || p.gachette_gauche >= 128,
            titre: b(bouton::Y),
        }
    }
}

/// Ce que la manette vient de demander.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Gestes {
    pub axe: Stick,
    pub nouveau_a: bool,
    pub nouveau_b: bool,
    pub nouveau_menu: bool,
    pub nouveau_y: bool,
    pub nouvelle_action: bool,
    pub nouvelle_visee: bool,
    pub avance: bool,
    pub turbo: bool,
    pub service: bool,
    pub visee: bool,
    pub disponible: bool,
    pub direction: i32,
}

/// Transforme les états successifs en gestes. Ce qui était tenu avant un
/// changement d'écran, de manette ou de fenêtre n'agit qu'après relâchement.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct EvenementsPad {
    source: u32,
    ancien: EntreePad,
    arme: bool,
    bloque_a: bool,
    bloque_b: bool,
    bloque_avance: bool,
    bloque_turbo: bool,
    bloque_visee: bool,
    derniere_direction: i32,
}
impl Default for EvenementsPad {
    fn default() -> Self {
        Self {
            source: MANETTES,
            ancien: EntreePad::default(),
            arme: false,
            bloque_a: false,
            bloque_b: false,
            bloque_avance: false,
            bloque_turbo: false,
            bloque_visee: false,
            derniere_direction: 0,
        }
    }
}
fn direction(v: Stick) -> i32 {
    if v.x.abs() >= v.y.abs() {
        i32::from(v.x > 0.55) - i32::from(v.x < -0.55)
    } else {
        i32::from(v.y < -0.55) - i32::from(v.y > 0.55)
    }
}
impl EvenementsPad {
    pub fn proteger(&mut self) {
        let a = self.ancien;
        self.bloque_a |= a.confirme;
        self.bloque_b |= a.retour;
        self.bloque_avance |= a.avance;
        self.bloque_turbo |= a.turbo;
        self.bloque_visee |= a.axe.intention();
    }
    pub fn actualiser(&mut self, etat: &EtatManette, id: u32, active: bool) -> Gestes {
        let p = EntreePad::lire(etat);
        if id >= MANETTES || !active || id != self.source || !self.arme {
            *self = Self {
                source: id,
                ancien: p,
                arme: active && id < MANETTES,
                bloque_a: p.confirme,
                bloque_b: p.retour,
                bloque_avance: p.avance,
                bloque_turbo: p.turbo,
                bloque_visee: p.axe.intention(),
                derniere_direction: direction(p.axe),
            };
            return Gestes::default();
        }
        let ancien = self.ancien;
        self.bloque_a &= p.confirme;
        self.bloque_b &= p.retour;
        self.bloque_avance &= p.avance;
        self.bloque_turbo &= p.turbo;
        self.bloque_visee &= p.axe.intention();
        let mut d = if self.bloque_visee {
            0
        } else {
            direction(p.axe)
        };
        // Entre deux seuils, la direction tenue le reste.
        if !self.bloque_visee && d == 0 && max_std(p.axe.x.abs(), p.axe.y.abs()) > 0.40 {
            d = self.derniere_direction;
        }
        let nouvelle = d != 0 && d != self.derniere_direction;
        self.derniere_direction = d;
        let axe = if self.bloque_visee {
            Stick::default()
        } else {
            p.axe
        };
        let nouveau_a = p.confirme && !ancien.confirme && !self.bloque_a;
        let nouvelle_avance = p.avance && !ancien.avance && !self.bloque_avance;
        let nouveau_turbo = p.turbo && !ancien.turbo && !self.bloque_turbo;
        self.ancien = p;
        Gestes {
            axe,
            nouveau_a,
            nouveau_b: p.retour && !ancien.retour && !self.bloque_b,
            nouveau_menu: p.menu && !ancien.menu,
            nouveau_y: p.titre && !ancien.titre,
            nouvelle_action: nouvelle_avance || nouveau_turbo,
            nouvelle_visee: axe.intention() && !ancien.axe.intention(),
            avance: p.confirme && !self.bloque_a || p.avance && !self.bloque_avance,
            turbo: p.retour && !self.bloque_b || p.turbo && !self.bloque_turbo,
            service: nouveau_a || nouvelle_avance,
            visee: axe.intention(),
            disponible: true,
            direction: if nouvelle { d } else { 0 },
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn cadence_bornee_a_un_dixieme() {
        let mut h = HorlogePas::default();
        h.ajouter(f64::NAN);
        h.ajouter(-3.);
        assert!(!h.prelever());
        h.ajouter(5.);
        let mut pas = 0;
        while h.prelever() {
            pas += 1;
        }
        assert!((11..=12).contains(&pas));
        h.ajouter(HorlogePas::PAS);
        h.reinitialiser();
        assert!(!h.prelever());
    }

    #[test]
    fn rien_de_tenu_n_agit_a_l_arrivee() {
        let mut e = EvenementsPad::default();
        let tenu = EtatManette {
            boutons: bouton::A | bouton::START,
            gachette_droite: 255,
            ..EtatManette::default()
        };
        assert_eq!(e.actualiser(&tenu, 0, true), Gestes::default());
        let g = e.actualiser(&tenu, 0, true);
        assert!(g.disponible && !g.nouveau_a && !g.avance && !g.service);
        e.actualiser(&EtatManette::default(), 0, true);
        let g = e.actualiser(&tenu, 0, true);
        assert!(g.nouveau_a && g.nouveau_menu && g.avance && g.service);
        // Un écran nouveau retient ce qui est encore tenu.
        e.proteger();
        assert!(!e.actualiser(&tenu, 0, true).avance);
    }

    #[test]
    fn la_croix_ne_se_repete_pas() {
        let mut e = EvenementsPad::default();
        e.actualiser(&EtatManette::default(), 2, true);
        let droite = EtatManette {
            boutons: bouton::DROITE,
            ..EtatManette::default()
        };
        assert_eq!(e.actualiser(&droite, 2, true).direction, 1);
        assert_eq!(e.actualiser(&droite, 2, true).direction, 0);
    }
}
