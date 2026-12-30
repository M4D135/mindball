//! Voies libres à travers le décor : trajet du vaisseau, passage d'une bille
//! et pose d'une bille immobile.
use super::decor::Decor;
use super::{R, RAYON, epaisseur, temps, vers_monde};
use crate::bille_tenue;
use crate::nombres::{hypot3, lerp_std};
use crate::simulation::PAS;
use crate::types::{Obstacle, Porte, V, est};
use crate::volumes::{self, Compte, P};
use crate::{mobiles, portes};

pub use ferro_arcade::navigation::Obstruction;
use ferro_arcade::navigation::{Bloc, Navigation, Ouverture, Porte as Sas, Route, Scene, Section};

// Une ouverture affichée porte la géométrie à cet instant et la graphie
// d'origine du triangle. Les contacts acceptent aussi les autres casses.
struct Decoupe(portes::Trou, bool);
impl Ouverture for Decoupe {
    fn centre(&self) -> V {
        V::new(self.0.x.into(), self.0.y.into())
    }
    fn taille(&self) -> (f32, f32) {
        (self.0.largeur, self.0.hauteur)
    }
    fn triangle(&self) -> bool {
        self.1
    }
    fn admet(&self, p: V, rayon: f32) -> bool {
        portes::admet(self.0, p, rayon)
    }
}
impl Scene for Decor {
    type Mobile = (portes::Obstacle, bool);
    fn demi(&self) -> V {
        self.demi
    }
    fn sections(&self) -> impl Iterator<Item = Section> {
        self.tranches().enumerate().map(|(rang, n)| Section {
            rang,
            origine: n.origine,
            portes: n.section.portes.len(),
            obstacles: n.section.obstacles.len(),
        })
    }
    fn porte(&self, n: Section, i: usize) -> Sas {
        let g = &self.niveau(n).portes[i];
        Sas {
            z: g.z,
            epaisseur: g.epaisseur,
            trous: g.trous.len(),
            cassable: g.cassable,
        }
    }
    fn ouvrir(&self, n: Section, i: usize, j: usize, t: f32) -> impl Ouverture {
        let h = &self.niveau(n).portes[i].trous[j];
        Decoupe(
            portes::ouvrir(h.into(), t, self.demi),
            h.forme == "triangle",
        )
    }
    fn obstacle(&self, n: Section, i: usize, demo: bool) -> Option<Bloc<Self::Mobile>> {
        let apres = if demo { n.rang != 0 } else { n.origine != 0. };
        let etat = if apres { &self.apercu } else { &self.ici };
        if etat.casse(i) {
            return None;
        }
        Some(ferro_arcade::camera::DecorCamera::bloc_complet(self, n, i))
    }
    fn va_et_vient(&self, o: &Bloc<Self::Mobile>) -> bool {
        o.mobile.1
    }
    fn centre(&self, o: &Bloc<Self::Mobile>, t: f32) -> V {
        portes::deplacer(o.mobile.0, t, self.demi)
    }
    fn contient(&self, o: &Bloc<Self::Mobile>, t: f32, p: V, rayon: f32) -> bool {
        portes::contient(o.mobile.0, t, self.demi, p, rayon)
    }
}
impl Decor {
    fn niveau(&self, n: Section) -> &crate::types::Section {
        if n.rang == 0 {
            self.section()
        } else {
            self.suivante().expect("section de l’aperçu")
        }
    }
    pub fn naviguer(&self, course: (f64, f64), marge: f32, axe: V, t: f32, detour: bool) -> Route {
        Navigation::naviguer(self, course, marge, axe, t, detour)
    }
    pub fn obstruction(&self, oeil: f64, vitesse: f32, tick: i64) -> Option<Obstruction> {
        Navigation::obstruction(self, oeil, vitesse, temps(tick))
    }
}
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
    fn entre(&self, front: f64, fond: f64) -> Option<(f64, f64)> {
        ferro_arcade::navigation::intervalle(self.z0, self.z1, front, fond)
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
    poussee: Option<&'a mut [f64; 2]>,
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
                            poussee[0] = c1.x - c0.x;
                            poussee[1] = c1.y - c0.y;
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
        poussee: Option<&mut [f64; 2]>,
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
    pub fn sphere_libre(&self, p: V, z: f64, t: f32) -> bool {
        Navigation::sphere_libre(self, p, z, t)
    }
    pub fn service_libre(&self, p: V, z: f64, t: f32) -> bool {
        Navigation::service_libre(self, p, z, t)
    }
}

impl ferro_arcade::camera::DecorCamera for Decor {
    fn bloc_complet(&self, n: Section, i: usize) -> Bloc<Self::Mobile> {
        let o = &self.niveau(n).obstacles[i];
        Bloc {
            mobile: (o.into(), o.mode == "move_ab"),
            z: o.z,
            largeur: o.largeur,
            hauteur: o.hauteur,
            profondeur: o.profondeur,
            rotation_x: o.rotation_x,
            rotation_y: o.rotation_y,
            angle: o.angle,
        }
    }
    fn ascenseur_rectangulaire(&self, n: Section, i: usize) -> bool {
        let h = &self.niveau(n).portes[i].trous[0];
        h.forme == "rect" && h.mode == "elevator" && h.rotation == 0.
    }
}
