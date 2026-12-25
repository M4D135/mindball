//! Voies libres à travers le décor : trajet du vaisseau, passage d'une bille
//! et pose d'une bille immobile.
use super::decor::{Decor, Tranche};
use super::{R, RAYON, epaisseur, temps, vers_monde};
use crate::bille_tenue;
use crate::nombres::{borner, hypot3, lerp_std, max_std, min_std, sinus_cosinus};
use crate::simulation::PAS;
use crate::types::{Obstacle, Porte, V, est};
use crate::volumes::{self, Compte, P};
use crate::{mobiles, portes};
use std::f64::consts::PI;

/// Ce qui barre l'œil de la Démo.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Obstruction {
    Porte = 1,
    Obstacle = 2,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub(super) struct Route {
    /// Abscisse atteinte sans rien toucher.
    pub libre: f64,
    pub axe: V,
    pub solide: Option<Obstruction>,
}

const EPS: f64 = 1e-8;
const FRACTIONS: [f64; 3] = [-0.26, 0., 0.26];
const GRILLE: [f64; 7] = [-0.92, -0.62, -0.31, 0., 0.31, 0.62, 0.92];

/// Formes de `volumes::coupe`.
const PYRAMIDE: u32 = 1;
const CONE: u32 = 2;
const CYLINDRE: u32 = 3;
const SPHERE: u32 = 4;

pub(super) fn demi_diagonale(o: &Obstacle) -> f64 {
    0.5 * f64::from(hypot3(o.largeur, o.hauteur, o.profondeur))
}
fn milieu(o: &Obstacle, z: f64) -> f64 {
    z + f64::from(o.profondeur) * 0.5
}
/// Vrai si un trou laisse passer un disque en `p` à cet instant.
pub(super) fn ouverte(g: &Porte, p: V, t: f32, demi: V, rayon: f32) -> bool {
    let mut trous = g.trous.iter();
    trous.any(|h| portes::admet(portes::ouvrir(h.into(), t, demi), p, rayon))
}

/// Tronçon de couloir à dégager autour d'un axe.
#[derive(Clone, Copy)]
struct Troncon {
    de: f64,
    a: f64,
    marge: f64,
    t: f32,
    demi: V,
}
impl Troncon {
    fn recoupe(&self, z: f64, fin: f64) -> bool {
        self.de <= fin + self.marge && self.a >= z - self.marge
    }
    /// Emprise longitudinale d'un obstacle, ou rien s'il est ailleurs.
    fn entree(&self, o: &Obstacle, origine: f64) -> Option<Emprise> {
        let z = origine + f64::from(o.z);
        let centre = milieu(o, z);
        let incline = o.rotation_x.abs() > 0.01 || o.rotation_y.abs() > 0.01;
        let rayon = demi_diagonale(o);
        let (face, fond) = if incline {
            (centre - rayon, centre + rayon)
        } else {
            (z, z + f64::from(o.profondeur))
        };
        self.recoupe(face, fond).then_some(Emprise {
            face,
            centre,
            rayon,
            incline,
        })
    }
    fn touche(&self, o: &Obstacle, e: &Emprise, p: V) -> bool {
        if e.incline {
            self.touche_incline(o, e.centre, p)
        } else {
            portes::contient(o.into(), self.t, self.demi, p, self.marge as f32)
        }
    }
    /// Projette le tronçon dans les trois axes de l'obstacle : une sphère
    /// enveloppante fermerait des voies latérales réelles.
    fn touche_incline(&self, o: &Obstacle, centre: f64, p: V) -> bool {
        const RAD: f64 = PI / 180.;
        let angle = |a: f32| sinus_cosinus(f64::from(a) * RAD);
        let ((sx, cx), (sy, cy)) = (angle(o.rotation_x), angle(o.rotation_y));
        let (sz, cz) = angle(o.angle);
        let c = portes::deplacer(o.into(), self.t, self.demi);
        let (x, y) = (p.x - c.x, p.y - c.y);
        let (u, v) = (cz * x + sz * y, -sz * x + cz * y);
        let origine = [cy * u, cx * v + sx * sy * u, -sx * v + cx * sy * u];
        let pente = [-sy, sx * cy, cx * cy];
        let taille = [o.largeur, o.hauteur, o.profondeur];
        let (mut lo, mut hi) = (self.de - centre, self.a - centre);
        for i in 0..3 {
            let demi = f64::from(taille[i]) * 0.5 + self.marge;
            if pente[i].abs() < 1e-7 {
                if origine[i].abs() > demi {
                    return false;
                }
                continue;
            }
            let v1 = (-demi - origine[i]) / pente[i];
            let v2 = (demi - origine[i]) / pente[i];
            lo = max_std(lo, min_std(v1, v2));
            hi = min_std(hi, max_std(v1, v2));
            if lo > hi {
                return false;
            }
        }
        true
    }
    /// Un même axe est-il libre sur tout le tronçon ?
    fn libre(&self, decor: &Decor, p: V) -> bool {
        if p.x.abs() > self.demi.x - self.marge || p.y.abs() > self.demi.y - self.marge {
            return false;
        }
        decor.tranches().all(|n| {
            n.section.portes.iter().all(|g| {
                let z = n.origine + f64::from(g.z);
                !self.recoupe(z, z + f64::from(epaisseur(g)))
                    || ouverte(g, p, self.t, self.demi, self.marge as f32)
            }) && n.debout().all(|o| {
                let entree = self.entree(o, n.origine);
                !entree.is_some_and(|e| self.touche(o, &e, p))
            })
        })
    }
}
struct Emprise {
    face: f64,
    centre: f64,
    rayon: f64,
    incline: bool,
}

/// Le plus proche axe libre trouvé autour de l'axe voulu.
struct Detour<'a> {
    decor: &'a Decor,
    troncon: Troncon,
    voulu: V,
    axe: V,
    prix: f64,
}
impl Detour<'_> {
    fn essayer(&mut self, x: f64, y: f64) {
        let p = V::new(x, y);
        let prix = (p - self.voulu).norme2();
        if prix < self.prix && self.troncon.libre(self.decor, p) {
            (self.axe, self.prix) = (p, prix);
        }
    }
}

/// Trajet d'une bille pendant un pas, ou pendant une fraction de ce pas.
#[derive(Clone, Copy)]
pub(super) struct Trajet {
    pub a: V,
    pub z0: f64,
    pub b: V,
    pub z1: f64,
    /// Bille tenue par la raquette : toute la corde compte, pas des points.
    pub collee: bool,
    pub debut: f64,
    pub fin: f64,
    /// Refuse aussi ce que le calcul ne sait pas trancher.
    pub stricte: bool,
}
impl Trajet {
    pub fn new(a: impl Into<V>, z0: f64, b: impl Into<V>, z1: f64) -> Self {
        Self {
            a: a.into(),
            z0,
            b: b.into(),
            z1,
            collee: false,
            debut: 0.,
            fin: 1.,
            stricte: false,
        }
    }
    /// Fractions du trajet entre deux plans. Une frontière seule ne traverse
    /// aucune épaisseur.
    fn entre(&self, front: f64, fond: f64) -> Option<(f64, f64)> {
        let dz = self.z1 - self.z0;
        if dz.abs() < EPS {
            return (self.z0 >= front && self.z0 <= fond).then_some((0., 1.));
        }
        let (mut lo, mut hi) = ((front - self.z0) / dz, (fond - self.z0) / dz);
        if lo > hi {
            (lo, hi) = (hi, lo);
        }
        lo = max_std(lo, 0.);
        hi = min_std(hi, 1.);
        // Un NaN garde le trajet, comme les deux comparaisons d'origine.
        (lo <= hi && !matches!((hi - lo).partial_cmp(&EPS), Some(std::cmp::Ordering::Less)))
            .then_some((lo, hi))
    }
    fn point(&self, f: f64) -> V {
        self.a + (self.b - self.a) * f
    }
}
/// Points de contrôle d'un intervalle.
fn etapes(lo: f64, hi: f64) -> [f64; 5] {
    [
        lo,
        lerp_std(lo, hi, 0.25),
        (lo + hi) * 0.5,
        lerp_std(lo, hi, 0.75),
        hi,
    ]
}

struct Passage<'a> {
    decor: &'a Decor,
    trajet: Trajet,
    /// Tick au début du pas.
    tick: f64,
    /// Poussée d'une caisse mobile sur un trajet tenu, si la sonde l'attend.
    poussee: Option<&'a mut [f32; 2]>,
}

impl Passage<'_> {
    fn instant(&self, f: f64) -> f32 {
        ((self.tick + lerp_std(self.trajet.debut, self.trajet.fin, f)) * PAS) as f32
    }
    fn porte_libre(&self, g: &Porte, origine: f64) -> bool {
        let t = &self.trajet;
        if !t.stricte && g.cassable && g.trous.is_empty() {
            return true; // Forme historique, sans contrat de profondeur.
        }
        let z = origine + f64::from(g.z);
        let Some((lo, hi)) = t.entre(z, z + f64::from(epaisseur(g))) else {
            return true;
        };
        if t.collee {
            return self.reste_dedans(g, lo, hi, 0);
        }
        etapes(lo, hi)
            .iter()
            .all(|f| ouverte(g, t.point(*f), self.instant(*f), self.decor.demi, 0.))
    }
    /// Une bille tenue ne saute pas d'un trou à l'autre à travers le montant,
    /// sauf là où ils se chevauchent.
    fn reste_dedans(&self, g: &Porte, u: f64, v: f64, niveau: u32) -> bool {
        let milieu = (u + v) * 0.5;
        let mut vus = [false; 3];
        let rayon = if self.trajet.collee && !self.trajet.stricte {
            RAYON
        } else {
            0.
        };
        for h in &g.trous {
            let passe = [u, milieu, v].map(|f| {
                let h = portes::ouvrir(h.into(), self.instant(f), self.decor.demi);
                portes::admet(h, self.trajet.point(f), rayon)
            });
            if passe == [true; 3] {
                return true;
            }
            for (vu, p) in vus.iter_mut().zip(passe) {
                *vu |= p;
            }
        }
        niveau != 6
            && vus == [true; 3]
            && self.reste_dedans(g, u, milieu, niveau + 1)
            && self.reste_dedans(g, milieu, v, niveau + 1)
    }

    fn obstacle_libre(&mut self, o: &Obstacle, origine: f64) -> bool {
        let t = &self.trajet;
        let z = origine + f64::from(o.z);
        let incline = f64::from(o.rotation_x.abs()) > 0.01 || f64::from(o.rotation_y.abs()) > 0.01;
        if incline || t.collee {
            return self.volume_libre(o, milieu(o, z));
        }
        let Some((lo, hi)) = t.entre(z, z + f64::from(o.profondeur)) else {
            return true;
        };
        !etapes(lo, hi).iter().any(|f| {
            let p = t.point(*f);
            portes::contient(o.into(), self.instant(*f), self.decor.demi, p, 0.)
        })
    }
    /// Même question avec le maillage affiché, incliné ou en mouvement.
    fn volume_libre(&mut self, o: &Obstacle, centre: f64) -> bool {
        let t = &self.trajet;
        if o.largeur <= 0. || o.hauteur <= 0. || o.profondeur <= 0. {
            return true;
        }
        let rayon = demi_diagonale(o);
        let Some((lo, hi)) = t.entre(centre - rayon, centre + rayon) else {
            return true;
        };
        let fixe = o.mode == "fixed";
        let mobile = matches!(&*o.mode, "move_x" | "move_y" | "move_ab");
        let entree = |autoriser_fixe| mobiles::Entree {
            o: o.balaye(),
            monde: self.decor.demi,
            z_centre: centre,
            taille: o.taille(),
            rotation: o.rotation(),
            a: profond(t.a, t.z0),
            b: profond(t.b, t.z1),
            t0: (self.tick + t.debut) * PAS,
            t1: (self.tick + t.fin) * PAS,
            debut: lo,
            fin: hi,
            fixe,
            autoriser_fixe,
        };
        let passe = |r: mobiles::Resultat| !(r.touche || t.stricte && r.incertain);
        // Le bumper a son propre maillage, quelle que soit sa forme déclarée.
        if est(&o.genre, "bumper") {
            if !(fixe || matches!(&*o.mode, "move_x" | "move_y")) {
                return !t.stricte;
            }
            let mut compte = Compte::default();
            return passe(mobiles::chercher(
                entree(true),
                volumes::bumper_possible,
                |p| volumes::bumper_dedans(p, &mut compte),
            ));
        }
        let boule = o.forme == "sphere";
        let forme = match &*o.forme {
            "pyramid" => Some(PYRAMIDE),
            "cone" => Some(CONE),
            "cylinder" => Some(CYLINDRE),
            "sphere" if fixe => Some(SPHERE),
            _ => None,
        };
        if forme.is_none() && !(mobile || fixe && !boule) {
            return !t.stricte;
        }
        let dedans = |p: P| match forme {
            Some(f) => volumes::coupe(f, p, p),
            None if boule => volumes::coupe(SPHERE, p, p),
            None => volumes::brique_dedans(p),
        };
        let local = |f: f64| {
            let c = portes::deplacer(o.into(), self.instant(f), self.decor.demi);
            let p = profond(t.point(f), lerp_std(t.z0, t.z1, f));
            volumes::local(profond(c, centre), o.taille(), o.rotation(), p)
        };
        // Ne pas se contenter des extrémités, ni du centre : subdiviser la
        // trajectoire relative des caisses mobiles au même pas que les
        // sondes temporelles ci-dessous.
        let brique_fixe = forme.is_none() && !boule && fixe;
        let brique_mobile = forme.is_none() && !boule && mobile;
        if t.collee && !t.stricte && (brique_fixe || brique_mobile) {
            let n = if brique_mobile { 8 } else { 1 };
            let mut u = local(lo);
            for i in 1..=n {
                let v = local(lerp_std(lo, hi, i as f64 / n as f64));
                if bille_tenue::longe(o, u, v, R) {
                    if brique_mobile {
                        let c1 = portes::deplacer(o.into(), self.instant(1.), self.decor.demi);
                        let c0 = portes::deplacer(o.into(), self.instant(0.), self.decor.demi);
                        if let Some(poussee) = &mut self.poussee {
                            poussee[0] = c1.x as f32 - c0.x as f32;
                            poussee[1] = c1.y as f32 - c0.y as f32;
                        }
                    }
                    return false;
                }
                u = v;
            }
        }
        if t.collee && !fixe {
            // L'arrivée et quelques points d'abord : une recherche à court de
            // budget ne doit pas faire oublier une arrivée déjà prouvée.
            let milieux = [0.5, 0.25, 0.75, 0.125, 0.375, 0.625, 0.875];
            if dedans(local(hi)) || milieux.iter().any(|h| dedans(local(lerp_std(lo, hi, *h)))) {
                return false;
            }
        }
        match forme {
            None if fixe => !volumes::brique_coupe(local(lo), local(hi)),
            None if boule => passe(mobiles::sphere(entree(false))),
            None => passe(mobiles::chercher(
                entree(false),
                volumes::brique_possible,
                volumes::brique_dedans,
            )),
            Some(f) if fixe => !volumes::coupe(f, local(lo), local(hi)),
            // La cible peut sauter d'un bord à l'autre en un seul pas.
            Some(_) if t.collee => passe(mobiles::chercher(entree(false), enveloppe_boite, dedans)),
            Some(_) => !etapes(lo, hi).iter().any(|f| dedans(local(*f))),
        }
    }
}
fn profond(p: V, z: f64) -> P {
    let V { x, y } = p;
    P { x, y, z }
}
fn enveloppe_boite(a: P, b: P, marge: f64) -> bool {
    let e = 1. / (1. + 2. * (marge + 4e-6));
    let dilater = |p: P| P {
        x: p.x * e,
        y: p.y * e,
        z: p.z * e,
    };
    volumes::coupe(0, dilater(a), dilater(b))
}

impl Decor {
    /// Vaisseau sur rails : une ouverture ou une voie latérale peut le guider.
    /// Sans voie libre, il ne franchit rien en profondeur.
    pub fn naviguer(&self, (de, a): (f64, f64), marge: f32, axe: V, t: f32, detour: bool) -> Route {
        let (de, a) = if a < de { (a, de) } else { (de, a) };
        let marge = f64::from(marge);
        let demi = self.demi;
        let troncon = Troncon {
            de,
            a,
            marge,
            t,
            demi,
        };
        let voie = |libre, axe| Route {
            libre,
            axe,
            solide: None,
        };
        let barree = Route {
            libre: de,
            axe,
            solide: Some(Obstruction::Obstacle),
        };
        if troncon.libre(self, axe) {
            return voie(a, axe);
        }
        if !detour {
            return barree;
        }
        let mut route = voie(a, axe);
        let mut borne = |z: f64, genre| {
            let limite = z - marge - 2.;
            if limite <= route.libre {
                route.libre = limite;
                route.solide = Some(genre);
            }
        };
        let mut c = Detour {
            decor: self,
            troncon,
            voulu: axe,
            axe,
            prix: 1e30,
        };
        for n in self.tranches() {
            for g in &n.section.portes {
                let z = n.origine + f64::from(g.z);
                if !troncon.recoupe(z, z + f64::from(epaisseur(g))) {
                    continue;
                }
                for trou in &g.trous {
                    let h = portes::ouvrir(trou.into(), t, demi);
                    let (x, y) = (f64::from(h.x), f64::from(h.y));
                    let (l, haut) = (f64::from(h.largeur), f64::from(h.hauteur));
                    c.essayer(x, y);
                    // Les triangles sont plus larges sous leur centre.
                    if trou.forme == "triangle" {
                        c.essayer(x, y + haut * 0.20);
                    }
                    for fx in FRACTIONS {
                        for fy in [-0.22, 0., 0.22] {
                            c.essayer(x + fx * l, y + fy * haut);
                        }
                    }
                }
                if !ouverte(g, axe, t, demi, marge as f32) {
                    borne(z, Obstruction::Porte);
                }
            }
            for o in n.debout() {
                let Some(e) = troncon.entree(o, n.origine) else {
                    continue;
                };
                let p = portes::deplacer(o.into(), t, demi);
                if troncon.touche(o, &e, axe) {
                    borne(e.face, Obstruction::Obstacle);
                }
                let ecart = |cote: f32| {
                    let demi_cote = if e.incline {
                        e.rayon
                    } else {
                        f64::from(cote) * 0.5
                    };
                    demi_cote + marge + 4.
                };
                let (dx, dy) = (ecart(o.largeur), ecart(o.hauteur));
                c.essayer(p.x - dx, axe.y);
                c.essayer(p.x + dx, axe.y);
                c.essayer(axe.x, p.y - dy);
                c.essayer(axe.x, p.y + dy);
            }
        }
        c.essayer(0., 0.);
        for x in GRILLE {
            for y in GRILLE {
                c.essayer(x * demi.x, y * demi.y);
            }
        }
        if c.prix < 1e30 {
            voie(a, c.axe)
        } else if route.solide.is_none() {
            barree
        } else {
            route
        }
    }

    /// Une bille ponctuelle peut-elle suivre ce trajet pendant le pas `tick` ?
    pub fn champ_libre(&self, tick: i64, trajet: Trajet) -> bool {
        self.champ_libre_poussee(tick, trajet, None)
    }
    /// Même question, avec la poussée d'une caisse mobile dans `poussee`
    /// quand un trajet tenu est refusé pour cette raison.
    pub fn champ_libre_poussee(
        &self,
        tick: i64,
        trajet: Trajet,
        poussee: Option<&mut [f32; 2]>,
    ) -> bool {
        let mut passage = Passage {
            decor: self,
            trajet: Trajet {
                a: vers_monde(self.demi, trajet.a, R),
                b: vers_monde(self.demi, trajet.b, R),
                ..trajet
            },
            tick: tick as f64 - 1.,
            poussee,
        };
        self.tranches().all(|n| {
            let mut portes = n.section.portes.iter();
            portes.all(|g| passage.porte_libre(g, n.origine))
                && n.debout().all(|o| passage.obstacle_libre(o, n.origine))
        })
    }
    /// La sphère entière tient-elle en `p`, donné dans le monde, sans mordre
    /// sur une porte ?
    pub fn sphere_libre(&self, p: V, z: f64, t: f32) -> bool {
        self.tranches().all(|n| {
            n.section.portes.iter().all(|g| {
                if g.cassable && g.trous.is_empty() {
                    return true;
                }
                let devant = n.origine + f64::from(g.z);
                let derriere = devant + f64::from(epaisseur(g));
                let d = max_std(max_std(devant - z, z - derriere), 0.);
                if d >= R {
                    return true;
                }
                let coupe = (R * R - d * d).sqrt() as f32;
                ouverte(g, p, t, self.demi, coupe)
            })
        })
    }
    /// Un service ne naît pas au contact d'un obstacle en va-et-vient.
    pub fn service_libre(&self, p: V, z: f64, t: f32) -> bool {
        self.tranches().all(|n| {
            n.debout().filter(|o| o.mode == "move_ab").all(|o| {
                let face = n.origine + f64::from(o.z);
                let dos = face + f64::from(super::decor::profondeur(o));
                !(z > face - R && z < dos + R && portes::contient(o.into(), t, self.demi, p, RAYON))
            })
        })
    }

    /// Ce que rencontrerait l'œil sur l'axe, devant ou juste derrière lui.
    pub fn obstruction(&self, oeil: f64, vitesse: f32, tick: i64) -> Option<Obstruction> {
        let marge = borner(40. + f64::from(vitesse) * 0.11, 40., 220.);
        let t = temps(tick);
        let hors = |z: f64, fin: f64| z > oeil + marge || fin < oeil - 2.;
        let bloque = |n: Tranche| {
            for g in &n.section.portes {
                let z = n.origine + f64::from(g.z);
                if !hors(z, z + f64::from(epaisseur(g))) && !ouverte(g, V::NUL, t, self.demi, 21.) {
                    return Some(Obstruction::Porte);
                }
            }
            n.debout()
                .any(|o| {
                    const DEGRE: f32 = std::f32::consts::PI;
                    let (sa, ca) = sinus_cosinus(o.rotation_y * DEGRE / 180.);
                    let (sh, ch) = sinus_cosinus(o.rotation_x * DEGRE / 180.);
                    let rayon = 0.5
                        * f64::from(
                            o.profondeur * (ca * ch).abs()
                                + o.largeur * sa.abs()
                                + o.hauteur * (sh * ca).abs(),
                        );
                    let z = milieu(o, n.origine + f64::from(o.z));
                    !hors(z - rayon, z + rayon)
                        && portes::contient(o.into(), t, self.demi, V::NUL, 21.)
                })
                .then_some(Obstruction::Obstacle)
        };
        // Ici la suite lit toujours ses propres obstacles cassés.
        self.tranches().enumerate().find_map(|(i, n)| {
            bloque(Tranche {
                traversee: if i == 0 { &self.ici } else { &self.apercu },
                ..n
            })
        })
    }
}
