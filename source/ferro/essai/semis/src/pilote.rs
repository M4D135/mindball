//! Un joueur automatique : il suit la boule et choisit son renvoi. Il sert aux
//! mesures de la règle, aux captures et au contrôle de l'application.

use crate::grille::*;
use crate::salle::*;

pub struct Hasard(pub u64);
impl Hasard {
    pub fn u(&mut self) -> f64 {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        (self.0 >> 11) as f64 / (1u64 << 53) as f64
    }
    pub fn autour(&mut self) -> f64 {
        (self.u() + self.u() + self.u() + self.u()) * 0.5 - 1.
    }
}

/// Ce qu'il reste à percer : pour la meilleure colonne, le nombre de verres de
/// couleurs différentes à traverser ; plus la matière proche de la vitre.
fn cout(g: &Grille, cran: i32) -> f64 {
    let mut mieux = f64::INFINITY;
    let mut somme = 0.;
    for y in 0..NY {
        for x in 0..NX {
            let (mut n, mut avant) = (0., 0);
            for z in cran..g.longueur {
                let c = g.couleur([x, y, z]);
                if c != 0 && c != avant {
                    n += 1.;
                }
                if c != 0 {
                    avant = c;
                }
            }
            mieux = f64::min(mieux, n);
            somme += n;
        }
    }
    let proche = (cran..cran + 3)
        .flat_map(|z| (0..NX * NY).map(move |i| [i % NX, i / NX, z]))
        .filter(|&c| g.couleur(c) != 0)
        .count();
    mieux * 10. + somme * 0.6 + proche as f64 * 1.5
}

struct Essai {
    ecart: [f64; 2],
    grille: Grille,
    vol: Vol,
    temps: f64,
    sortie: bool,
}

fn essayer(p: &Partie, g: &Grille, arrivee: &Vol, couleur: u8, ecart: [f64; 2]) -> Option<Essai> {
    let mut grille = g.clone();
    let mut vol = arrivee.clone();
    vol.v = p.visee(ecart);
    vol.couleur = couleur;
    match vol.avancer(&mut grille, &p.regle, p.cran, 30., &mut |_| {}) {
        Suite::Vitre(r) => Some(Essai {
            ecart,
            grille,
            vol,
            temps: 30. - r,
            sortie: false,
        }),
        Suite::Sortie(r) => Some(Essai {
            ecart,
            grille,
            vol,
            temps: 30. - r,
            sortie: true,
        }),
        Suite::EnVol => None,
    }
}

/// Écarts possibles : la vitre doit pouvoir s'y placer sans sortir du couloir.
fn choix(p: &Partie, arrivee: P3, n: [i32; 2]) -> Vec<[f64; 2]> {
    let l = p.limites();
    let mut v = Vec::new();
    for i in 0..n[0] {
        for j in 0..n[1] {
            let e = [
                (f64::from(2 * i + 1) / f64::from(n[0]) - 1.) * 0.95,
                (f64::from(2 * j + 1) / f64::from(n[1]) - 1.) * 0.95,
            ];
            let c = [
                arrivee[0] - e[0] * p.reglages.portee[0],
                arrivee[1] - e[1] * p.reglages.portee[1],
            ];
            if (0..2).all(|k| c[k] >= l[k][0] - 1e-9 && c[k] <= l[k][1] + 1e-9) {
                v.push(e);
            }
        }
    }
    v
}

#[derive(Clone, Copy, PartialEq)]
pub enum Force {
    Aleatoire,
    Un,
    Deux,
}

fn viser(p: &Partie, g: &Grille, arrivee: &Vol, force: Force, h: &mut Hasard) -> [f64; 2] {
    let liste = choix(p, arrivee.p, [9, 5]);
    if liste.is_empty() {
        return [0., 0.];
    }
    if force == Force::Aleatoire {
        return liste[(h.u() * liste.len() as f64) as usize % liste.len()];
    }
    let mut mieux = (f64::INFINITY, [0.; 2]);
    for e in liste {
        let Some(a) = essayer(p, g, arrivee, p.file[0], e) else {
            continue;
        };
        // L'aller-retour où l'on perd la boule dehors n'existe pas : sortir gagne.
        let mut c = if a.sortie {
            -100.
        } else {
            cout(&a.grille, p.cran) + a.temps * 0.5
        };
        if force == Force::Deux && !a.sortie {
            let mut suite = f64::INFINITY;
            for f in choix(p, a.vol.p, [7, 3]) {
                if let Some(b) = essayer(p, &a.grille, &a.vol, p.file[1], f) {
                    let d = if b.sortie {
                        -50.
                    } else {
                        cout(&b.grille, p.cran)
                    };
                    suite = suite.min(d + (a.temps + b.temps) * 0.5);
                }
            }
            c = c * 0.2 + suite * 0.8;
        }
        c += h.u() * 0.01;
        if c < mieux.0 {
            mieux = (c, a.ecart);
        }
    }
    mieux.1
}

pub struct Pilote {
    hasard: Hasard,
    force: Force,
    bruit: f64,
    pub avance: bool,
    /// Secondes pour rejoindre le but ; 0 : la vitre y est aussitôt.
    pub douceur: f64,
    but: [f64; 2],
    place: Option<[f64; 2]>,
    decide: i64,
}

impl Pilote {
    pub fn nouveau(graine: u64, force: Force, bruit: f64) -> Self {
        Self {
            hasard: Hasard(graine.wrapping_mul(0x9E37_79B9_7F4A_7C15) | 1),
            force,
            bruit,
            avance: true,
            douceur: 0.,
            but: [3., 1.5],
            place: None,
            decide: -1,
        }
    }

    pub fn commandes(&mut self, p: &Partie) -> Commandes {
        let l = p.limites();
        // Décision prise quand la boule revient, à moins de 0,45 s de la vitre.
        if p.phase == Phase::Vol {
            if let Some((t, false, v, g)) = p.avenir(p.cran) {
                let coup = p.bilan.renvois as i64 * 64 + i64::from(p.cran);
                if t < 0.45 && self.decide != coup {
                    self.decide = coup;
                    let e = viser(p, &g, &v, self.force, &mut self.hasard);
                    let e = [
                        (e[0] + self.hasard.autour() * self.bruit).clamp(-0.98, 0.98),
                        (e[1] + self.hasard.autour() * self.bruit).clamp(-0.98, 0.98),
                    ];
                    self.but = [
                        v.p[0] - e[0] * p.reglages.portee[0],
                        v.p[1] - e[1] * p.reglages.portee[1],
                    ];
                }
            }
        } else if p.phase == Phase::Service {
            if self.douceur <= 0. || self.place.is_none() || self.decide != -2 {
                self.but = [
                    3. + self.hasard.autour() * 1.5,
                    1.5 + self.hasard.autour() * 0.6,
                ];
            }
            self.decide = -2;
        }
        let mut place = self.but;
        if self.douceur > 0. {
            let avant = self.place.unwrap_or([p.vitre[0], p.vitre[1]]);
            let k = 1. - (-PAS / self.douceur).exp();
            place = [0, 1].map(|i| avant[i] + (self.but[i] - avant[i]) * k);
        }
        self.place = Some(place);
        Commandes {
            x: (place[0] - l[0][0]) / (l[0][1] - l[0][0]) * 2. - 1.,
            y: ((3. - place[1]) - l[1][0]) / (l[1][1] - l[1][0]) * 2. - 1.,
            avance: self.avance,
            lance: true,
            ..Default::default()
        }
    }
}
