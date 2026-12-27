//! Trajet de la boule face aux obstacles mobiles. Les enveloppes majorent
//! le déplacement du centre pendant chaque intervalle. Seul un point
//! intérieur à son instant exact confirme une collision. Une recherche
//! inachevée reste distincte d'un contact pour la visée stricte.
pub mod champ;

use super::{
    BOITE, CYLINDRE, Face, P, Rotation, SPHERE, dedans, intersection, moins, produit,
    trip_volume_interne,
};
use crate::passages::{Obstacle, Point, trip_centre_obstacle};

const MARGE_BUTOIR: f64 = 2e-6;
const BUDGET_NOEUDS: u32 = 4096;
const BUDGET_TRIANGLES: u32 = 4096;

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Noeud {
    pub ax: i32,
    pub ay: i32,
    pub az: i32,
    pub bx: i32,
    pub by: i32,
    pub bz: i32,
    pub premier: u16,
    pub quantite: u16,
    pub droite: u16,
}

const _: () = {
    use std::mem::{offset_of, size_of};
    assert!(size_of::<Tables>() == 48 && size_of::<Compte>() == 12);
    assert!(
        size_of::<Requete>() == 192
            && offset_of!(Requete, o) == 136
            && offset_of!(Requete, forme) == 188
    );
    assert!(
        size_of::<Resultat>() == 72
            && offset_of!(Resultat, temps) == 48
            && offset_of!(Resultat, contact) == 68
    );
    assert!(size_of::<Noeud>() == 32);
};

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Tables<'a> {
    pub brique: &'a [Face; 756],
    pub sommets: &'a [[i32; 3]; 2310],
    pub triangles: &'a [[u16; 3]; 4700],
    pub arbre: &'a [Noeud; 1917],
    pub racines: &'a [u16; 3],
    pub plans: &'a [[f64; 4]; 26],
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Requete {
    pub a: P,
    pub b: P,
    pub angles: P,
    pub monde_x: f64,
    pub monde_y: f64,
    pub centre_z: f64,
    pub profondeur: f64,
    pub t0: f64,
    pub t1: f64,
    pub debut: f64,
    pub fin: f64,
    pub o: Obstacle,
    pub forme: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Resultat {
    pub point: P,
    pub fraction: f64,
    pub centre_x: f64,
    pub centre_y: f64,
    pub temps: f32,
    pub intervalles: u32,
    pub parites: u32,
    pub noeuds: u32,
    pub triangles: u32,
    pub contact: bool,
    pub incertain: bool,
    pub incomplet: bool,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Compte {
    pub noeuds: u32,
    pub triangles: u32,
    pub incomplet: bool,
}

fn max_cpp(a: f64, b: f64) -> f64 {
    if a < b { b } else { a }
}

fn min_cpp(a: f64, b: f64) -> f64 {
    if b < a { b } else { a }
}

fn lerp(a: f64, b: f64, t: f64) -> f64 {
    if (a <= 0.0 && b >= 0.0) || (a >= 0.0 && b <= 0.0) {
        return t * b + (1.0 - t) * a;
    }
    if t == 1.0 {
        return b;
    }
    let x = a + t * (b - a);
    if (t > 1.0) == (b > a) {
        if b < x { x } else { b }
    } else if x < b {
        x
    } else {
        b
    }
}

fn dilater(p: P, e: f64) -> P {
    P {
        x: p.x * e,
        y: p.y * e,
        z: p.z * e,
    }
}

fn absolu_p(r: &Requete, u: f64) -> P {
    P {
        x: lerp(r.a.x, r.b.x, u),
        y: lerp(r.a.y, r.b.y, u),
        z: lerp(r.a.z, r.b.z, u),
    }
}

fn temps_p(r: &Requete, u: f64) -> f32 {
    lerp(r.t0, r.t1, u) as f32
}

fn centre_p(r: &Requete, u: f64) -> Point {
    trip_centre_obstacle(&r.o, r.monde_x as f32, r.monde_y as f32, temps_p(r, u))
}

fn enveloppe_plans(a: P, b: P, delta: f64, tables: &Tables<'_>) -> bool {
    let mut lo = 0.0;
    let mut hi = 1.0;
    for plan in tables.plans {
        let normale = P {
            x: plan[0],
            y: plan[1],
            z: plan[2],
        };
        let x = produit(normale, a) - plan[3] - delta;
        let y = produit(normale, b) - plan[3] - delta;
        if x > 0.0 && y > 0.0 {
            return false;
        }
        if x <= 0.0 && y <= 0.0 {
            continue;
        }
        let t = x / (x - y);
        if x > 0.0 {
            lo = max_cpp(lo, t);
        } else {
            hi = min_cpp(hi, t);
        }
        if lo > hi {
            return false;
        }
    }
    true
}

// Les trois directions du test de parité sont strictement positives.
// Une corde quelconque, elle, peut revenir en arrière ou rester sur un axe.
fn intervalle_butoir<const RAYON: bool>(
    noeud: &Noeud,
    point: P,
    vitesse: P,
    lo: &mut f64,
    hi: &mut f64,
    delta: f64,
) -> bool {
    let mini = [
        1e-6 * f64::from(noeud.ax) - delta,
        1e-6 * f64::from(noeud.ay) - delta,
        1e-6 * f64::from(noeud.az) - delta,
    ];
    let maxi = [
        1e-6 * f64::from(noeud.bx) + delta,
        1e-6 * f64::from(noeud.by) + delta,
        1e-6 * f64::from(noeud.bz) + delta,
    ];
    let points = [point.x, point.y, point.z];
    let vitesses = [vitesse.x, vitesse.y, vitesse.z];
    for ((&mini, &maxi), (&point, &vitesse)) in mini
        .iter()
        .zip(maxi.iter())
        .zip(points.iter().zip(vitesses.iter()))
    {
        if !RAYON && vitesse.abs() < 1e-15 {
            if point < mini || point > maxi {
                return false;
            }
        } else {
            let mut a = (mini - point) / vitesse;
            let mut b = (maxi - point) / vitesse;
            if !RAYON && a > b {
                std::mem::swap(&mut a, &mut b);
            }
            *lo = max_cpp(*lo, a);
            *hi = min_cpp(*hi, b);
            if *lo > *hi {
                return false;
            }
        }
    }
    true
}

fn sommet_butoir(v: [i32; 3]) -> P {
    P {
        x: 1e-6 * f64::from(v[0]),
        y: 1e-6 * f64::from(v[1]),
        z: 1e-6 * f64::from(v[2]),
    }
}

fn peut_contenir_butoir(a: P, b: P, delta: f64, t: &Tables<'_>) -> bool {
    let d = moins(b, a);
    for &racine in t.racines.iter() {
        if (racine as usize) >= t.arbre.len() {
            continue;
        }
        let mut lo = 0.0;
        let mut hi = 1.0;
        if intervalle_butoir::<false>(
            &t.arbre[racine as usize],
            a,
            d,
            &mut lo,
            &mut hi,
            delta + 4e-6,
        ) {
            return true;
        }
    }
    false
}

struct Parcours<'a, 'b> {
    compte: &'a mut Compte,
    tables: &'b Tables<'a>,
    point: P,
    direction: P,
    ts: [f64; 64],
    taille: usize,
}

impl<'a, 'b> Parcours<'a, 'b> {
    fn parcours(&mut self, r: usize, profondeur: usize) -> bool {
        if profondeur >= 32 {
            self.compte.incomplet = true;
            return false;
        }
        if self.compte.noeuds >= BUDGET_NOEUDS {
            self.compte.incomplet = true;
            return false;
        }
        self.compte.noeuds += 1;
        if r >= self.tables.arbre.len() {
            self.compte.incomplet = true;
            return false;
        }
        let n = self.tables.arbre[r];
        let mut lo = -MARGE_BUTOIR;
        let mut hi = 2.0;
        if !intervalle_butoir::<true>(&n, self.point, self.direction, &mut lo, &mut hi, 4e-6) {
            return true;
        }
        if n.quantite == 0 {
            return self.parcours(n.premier as usize, profondeur + 1)
                && self.parcours(n.droite as usize, profondeur + 1);
        }
        let debut = n.premier as usize;
        let fin = debut + n.quantite as usize;
        if fin > self.tables.triangles.len() {
            self.compte.incomplet = true;
            return false;
        }
        for i in debut..fin {
            if self.compte.triangles >= BUDGET_TRIANGLES {
                self.compte.incomplet = true;
                return false;
            }
            self.compte.triangles += 1;
            let [Some(a), Some(b), Some(c)] =
                self.tables.triangles[i].map(|indice| self.tables.sommets.get(indice as usize))
            else {
                self.compte.incomplet = true;
                return false;
            };
            let [a, b, c] = [*a, *b, *c].map(sommet_butoir);
            let t_rayon = intersection(
                self.point,
                self.direction,
                Face {
                    a,
                    u: moins(b, a),
                    v: moins(c, a),
                },
            );
            if t_rayon > -MARGE_BUTOIR && t_rayon < MARGE_BUTOIR {
                return false;
            }
            if !(MARGE_BUTOIR..2.0).contains(&t_rayon) {
                continue;
            }
            if self.taille == self.ts.len() {
                self.compte.incomplet = true;
                return false;
            }
            self.ts[self.taille] = t_rayon;
            self.taille += 1;
        }
        true
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_butoir(p: P, compte: &mut Compte, t: &Tables<'_>) -> bool {
    // Les trois coquilles forment une union. Un point intérieur à une
    // seule coquille reste intérieur même s'il est sur la paroi d'une autre.
    for &racine in t.racines.iter() {
        let mut lo = 0.0;
        let mut hi = 0.0;
        if (racine as usize) >= t.arbre.len() {
            continue;
        }
        if !intervalle_butoir::<false>(
            &t.arbre[racine as usize],
            p,
            P {
                x: 0.0,
                y: 0.0,
                z: 0.0,
            },
            &mut lo,
            &mut hi,
            4e-6,
        ) {
            continue;
        }
        let mut interieur = true;
        for direction in [
            P {
                x: 3.17,
                y: 0.239,
                z: 0.647,
            },
            P {
                x: 0.281,
                y: 4.812,
                z: 0.975,
            },
            P {
                x: 0.581,
                y: 0.213,
                z: 3.737,
            },
        ] {
            let mut etat = Parcours {
                compte: &mut *compte,
                tables: t,
                point: p,
                direction,
                ts: [0.0; 64],
                taille: 0,
            };
            if !etat.parcours(racine as usize, 0) {
                interieur = false;
                break;
            }
            etat.ts[..etat.taille].sort_unstable_by(f64::total_cmp);
            let mut distinct = 0usize;
            for i in 0..etat.taille {
                if distinct == 0 || etat.ts[i] - etat.ts[distinct - 1] >= 1e-7 {
                    etat.ts[distinct] = etat.ts[i];
                    distinct += 1;
                }
            }
            if distinct.is_multiple_of(2) {
                interieur = false;
                break;
            }
        }
        if interieur {
            return true;
        }
        if compte.incomplet {
            return false;
        }
    }
    false
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_cadre_butoir(a: P, b: P, delta: f64, t: &Tables<'_>) -> bool {
    peut_contenir_butoir(a, b, delta, t)
}

struct Bornes {
    vitesse: f64,
    erreur: f64,
}

fn bornes_aller_retour(r: &Requete, t_max: f64) -> Option<Bornes> {
    let echelle = if r.o.brique { 1.0 } else { r.monde_x / 360.0 };
    let travel = max_cpp(0.1, f64::from(r.o.trajet));
    let pause = max_cpp(0.0, f64::from(r.o.pause));
    let cycle = 2.0 * (travel + pause);
    if !f64::from(r.o.phase).is_finite() || !cycle.is_finite() || cycle > f64::from(f32::MAX) {
        return None;
    }
    let corde = f64::hypot(
        min_cpp(
            (f64::from(r.o.x2) - f64::from(r.o.x)).abs() * echelle,
            2.0 * r.monde_x,
        ),
        min_cpp(
            (f64::from(r.o.y2) - f64::from(r.o.y)).abs(),
            2.0 * r.monde_y,
        ),
    );
    let vitesse = 1.5 * corde / travel;
    let erreur = 32.0
        * f64::from(f32::EPSILON)
        * (vitesse * (1.0 + t_max + f64::from(r.o.phase).abs() + cycle)
            + r.monde_x
            + r.monde_y
            + corde
            + 1.0);
    if !erreur.is_finite() {
        return None;
    }
    Some(Bornes { vitesse, erreur })
}

fn vitesses(r: &Requete, fixe: bool) -> Option<(f64, f64)> {
    if fixe {
        return Some((0.0, 0.0));
    }
    let horizontal = r.o.mode == 2;
    let facteur = if horizontal && !r.o.brique {
        r.monde_x / 360.0
    } else {
        1.0
    };
    let amplitude = f64::from(r.o.amplitude).abs() * facteur;
    let vitesse_abs = f64::from(r.o.vitesse).abs();
    let t_max = max_cpp(r.t0.abs(), r.t1.abs());
    let v_max = amplitude * vitesse_abs;
    let monde_axe = if horizontal { r.monde_x } else { r.monde_y };
    let erreur = 24.0
        * f64::from(f32::EPSILON)
        * (amplitude * (1.0 + vitesse_abs * t_max + f64::from(r.o.phase).abs()) + monde_axe + 1.0);
    if r.o.mode == 1 {
        let bornes = bornes_aller_retour(r, t_max)?;
        return Some((bornes.vitesse, bornes.erreur));
    }
    Some((v_max, erreur))
}

#[derive(Clone, Copy)]
enum FormeEnveloppe {
    Boite(i32),
    Plans,
    Bumper,
}

#[derive(Clone, Copy)]
enum ModeBalayage {
    Forme(FormeEnveloppe),
    Sphere,
}

struct Balayage<'a> {
    mode: ModeBalayage,
    rotation: Rotation,
    requete: &'a Requete,
    tables: &'a Tables<'a>,
    compte: &'a mut Compte,
    resultat: Resultat,
    v_max: f64,
    erreur: f64,
    axe: f64,
}

impl Balayage<'_> {
    fn local(&self, centre: Point, point: P) -> P {
        let r = self.requete;
        self.rotation.local(
            point,
            P {
                x: centre.x,
                y: centre.y,
                z: r.centre_z,
            },
            P {
                x: f64::from(r.o.largeur),
                y: f64::from(r.o.hauteur),
                z: r.profondeur,
            },
        )
    }

    fn enregistrer(&mut self, fraction: f64, temps: f32, point: P, centre: Point) {
        self.resultat.fraction = fraction;
        self.resultat.temps = temps;
        self.resultat.point = point;
        self.resultat.centre_x = centre.x;
        self.resultat.centre_y = centre.y;
        self.resultat.contact = true;
    }

    fn enveloppe_forme(&self, kind: FormeEnveloppe, a: P, b: P, delta: f64) -> bool {
        match kind {
            FormeEnveloppe::Boite(_) => {
                let e = 1.0 / (1.0 + 2.0 * (delta + 4e-6));
                trip_volume_interne(BOITE, dilater(a, e), dilater(b, e))
            }
            FormeEnveloppe::Plans => enveloppe_plans(a, b, delta, self.tables),
            FormeEnveloppe::Bumper => peut_contenir_butoir(a, b, delta, self.tables),
        }
    }

    fn contient_forme(&mut self, kind: FormeEnveloppe, p: P) -> bool {
        match kind {
            FormeEnveloppe::Boite(forme) => trip_volume_interne(forme, p, p),
            FormeEnveloppe::Plans => dedans(p, self.tables.brique),
            FormeEnveloppe::Bumper => trip_butoir(p, &mut *self.compte, self.tables),
        }
    }

    fn interieur(&mut self, f: f64) -> bool {
        let point = absolu_p(self.requete, f);
        let temps = temps_p(self.requete, f);
        let centre = trip_centre_obstacle(
            &self.requete.o,
            self.requete.monde_x as f32,
            self.requete.monde_y as f32,
            temps,
        );
        let p = self.local(centre, point);
        match self.mode {
            ModeBalayage::Sphere => {
                if trip_volume_interne(SPHERE, p, p) {
                    self.enregistrer(f, temps, point, centre);
                    true
                } else {
                    false
                }
            }
            ModeBalayage::Forme(kind) => {
                if !self.enveloppe_forme(kind, p, p, 0.0) {
                    return false;
                }
                if self.resultat.parites >= 24 {
                    self.resultat.incertain = true;
                    return false;
                }
                self.resultat.parites += 1;
                if !self.contient_forme(kind, p) {
                    return false;
                }
                self.enregistrer(f, temps, point, centre);
                true
            }
        }
    }

    fn chercher(&mut self, u: f64, v: f64, niveau: u32) -> bool {
        match self.mode {
            ModeBalayage::Sphere => {
                if self.resultat.intervalles == 192 {
                    self.resultat.incertain = true;
                    return false;
                }
            }
            ModeBalayage::Forme(_) => {
                if self.resultat.intervalles >= 64 || self.resultat.parites >= 24 {
                    self.resultat.incertain = true;
                    return false;
                }
            }
        }
        self.resultat.intervalles += 1;
        let m = (u + v) * 0.5;
        let centre_m = centre_p(self.requete, m);
        let delta = (self.v_max * (self.requete.t1 - self.requete.t0) * (v - u) * 0.5
            + self.erreur)
            / self.axe;
        let a = self.local(centre_m, absolu_p(self.requete, u));
        let b = self.local(centre_m, absolu_p(self.requete, v));
        let passe = match self.mode {
            ModeBalayage::Forme(kind) => self.enveloppe_forme(kind, a, b, delta),
            ModeBalayage::Sphere => {
                // Le maillage normalisé contient une boule de rayon 0,499.
                let e = 1.0 / (1.0 + (delta + 4e-6) / 0.499);
                trip_volume_interne(SPHERE, dilater(a, e), dilater(b, e))
            }
        };
        if !passe {
            return false;
        }
        match self.mode {
            ModeBalayage::Sphere => {
                if self.interieur(u) {
                    return true;
                }
                if self.interieur(m) {
                    let mut gauche = u;
                    let mut droite = m;
                    for _ in 0..13 {
                        let essai = (gauche + droite) * 0.5;
                        if self.interieur(essai) {
                            droite = essai;
                        } else {
                            gauche = essai;
                        }
                    }
                    return true;
                }
                if niveau == 12 {
                    if self.interieur(v) {
                        return true;
                    }
                    self.resultat.incertain = true;
                    return false;
                }
                self.chercher(u, m, niveau + 1) || self.chercher(m, v, niveau + 1)
            }
            ModeBalayage::Forme(_) => {
                if self.interieur(u) || self.interieur(m) {
                    return true;
                }
                if niveau == 8 {
                    if self.interieur(v) {
                        return true;
                    }
                    self.resultat.incertain = true;
                    return false;
                }
                self.chercher(u, m, niveau + 1) || self.chercher(m, v, niveau + 1)
            }
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_balayer(r: &Requete, tables: &Tables<'_>) -> Resultat {
    let mode = match r.forme {
        BOITE..=CYLINDRE => ModeBalayage::Forme(FormeEnveloppe::Boite(r.forme)),
        SPHERE => ModeBalayage::Sphere,
        5 => ModeBalayage::Forme(FormeEnveloppe::Plans),
        6 => ModeBalayage::Forme(FormeEnveloppe::Bumper),
        _ => return Resultat::default(),
    };
    let fixe = r.o.mode == 0 && matches!(mode, ModeBalayage::Forme(FormeEnveloppe::Bumper));
    let sphere = matches!(mode, ModeBalayage::Sphere);
    let largeur = f64::from(r.o.largeur);
    let hauteur = f64::from(r.o.hauteur);
    // Le moteur d'origine ne traite pas de la même façon les temps NaN
    // d'une sphère et ceux des autres formes.
    let ordre_valide = if sphere {
        !(r.t0 > r.t1 || r.debut > r.fin)
    } else {
        r.t0 <= r.t1 && r.debut <= r.fin
    };
    if (!fixe && !(1..=3).contains(&r.o.mode))
        || largeur <= 0.0
        || hauteur <= 0.0
        || r.profondeur <= 0.0
        || !ordre_valide
    {
        return Resultat::default();
    }
    let mut compte = Compte::default();
    let mut balayage = Balayage {
        mode,
        rotation: Rotation::nouvelle(r.angles),
        requete: r,
        tables,
        compte: &mut compte,
        resultat: Resultat::default(),
        v_max: 0.0,
        erreur: 0.0,
        axe: min_cpp(min_cpp(largeur, hauteur), r.profondeur),
    };
    if r.a.x == r.b.x && r.a.y == r.b.y && r.a.z == r.b.z {
        // Au service, seule la place libre à l'instant final compte.
        balayage.interieur(r.fin);
    } else {
        let Some((vitesse, erreur)) = vitesses(r, fixe) else {
            return Resultat::default();
        };
        if !sphere && (!vitesse.is_finite() || !erreur.is_finite()) {
            return Resultat::default();
        }
        balayage.v_max = vitesse;
        balayage.erreur = erreur;
        balayage.chercher(r.debut, r.fin, 0);
    }
    let mut resultat = balayage.resultat;
    resultat.noeuds = compte.noeuds;
    resultat.triangles = compte.triangles;
    resultat.incomplet = compte.incomplet;
    resultat
}

#[cfg(test)]
mod tests {
    use super::*;

    pub(super) struct TablesTest {
        brique: Box<[Face; 756]>,
        sommets: Box<[[i32; 3]; 2310]>,
        triangles: Box<[[u16; 3]; 4700]>,
        arbre: Box<[Noeud; 1917]>,
        racines: Box<[u16; 3]>,
        plans: Box<[[f64; 4]; 26]>,
    }

    impl TablesTest {
        pub(super) fn nouvelles() -> Self {
            Self {
                brique: Box::new(std::array::from_fn(|_| Face::default())),
                sommets: Box::new(std::array::from_fn(|_| [0, 0, 0])),
                triangles: Box::new(std::array::from_fn(|_| [0, 0, 0])),
                arbre: Box::new(std::array::from_fn(|_| Noeud::default())),
                racines: Box::new([u16::MAX; 3]),
                plans: Box::new(std::array::from_fn(|_| [0.0, 0.0, 0.0, 0.0])),
            }
        }

        pub(super) fn tables(&self) -> Tables<'_> {
            Tables {
                brique: &self.brique,
                sommets: &self.sommets,
                triangles: &self.triangles,
                arbre: &self.arbre,
                racines: &self.racines,
                plans: &self.plans,
            }
        }
    }

    fn requete(forme: i32, mode: i32) -> Requete {
        let obstacle = Obstacle {
            mode,
            largeur: 1.0,
            hauteur: 1.0,
            trajet: 1.0,
            ..Obstacle::default()
        };
        Requete {
            a: P::default(),
            b: P {
                x: 1.0,
                y: 0.0,
                z: 0.0,
            },
            angles: P::default(),
            monde_x: 360.0,
            monde_y: 640.0,
            centre_z: 0.0,
            profondeur: 1.0,
            t0: 0.0,
            t1: 1.0,
            debut: 0.0,
            fin: 1.0,
            o: obstacle,
            forme,
        }
    }

    fn noeud_large() -> Noeud {
        Noeud {
            ax: -1_000_000,
            ay: -1_000_000,
            az: -1_000_000,
            bx: 1_000_000,
            by: 1_000_000,
            bz: 1_000_000,
            premier: 0,
            quantite: 0,
            droite: 0,
        }
    }

    #[test]
    fn lerp_reproduit_la_reference() {
        assert_eq!(lerp(0.0, 10.0, 0.5), 5.0);
        assert_eq!(lerp(-5.0, 5.0, 0.25), -2.5);
        assert_eq!(lerp(2.0, 4.0, 2.0), 6.0);
        assert_eq!(lerp(4.0, 2.0, 2.0), 0.0);
        assert_eq!(lerp(10.0, 20.0, 1.0), 20.0);
    }

    #[test]
    fn max_min_comme_en_cpp() {
        assert_eq!(max_cpp(1.0, 2.0), 2.0);
        assert_eq!(min_cpp(1.0, 2.0), 1.0);
        assert!(max_cpp(f64::NAN, 1.0).is_nan());
        assert!(min_cpp(f64::NAN, 1.0).is_nan());
        assert_eq!(min_cpp(1.0, f64::NAN), 1.0);
        assert_eq!(max_cpp(1.0, f64::NAN), 1.0);
    }

    #[test]
    fn intervalle_butoir_limites() {
        let noeud = noeud_large();
        let mut lo = 0.0;
        let mut hi = 0.0;
        assert!(intervalle_butoir::<false>(
            &noeud,
            P::default(),
            P::default(),
            &mut lo,
            &mut hi,
            0.0
        ));
        assert!(!intervalle_butoir::<false>(
            &noeud,
            P {
                x: 2.0,
                y: 0.0,
                z: 0.0
            },
            P::default(),
            &mut lo,
            &mut hi,
            0.0
        ));
    }

    #[test]
    fn cadre_butoir_racines_invalides_et_grille() {
        let mut test = TablesTest::nouvelles();
        assert!(!trip_cadre_butoir(
            P::default(),
            P::default(),
            0.0,
            &test.tables()
        ));
        test.arbre[0] = noeud_large();
        test.racines[0] = 0;
        assert!(trip_cadre_butoir(
            P::default(),
            P::default(),
            0.0,
            &test.tables()
        ));
        assert!(!trip_cadre_butoir(
            P {
                x: 2.0,
                y: 0.0,
                z: 0.0
            },
            P {
                x: 2.0,
                y: 0.0,
                z: 0.0
            },
            0.0,
            &test.tables()
        ));
    }

    #[test]
    fn butoir_hors_noeud_ne_compte_rien() {
        let mut test = TablesTest::nouvelles();
        test.arbre[0] = noeud_large();
        test.racines[0] = 0;
        let mut compte = Compte::default();
        assert!(!trip_butoir(
            P {
                x: 2.0,
                y: 0.0,
                z: 0.0
            },
            &mut compte,
            &test.tables()
        ));
        assert_eq!(compte.noeuds, 0);
        assert!(!compte.incomplet);
    }

    #[test]
    fn butoir_profondeur_limitee() {
        let mut test = TablesTest::nouvelles();
        *test.racines = [0; 3];
        let mut compte = Compte::default();
        assert!(!trip_butoir(P::default(), &mut compte, &test.tables()));
        assert_eq!(compte.noeuds, 32);
        assert!(compte.incomplet);
    }

    #[test]
    fn enveloppe_plans_rejette() {
        let mut test = TablesTest::nouvelles();
        test.plans[0] = [1.0, 0.0, 0.0, 0.5];
        assert!(!enveloppe_plans(
            P {
                x: 1.0,
                y: 0.0,
                z: 0.0
            },
            P {
                x: 1.0,
                y: 0.0,
                z: 0.0
            },
            0.0,
            &test.tables()
        ));
        assert!(enveloppe_plans(
            P::default(),
            P::default(),
            0.0,
            &test.tables()
        ));
    }

    #[test]
    fn bornes_aller_retour_phase_nan() {
        let mut r = requete(4, 1);
        r.o.phase = f32::NAN;
        assert!(bornes_aller_retour(&r, 1.0).is_none());
    }

    #[test]
    fn bornes_aller_retour_vitesse() {
        let mut r = requete(4, 1);
        r.o.x = 0.0;
        r.o.x2 = 10.0;
        r.o.y = 0.0;
        r.o.y2 = 0.0;
        let option = bornes_aller_retour(&r, 1.0);
        assert!(option.is_some());
        if let Some(bornes) = option {
            assert_eq!(bornes.vitesse, 15.0);
            assert!(bornes.erreur.is_finite());
        }
    }

    #[test]
    fn balayer_formes_inconnues_et_limites() {
        let test = TablesTest::nouvelles();
        let resultat = trip_balayer(&requete(99, 2), &test.tables());
        assert!(!resultat.contact);
        assert_eq!(resultat.intervalles, 0);
        let mut r = requete(5, 2);
        r.o.largeur = 0.0;
        assert!(!trip_balayer(&r, &test.tables()).contact);
        assert!(!trip_balayer(&requete(5, 0), &test.tables()).contact);
        assert!(!trip_balayer(&requete(6, -1), &test.tables()).contact);
        assert!(!trip_balayer(&requete(4, 0), &test.tables()).contact);
    }

    #[test]
    fn balayer_intervalles_inverses() {
        let test = TablesTest::nouvelles();
        let mut r = requete(1, 2);
        r.t0 = 1.0;
        r.t1 = 0.0;
        assert!(!trip_balayer(&r, &test.tables()).contact);
        let mut r = requete(4, 2);
        r.t0 = 1.0;
        r.t1 = 0.0;
        assert!(!trip_balayer(&r, &test.tables()).contact);
    }

    #[test]
    fn balayer_placement_butoir_fixe_enveloppe_invalide() {
        let test = TablesTest::nouvelles();
        let mut r = requete(6, 0);
        r.b = r.a;
        let resultat = trip_balayer(&r, &test.tables());
        assert!(!resultat.contact);
        assert_eq!(resultat.parites, 0);
        assert_eq!(resultat.noeuds, 0);
    }

    #[test]
    fn balayer_placement_convexe_lointain() {
        let test = TablesTest::nouvelles();
        let mut r = requete(0, 2);
        r.a = P {
            x: 10.0,
            y: 10.0,
            z: 10.0,
        };
        r.b = r.a;
        let resultat = trip_balayer(&r, &test.tables());
        assert!(!resultat.contact);
        assert_eq!(resultat.parites, 0);
    }

    #[test]
    fn service_ne_verifie_que_la_fin_du_trajet() {
        let t = TablesTest::nouvelles();
        for forme in [BOITE, SPHERE] {
            let mut r = requete(forme, 1);
            r.b = r.a;
            r.o.x2 = 4.0;
            let libre = trip_balayer(&r, &t.tables());
            assert!(!libre.contact && !libre.incertain);
            assert_eq!(libre.intervalles, 0);
            r.o.x = 4.0;
            r.o.x2 = 0.0;
            let pris = trip_balayer(&r, &t.tables());
            assert!(pris.contact && !pris.incertain);
            assert_eq!(pris.intervalles, 0);
            assert_eq!(pris.fraction, 1.0);
            assert_eq!(pris.temps, 1.0);
            assert_eq!(pris.centre_x, 0.0);
        }
    }

    #[test]
    fn la_sphere_affine_le_premier_instant_interieur() {
        let t = TablesTest::nouvelles();
        let mut r = requete(SPHERE, 2);
        r.a.x = -1.0;
        r.b.x = 1.0;
        r.t0 = 2.0;
        r.t1 = 3.0;
        let s = trip_balayer(&r, &t.tables());
        assert!(s.contact && !s.incertain);
        assert!(s.fraction > 0.25 && s.fraction < 0.251);
        assert_eq!(s.point.x, 2.0 * s.fraction - 1.0);
        assert_eq!(s.temps, (2.0 + s.fraction) as f32);
        assert_eq!(s.intervalles, 1);
        assert_eq!(s.parites, 0);
    }

    #[test]
    fn trajectoire_rasante_sans_penetration() {
        let t = TablesTest::nouvelles();
        for forme in [BOITE, SPHERE] {
            let mut r = requete(forme, 2);
            r.a.x = -1.0;
            r.a.y = 0.5;
            r.b.y = 0.5;
            let s = trip_balayer(&r, &t.tables());
            assert!(!s.contact);
            assert!(s.incertain);
            assert!(s.intervalles <= if forme == SPHERE { 192 } else { 64 });
            assert!(s.parites <= 24);
        }
    }

    #[test]
    fn le_milieu_du_trajet_peut_etre_le_seul_point_occupe() {
        let t = TablesTest::nouvelles();
        let mut r = requete(BOITE, 1);
        r.o.x = -3.0;
        r.o.x2 = 3.0;
        r.a.y = -0.1;
        r.b.x = 0.0;
        r.b.y = 0.1;
        let s = trip_balayer(&r, &t.tables());
        assert!(s.contact);
        assert_eq!(s.fraction, 0.5);
        assert_eq!(s.centre_x, 0.0);
        assert_eq!(s.point.y, 0.0);
        assert_eq!(s.intervalles, 1);
        assert_eq!(s.parites, 1);
    }

    #[test]
    fn butoir_arrete_un_triangle_corrompu_ou_un_budget_epuise() {
        let mut t = TablesTest::nouvelles();
        t.racines[0] = 0;
        t.arbre[0] = noeud_large();
        t.arbre[0].quantite = 1;
        t.triangles[0][1] = u16::MAX;
        for initial in [0, BUDGET_TRIANGLES] {
            let mut c = Compte {
                triangles: initial,
                ..Compte::default()
            };
            assert!(!trip_butoir(P::default(), &mut c, &t.tables()));
            assert!(c.incomplet);
            assert_eq!(c.noeuds, 1);
            assert_eq!(c.triangles, (initial + 1).min(BUDGET_TRIANGLES));
        }
    }
}
