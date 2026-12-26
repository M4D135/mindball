//! Clavier, souris et manette du joueur (`Mac.mm`).
//!
//! Les positions sont en points depuis le coin haut gauche de la vue. Une
//! méthode qui rend faux laisse l'évènement à macOS.
use super::etats::Application;
use super::systeme::Systeme;
use crate::menu_mac::{Action, Clic, Ecran, Etat};
use ricochey::manette::Stick;
use ricochey::nombres::{borner, max_std};
use ricochey::partie::souris;
use ricochey::simulation::Commandes;

/// Commandes tenues à la souris et au clavier.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Clavier {
    pub avance: bool,
    pub boost: bool,
    /// Relance d'une balle collée, consommée par le premier pas.
    pub lance: bool,
    pub avance_touche: bool,
    pub boost_touche: bool,
    pub gauche: bool,
    pub droite: bool,
    pub haut: bool,
    pub bas: bool,
}
/// Position du pointeur, de 0 à 1 dans la vue.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Souris {
    pub position: [f64; 2],
    /// Dernier point qui a compté comme un geste, en points.
    pub derniere: [f64; 2],
    pub reperee: bool,
}
impl Default for Souris {
    fn default() -> Self {
        Self {
            position: [0.5; 2],
            derniere: [0.; 2],
            reperee: false,
        }
    }
}

/// Valeurs brutes d'un profil complet de GameController.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Manette {
    pub gauche: [f32; 2],
    pub droite: [f32; 2],
    pub croix: [f32; 2],
    pub a: bool,
    pub b: bool,
    pub x: bool,
    pub menu: bool,
    pub epaules: [bool; 2],
    pub gachettes: [f32; 2],
}
/// Ce que le jeu en retient.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct EntreePad {
    pub axe: Stick,
    pub a: bool,
    pub b: bool,
    pub menu: bool,
    pub avance: bool,
    pub boost: bool,
}
impl From<Manette> for EntreePad {
    fn from(m: Manette) -> Self {
        // Zone morte de 5 %, puis pleine course.
        let axe = |x: f32| {
            let v = x.abs();
            if v > 0.05 {
                ((v - 0.05) / 0.95).copysign(x)
            } else {
                0.
            }
        };
        let somme = |i: usize| f64::from(axe(m.gauche[i]) + axe(m.droite[i]) + m.croix[i]);
        Self {
            axe: Stick {
                x: somme(0),
                y: somme(1),
            },
            a: m.a,
            b: m.b,
            menu: m.menu,
            avance: m.epaules[1] || m.gachettes[1] > 0.5,
            boost: m.x || m.epaules[0] || m.gachettes[0] > 0.5,
        }
    }
}
/// Manette d'une image à l'autre.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Pad {
    /// Appareil suivi, pour ignorer l'image d'un branchement.
    pub appareil: Option<usize>,
    /// Le stick pilote la raquette à la place de la souris.
    pub active: bool,
    pub avance: bool,
    pub boost: bool,
    pub brut: Stick,
    pub lisse: Stick,
    ancien: EntreePad,
    ancienne_visee: bool,
    ancienne_direction: i32,
    /// Bouton déjà enfoncé dans un menu : sans effet en vol avant d'être
    /// relâché.
    retenir_a: bool,
    retenir_b: bool,
}
impl Pad {
    pub(super) fn centrer(self) -> Self {
        Self {
            lisse: Stick::default(),
            ..self
        }
    }
    fn retenir(&mut self, p: &EntreePad) {
        self.retenir_a |= p.a;
        self.retenir_b |= p.b;
    }
}

/// Une touche enfoncée ou relâchée.
#[derive(Clone, Copy, Debug)]
pub struct Touche<'a> {
    pub code: u16,
    pub repetee: bool,
    pub majuscule: bool,
    /// Commande, Contrôle ou Option.
    pub raccourci: bool,
    /// `charactersIgnoringModifiers`.
    pub lettres: &'a str,
}
/// Codes matériels des touches d'AppKit.
mod code {
    pub const ENTREE: u16 = 36;
    pub const TABULATION: u16 = 48;
    pub const ESPACE: u16 = 49;
    pub const ECHAP: u16 = 53;
    pub const ENTREE_PAVE: u16 = 76;
    pub const GAUCHE: u16 = 123;
    pub const DROITE: u16 = 124;
    pub const BAS: u16 = 125;
    pub const HAUT: u16 = 126;
}

impl<S: Systeme> Application<S> {
    pub(super) fn relacher_clavier(&self) {
        self.clavier.set(Clavier::default());
    }
    fn tenir(&self, f: impl FnOnce(&mut Clavier)) {
        let mut c = self.clavier.get();
        f(&mut c);
        self.clavier.set(c);
    }
    /// La souris ou le clavier reprend la raquette.
    fn lacher_manette(&self) {
        self.pad.update(|p| Pad { active: false, ..p });
    }
    pub(super) fn arreter_manette(&self) {
        self.lacher_manette();
        self.pad.update(Pad::centrer);
    }

    // --- Souris ------------------------------------------------------------------
    fn poser_souris(&self, x: f64, y: f64) {
        let (largeur, hauteur) = self.systeme.taille();
        self.souris.update(|s| Souris {
            position: [x / max_std(1., largeur), y / max_std(1., hauteur)],
            ..s
        });
        self.arreter_manette();
    }
    pub fn souris_bougee(&self, x: f64, y: f64) {
        let s = self.souris.get();
        if !s.reperee || (x - s.derniere[0]).abs() > 4. || (y - s.derniere[1]).abs() > 4. {
            self.souris.set(Souris {
                derniere: [x, y],
                reperee: true,
                ..s
            });
            if !self.presentation() {
                self.geste_attract();
            }
        }
        self.poser_souris(x, y);
    }
    /// Bouton gauche ou droit tenu.
    pub fn souris_glissee(&self, x: f64, y: f64) {
        if !self.presentation() && !self.geste_attract() {
            self.poser_souris(x, y);
        }
    }
    pub fn bouton_gauche(&self, x: f64, y: f64) {
        if self.geste_attract() {
            return; // Un clic volontaire ramène au titre.
        }
        self.menu.borrow_mut().effacer_focus();
        self.poser_souris(x, y);
        let c = self.menu.borrow_mut().presser(x, y);
        if c.action != Action::Aucune {
            self.agir(c);
        } else if self.etat.get().ecran == Ecran::Jeu {
            self.tenir(|c| (c.avance, c.lance) = (true, true));
        }
    }
    pub fn bouton_gauche_relache(&self) {
        self.menu.borrow_mut().relacher();
        self.tenir(|c| c.avance = false);
    }
    pub fn bouton_droit(&self) {
        if !self.presentation() && !self.geste_attract() {
            self.tenir(|c| c.boost = true);
        }
    }
    pub fn bouton_droit_relache(&self) {
        self.tenir(|c| c.boost = false);
    }
    pub fn autre_bouton(&self) {
        if !self.presentation() {
            self.geste_attract();
        }
    }
    pub fn molette(&self) -> bool {
        self.presentation() || self.geste_attract()
    }

    // --- Clavier ------------------------------------------------------------------
    pub fn touche(&self, t: &Touche) -> bool {
        use Action as A;
        use Ecran as E;
        if self.presentation() {
            if t.code == code::ECHAP && !t.repetee {
                self.geste_attract();
                self.touche_demo.set(Some(t.code));
                return true;
            }
            return !t.raccourci;
        }
        if t.repetee && self.touche_demo.get() == Some(t.code) {
            return true;
        }
        if self.geste_attract() {
            self.touche_demo.set(Some(t.code));
            return true;
        }
        // Les raccourcis de macOS et les boutons d'une boîte de confirmation
        // gardent leur clavier.
        if t.raccourci || self.systeme.feuille() {
            return false;
        }
        let ecran = self.etat.get().ecran;
        let en_jeu = ecran == E::Jeu;
        let fleche = |sens: i32, poser: fn(&mut Clavier)| {
            if ecran == E::Titre {
                self.menu.borrow_mut().effacer_focus();
                self.changer(|e| e.orienter_vol(sens));
            } else if en_jeu {
                self.tenir(poser);
                self.lacher_manette();
            }
        };
        let avancer = || {
            self.tenir(|c| {
                c.avance_touche = true;
                c.lance |= !t.repetee;
            });
        };
        match t.code {
            code::TABULATION => {
                if !t.repetee {
                    let sens = if t.majuscule { -1 } else { 1 };
                    let vol = self.etat.get().vol;
                    self.menu.borrow_mut().tabuler(ecran, sens, vol);
                }
            }
            code::ECHAP => {
                self.menu.borrow_mut().effacer_focus();
                match ecran {
                    E::Jeu => self.faire(A::Pause),
                    E::Pause => self.faire(A::Reprendre),
                    E::Aide => self.faire(A::Retour),
                    _ => self.changer(|e| e.ecran = E::Titre),
                }
            }
            code::ENTREE | code::ENTREE_PAVE => {
                if !t.repetee && !self.activer_focus() && ecran == E::Titre {
                    self.agir(self.etat.get().confirmer_vol());
                }
            }
            code::ESPACE if en_jeu => avancer(),
            code::ESPACE => {
                if !t.repetee {
                    self.activer_focus();
                }
            }
            code::GAUCHE => fleche(-1, |c| c.gauche = true),
            code::DROITE => fleche(1, |c| c.droite = true),
            code::BAS => fleche(1, |c| c.bas = true),
            code::HAUT => fleche(-1, |c| c.haut = true),
            _ => match t.lettres.to_lowercase().as_str() {
                "q" if en_jeu => avancer(),
                "s" if en_jeu => self.tenir(|c| c.boost_touche = true),
                "d" => {
                    if !t.repetee {
                        self.faire(A::Orientation);
                    }
                }
                "u" if !t.repetee => self.faire(A::MiseAJour),
                _ => return false,
            },
        }
        true
    }
    /// Valide la commande choisie au clavier, s'il y en a une.
    fn activer_focus(&self) -> bool {
        let choix = self.focus();
        self.agir(choix);
        choix.action != Action::Aucune
    }
    pub(super) fn focus(&self) -> Clic {
        self.menu.borrow().confirmer_focus(self.etat.get().ecran)
    }
    pub fn touche_relachee(&self, t: &Touche) -> bool {
        if self.touche_demo.get() == Some(t.code) {
            self.touche_demo.set(None);
            return true;
        }
        let lettre = t.lettres.to_lowercase();
        let relacher: fn(&mut Clavier) = match t.code {
            code::ESPACE => |c| c.avance_touche = false,
            _ if lettre == "q" => |c| c.avance_touche = false,
            _ if lettre == "s" => |c| c.boost_touche = false,
            code::GAUCHE => |c| c.gauche = false,
            code::DROITE => |c| c.droite = false,
            code::BAS => |c| c.bas = false,
            code::HAUT => |c| c.haut = false,
            _ => return false,
        };
        self.tenir(relacher);
        true
    }

    // --- Manette ------------------------------------------------------------------
    /// Lit la manette au début d'une image.
    pub(super) fn lire_manette(&self) {
        let lue = self.systeme.manette();
        let appareil = lue.map(|(id, _)| id);
        let branchement = appareil != self.pad.get().appareil;
        self.pad.update(|p| Pad { appareil, ..p });
        let Some((_, manette)) = lue else {
            return self.router_manette(EntreePad::default(), false);
        };
        let s = &self.systeme;
        let active = !branchement && s.fenetre_active() && !s.feuille();
        self.router_manette(manette.into(), active);
    }
    pub(super) fn router_manette(&self, p: EntreePad, active: bool) {
        use Action as A;
        use Ecran as E;
        let avant = self.pad.get();
        let brut = if active {
            Stick {
                x: borner(p.axe.x, -1., 1.),
                y: borner(p.axe.y, -1., 1.),
            }
        } else {
            Stick::default()
        };
        let visee = brut.intention();
        let action = p.avance || p.boost;
        let a = p.a && !avant.ancien.a;
        let b = p.b && !avant.ancien.b;
        let pause = p.menu && !avant.ancien.menu;
        let ancienne_action = avant.ancien.avance || avant.ancien.boost;
        let mut direction = Etat::direction_vol(brut.x, brut.y);
        // Le stick doit repasser sous 40 % avant de se répéter dans le même
        // sens : un axe qui oscille autour de 55 % n'avance qu'une fois.
        if direction == 0 && max_std(brut.x.abs(), brut.y.abs()) > 0.40 {
            direction = avant.ancienne_direction;
        }
        let naviguer = direction != 0 && direction != avant.ancienne_direction;
        let mut pad = Pad {
            avance: false,
            boost: false,
            brut,
            ancien: p,
            ancienne_visee: visee,
            ancienne_direction: direction,
            retenir_a: avant.retenir_a && p.a,
            retenir_b: avant.retenir_b && p.b,
            ..avant
        };
        if !active {
            (pad.retenir_a, pad.retenir_b) = (p.a, p.b);
            (pad.active, pad.lisse) = (false, Stick::default());
            return self.pad.set(pad);
        }
        let etat = self.etat.get();
        let depart = etat.ecran;
        if depart != E::Jeu {
            pad.retenir(&p);
        }
        if etat.demo {
            // Une dérive du stick ou une gâchette ne quitte pas la
            // présentation, ni le bouton qui vient de la lancer.
            let quitter = if self.presentation() {
                b || pause
            } else {
                a || b
                    || pause
                    || (action && !ancienne_action)
                    || naviguer
                    || (visee && !avant.ancienne_visee)
            };
            if quitter {
                pad.retenir(&p);
            }
            self.pad.set(pad);
            if quitter {
                self.geste_attract();
            }
            return;
        }
        if depart == E::Jeu {
            if pause {
                pad.retenir(&p);
            } else {
                pad.active |= visee;
                pad.avance = p.avance || (p.a && !pad.retenir_a);
                pad.boost = p.boost || (p.b && !pad.retenir_b);
            }
            self.pad.set(pad);
            if pause {
                self.faire(A::Pause);
            }
            return;
        }
        self.pad.set(pad);
        if b || (pause && depart == E::Pause) {
            self.menu.borrow_mut().effacer_focus();
            match depart {
                E::Pause => self.faire(A::Reprendre),
                E::Titre => {}
                _ => self.faire(A::Retour),
            }
            return;
        }
        if naviguer {
            let mut menu = self.menu.borrow_mut();
            // Le vol déjà affiché sert de point de départ : droite ou bas
            // avance réellement d'une case.
            if depart == E::Titre && menu.confirmer_focus(depart).action == A::Aucune {
                menu.tabuler(depart, 1, etat.vol);
            }
            menu.tabuler(depart, direction, etat.vol);
            if depart == E::Titre {
                match menu.confirmer_focus(depart).action {
                    A::Infini => self.changer(|e| e.orienter_vol(1)),
                    A::Arcade | A::NouveauVoyage => self.changer(|e| e.orienter_vol(-1)),
                    _ => {}
                }
            }
        }
        if a {
            let choix = self.menu.borrow().confirmer_focus(depart);
            if choix.action != A::Aucune {
                self.agir(choix);
            } else if depart == E::Titre {
                self.agir(self.etat.get().confirmer_vol());
            } else if depart == E::Pause {
                self.faire(A::Reprendre);
            }
        }
    }

    /// Commandes d'un pas : manette, flèches ou souris.
    pub(super) fn commandes(&self, c: &mut Commandes) {
        let sensibilite = self.reglages.borrow().sensibilite;
        let mut pad = self.pad.get();
        let k = self.clavier.get();
        if pad.active {
            pad.lisse = pad.lisse.suivre(pad.brut.courbe(), 1. / 120.);
            self.pad.set(pad);
            let gain = |x: f64| (x * f64::from(Stick::GAIN) * f64::from(sensibilite)) as f32;
            (c.x, c.y) = (gain(pad.lisse.x), gain(pad.lisse.y));
        } else if k.gauche || k.droite || k.haut || k.bas {
            let sens = |plus, moins| f32::from(i8::from(plus) - i8::from(moins)) * sensibilite;
            (c.x, c.y) = (sens(k.droite, k.gauche), sens(k.haut, k.bas));
        } else {
            let [x, y] = self.souris.get().position;
            souris(c, x, y, 1., 1.);
        }
        c.avance = k.avance || k.avance_touche || pad.avance;
        c.turbo = k.boost || k.boost_touche || pad.boost;
        c.lancer = k.lance;
        self.tenir(|k| k.lance = false);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn manette_lue() {
        let m = Manette {
            gauche: [0.05, -1.],
            droite: [0.525, 0.04],
            croix: [1., 0.],
            gachettes: [0.5, 0.51],
            ..Manette::default()
        };
        let p = EntreePad::from(m);
        // La zone morte s'enlève par stick, avant la somme.
        assert_eq!(p.axe.x, f64::from((0.525f32 - 0.05) / 0.95 + 1.));
        assert_eq!(p.axe.y, -1.);
        assert!(p.avance && !p.boost);
        let p = EntreePad::from(Manette {
            epaules: [true, false],
            ..m
        });
        assert!(p.boost);
    }
}
