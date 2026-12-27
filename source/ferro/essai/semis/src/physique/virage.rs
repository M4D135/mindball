//! Dans le virage, la caméra épouse les rails. La boule va droit dans
//! l’espace entre deux contacts. Les positions des portes, du joueur et
//! des bonus restent en coordonnées du couloir.
use super::{PAS_FIXE, Pas, RAYON, Vecteur};
use crate::couloir::{DEMI, LONGUEUR, R, Repere};

#[derive(Clone, Copy)]
struct Point {
    x: f64,
    z: f64,
}
impl Point {
    fn avancer(self, v: Self, t: f64) -> Self {
        Self {
            x: self.x + v.x * t,
            z: self.z + v.z * t,
        }
    }
    fn produit(self, v: Self) -> f64 {
        self.x * v.x + self.z * v.z
    }
}

impl Repere {
    fn rotation(self, du: f64, dz: f64) -> Point {
        Point {
            x: du * self.cos + dz * self.sin,
            z: dz * self.cos - du * self.sin,
        }
    }
    fn axe(self, p: Point) -> f64 {
        p.x * self.cos - p.z * self.sin
    }
    fn avant(self, p: Point) -> f64 {
        p.x * self.sin + p.z * self.cos
    }
    fn ecart(self, p: Point) -> Point {
        Point {
            x: p.x - self.x,
            z: p.z - self.z,
        }
    }
}

fn abscisse(p: Point, m: Repere) -> f64 {
    // Le plan de raccord est perpendiculaire à la tangente commune.
    let suite = m.avant(m.ecart(p)) > 0.;
    let q = if suite {
        Point {
            x: 2. * m.x - p.x,
            z: 2. * m.z - p.z,
        }
    } else {
        p
    };
    let s = if q.z <= 0. {
        q.z
    } else {
        R * q.z.atan2(R - q.x)
    };
    if suite { LONGUEUR - s } else { s }
}

fn avancer(s: f64, u: f64, du: f64, dz: f64, dt: f64, limite: f64) -> (f64, f64, f64, f64, bool) {
    let a = Repere::nouveau(s, R);
    let mut p = Point {
        x: a.x + a.cos * u,
        z: a.z - a.sin * u,
    };
    let mut v = a.rotation(du, dz);
    let m = Repere::nouveau(DEMI, R);
    let fin = Point {
        x: m.x * 2.,
        z: m.z * 2.,
    };
    let mut reste = dt;
    let mut choc = false;
    // Un pas peut chevaucher une jonction. Chercher le tout premier
    // contact, y compris si la corde entre et ressort d’une paroi.
    for _ in 0..8 {
        if reste <= 0. {
            break;
        }
        let mut temps = reste;
        let mut normale = None;
        let mut retenir = |t: f64, n: Point| {
            if t >= -1e-10 && t <= temps && v.produit(n) < -1e-9 {
                temps = t.max(0.);
                normale = Some(n);
            }
        };
        let vitesse2 = v.produit(v);
        for cote in [-1., 1.] {
            if v.x != 0. {
                let t = (cote * limite - p.x) / v.x;
                if p.z + v.z * t <= 0. {
                    retenir(t, Point { x: -cote, z: 0. });
                }
                let t = (fin.x + cote * limite - p.x) / v.x;
                if p.z + v.z * t >= fin.z {
                    retenir(t, Point { x: -cote, z: 0. });
                }
            }
            if vitesse2 == 0. {
                continue;
            }
            for suite in [false, true] {
                let (ox, oz, signe) = if suite {
                    (fin.x - R, fin.z, cote)
                } else {
                    (R, 0., -cote)
                };
                let rayon = R + signe * limite;
                let d = Point {
                    x: p.x - ox,
                    z: p.z - oz,
                };
                let b = d.produit(v);
                let delta = b * b - vitesse2 * (d.produit(d) - rayon * rayon);
                if delta <= 0. {
                    continue;
                }
                let t = (-b + signe * delta.sqrt()) / vitesse2;
                if t < -1e-10 || t > reste {
                    continue;
                }
                let q = p.avancer(v, t);
                if q.z < 0. || q.z > fin.z || (m.avant(m.ecart(q)) > 0.) != suite {
                    continue;
                }
                retenir(
                    t,
                    Point {
                        x: (ox - q.x) * signe / rayon,
                        z: (oz - q.z) * signe / rayon,
                    },
                );
            }
        }
        p = p.avancer(v, temps);
        let Some(n) = normale else {
            break;
        };
        v = v.avancer(n, -2. * v.produit(n));
        reste -= temps;
        choc = true;
    }
    let sortie = abscisse(p, m);
    let f = Repere::nouveau(sortie, R);
    let x = f.axe(f.ecart(p));
    let mut vx = f.axe(v);
    // Tangence exacte sur l’extérieur du coude ou erreur d’arrondi.
    if x.abs() > limite + 1e-8 && x * vx > 0. {
        vx = -vx;
        choc = true;
    }
    (sortie, x.clamp(-limite, limite), vx, f.avant(v), choc)
}

#[repr(C)]
pub struct Route {
    pub avant: f64,
    pub debut: f32,
    pub suite: f32,
    pub sens: u32,
}
const _: () = assert!(size_of::<Route>() == 24 && std::mem::offset_of!(Route, sens) == 16);

impl Route {
    fn courbe(&self, z: f32, marge: f64) -> Option<(f64, u32)> {
        if !(1..=4).contains(&self.sens) {
            return None;
        }
        for (depart, axe) in [(self.debut, self.sens), (self.suite, self.sens % 4 + 1)] {
            let s = self.avant + f64::from(z) - f64::from(depart);
            if depart > 0. && (-marge..=LONGUEUR + marge).contains(&s) {
                return Some((s, axe));
            }
        }
        None
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_vol_courbe(
    b: &mut Vecteur,
    v: &mut Vecteur,
    z: &mut f32,
    vz: &mut f32,
    effet: &mut Vecteur,
    p: &Pas,
    route: &Route,
) -> i32 {
    super::depart_retour(z, *vz, p);
    let avance = f64::from(p.vitesse) * PAS_FIXE;
    let dt = p.dt * p.rythme;
    let deplacement = avance + f64::from(super::profondeur_libre(*z, *vz, p, dt));
    // Marge d’un pas, avec les deux prolongements rectilignes. La partie
    // courbe n’est jamais sélectionnée sur un autre terrain ou en Confort.
    let Some((s, axe)) = route.courbe(*z, deplacement.abs() + 1.) else {
        return super::trip_vol(b, v, z, *vz, effet, p);
    };
    if (s <= 0. && s + deplacement <= 0.) || (s >= LONGUEUR && s + deplacement >= LONGUEUR) {
        return super::trip_vol(b, v, z, *vz, effet, p);
    }
    super::appliquer_effet(v, effet, p, dt);
    let vertical = axe == 2 || axe == 4;
    let signe = if axe > 2 { -1. } else { 1. };
    let (u, du, y, dy, demi, limite, bord) = if vertical {
        (
            &mut b.y, &mut v.y, &mut b.x, &mut v.x, p.monde.y, 0.78, 0.92,
        )
    } else {
        (
            &mut b.x, &mut v.x, &mut b.y, &mut v.y, p.monde.x, 0.92, 0.78,
        )
    };
    let rayon = demi - f64::from(RAYON);
    // La cadence du vol libre donne un temps de parcours, jamais un
    // déplacement ajouté suivant l’axe tournant du rail.
    let lateral = 0.63;
    let u0 = signe * *u * rayon;
    let vu = signe * *du * rayon * lateral;
    let propre = f64::from(*vz);
    // Lors d'un retour très court, le défilement peut porter la boule
    // vers l'avant du monde bien qu'elle se rapproche toujours de la vitre.
    // Ne jamais réinjecter cette vitesse de transport au prochain pas.
    let porte = propre < 0. && deplacement >= 0. && dt > 0.;
    let dz = if porte {
        deplacement / f64::from(dt)
    } else {
        propre
    };
    let vol = |t| avancer(s, u0, vu, dz, t, limite * rayon);
    // Le bord extérieur de la piste parcourt plus de distance que son axe.
    // Intersecter la droite du tir avec la section visée, sans infléchir le tir.
    // Limiter le pas en fonction de la distance à couvrir pendant une ruée.
    let max_t = f64::from(dt).max(2. * deplacement.abs() / dz.abs().max(100.));
    let mut temps = if dz.abs() > 1. && deplacement * dz > 0. {
        let depart = Repere::nouveau(s, R);
        let cible = Repere::nouveau(s + deplacement, R);
        let point = Point {
            x: depart.x + depart.cos * u0,
            z: depart.z - depart.sin * u0,
        };
        let vitesse = cible.avant(depart.rotation(vu, dz));
        if vitesse * dz > 0. {
            (-cible.avant(cible.ecart(point)) / vitesse).clamp(0., max_t)
        } else {
            f64::from(dt)
        }
    } else {
        f64::from(dt)
    };
    let mut trajet = vol(temps);
    // Si une paroi a coupé la droite, corriger la durée du trajet brisé.
    if trajet.4 && dz * trajet.3 > 1. && deplacement * dz > 0. {
        temps = (temps + (s + deplacement - trajet.0) / trajet.3).clamp(0., max_t);
        trajet = vol(temps);
    }
    let (fin, x, vx, profondeur, choc) = trajet;
    *u = signe * x / rayon;
    *du = signe * vx / (rayon * lateral);
    *z = (f64::from(*z) + (fin - s) - avance) as f32;
    *vz = (if porte { propre } else { profondeur }) as f32;
    *y += *dy * lateral * temps;
    let plat = y.abs() > bord;
    if plat {
        *y = y.signum() * (2. * bord - y.abs());
        *dy = -*dy;
    }
    if vertical {
        i32::from(plat) | (i32::from(choc) << 1)
    } else {
        i32::from(choc) | (i32::from(plat) << 1)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn pas() -> Pas {
        Pas {
            monde: Vecteur { x: 500., y: 390. },
            depuis_renvoi: 120.,
            dt: PAS_FIXE as f32,
            vitesse: 0.,
            rythme: 1.,
            actif: true,
            seule: true,
        }
    }

    #[test]
    fn tir_droit_dans_quatre_sens_et_retour() {
        // L’œil pivote, la position latérale monde du projectile reste nulle.
        for sens in 1..=4 {
            for signe in [1., -1.] {
                let mut b = Vecteur::default();
                let mut v = b;
                let mut z = if signe > 0. {
                    100.
                } else {
                    100. + LONGUEUR as f32
                };
                let mut vz = signe * 1150.;
                let route = Route {
                    avant: 0.,
                    debut: 100.,
                    suite: 0.,
                    sens,
                };
                for _ in 0..70 {
                    assert_eq!(
                        trip_vol_courbe(
                            &mut b,
                            &mut v,
                            &mut z,
                            &mut vz,
                            &mut Vecteur::default(),
                            &pas(),
                            &route
                        ),
                        0
                    );
                    let u = match sens {
                        1 => b.x * 460.,
                        2 => b.y * 350.,
                        3 => -b.x * 460.,
                        _ => -b.y * 350.,
                    };
                    let f = Repere::nouveau(f64::from(z) - 100., R);
                    let origine = if signe > 0. {
                        0.
                    } else {
                        Repere::nouveau(LONGUEUR, R).x
                    };
                    assert!((f.x + u * f.cos - origine).abs() < 0.002);
                }
            }
        }
    }
    #[test]
    fn rebond_monde_sur_les_deux_arcs() {
        // Le tir excentré touche le bord extérieur, aller et retour.
        for retour in [false, true] {
            let (s, u, vz) = if retour {
                (LONGUEUR, 260., -1200.)
            } else {
                (0., -260., 1200.)
            };
            let (fin, x, vx, z, choc) = avancer(s, u, 0., vz, 1.4, 380.);
            assert!(choc && x.abs() <= 380. && (0. ..LONGUEUR).contains(&fin));
            assert!(vx * vz > 0.);
            assert!((vx.hypot(z) - vz.abs()).abs() < 1e-6);
        }
    }

    #[test]
    fn tir_centre_32m_traverse_droit() {
        // La bille va droit en coordonnées monde. À la sortie, l'axe du
        // couloir s'est décalé d'environ 2,55 m, la bille est donc excentrée.
        let (fin, x, vx, z, choc) = avancer(0., 0., 0., 1200., 2.8, 380.);
        assert!(!choc);
        assert!(fin >= LONGUEUR - 1e-6);
        let decalage = 2. * R * (1. - (DEMI / R).cos());
        assert!((250. ..260.).contains(&decalage));
        assert!((x + decalage).abs() < 1e-6);
        assert!(vx.abs() < 1e-6);
        assert!((z - 1200.).abs() < 1e-6);
    }
    #[test]
    fn impact_exterieur_quatre_cotes_et_multiballe() {
        for sens in 1..=4 {
            for seule in [true, false] {
                let p = Pas { seule, ..pas() };
                let route = Route {
                    avant: 0.,
                    debut: 100.,
                    suite: 0.,
                    sens,
                };
                let mut b = Vecteur::default();
                let mut v = b;
                let signe = if sens > 2 { -1. } else { 1. };
                if sens % 2 == 1 {
                    b.x = -0.85 * signe;
                } else {
                    b.y = -0.70 * signe;
                }
                let mut z = 100.;
                let mut vz = 1150.;
                let mut chocs = 0;
                for _ in 0..220 {
                    let masque = trip_vol_courbe(
                        &mut b,
                        &mut v,
                        &mut z,
                        &mut vz,
                        &mut Vecteur::default(),
                        &p,
                        &route,
                    );
                    if masque != 0 {
                        assert_eq!(masque, if sens % 2 == 1 { 1 } else { 2 });
                        assert!(signe * if sens % 2 == 1 { v.x } else { v.y } > 0.);
                        chocs += 1;
                    }
                    assert!(b.x.abs() <= 0.9200001 && b.y.abs() <= 0.7800001);
                }
                assert_eq!(chocs, 1);
            }
        }
    }
    #[test]
    fn apercu_et_changement_de_section_memes_coordonnees() {
        let p = Pas {
            vitesse: 510.,
            ..pas()
        };
        let mut a = (Vecteur::default(), Vecteur { x: 0.1, y: 0.3 }, 630., 1150.);
        let mut b = a;
        let mut r = Route {
            avant: 5900.,
            debut: 1400.,
            suite: 6500.,
            sens: 4,
        };
        let mut q = Route {
            avant: 900.,
            debut: 1500.,
            suite: 0.,
            sens: 1,
        };
        for _ in 0..123 {
            let m = trip_vol_courbe(
                &mut a.0,
                &mut a.1,
                &mut a.2,
                &mut a.3,
                &mut Vecteur::default(),
                &p,
                &r,
            );
            let n = trip_vol_courbe(
                &mut b.0,
                &mut b.1,
                &mut b.2,
                &mut b.3,
                &mut Vecteur::default(),
                &p,
                &q,
            );
            assert_eq!(m, n);
            assert_eq!(a, b);
            r.avant += 4.25;
            q.avant += 4.25;
        }
    }
    #[test]
    fn le_service_distancie_la_vitre_meme_au_ralenti_sur_le_bord_exterieur() {
        let p = Pas {
            vitesse: 5760.,
            rythme: 0.351,
            ..pas()
        };
        for sens in 1..=4 {
            for avant in [101., 545., 893., 1486., 1690.] {
                let route = Route {
                    avant,
                    debut: 100.,
                    suite: 0.,
                    sens,
                };
                let signe = if sens > 2 { 1. } else { -1. };
                let mut b = Vecteur {
                    x: 0.85 * signe,
                    y: 0.7 * signe,
                };
                let mut z = 1.;
                let mut vz = 1150.;
                trip_vol_courbe(
                    &mut b,
                    &mut Vecteur::default(),
                    &mut z,
                    &mut vz,
                    &mut Vecteur::default(),
                    &p,
                    &route,
                );
                assert!(z > 1. && vz > 0.);
            }
        }
    }
    #[test]
    fn retour_court_en_ruee_reste_jouable() {
        let p = Pas {
            vitesse: 2646.,
            depuis_renvoi: 21.,
            ..pas()
        };
        let route = Route {
            avant: 2627.,
            debut: 2400.,
            suite: 0.,
            sens: 1,
        };
        let mut b = Vecteur {
            x: 0.724,
            y: -0.547,
        };
        let mut z = 236.9;
        let mut vz = -1399.;
        trip_vol_courbe(
            &mut b,
            &mut Vecteur::default(),
            &mut z,
            &mut vz,
            &mut Vecteur::default(),
            &p,
            &route,
        );
        let attendu = 236.9 + super::super::profondeur_libre(236.9, -1399., &p, p.dt);
        assert!((z - attendu).abs() < 0.001 && z < 236.9 && vz < 0.);
    }
    #[test]
    fn pas_de_double_renvoi_quand_la_cloison_rejoint_la_vitre() {
        let p = Pas {
            vitesse: 2280.,
            depuis_renvoi: 2.,
            ..pas()
        };
        let mut b = Vecteur {
            x: -0.812,
            y: -0.620,
        };
        let mut z = 0.;
        let mut vz = -1495.;
        let r = Route {
            avant: 3736.,
            debut: 2400.,
            suite: 0.,
            sens: 2,
        };
        trip_vol_courbe(
            &mut b,
            &mut Vecteur::default(),
            &mut z,
            &mut vz,
            &mut Vecteur::default(),
            &p,
            &r,
        );
        assert!(z > 0. && z < 1. && vz < 0.);
    }
    #[test]
    fn droit_et_confort_inchanges() {
        for route in [
            Route {
                avant: 700.,
                debut: 0.,
                suite: 0.,
                sens: 0,
            },
            Route {
                avant: 500.,
                debut: 2000.,
                suite: 7500.,
                sens: 3,
            },
            Route {
                avant: 1000. + LONGUEUR + 400.,
                debut: 1000.,
                suite: 7500.,
                sens: 2,
            },
        ] {
            let p = Pas {
                vitesse: 380.,
                rythme: 1.13,
                ..pas()
            };
            let mut a = (
                Vecteur { x: -0.919, y: 0.34 },
                Vecteur { x: -0.8, y: 0.55 },
                605.,
                -1080.,
                Vecteur { x: 0., y: -0.13 },
            );
            let mut b = a;
            let m = trip_vol_courbe(&mut a.0, &mut a.1, &mut a.2, &mut a.3, &mut a.4, &p, &route);
            let n = super::super::trip_vol(&mut b.0, &mut b.1, &mut b.2, b.3, &mut b.4, &p);
            assert_eq!((a, m), (b, n));
        }
    }
}
