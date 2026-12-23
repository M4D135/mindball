//! Couloir courbe en volume (`TrajetCouloir.hpp`), sans changer l'espace de
//! jeu. Centimètres ; x à droite, y en haut, `s` le long de la ligne centrale.
use crate::nombres::{borner, max_std, sinus_cosinus};
use crate::volumes::P;
use std::f64::consts::PI;

const fn point(x: f64, y: f64, z: f64) -> P {
    P { x, y, z }
}
fn plus(a: P, b: P) -> P {
    point(a.x + b.x, a.y + b.y, a.z + b.z)
}
fn moins(a: P, b: P) -> P {
    point(a.x - b.x, a.y - b.y, a.z - b.z)
}
fn fois(a: P, k: f64) -> P {
    point(a.x * k, a.y * k, a.z * k)
}
fn scalaire(a: P, b: P) -> f64 {
    a.x * b.x + a.y * b.y + a.z * b.z
}

#[derive(Clone, Copy, Debug)]
pub struct Repere {
    pub centre: P,
    pub droite: P,
    pub haut: P,
    pub avant: P,
}
impl Default for Repere {
    fn default() -> Self {
        Self {
            centre: point(0., 0., 0.),
            droite: point(1., 0., 0.),
            haut: point(0., 1., 0.),
            avant: point(0., 0., 1.),
        }
    }
}
impl Repere {
    pub fn monde(&self, x: f64, y: f64) -> P {
        plus(plus(self.centre, fois(self.droite, x)), fois(self.haut, y))
    }
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Sens {
    Droit,
    Gauche,
    Droite,
    Haut,
    Bas,
}
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Curseur {
    pub section: usize,
    pub s: f64,
}
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Mouvement {
    pub arrivee: Curseur,
    /// Part du déplacement qui dépasse un bout du trajet.
    pub reste: f64,
}
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Local {
    pub x: f64,
    pub y: f64,
    pub s: f64,
}
/// Les deux exceptions de l'original.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Refus {
    /// Valeur invalide ou hors du trajet.
    Valeur,
    /// Section absente.
    Section,
}

#[derive(Clone, Copy)]
struct Section {
    entree: Repere,
    depart: f64,
    longueur: f64,
    angle: f64,
    sens: Sens,
}
#[derive(Clone)]
pub struct Trajet {
    sections: Vec<Section>,
    bout: Repere,
    total: f64,
    demi_x: f64,
    demi_y: f64,
}

/// Profil quintique, de courbure nulle aux deux bouts.
fn douceur(u: f64) -> f64 {
    u * u * u * (10. + u * (-15. + 6. * u))
}
fn horizontal(s: Sens) -> bool {
    matches!(s, Sens::Gauche | Sens::Droite)
}
/// Pente maximale de `douceur`.
const PENTE: f64 = 1.875;
/// Part du rayon de courbure que le couloir peut occuper sans se replier.
const MARGE: f64 = 0.45;

impl Section {
    fn repere(&self, s: f64) -> Repere {
        let u = s / self.longueur;
        let q = &self.entree;
        if self.angle == 0. {
            return Repere {
                centre: plus(q.centre, fois(q.avant, s)),
                ..*q
            };
        }
        let travers = if horizontal(self.sens) {
            q.droite
        } else {
            q.haut
        };
        // Gauss-Legendre à seize points : `s` reste une longueur d'arc.
        const NOEUDS: [(f64, f64); 8] = [
            (0.09501250983763744, 0.1894506104550685),
            (0.2816035507792589, 0.1826034150449236),
            (0.4580167776572274, 0.1691565193950025),
            (0.6178762444026437, 0.1495959888165767),
            (0.755404408355003, 0.1246289712555339),
            (0.8656312023878317, 0.0951585116824928),
            (0.9445750230732326, 0.0622535239386479),
            (0.9894009349916499, 0.0271524594117541),
        ];
        let (mut f, mut t) = (0., 0.);
        for (noeud, poids) in NOEUDS {
            for signe in [-1., 1.] {
                let angle = self.angle * douceur(u * 0.5 * (1. + signe * noeud));
                let (sin, cos) = sinus_cosinus(angle);
                f += poids * cos;
                t += poids * sin;
            }
        }
        let (b, c) = sinus_cosinus(self.angle * douceur(u));
        let corde = plus(fois(q.avant, f), fois(travers, t));
        let tourne = moins(fois(travers, c), fois(q.avant, b));
        let (droite, haut) = if horizontal(self.sens) {
            (tourne, q.haut)
        } else {
            (q.droite, tourne)
        };
        Repere {
            centre: plus(q.centre, fois(corde, s * 0.5)),
            droite,
            haut,
            avant: plus(fois(q.avant, c), fois(travers, b)),
        }
    }
}

impl Trajet {
    pub fn new(demi_x: f64, demi_y: f64) -> Result<Self, Refus> {
        let utile = |x: f64| x.is_finite() && x > 0.;
        if !utile(demi_x) || !utile(demi_y) {
            return Err(Refus::Valeur);
        }
        Ok(Self {
            sections: Vec::new(),
            bout: Repere::default(),
            total: 0.,
            demi_x,
            demi_y,
        })
    }
    /// Ajoute une section au bout du trajet. L'angle, en degrés, est nul en
    /// ligne droite, sinon entre 0 et 90.
    pub fn ajouter(&mut self, longueur: f64, sens: Sens, degres: f64) -> Result<(), Refus> {
        let total = self.total + longueur;
        let angle_permis = if sens == Sens::Droit {
            degres == 0.
        } else {
            degres > 0. && degres <= 90.
        };
        if !longueur.is_finite()
            || longueur <= 0.
            || !total.is_finite()
            || total <= self.total
            || !angle_permis
        {
            return Err(Refus::Valeur);
        }
        let angle = degres * PI / 180.;
        let demi = if horizontal(sens) {
            self.demi_x
        } else {
            self.demi_y
        };
        // Trop serré, le mur intérieur se replierait.
        if PENTE * angle / longueur * demi > MARGE {
            return Err(Refus::Valeur);
        }
        let signe = if matches!(sens, Sens::Gauche | Sens::Bas) {
            -1.
        } else {
            1.
        };
        let q = Section {
            entree: self.bout,
            depart: self.total,
            longueur,
            angle: signe * angle,
            sens,
        };
        self.bout = q.repere(longueur);
        self.sections.push(q);
        self.total = total;
        Ok(())
    }
    pub fn nombre(&self) -> usize {
        self.sections.len()
    }
    pub fn courbure_max(&self) -> f64 {
        self.sections
            .iter()
            .fold(0., |k, q| max_std(k, PENTE * q.angle.abs() / q.longueur))
    }
    pub fn longueur(&self) -> f64 {
        self.total
    }
    fn section(&self, i: usize) -> Result<&Section, Refus> {
        self.sections.get(i).ok_or(Refus::Section)
    }
    pub fn longueur_section(&self, i: usize) -> Result<f64, Refus> {
        Ok(self.section(i)?.longueur)
    }
    fn placer(&self, c: Curseur) -> Result<&Section, Refus> {
        let q = self.section(c.section)?;
        let dedans = (0. ..=q.longueur).contains(&c.s);
        dedans.then_some(q).ok_or(Refus::Valeur)
    }
    pub fn abscisse(&self, c: Curseur) -> Result<f64, Refus> {
        Ok(self.placer(c)?.depart + c.s)
    }
    pub fn repere(&self, c: Curseur) -> Result<Repere, Refus> {
        Ok(self.placer(c)?.repere(c.s))
    }
    /// Un raccord appartient à la section qui commence.
    pub fn situer(&self, s: f64) -> Result<Curseur, Refus> {
        let derniere = self.sections.last().ok_or(Refus::Valeur)?;
        if !(0. ..=self.total).contains(&s) {
            return Err(Refus::Valeur);
        }
        if s == self.total {
            return Ok(Curseur {
                section: self.sections.len() - 1,
                s: derniere.longueur,
            });
        }
        // La première section part de zéro : il y en a toujours une avant `s`.
        let i = self.sections.partition_point(|q| q.depart <= s) - 1;
        Ok(Curseur {
            section: i,
            s: s - self.sections[i].depart,
        })
    }
    pub fn avancer(&self, depuis: Curseur, delta: f64) -> Result<Mouvement, Refus> {
        let demande = self.abscisse(depuis)? + delta;
        if !demande.is_finite() {
            return Err(Refus::Valeur);
        }
        let arrivee = borner(demande, 0., self.total);
        Ok(Mouvement {
            arrivee: self.situer(arrivee)?,
            reste: demande - arrivee,
        })
    }
    /// Position dans le couloir d'un point du monde. L'appelant connaît la
    /// section et une fenêtre d'abscisses ; en dehors, aucune réponse.
    pub fn local(
        &self,
        monde: P,
        section: usize,
        mut bas: f64,
        mut haut: f64,
    ) -> Result<Option<Local>, Refus> {
        const EPS: f64 = 1e-7;
        let q = self.section(section)?;
        let finis = [monde.x, monde.y, monde.z, bas, haut];
        if finis.iter().any(|v| !v.is_finite()) || bas < 0. || haut > q.longueur || bas > haut {
            return Ok(None);
        }
        let ecart = |s: f64| {
            let r = q.repere(s);
            scalaire(moins(monde, r.centre), r.avant)
        };
        if ecart(bas) < -EPS || ecart(haut) > EPS {
            return Ok(None);
        }
        for _ in 0..48 {
            let s = (bas + haut) * 0.5;
            if ecart(s) > 0. {
                bas = s;
            } else {
                haut = s;
            }
        }
        let s = (bas + haut) * 0.5;
        let r = q.repere(s);
        let v = moins(monde, r.centre);
        let (x, y) = (scalaire(v, r.droite), scalaire(v, r.haut));
        let dehors = x.abs() > self.demi_x + EPS
            || y.abs() > self.demi_y + EPS
            || scalaire(v, r.avant).abs() > EPS;
        Ok((!dehors).then_some(Local { x, y, s }))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn aller_retour_dans_un_virage() {
        let mut t = Trajet::new(462., 260.).unwrap();
        t.ajouter(1000., Sens::Droit, 0.).unwrap();
        t.ajouter(4000., Sens::Gauche, 45.).unwrap();
        let c = t.situer(3000.).unwrap();
        assert_eq!((c.section, c.s), (1, 2000.));
        let p = t.repere(c).unwrap().monde(120., -80.);
        let l = t.local(p, 1, 1500., 2500.).unwrap().unwrap();
        assert!((l.x - 120.).abs() < 1e-6 && (l.y + 80.).abs() < 1e-6);
        assert!((l.s - 2000.).abs() < 1e-6);
        assert_eq!(t.local(p, 1, 0., 1000.), Ok(None));
    }
    #[test]
    fn refus() {
        assert!(Trajet::new(f64::NAN, 1.).is_err());
        let mut t = Trajet::new(462., 260.).unwrap();
        assert_eq!(t.situer(0.), Err(Refus::Valeur));
        assert_eq!(t.ajouter(500., Sens::Haut, 90.), Err(Refus::Valeur));
        assert_eq!(t.ajouter(500., Sens::Droit, 1.), Err(Refus::Valeur));
        assert_eq!(t.longueur_section(0), Err(Refus::Section));
        t.ajouter(500., Sens::Droit, 0.).unwrap();
        assert_eq!(
            t.situer(500.),
            Ok(Curseur {
                section: 0,
                s: 500.
            })
        );
        let m = t
            .avancer(
                Curseur {
                    section: 0,
                    s: 400.,
                },
                250.,
            )
            .unwrap();
        assert_eq!((m.arrivee.s, m.reste), (500., 150.));
    }
}
