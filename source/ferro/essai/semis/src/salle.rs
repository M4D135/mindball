//! La partie : la vitre, le vaisseau, les couleurs, les salles.
//!
//! But d'une salle : faire passer la boule par la porte. Le vaisseau la suit
//! alors à travers toute la matière que l'échange a fait pousser.
//! Pas fixe de 1/120 s, aucune horloge ni aléa extérieur.

use crate::grille::*;

pub const PAS: f64 = 1. / 120.;
/// Double croche à 140 à la noire : la boule franchit une case.
pub const DOUBLE: f64 = 3. / 28.;
/// Marge avant le retour de la boule pour laisser le vaisseau finir un cran.
const MARGE: f64 = 2. * PAS;
/// La casse se propage deux fois plus vite que la boule.
const PROPAGATION: f64 = 2. / DOUBLE;
pub const DUREE_ECLAT: f64 = 0.55;
/// Cases du couloir de liaison entre deux salles.
pub const LIAISON: i32 = 12;
/// Départ et arrivée de l'envol : deux cases en quatre doubles croches.
const ELAN: f64 = 4.;

#[derive(Clone, Debug, PartialEq)]
pub struct Modele {
    pub nom: String,
    pub longueur: i32,
    pub couleurs: u8,
    /// Matière déjà là : couche, puis trois lignes de six couleurs.
    pub murs: Vec<(i32, [[u8; 6]; 3])>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Reglages {
    pub regle: Regle,
    /// Demi-portée de contact de la vitre, puis demi-taille visible, en cases.
    pub portee: [f64; 2],
    pub corps: [f64; 2],
    /// Rayon de la boule en cases : la matière visible est rognée d'autant.
    pub rayon: [f64; 2],
    /// Part linéaire de la visée ; le reste est cubique, donc fort au bord.
    pub lineaire: f64,
    /// Durée d'un cran d'avance, en doubles croches.
    pub cran: f64,
    /// Couches libres que le vaisseau garde devant sa vitre.
    pub distance: i32,
    pub vies: u8,
    pub echange: bool,
    /// Couleurs tirées par paquets mélangés au lieu d'un cycle fixe.
    pub paquets: bool,
    pub modeles: Vec<Modele>,
}

impl Default for Reglages {
    fn default() -> Self {
        Self {
            regle: Regle::default(),
            portee: [145. / 140.666, 145. / 146.666],
            corps: [105. / 140.666, 105. / 146.666],
            rayon: [40. / 140.666, 40. / 146.666],
            lineaire: 0.6,
            cran: 4.,
            distance: 4,
            vies: 5,
            echange: false,
            paquets: false,
            modeles: Vec::new(),
        }
    }
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Commandes {
    /// Position voulue du centre de la vitre, de -1 à 1, y vers le haut.
    pub x: f64,
    pub y: f64,
    pub avance: bool,
    pub lance: bool,
    pub echange: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Phase {
    /// La boule est tenue par la vitre.
    Service = 0,
    Vol = 1,
    /// Manquée : courte respiration avant le service suivant.
    Manque = 2,
    /// La boule a passé la porte : le vaisseau la suit jusqu'à l'autre salle.
    Envol = 3,
    Fin = 4,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Evenement {
    Fait(Fait),
    Lancer {
        p: P3,
        couleur: u8,
    },
    /// Renvoi, avec l'écart au centre de la vitre rapporté à la portée.
    Renvoi {
        p: P3,
        couleur: u8,
        ecart: [f64; 2],
    },
    Manque {
        p: P3,
    },
    Avance {
        cran: i32,
    },
    /// La matière a touché la vitre et repousse le vaisseau.
    Recul {
        cran: i32,
    },
    /// Plus de place pour reculer : la vitre se fend.
    Fente {
        vies: u8,
    },
    /// La boule vient de passer la porte.
    Porte {
        p: P3,
        couleur: u8,
        salle: u32,
    },
    /// En envol : une matière dépassée joue sa note, ou éclate sur la vitre.
    Note {
        case: Case,
        couleur: u8,
        prise: bool,
    },
    Entree {
        salle: u32,
    },
    Echange,
    Fin,
}

#[derive(Clone, Copy, Debug, PartialEq)]
struct Mouvement {
    de: f64,
    vers: i32,
    t: f64,
    duree: f64,
    v0: f64,
    v1: f64,
    glisse: [f64; 2],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Naissance {
    pub tick: i64,
    pub axe: u8,
    pub sens: i8,
    pub rang: u8,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Mourant {
    pub case: Case,
    pub couleur: u8,
    pub voisins: u8,
    pub tick: i64,
    pub retard: f64,
    pub origine: P3,
}

/// Une matière à dessiner, en cases dans le repère de la salle.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Cristal {
    pub min: P3,
    pub max: P3,
    pub case: Case,
    pub couleur: u8,
    /// Bits : -x, +x, -y, +y, -z, +z occupés par une matière ou une paroi.
    pub voisins: u8,
    /// Âge en secondes depuis la pousse, borné à 9.
    pub age: f64,
    /// 0 : entière ; jusqu'à 1 : en éclats.
    pub eclat: f64,
    /// 0 à 1 : lueur de la note jouée pendant l'envol.
    pub note: f64,
    pub axe: u8,
    pub sens: i8,
    pub origine: P3,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Bilan {
    pub renvois: u32,
    pub casses: u32,
    pub pousses: u32,
    pub plus_grosse: u32,
    pub reculs: u32,
    pub fentes: u32,
    pub manques: u32,
    pub salles: u32,
}

#[derive(Clone, Debug)]
pub struct Partie {
    pub reglages: Reglages,
    pub tick: i64,
    pub phase: Phase,
    pub grille: Grille,
    pub regle: Regle,
    pub salle: u32,
    /// Couche où se tient la vitre quand le vaisseau est posé.
    pub cran: i32,
    mouvement: Option<Mouvement>,
    /// Le cran en cours s'enchaîne avec le suivant, sans arrêt.
    elan: bool,
    /// Position de la vitre le long de l'axe, en cases.
    pub z: f64,
    pub vitre: [f64; 2],
    pub vol: Option<Vol>,
    /// Couleur que la vitre donnera, puis les deux suivantes.
    pub file: [u8; 3],
    rang_couleur: u32,
    graine: u64,
    echange_pris: bool,
    pub vies: u8,
    pub score: u64,
    /// Amas brisés depuis le dernier renvoi.
    pub serie: u32,
    /// Temps restant après une boule manquée.
    pub attente: f64,
    /// Envol : temps écoulé en doubles croches, départ et couche dépassée.
    envol: f64,
    depart: f64,
    depassee: i32,
    naissances: Vec<Naissance>,
    notes: Vec<i64>,
    pub mourants: Vec<Mourant>,
    pub evenements: Vec<Evenement>,
    faits: Vec<Fait>,
    /// Point du dernier amas touché : ses éclats en partent.
    origine: P3,
    pub bilan: Bilan,
    pub suivante: Grille,
}

fn hermite(u: f64, v0: f64, v1: f64) -> f64 {
    let (u2, u3) = (u * u, u * u * u);
    3. * u2 - 2. * u3 + v0 * (u3 - 2. * u2 + u) + v1 * (u3 - u2)
}

impl Partie {
    pub fn nouvelle(reglages: Reglages, graine: u64) -> Self {
        let mut p = Self {
            grille: Grille::vide(12),
            suivante: Grille::vide(12),
            regle: reglages.regle,
            tick: 0,
            phase: Phase::Service,
            salle: 0,
            cran: 0,
            mouvement: None,
            elan: false,
            z: 0.,
            vitre: [3., 1.5],
            vol: None,
            file: [1, 2, 3],
            rang_couleur: 0,
            graine,
            echange_pris: false,
            vies: reglages.vies,
            score: 0,
            serie: 0,
            attente: 0.,
            envol: 0.,
            depart: 0.,
            depassee: 0,
            naissances: vec![
                Naissance {
                    tick: -10_000,
                    axe: 2,
                    sens: 1,
                    rang: 0
                };
                CASES
            ],
            notes: vec![-10_000; CASES],
            mourants: Vec::with_capacity(CASES),
            evenements: Vec::with_capacity(64),
            faits: Vec::with_capacity(64),
            origine: [0.; 3],
            bilan: Bilan::default(),
            reglages,
        };
        p.entrer(0);
        p
    }

    /// Salle écrite, ou variante tirée de la graine au-delà de la dernière.
    pub fn modele(&self, salle: u32) -> (Grille, u8) {
        let n = self.reglages.modeles.len() as u32;
        if n == 0 {
            return (Grille::vide(14), self.reglages.regle.couleurs);
        }
        let m = &self.reglages.modeles[(salle % n) as usize];
        let mut g = Grille::vide(m.longueur);
        let tour = salle / n;
        let couleurs = (m.couleurs + tour.min(2) as u8).clamp(2, 4);
        // Au second tour, mêmes lieux retournés et couleurs permutées.
        let melange = self.graine.wrapping_mul(0x9E37_79B9_7F4A_7C15) ^ u64::from(tour);
        let decalage = if tour == 0 {
            0
        } else {
            (melange % u64::from(couleurs)) as u8
        };
        for (z, lignes) in &m.murs {
            for (y, ligne) in lignes.iter().enumerate() {
                for (x, &c) in ligne.iter().enumerate() {
                    if c == 0 {
                        continue;
                    }
                    let x = if tour % 2 == 1 {
                        NX as usize - 1 - x
                    } else {
                        x
                    };
                    g.poser([x as i32, y as i32, *z], (c - 1 + decalage) % couleurs + 1);
                }
            }
        }
        (g, couleurs)
    }

    /// Commence directement à une salle, pour l'essai et les contrôles.
    pub fn aller(&mut self, salle: u32) {
        self.evenements.clear();
        self.entrer(salle);
    }

    fn entrer(&mut self, salle: u32) {
        let (g, couleurs) = self.modele(salle);
        self.grille = g;
        self.suivante = self.modele(salle + 1).0;
        self.salle = salle;
        self.regle = Regle {
            couleurs,
            ..self.reglages.regle
        };
        self.cran = 0;
        self.z = 0.;
        self.mouvement = None;
        self.elan = false;
        self.mourants.clear();
        self.naissances.fill(Naissance {
            tick: self.tick - 10_000,
            axe: 2,
            sens: 1,
            rang: 0,
        });
        self.notes.fill(self.tick - 10_000);
        self.rang_couleur = 0;
        for i in 0..3 {
            self.file[i] = self.prochaine();
        }
        self.echange_pris = false;
        self.phase = Phase::Service;
        self.attente = 0.;
        self.vol = None;
        self.serie = 0;
        self.evenements.push(Evenement::Entree { salle });
    }

    fn prochaine(&mut self) -> u8 {
        let n = u32::from(self.regle.couleurs);
        let i = self.rang_couleur;
        self.rang_couleur += 1;
        if !self.reglages.paquets {
            return (i % n) as u8 + 1;
        }
        // Paquet mélangé, rejouable depuis la graine et le numéro du paquet.
        let mut sac = [1u8, 2, 3, 4];
        let mut h = self.graine
            ^ u64::from(i / n + 1).wrapping_mul(0x9E37_79B9_7F4A_7C15)
            ^ (u64::from(self.salle) << 40);
        for k in (1..n as usize).rev() {
            h ^= h << 13;
            h ^= h >> 7;
            h ^= h << 17;
            sac.swap(k, (h % (k as u64 + 1)) as usize);
        }
        sac[(i % n) as usize]
    }

    /// Vitesse donnée par l'endroit de la vitre qui touche la boule. L'arrivée
    /// ne compte pas : on vise toujours de la même façon.
    pub fn visee(&self, ecart: [f64; 2]) -> P3 {
        let r = &self.regle;
        let l = self.reglages.lineaire;
        let f = |u: f64| {
            let u = u.clamp(-1., 1.);
            l * u + (1. - l) * u * u * u
        };
        [f(ecart[0]) * r.vx, f(ecart[1]) * r.vy, r.vz]
    }

    pub(crate) fn naissance(&self, c: Case) -> Naissance {
        self.naissances[indice(c)]
    }
    pub(crate) fn note(&self, c: Case) -> i64 {
        self.notes[indice(c)]
    }

    pub fn ecart(&self, x: f64, y: f64) -> [f64; 2] {
        [
            (x - self.vitre[0]) / self.reglages.portee[0],
            (y - self.vitre[1]) / self.reglages.portee[1],
        ]
    }

    /// La vitre centrée en `c` touche-t-elle la matière visible de `case` ?
    fn touche(&self, c: [f64; 2], [x, y, z]: Case) -> bool {
        let g = &self.reglages;
        // Étendue visible : rognée du rayon, pleine contre une voisine.
        let etendue = |k: usize, i: i32| {
            let n = [NX, NY][k];
            let plein = |d: i32| {
                let mut v = [x, y, z];
                v[k] += d;
                i + d < 0 || i + d >= n || self.grille.couleur(v) != 0
            };
            let a = f64::from(i) + if plein(-1) { 0. } else { g.rayon[k] };
            let b = f64::from(i + 1) - if plein(1) { 0. } else { g.rayon[k] };
            (a, b)
        };
        let (ax, bx) = etendue(0, x);
        let (ay, by) = etendue(1, y);
        c[0] + g.corps[0] > ax
            && c[0] - g.corps[0] < bx
            && c[1] + g.corps[1] > ay
            && c[1] - g.corps[1] < by
    }

    /// Case dont la matière gênerait la vitre centrée en `c` dans la couche `z`.
    fn gene(&self, c: [f64; 2], z: i32) -> Option<Case> {
        (0..NX * NY)
            .map(|i| [i % NX, i / NX, z])
            .find(|&k| self.grille.couleur(k) != 0 && self.touche(c, k))
    }

    pub fn limites(&self) -> [[f64; 2]; 2] {
        let g = &self.reglages;
        let borne = |n: i32, k: usize| {
            let n = f64::from(n);
            // La vitre va jusqu'à la paroi, située un rayon au-delà des cases.
            [g.corps[k] - g.rayon[k], n + g.rayon[k] - g.corps[k]]
        };
        [borne(NX, 0), borne(NY, 1)]
    }

    /// Plus petit glissement qui fait passer la vitre dans la couche `z`.
    pub fn voie(&self, z: i32) -> Result<[f64; 2], Case> {
        let Some(fautive) = self.gene(self.vitre, z) else {
            return Ok([0.; 2]);
        };
        let l = self.limites();
        let mut meilleur: Option<(f64, [f64; 2])> = None;
        for i in -5..=5i32 {
            for j in -5..=5i32 {
                let d = [f64::from(i) * 0.1, f64::from(j) * 0.1];
                let c = [
                    (self.vitre[0] + d[0]).clamp(l[0][0], l[0][1]),
                    (self.vitre[1] + d[1]).clamp(l[1][0], l[1][1]),
                ];
                let n = d[0] * d[0] + d[1] * d[1];
                if meilleur.is_none_or(|(m, _)| n < m) && self.gene(c, z).is_none() {
                    meilleur = Some((n, [c[0] - self.vitre[0], c[1] - self.vitre[1]]));
                }
            }
        }
        meilleur.map(|(_, d)| d).ok_or(fautive)
    }

    /// Temps avant que la boule atteigne le plan `cran` ou la porte, avec son
    /// état et la matière à cet instant.
    pub fn avenir(&self, cran: i32) -> Option<(f64, bool, Vol, Grille)> {
        let vol = self.vol.as_ref()?;
        if vol.p[2] < f64::from(cran) || vol.case[2] < cran {
            return None;
        }
        let (mut v, mut g) = (vol.clone(), self.grille.clone());
        const HORIZON: f64 = 30.;
        match v.avancer(&mut g, &self.regle, cran, HORIZON, &mut |_| {}) {
            Suite::Vitre(r) => Some((HORIZON - r, false, v, g)),
            Suite::Sortie(r) => Some((HORIZON - r, true, v, g)),
            Suite::EnVol => None,
        }
    }

    fn deplacer(&mut self, c: Commandes) {
        let l = self.limites();
        let n = f64::from(NY);
        // Le pointeur couvre toute la section ; y vers le haut à l'écran.
        let voulu = [
            (c.x.clamp(-1., 1.) + 1.) * 0.5 * (l[0][1] - l[0][0]) + l[0][0],
            n - ((c.y.clamp(-1., 1.) + 1.) * 0.5 * (l[1][1] - l[1][0]) + l[1][0]),
        ];
        let Some(m) = &mut self.mouvement else {
            self.vitre = voulu;
            return;
        };
        m.t += PAS;
        let u = (m.t / m.duree).min(1.);
        self.z = m.de + (f64::from(m.vers) - m.de) * hermite(u, m.v0, m.v1);
        // Pendant la traversée d'une couche, la vitre reste dans le passage.
        let avance = f64::from(m.vers) > m.de;
        if avance {
            for k in 0..2 {
                let pas = m.glisse[k] * PAS / m.duree * 2.5;
                let d = if pas.abs() < m.glisse[k].abs() {
                    pas
                } else {
                    m.glisse[k]
                };
                self.vitre[k] += d;
                m.glisse[k] -= d;
            }
        }
        let vers = m.vers;
        if !avance || self.gene(voulu, vers - 1).is_none() {
            self.vitre = voulu;
        } else {
            // Glisser le long du bord sans entrer dans la matière.
            for k in 0..2 {
                let mut essai = self.vitre;
                essai[k] = voulu[k];
                if self.gene(essai, vers - 1).is_none() {
                    self.vitre = essai;
                }
            }
        }
        if u >= 1. {
            self.z = f64::from(vers);
            self.mouvement = None;
        }
    }

    fn briser(&mut self, case: Case, origine: P3, d: u8, couleur: u8) {
        self.mourants.push(Mourant {
            case,
            couleur,
            voisins: 0,
            tick: self.tick,
            retard: f64::from(d) / PROPAGATION,
            origine,
        });
    }

    fn oter(&mut self, case: Case, origine: P3, d: u8) {
        let couleur = self.grille.couleur(case);
        if couleur != 0 {
            self.grille.v[indice(case)] = 0;
            self.briser(case, origine, d, couleur);
        }
    }

    fn reculer(&mut self) {
        if self.cran == 0 {
            self.fendre();
            return;
        }
        self.bilan.reculs += 1;
        self.cran -= 1;
        self.elan = false;
        // La vitre recule dans une couche déjà traversée : elle y dégage sa place.
        while let Some(case) = self.gene(self.vitre, self.cran) {
            let origine = [self.vitre[0], self.vitre[1], f64::from(self.cran)];
            self.oter(case, origine, 0);
        }
        self.mouvement = Some(Mouvement {
            de: self.z,
            vers: self.cran,
            t: 0.,
            duree: DOUBLE,
            v0: 0.,
            v1: 0.,
            glisse: [0.; 2],
        });
        self.evenements.push(Evenement::Recul { cran: self.cran });
    }

    /// Plus de recul possible : une vie, et une onde qui dégage l'entrée.
    fn fendre(&mut self) {
        self.bilan.fentes += 1;
        self.vies = self.vies.saturating_sub(1);
        self.evenements.push(Evenement::Fente { vies: self.vies });
        let origine = [self.vitre[0], self.vitre[1], 0.];
        for i in 0..NX * NY * 5 {
            let case = [i % NX, i / NX % NY, i / (NX * NY)];
            self.oter(case, origine, case[2] as u8);
        }
        if self.vies == 0 {
            self.finir();
        }
    }

    fn finir(&mut self) {
        self.phase = Phase::Fin;
        self.vol = None;
        self.evenements.push(Evenement::Fin);
    }

    /// Tant qu'on la demande, l'avance prend un cran à chaque temps, sauf si la
    /// boule revient trop tôt ou si la matière est à portée de bras.
    fn avancer(&mut self, c: Commandes) {
        if !c.avance
            || self.mouvement.is_some()
            || !matches!(self.phase, Phase::Service | Phase::Vol)
        {
            return;
        }
        let k = self.reglages.distance;
        let voisine = |p: &Self, cran: i32| {
            cran + k < p.grille.longueur
                && (cran + 1..=cran + k).all(|z| p.gene(p.vitre, z).is_none())
        };
        if !voisine(self, self.cran) {
            self.elan = false;
            return;
        }
        let Ok(glisse) = self.voie(self.cran) else {
            return;
        };
        let duree = self.reglages.cran * DOUBLE;
        let temps = match self.phase {
            Phase::Service => f64::INFINITY,
            _ => match self.avenir(self.cran + 1) {
                Some((t, ..)) => t,
                None => return,
            },
        };
        if temps < duree + MARGE {
            self.elan = false;
            return;
        }
        let suite = temps >= 2. * duree + MARGE && voisine(self, self.cran + 1);
        let v0 = if self.elan { 1. } else { 0. };
        self.cran += 1;
        self.elan = suite;
        self.mouvement = Some(Mouvement {
            de: self.z,
            vers: self.cran,
            t: 0.,
            duree,
            v0,
            v1: if suite { 1. } else { 0. },
            glisse,
        });
        self.evenements.push(Evenement::Avance { cran: self.cran });
    }

    /// La boule a passé la porte.
    fn ouvrir(&mut self, vol: Vol) {
        self.phase = Phase::Envol;
        self.mouvement = None;
        self.elan = false;
        self.envol = 0.;
        self.depart = self.z;
        self.depassee = self.cran;
        self.bilan.salles += 1;
        self.score += 500 * u64::from(self.salle + 1);
        self.evenements.push(Evenement::Porte {
            p: vol.p,
            couleur: vol.couleur,
            salle: self.salle,
        });
        self.vol = Some(vol);
    }

    /// Durée de l'envol en doubles croches, et vitesse du début à la fin.
    pub fn envol(&self) -> Option<(f64, f64)> {
        (self.phase == Phase::Envol).then(|| {
            let d = f64::from(self.grille.longueur + LIAISON) - self.depart;
            (self.envol, d + ELAN)
        })
    }

    /// Le vaisseau suit la boule : une case par double croche, si bien que la
    /// matière traversée se joue comme une portée.
    fn suivre(&mut self) {
        self.envol += PAS / DOUBLE;
        let but = f64::from(self.grille.longueur + LIAISON);
        let d = but - self.depart;
        let (t, fin) = (self.envol, d + ELAN);
        let lent = |u: f64| u * u / (2. * ELAN);
        self.z = self.depart
            + if t < ELAN {
                lent(t)
            } else if t < fin - ELAN {
                t - ELAN * 0.5
            } else {
                d - lent((fin - t).max(0.))
            };
        // La boule file devant, puis attend au centre de la salle suivante.
        if let Some(v) = &mut self.vol {
            let r = (self.envol / 14.).min(1.);
            let s = r * r * (3. - 2. * r);
            v.p[2] = (v.p[2] + PAS / DOUBLE * 1.15).min(but);
            for (k, centre) in [3., 1.5].into_iter().enumerate() {
                v.p[k] += (centre - v.p[k]) * s * 0.06;
            }
        }
        while self.depassee < self.grille.longueur && f64::from(self.depassee) + 0.5 <= self.z {
            let z = self.depassee;
            self.depassee += 1;
            for i in 0..NX * NY {
                let case = [i % NX, i / NX, z];
                let couleur = self.grille.couleur(case);
                if couleur == 0 {
                    continue;
                }
                // L'œil passe au centre : ce qui s'y trouve éclate aussi.
                let axe = (2..4).contains(&case[0]) && case[1] == 1;
                let prise = axe || self.touche(self.vitre, case);
                if prise {
                    self.score += 25;
                    self.oter(case, [self.vitre[0], self.vitre[1], f64::from(z)], 0);
                } else {
                    self.notes[indice(case)] = self.tick;
                }
                self.evenements.push(Evenement::Note {
                    case,
                    couleur,
                    prise,
                });
            }
        }
        if t >= fin {
            let salle = self.salle + 1;
            self.entrer(salle);
        }
    }

    /// La vitre à gauche envoie vers la droite : l'angle du service se choisit.
    pub fn visee_service(&self) -> P3 {
        let l = self.limites();
        let u = |k: usize| {
            let milieu = (l[k][0] + l[k][1]) * 0.5;
            (milieu - self.vitre[k]) / (l[k][1] - milieu) * 0.7
        };
        self.visee([u(0), u(1)])
    }

    fn lancer(&mut self) {
        let v = self.visee_service();
        let couleur = self.donner();
        let vol = Vol::depart(self.vitre[0], self.vitre[1], self.cran, v, couleur);
        // Une matière collée à la vitre cède sous le lancer.
        self.oter(vol.case, vol.p, 0);
        self.evenements
            .push(Evenement::Lancer { p: vol.p, couleur });
        self.vol = Some(vol);
        self.phase = Phase::Vol;
    }

    /// La vitre donne sa couleur et prend la suivante.
    fn donner(&mut self) -> u8 {
        let couleur = self.file[0];
        self.file = [self.file[1], self.file[2], self.prochaine()];
        self.echange_pris = false;
        self.serie = 0;
        couleur
    }

    fn recevoir(&mut self, mut vol: Vol) -> bool {
        let e = self.ecart(vol.p[0], vol.p[1]);
        if e[0].abs() > 1. || e[1].abs() > 1. {
            self.evenements.push(Evenement::Manque { p: vol.p });
            self.vol = Some(vol);
            self.phase = Phase::Manque;
            self.attente = 0.9;
            self.vies = self.vies.saturating_sub(1);
            self.bilan.manques += 1;
            return false;
        }
        vol.v = self.visee(e);
        vol.couleur = self.donner();
        self.bilan.renvois += 1;
        self.evenements.push(Evenement::Renvoi {
            p: vol.p,
            couleur: vol.couleur,
            ecart: e,
        });
        self.vol = Some(vol);
        true
    }

    fn noter(&mut self, faits: &[Fait]) {
        for &f in faits {
            match f {
                Fait::Casse { p, n, .. } => {
                    self.origine = p;
                    self.serie += 1;
                    self.bilan.casses += n;
                    self.bilan.plus_grosse = self.bilan.plus_grosse.max(n);
                    self.score += 10 * u64::from(n) * u64::from(self.serie);
                }
                Fait::Pousse {
                    case,
                    axe,
                    sens,
                    rang,
                    ..
                } => {
                    self.bilan.pousses += 1;
                    self.naissances[indice(case)] = Naissance {
                        tick: self.tick,
                        axe,
                        sens,
                        rang,
                    };
                }
                Fait::Eclat { case, couleur, d } => {
                    let origine = self.origine;
                    self.briser(case, origine, d, couleur);
                }
                _ => {}
            }
            self.evenements.push(Evenement::Fait(f));
        }
    }

    pub fn pas(&mut self, c: Commandes) {
        self.evenements.clear();
        if self.phase == Phase::Fin {
            return;
        }
        self.tick += 1;
        let tick = self.tick;
        self.mourants
            .retain(|m| (tick - m.tick) as f64 * PAS < m.retard + DUREE_ECLAT);
        self.deplacer(c);
        match self.phase {
            Phase::Envol => return self.suivre(),
            Phase::Manque => {
                self.attente -= PAS;
                if let Some(v) = &mut self.vol {
                    for k in 0..3 {
                        v.p[k] += v.v[k] * PAS;
                    }
                }
                if self.attente <= 0. {
                    self.vol = None;
                    if self.vies == 0 {
                        self.finir();
                    } else {
                        self.phase = Phase::Service;
                    }
                }
                return;
            }
            _ => {}
        }
        if c.echange && self.reglages.echange && !self.echange_pris {
            self.file.swap(0, 1);
            self.echange_pris = true;
            self.evenements.push(Evenement::Echange);
        }
        self.avancer(c);
        if self.phase == Phase::Service && c.lance && self.mouvement.is_none() {
            self.lancer();
        }
        if self.phase != Phase::Vol {
            return;
        }
        let Some(mut vol) = self.vol.take() else {
            return;
        };
        let mut faits = std::mem::take(&mut self.faits);
        faits.clear();
        let mut reste = PAS;
        // Entre la vitre et un cristal voisin, un aller-retour dure au moins
        // deux doubles croches : quelques tours suffisent.
        for _ in 0..8 {
            match vol.avancer(&mut self.grille, &self.regle, self.cran, reste, &mut |f| {
                faits.push(f)
            }) {
                Suite::EnVol => {
                    self.vol = Some(vol);
                    break;
                }
                Suite::Sortie(_) => {
                    self.noter(&faits);
                    faits.clear();
                    self.ouvrir(vol);
                    break;
                }
                Suite::Vitre(r) => {
                    reste = r;
                    if !self.recevoir(vol) {
                        break;
                    }
                    let Some(v) = self.vol.take() else { break };
                    vol = v.clone();
                    self.vol = Some(v);
                }
            }
        }
        self.noter(&faits);
        // Une pousse contre la vitre repousse le vaisseau d'un cran.
        let cran = self.cran;
        let contre = faits
            .iter()
            .any(|f| matches!(f, Fait::Pousse { case, .. } if case[2] == cran));
        self.faits = faits;
        if contre && self.phase == Phase::Vol {
            self.reculer();
        }
    }
}
