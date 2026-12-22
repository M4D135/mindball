//! Balayage des obstacles C1 entre deux instants de simulation.
use crate::pilote::V;
use crate::portes::{Obstacle, deplacer};
use crate::volumes::{P, coupe, local};

#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct Entree {
    pub o: Obstacle,
    pub monde: V,
    pub z_centre: f64,
    pub taille: P,
    pub rotation: P,
    pub a: P,
    pub b: P,
    pub t0: f64,
    pub t1: f64,
    pub debut: f64,
    pub fin: f64,
    pub fixe: bool,
    pub autoriser_fixe: bool,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct Resultat {
    pub fraction: f64,
    pub temps: f32,
    pub point: P,
    pub centre: V,
    pub intervalles: u32,
    pub parites: u32,
    pub incertain: bool,
    pub touche: bool,
}

// Interpolation std::lerp, formule libc++.
fn lerp_f64(a: f64, b: f64, t: f64) -> f64 {
    if (a <= 0.0 && b >= 0.0) || (a >= 0.0 && b <= 0.0) {
        return t * b + (1.0 - t) * a;
    }
    if t == 1.0 {
        return b;
    }
    let x = a + t * (b - a);
    if (t > 1.0) == (b > a) {
        x.max(b)
    } else {
        x.min(b)
    }
}

// Bornes du trajet aller-retour (mouvement::allerRetour).
fn bornes_aller_retour(o: &Obstacle, monde: V, t_max: f64) -> Option<(f64, f64)> {
    let echelle = if o.prisme { 1.0 } else { monde.x / 360.0 };
    let travel = 0.1_f64.max(o.trajet as f64);
    let pause = 0.0_f64.max(o.pause as f64);
    let cycle = 2.0 * (travel + pause);
    if !(o.phase as f64).is_finite() || !cycle.is_finite() || cycle > f32::MAX as f64 {
        return None;
    }
    let corde = ((o.x2 as f64 - o.x as f64).abs() * echelle)
        .min(2.0 * monde.x)
        .hypot((o.y2 as f64 - o.y as f64).abs().min(2.0 * monde.y));
    let v_max = 1.5 * corde / travel;
    let erreur = 32.0
        * f32::EPSILON as f64
        * (v_max * (1.0 + t_max + (o.phase as f64).abs() + cycle)
            + monde.x
            + monde.y
            + corde
            + 1.0);
    if !erreur.is_finite() {
        return None;
    }
    Some((v_max, erreur))
}

struct Balayage<'a, E, C> {
    entree: &'a Entree,
    enveloppe: E,
    dedans: C,
    res: Resultat,
    v_max: f64,
    erreur: f64,
    axe: f64,
}

fn bornes(e: &Entree) -> Option<(f64, f64)> {
    let o = &e.o;
    let horizontal = o.mode == 2;
    if o.mode == 1 {
        return bornes_aller_retour(o, e.monde, e.t0.abs().max(e.t1.abs()));
    }
    if o.mode == 0 {
        return Some((0., 0.));
    }
    let amplitude = (o.amplitude as f64).abs()
        * if horizontal && !o.prisme {
            e.monde.x / 360.0
        } else {
            1.0
        };
    let demi_monde = if horizontal { e.monde.x } else { e.monde.y };
    let v_max = amplitude * (o.vitesse as f64).abs();
    let erreur = 24.0
        * f32::EPSILON as f64
        * (amplitude
            * (1.0
                + (o.vitesse as f64).abs() * e.t0.abs().max(e.t1.abs())
                + (o.phase as f64).abs())
            + demi_monde
            + 1.0);
    Some((v_max, erreur))
}

impl<E: FnMut(P, P, f64) -> bool, C: FnMut(P) -> bool> Balayage<'_, E, C> {
    fn absolu(&self, u: f64) -> P {
        let Entree { a, b, .. } = *self.entree;
        P {
            x: lerp_f64(a.x, b.x, u),
            y: lerp_f64(a.y, b.y, u),
            z: lerp_f64(a.z, b.z, u),
        }
    }
    fn temps(&self, u: f64) -> f32 {
        lerp_f64(self.entree.t0, self.entree.t1, u) as f32
    }
    fn centre(&self, u: f64) -> V {
        deplacer(self.entree.o, self.temps(u), self.entree.monde)
    }
    fn localise(&self, c: V, p: P) -> P {
        let e = self.entree;
        local(
            P {
                x: c.x,
                y: c.y,
                z: e.z_centre,
            },
            e.taille,
            e.rotation,
            p,
        )
    }
    fn interieur<const SPHERE: bool>(&mut self, f: f64) -> bool {
        let point = self.absolu(f);
        let centre = self.centre(f);
        let p = self.localise(centre, point);
        if !SPHERE {
            if !(self.enveloppe)(p, p, 0.) {
                return false;
            }
            if self.res.parites >= 24 {
                self.res.incertain = true;
                return false;
            }
            self.res.parites += 1;
        }
        if !(self.dedans)(p) {
            return false;
        }
        self.res.fraction = f;
        self.res.temps = self.temps(f);
        self.res.centre = centre;
        self.res.point = point;
        self.res.touche = true;
        true
    }
    fn intervalle<const SPHERE: bool>(&mut self, u: f64, v: f64, niveau: u32) -> bool {
        let limite = if SPHERE { 192 } else { 64 };
        if self.res.intervalles >= limite || self.res.parites >= 24 {
            self.res.incertain = true;
            return false;
        }
        self.res.intervalles += 1;
        let m = (u + v) * 0.5;
        let c = self.centre(m);
        // Translation bornée autour du milieu, dans les coordonnées locales.
        let delta = (self.v_max * (self.entree.t1 - self.entree.t0) * (v - u) * 0.5 + self.erreur)
            / self.axe;
        let a = self.localise(c, self.absolu(u));
        let b = self.localise(c, self.absolu(v));
        if !(self.enveloppe)(a, b, delta) {
            return false;
        }
        if self.interieur::<SPHERE>(u) {
            return true;
        }
        if self.interieur::<SPHERE>(m) {
            // Seule la sphère affine l'instant du contact par dichotomie.
            if SPHERE {
                let (mut g, mut d) = (u, m);
                for _ in 0..13 {
                    let f = (g + d) * 0.5;
                    if self.interieur::<SPHERE>(f) {
                        d = f;
                    } else {
                        g = f;
                    }
                }
            }
            return true;
        }
        let profondeur = if SPHERE { 12 } else { 8 };
        if niveau == profondeur {
            if self.interieur::<SPHERE>(v) {
                return true;
            }
            self.res.incertain = true;
            return false;
        }
        self.intervalle::<SPHERE>(u, m, niveau + 1) || self.intervalle::<SPHERE>(m, v, niveau + 1)
    }
    fn executer<const SPHERE: bool>(mut self) -> Resultat {
        let e = self.entree;
        let fixe_admis = !SPHERE && e.autoriser_fixe && e.fixe;
        let dates_invalides = if SPHERE {
            e.t0 > e.t1 || e.debut > e.fin
        } else {
            !(e.t0 <= e.t1 && e.debut <= e.fin)
        };
        if (!matches!(e.o.mode, 1..=3) && !fixe_admis)
            || e.taille.x <= 0.
            || e.taille.y <= 0.
            || e.taille.z <= 0.
            || dates_invalides
        {
            return self.res;
        }
        // Un service est un placement au temps final. Le centre antérieur ne compte pas.
        if e.a.x == e.b.x && e.a.y == e.b.y && e.a.z == e.b.z {
            self.interieur::<SPHERE>(e.fin);
        } else if let Some((v_max, erreur)) = bornes(e)
            && (SPHERE || (v_max.is_finite() && erreur.is_finite()))
        {
            self.v_max = v_max;
            self.erreur = erreur;
            self.intervalle::<SPHERE>(e.debut, e.fin, 0);
        }
        self.res
    }
}

fn balayer<const SPHERE: bool>(
    entree: &Entree,
    enveloppe: impl FnMut(P, P, f64) -> bool,
    dedans: impl FnMut(P) -> bool,
) -> Resultat {
    let t = entree.taille;
    Balayage {
        entree,
        enveloppe,
        dedans,
        res: Resultat::default(),
        v_max: 0.,
        erreur: 0.,
        axe: t.x.min(t.y).min(t.z),
    }
    .executer::<SPHERE>()
}

pub fn chercher(
    e: Entree,
    enveloppe: impl FnMut(P, P, f64) -> bool,
    dedans: impl FnMut(P) -> bool,
) -> Resultat {
    balayer::<false>(&e, enveloppe, dedans)
}

pub fn sphere(e: Entree) -> Resultat {
    balayer::<true>(
        &e,
        |a, b, delta| {
            let k = 1. / (1. + (delta + 4e-6) / 0.499);
            let corde = |p: P| P {
                x: p.x * k,
                y: p.y * k,
                z: p.z * k,
            };
            coupe(4, corde(a), corde(b))
        },
        |p| coupe(4, p, p),
    )
}

#[cfg(test)]
mod tests {
    use super::*;
    fn trajet() -> Entree {
        Entree {
            monde: V { x: 360., y: 250. },
            taille: P {
                x: 12.,
                y: 12.,
                z: 12.,
            },
            o: Obstacle {
                mode: 2,
                largeur: 12.,
                hauteur: 12.,
                amplitude: 100.,
                vitesse: 180.,
                phase: -0.1875,
                ..Default::default()
            },
            a: P {
                x: 0.,
                y: 0.,
                z: 2.,
            },
            b: P {
                x: 0.,
                y: 0.,
                z: -1.,
            },
            t1: 1. / 120.,
            fin: 1.,
            ..Default::default()
        }
    }
    #[test]
    fn contact_entre_deux_echantillons() {
        let e = trajet();
        let r = sphere(e);
        assert!(r.touche && !r.incertain);
        assert!(r.fraction > 0. && r.fraction < 0.125);
        assert_eq!(r.temps, (r.fraction / 120.) as f32);
        assert_eq!(r.parites, 0);
        // Le même trajet du centre ne bloque pas une balle placée au dernier instant.
        let placement = sphere(Entree { b: e.a, ..e });
        assert!(!placement.touche);
        assert_eq!(placement.intervalles, 0);
    }
    #[test]
    fn enveloppe_sans_contact_et_mouvement_inconnu() {
        let mut e = trajet();
        let r = chercher(e, |_, _, _| true, |_| false);
        assert!(!r.touche && r.incertain);
        assert_eq!(r.parites, 24);
        e.o.mode = 0;
        e.autoriser_fixe = true;
        assert!(!chercher(e, |_, _, _| true, |_| true).touche);
        e.fixe = true;
        assert!(chercher(e, |_, _, _| true, |_| true).touche);
        assert!(!sphere(e).touche);
    }
}
