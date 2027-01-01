//! La matière et le vol de la boule, en unités de cases.
//!
//! Le verre laisse passer sa couleur : une boule rouge traverse et brise le
//! verre rouge. Partout ailleurs elle rebondit et fait pousser sa matière.
//!
//! Le centre de la boule est un point dans une grille. La matière visible est
//! cette grille rognée du rayon : la boule touche donc exactement ce que l'on
//! voit. Aucune fonction transcendante ici, pour rejouer une partie au bit près.

pub const NX: i32 = 6;
pub const NY: i32 = 3;
/// Profondeur maximale d'une salle.
pub const NZ: i32 = 24;
pub const CASES: usize = (NX * NY * NZ) as usize;

pub type Case = [i32; 3];
pub type P3 = [f64; 3];

pub fn indice([x, y, z]: Case) -> usize {
    (x + NX * (y + NY * z)) as usize
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Regle {
    /// Nombre de couleurs dans la salle, de 2 à 4.
    pub couleurs: u8,
    /// Cases franchies par seconde dans l'axe : une par double croche.
    pub vz: f64,
    pub vx: f64,
    pub vy: f64,
    /// Cases qui poussent sur une paroi nue, puis sur une autre couleur.
    pub pousse_mur: u8,
    pub pousse_autre: u8,
    /// La boule traverse le verre de sa couleur au lieu d'y rebondir.
    pub traverse: bool,
}

impl Default for Regle {
    fn default() -> Self {
        Self {
            couleurs: 3,
            vz: 28. / 3.,
            vx: 4.4,
            vy: 2.4,
            pousse_mur: 5,
            pousse_autre: 5,
            traverse: true,
        }
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct Grille {
    pub v: [u8; CASES],
    pub longueur: i32,
}

impl Grille {
    pub fn vide(longueur: i32) -> Self {
        Self {
            v: [0; CASES],
            longueur: longueur.clamp(4, NZ),
        }
    }
    pub fn dedans(&self, [x, y, z]: Case) -> bool {
        (0..NX).contains(&x) && (0..NY).contains(&y) && (0..self.longueur).contains(&z)
    }
    pub fn couleur(&self, c: Case) -> u8 {
        if self.dedans(c) { self.v[indice(c)] } else { 0 }
    }
    pub fn poser(&mut self, c: Case, couleur: u8) -> bool {
        let libre = self.dedans(c) && self.v[indice(c)] == 0;
        if libre {
            self.v[indice(c)] = couleur;
        }
        libre
    }
    pub fn nombre(&self) -> usize {
        self.v.iter().filter(|&&c| c != 0).count()
    }
    /// Retire l'amas d'une même couleur. Chaque case garde sa distance au point
    /// touché : la casse se propage de proche en proche.
    pub fn eclater(&mut self, depart: Case) -> Amas {
        let mut amas = Amas {
            cases: [([0; 3], 0); CASES],
            nombre: 0,
        };
        let couleur = self.couleur(depart);
        if couleur == 0 {
            return amas;
        }
        self.v[indice(depart)] = 0;
        amas.cases[0] = (depart, 0);
        amas.nombre = 1;
        let mut lu = 0;
        while lu < amas.nombre {
            let (c, d) = amas.cases[lu];
            lu += 1;
            for axe in 0..3 {
                for sens in [-1, 1] {
                    let mut n = c;
                    n[axe] += sens;
                    if self.couleur(n) == couleur {
                        self.v[indice(n)] = 0;
                        amas.cases[amas.nombre] = (n, d.saturating_add(1));
                        amas.nombre += 1;
                    }
                }
            }
        }
        amas
    }
}

pub struct Amas {
    cases: [(Case, u8); CASES],
    nombre: usize,
}

impl Amas {
    pub fn cases(&self) -> &[(Case, u8)] {
        &self.cases[..self.nombre]
    }
}

/// Une grappe attend que la boule ait quitté toutes ses cases.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Depot {
    pub cases: [Case; 5],
    pub nombre: u8,
    pub couleur: u8,
    /// Axe et sens de la face d'où sort la matière.
    pub axe: u8,
    pub sens: i8,
}

const DEPOTS: usize = 16;

#[derive(Clone, Debug, PartialEq)]
pub struct Vol {
    pub p: P3,
    pub v: P3,
    pub case: Case,
    pub couleur: u8,
    depots: [Option<Depot>; DEPOTS],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Fait {
    /// Choc contre une paroi du couloir.
    Paroi { p: P3, axe: u8, sens: i8 },
    /// Choc contre une autre couleur.
    Rebond {
        p: P3,
        axe: u8,
        sens: i8,
        case: Case,
        couleur: u8,
    },
    /// Entrée dans le verre de sa couleur : `n` cases éclatent.
    Casse {
        p: P3,
        case: Case,
        couleur: u8,
        n: u32,
    },
    /// Une case de l'amas, à `d` cases du point touché.
    Eclat { case: Case, couleur: u8, d: u8 },
    /// Une case vient de pousser depuis la face opposée au sens indiqué.
    Pousse {
        case: Case,
        couleur: u8,
        axe: u8,
        sens: i8,
        rang: u8,
    },
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Suite {
    EnVol,
    /// La boule est au plan de la vitre ; temps restant dans le pas.
    Vitre(f64),
    /// La boule a passé la porte ; temps restant dans le pas.
    Sortie(f64),
}

impl Vol {
    /// Départ depuis le plan de la vitre, vers le fond.
    pub fn depart(x: f64, y: f64, cran: i32, v: P3, couleur: u8) -> Self {
        let x = x.clamp(0., f64::from(NX));
        let y = y.clamp(0., f64::from(NY));
        Self {
            p: [x, y, f64::from(cran)],
            v,
            case: [(x as i32).min(NX - 1), (y as i32).min(NY - 1), cran],
            couleur,
            depots: [None; DEPOTS],
        }
    }

    pub fn depots(&self) -> impl Iterator<Item = &Depot> {
        self.depots.iter().flatten()
    }

    fn semer(&mut self, axe: usize, taille: u8) {
        let (u, w) = ((axe + 1) % 3, (axe + 2) % 3);
        let mut cases = [self.case; 5];
        cases[1][u] += 1;
        cases[2][w] -= 1;
        cases[3][u] -= 1;
        cases[4][w] += 1;
        let depot = Depot {
            cases,
            nombre: taille.clamp(1, 5),
            couleur: self.couleur,
            axe: axe as u8,
            sens: if self.v[axe] > 0. { 1 } else { -1 },
        };
        if let Some(libre) = self.depots.iter_mut().find(|d| d.is_none()) {
            *libre = Some(depot);
        }
    }

    /// Fait pousser les grappes que la boule a quittées.
    pub fn planter(&mut self, g: &mut Grille, cran: i32, faits: &mut impl FnMut(Fait)) {
        for emplacement in &mut self.depots {
            let Some(d) = *emplacement else { continue };
            let cases = &d.cases[..usize::from(d.nombre)];
            if cases.contains(&self.case) {
                continue;
            }
            *emplacement = None;
            for (rang, &case) in cases.iter().enumerate() {
                if case[2] >= cran && g.poser(case, d.couleur) {
                    faits(Fait::Pousse {
                        case,
                        couleur: d.couleur,
                        axe: d.axe,
                        sens: d.sens,
                        rang: rang as u8,
                    });
                }
            }
        }
    }

    /// Avance la boule de `dt` secondes ou jusqu'au plan de la vitre.
    pub fn avancer(
        &mut self,
        g: &mut Grille,
        r: &Regle,
        cran: i32,
        dt: f64,
        faits: &mut impl FnMut(Fait),
    ) -> Suite {
        let mut reste = dt;
        // Une borne très large : un pas de 1/120 s franchit au plus trois bords.
        for _ in 0..100_000 {
            let (mut t, mut axe) = (f64::INFINITY, 0);
            for k in 0..3 {
                if self.v[k] == 0. {
                    continue;
                }
                let bord = f64::from(self.case[k] + i32::from(self.v[k] > 0.));
                let d = ((bord - self.p[k]) / self.v[k]).max(0.);
                if d < t {
                    (t, axe) = (d, k);
                }
            }
            if t > reste {
                for k in 0..3 {
                    self.p[k] += self.v[k] * reste;
                }
                self.planter(g, cran, faits);
                return Suite::EnVol;
            }
            reste -= t;
            for k in 0..3 {
                self.p[k] += self.v[k] * t;
            }
            let sens = if self.v[axe] > 0. { 1 } else { -1 };
            // Le bord atteint est un entier : pas de dérive de l'arrondi.
            self.p[axe] = f64::from(self.case[axe] + i32::from(sens > 0));
            let mut suivante = self.case;
            suivante[axe] += sens;
            if axe == 2 && suivante[2] < cran {
                self.planter(g, cran, faits);
                return Suite::Vitre(reste);
            }
            if suivante[2] >= g.longueur {
                self.planter(g, cran, faits);
                return Suite::Sortie(reste);
            }
            let sens8 = sens as i8;
            let axe8 = axe as u8;
            if !g.dedans(suivante) {
                faits(Fait::Paroi {
                    p: self.p,
                    axe: axe8,
                    sens: sens8,
                });
                self.semer(axe, r.pousse_mur);
                self.v[axe] = -self.v[axe];
                continue;
            }
            let devant = g.couleur(suivante);
            if devant == 0 {
                self.case = suivante;
                self.planter(g, cran, faits);
                continue;
            }
            if devant == self.couleur {
                let amas = g.eclater(suivante);
                faits(Fait::Casse {
                    p: self.p,
                    case: suivante,
                    couleur: devant,
                    n: amas.cases().len() as u32,
                });
                for &(case, d) in amas.cases() {
                    faits(Fait::Eclat {
                        case,
                        couleur: devant,
                        d,
                    });
                }
                if r.traverse {
                    self.case = suivante;
                    self.planter(g, cran, faits);
                } else {
                    self.v[axe] = -self.v[axe];
                }
                continue;
            }
            faits(Fait::Rebond {
                p: self.p,
                axe: axe8,
                sens: sens8,
                case: suivante,
                couleur: devant,
            });
            self.semer(axe, r.pousse_autre);
            self.v[axe] = -self.v[axe];
        }
        Suite::EnVol
    }
}
