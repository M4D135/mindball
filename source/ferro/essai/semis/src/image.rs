//! Ce que l'on montre : la matière avec ses mouvements, et l'avenir de la boule.

use crate::grille::*;
use crate::salle::*;

/// Les cases d'une grappe sortent l'une après l'autre.
const RETARD_RANG: f64 = 0.035;
const DUREE_NOTE: f64 = 0.45;

/// Un point du trajet annoncé.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Etape {
    pub p: P3,
    /// 0 départ, 1 choc qui fait pousser, 2 entrée dans sa couleur, 3 retour
    /// à la vitre, 4 passage de la porte.
    pub genre: u8,
    pub couleur: u8,
    pub n: u32,
}

fn voisins(g: &Grille, c: Case) -> u8 {
    let mut bits = 0;
    for k in 0..3 {
        for (i, d) in [-1, 1].into_iter().enumerate() {
            let mut v = c;
            v[k] += d;
            let paroi = match k {
                0 => !(0..NX).contains(&v[0]),
                1 => !(0..NY).contains(&v[1]),
                _ => false,
            };
            if paroi || g.couleur(v) != 0 {
                bits |= 1 << (2 * k + i);
            }
        }
    }
    bits
}

/// Boîte visible d'une case : rognée du rayon sur ses faces libres, jointive
/// contre une voisine, prolongée jusqu'à la paroi réelle.
fn boite(c: Case, bits: u8, rayon: P3) -> (P3, P3) {
    let n = [NX, NY, i32::MAX];
    let (mut a, mut b) = ([0.; 3], [0.; 3]);
    for k in 0..3 {
        let (i, r) = (c[k], rayon[k]);
        a[k] = f64::from(i)
            + if bits >> (2 * k) & 1 == 0 {
                r
            } else if i == 0 && k < 2 {
                -r
            } else {
                0.
            };
        b[k] = f64::from(i + 1)
            - if bits >> (2 * k + 1) & 1 == 0 {
                r
            } else if i + 1 == n[k] {
                -r
            } else {
                0.
            };
    }
    (a, b)
}

impl Partie {
    fn rayon3(&self) -> P3 {
        // 40 cm dans l'axe, où une case mesure 200 cm.
        [self.reglages.rayon[0], self.reglages.rayon[1], 0.2]
    }

    pub fn cristaux(&self, mut vu: impl FnMut(Cristal)) {
        let rayon = self.rayon3();
        let l = self.grille.longueur;
        for z in 0..l {
            for y in 0..NY {
                for x in 0..NX {
                    let case = [x, y, z];
                    let couleur = self.grille.couleur(case);
                    if couleur == 0 {
                        continue;
                    }
                    let n = self.naissance(case);
                    let t = (self.tick - n.tick) as f64 * PAS - f64::from(n.rang) * RETARD_RANG;
                    let bits = voisins(&self.grille, case);
                    let (min, max) = boite(case, bits, rayon);
                    vu(Cristal {
                        min,
                        max,
                        case,
                        couleur,
                        voisins: bits,
                        age: t.clamp(0., 9.),
                        eclat: 0.,
                        note: (1. - (self.tick - self.note(case)) as f64 * PAS / DUREE_NOTE)
                            .max(0.),
                        axe: n.axe,
                        sens: n.sens,
                        origine: [0.; 3],
                    });
                }
            }
        }
        for m in &self.mourants {
            let t = (self.tick - m.tick) as f64 * PAS - m.retard;
            let (min, max) = boite(m.case, m.voisins, rayon);
            vu(Cristal {
                min,
                max,
                case: m.case,
                couleur: m.couleur,
                voisins: m.voisins,
                age: 9.,
                eclat: (t / DUREE_ECLAT).clamp(0., 1.),
                note: 0.,
                axe: 2,
                sens: 1,
                origine: m.origine,
            });
        }
    }

    /// Matière de la salle suivante, vue de loin à travers la liaison.
    pub fn horizon(&self, mut vu: impl FnMut(Cristal)) {
        let rayon = self.rayon3();
        let l = self.suivante.longueur;
        let decalage = self.grille.longueur + LIAISON;
        for z in 0..l {
            for y in 0..NY {
                for x in 0..NX {
                    let case = [x, y, z];
                    let couleur = self.suivante.couleur(case);
                    if couleur == 0 {
                        continue;
                    }
                    let bits = voisins(&self.suivante, case);
                    let (mut min, mut max) = boite(case, bits, rayon);
                    min[2] += f64::from(decalage);
                    max[2] += f64::from(decalage);
                    vu(Cristal {
                        min,
                        max,
                        case: [x, y, z + decalage],
                        couleur,
                        voisins: bits,
                        age: 9.,
                        eclat: 0.,
                        note: 0.,
                        axe: 2,
                        sens: 1,
                        origine: [0.; 3],
                    });
                }
            }
        }
    }

    /// Trajet que prendra la boule si la vitre la reçoit là où elle est
    /// maintenant, jusqu'au `chocs`-ième choc. Rend le temps avant l'arrivée,
    /// ou rien si la vitre ne couvre pas le point d'arrivée.
    pub fn prevoir(&self, chocs: usize, mut vu: impl FnMut(Etape)) -> Option<(f64, P3)> {
        let couleur = self.file[0];
        let (temps, mut vol, mut grille) = match self.phase {
            Phase::Service => {
                let v = self.visee_service();
                let vol = Vol::depart(self.vitre[0], self.vitre[1], self.cran, v, couleur);
                (0., vol, self.grille.clone())
            }
            Phase::Vol => {
                // Même boule, avec les pousses qu'elle n'a pas encore quittées.
                let (t, sortie, mut vol, g) = self.avenir(self.cran)?;
                let e = self.ecart(vol.p[0], vol.p[1]);
                if sortie || e[0].abs() > 1. || e[1].abs() > 1. {
                    return None;
                }
                vol.v = self.visee(e);
                vol.couleur = couleur;
                (t, vol, g)
            }
            _ => return None,
        };
        let arrivee = vol.p;
        vu(Etape {
            p: arrivee,
            genre: 0,
            couleur,
            n: 0,
        });
        let mut comptes = 0;
        // Pas courts : on s'arrête juste après le choc demandé.
        for _ in 0..3000 {
            let suite = vol.avancer(&mut grille, &self.regle, self.cran, PAS, &mut |f| {
                if comptes >= chocs {
                    return;
                }
                let e = match f {
                    Fait::Paroi { p, .. } => Etape {
                        p,
                        genre: 1,
                        couleur,
                        n: 0,
                    },
                    Fait::Rebond { p, .. } => Etape {
                        p,
                        genre: 1,
                        couleur,
                        n: 0,
                    },
                    Fait::Casse { p, n, .. } => Etape {
                        p,
                        genre: 2,
                        couleur,
                        n,
                    },
                    _ => return,
                };
                comptes += 1;
                vu(e);
            });
            if comptes >= chocs {
                break;
            }
            match suite {
                Suite::EnVol => {}
                Suite::Vitre(_) => {
                    vu(Etape {
                        p: vol.p,
                        genre: 3,
                        couleur,
                        n: 0,
                    });
                    break;
                }
                Suite::Sortie(_) => {
                    vu(Etape {
                        p: vol.p,
                        genre: 4,
                        couleur,
                        n: 0,
                    });
                    break;
                }
            }
        }
        Some((temps, arrivee))
    }
}
