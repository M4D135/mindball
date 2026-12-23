//! Œil du joueur : focale du couloir et passage de la caméra dans les sas.
use super::{Partie, epaisseur};
use crate::nombres::{borner, hypot3, max_std, min_std};
use crate::portes;
use crate::types::{Porte, V};

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct PointVue {
    pub x: f64,
    pub y: f64,
    pub z: f64,
}
impl PointVue {
    fn new(V { x, y }: V, z: f64) -> Self {
        Self { x, y, z }
    }
}
/// Dernière pose devant un sas mobile, gardée d'une image à l'autre.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct VueSasMobile {
    pub pose: PointVue,
    pub tick: i64,
    pub section: i32,
    pub face: f64,
    pub confort: bool,
}
impl Default for VueSasMobile {
    fn default() -> Self {
        Self {
            pose: PointVue::default(),
            tick: -1,
            section: -1,
            face: -1.,
            confort: false,
        }
    }
}

/// Place à garder autour de l'œil.
const MARGE: f32 = 18.;
const M: f64 = MARGE as f64;
/// Longueur sur laquelle l'œil se déporte avant et après un sas.
const PORTEE: f64 = 160.;

fn adoucir(u: f64) -> f64 {
    u * u * (3. - 2. * u)
}

/// Unique sas à portée de l'œil.
struct Sas {
    face: f64,
    dos: f64,
    /// Bord que l'œil franchira ou vient de franchir.
    bord: f64,
}

impl Partie {
    /// Distance de l'œil à la raquette.
    pub fn focale(&self, confort: bool) -> f32 {
        const DEGRE: f32 = 0.017_453_292;
        let h = self.monde().y as f32;
        let base = 2. * (h / 600.).atan() * 1.15 / DEGRE;
        let vitesse = 4. * borner(self.etat().speed / 1400., 0., 1.) * (1. - self.boost);
        let angle = if confort {
            base
        } else {
            base + (93. - base) * self.boost + vitesse
        };
        h / (borner(angle, 30., 132.) * DEGRE * 0.5).tan()
    }

    /// L'œil peut-il se tenir en `axe`, à cinq unités près en profondeur ?
    fn oeil_libre(&self, z: f64, axe: V) -> bool {
        let t = self.temps();
        let route = self.decor.naviguer((z - 5., z + 5.), MARGE, axe, t, false);
        route.solide.is_none()
    }

    /// Le seul sas proche, s'il a un trou et aucun voisin. Le voisinage part
    /// du sas et non de l'œil, sinon la trajectoire aurait des à-coups.
    fn sas_isole(&self, z: f64) -> Option<Sas> {
        const LOIN: f64 = 2. * (PORTEE + M + 5.);
        let mut trouve: Option<(&Porte, Sas)> = None;
        for n in self.decor.tranches() {
            for g in &n.section.portes {
                let face = n.origine + f64::from(g.z);
                let dos = face + f64::from(epaisseur(g));
                if z + PORTEE < face - M - 5. || z - PORTEE > dos + M + 5. {
                    continue;
                }
                let bord = if z < face {
                    face - M - 5.
                } else {
                    dos + M + 5.
                };
                trouve = Some((g, Sas { face, dos, bord }));
            }
        }
        let (porte, sas) = trouve.filter(|(g, _)| g.trous.len() == 1)?;
        let voisin = |a: f64, b: f64| a <= sas.dos + LOIN && b >= sas.face - LOIN;
        let gene = self.decor.tranches().any(|n| {
            n.section.portes.iter().any(|g| {
                let face = n.origine + f64::from(g.z);
                !std::ptr::eq(g, porte) && voisin(face, face + f64::from(epaisseur(g)))
            }) || n.section.obstacles.iter().any(|o| {
                let incline = o.rotation_x.abs() > 0.01 || o.rotation_y.abs() > 0.01;
                let c = n.origine + f64::from(o.z) + f64::from(o.profondeur) * 0.5;
                let r = if incline {
                    0.5 * f64::from(hypot3(o.largeur, o.hauteur, o.profondeur))
                } else {
                    f64::from(o.profondeur) * 0.5
                };
                voisin(c - r, c + r)
            })
        });
        (!gene).then_some(sas)
    }

    /// Point de vue qui n'entre jamais dans le décor. L'œil se déporte un peu
    /// avant une ouverture excentrée et revient au centre derrière elle.
    pub fn vue_securisee(&self, confort: bool) -> PointVue {
        let z = self.etat().travel - f64::from(self.focale(confort));
        let centre = PointVue::new(V::NUL, z);
        if self.pose_forcee {
            return centre;
        }
        let t = self.temps();
        let voie = |de, a| self.decor.naviguer((de, a), MARGE, V::NUL, t, true);
        let proche = voie(z - 5., z + 5.);
        if proche.solide.is_some() {
            return PointVue::new(V::NUL, min_std(z, proche.libre));
        }
        if proche.axe != V::NUL {
            return PointVue::new(proche.axe, z);
        }
        if let Some(Sas { bord, .. }) = self.sas_isole(z) {
            let signe = if bord > z { 1. } else { -1. };
            let au_bord = bord + signe * 0.1;
            let autre = voie(au_bord - 5., au_bord + 5.);
            if autre.solide.is_none() {
                let u = borner(1. - (bord - z).abs() / PORTEE, 0., 1.);
                let cible = autre.axe * adoucir(u);
                if self.oeil_libre(z, cible) {
                    return PointVue::new(cible, z);
                }
            }
        }
        for d in [32., 64., 96., 128., 160.] {
            for sens in [1., -1.] {
                let p = z + sens * d;
                let loin = voie(p, p);
                if loin.solide.is_some() || loin.axe == V::NUL {
                    continue;
                }
                let u = borner(1. - (d - 24.) / PORTEE, 0., 1.);
                let cible = loin.axe * adoucir(u);
                if self.oeil_libre(z, cible) {
                    return PointVue::new(cible, z);
                }
                // L'axe neutre est libre ici : avancer jusqu'au bord du décor.
                let (mut bon, mut obstrue) = (0., 1.);
                for _ in 0..8 {
                    let f = (bon + obstrue) * 0.5;
                    if self.oeil_libre(z, cible * f) {
                        bon = f;
                    } else {
                        obstrue = f;
                    }
                }
                return PointVue::new(cible * bon, z);
            }
        }
        centre
    }

    /// Ascenseur rectangulaire isolé de la section jouée, avec ses deux faces.
    fn ascenseur(&self, z: f64) -> Option<(&Porte, f64, f64)> {
        const AUTOUR: f64 = 265.;
        if self.pose_forcee {
            return None;
        }
        let s = self.section();
        let faces = |g: &Porte| (f64::from(g.z), f64::from(g.z + epaisseur(g)));
        let mut candidats = s.portes.iter().filter(|g| {
            let (face, dos) = faces(g);
            let ascenseur = matches!(&g.trous[..], [h]
                if h.forme == "rect" && h.mode == "elevator" && h.rotation == 0.);
            !(z < face - AUTOUR || z > dos + AUTOUR) && ascenseur
        });
        let porte = candidats.next()?;
        if candidats.next().is_some() {
            return None;
        }
        let (face, dos) = faces(porte);
        let voisin = |a: f64, b: f64| b > face - AUTOUR && a < dos + AUTOUR;
        let gene = s.obstacles.iter().any(|o| {
            let c = f64::from(o.z) + f64::from(o.profondeur) * 0.5;
            let r = 0.5 * f64::from(hypot3(o.largeur, o.hauteur, o.profondeur));
            voisin(c - r, c + r)
        }) || s.portes.iter().any(|g| {
            let (a, b) = faces(g);
            !std::ptr::eq(g, porte) && voisin(a, b)
        });
        (!gene).then_some((porte, face, dos))
    }

    /// `vue_securisee`, dont le suivi d'un ascenseur isolé est lissé dans le
    /// temps. `suivi` appartient à l'appelant.
    pub fn vue_jeu_securisee(&self, suivi: &mut VueSasMobile, confort: bool) -> PointVue {
        const TAMPON: f64 = M + 5. + 1e-3;
        const COURSE: f64 = 240.;
        let brute = self.vue_securisee(confort);
        let e = self.etat();
        let (tick, section) = (e.tick, e.stage);
        let z = e.travel - f64::from(self.focale(confort));
        let Some((porte, face, dos)) = self.ascenseur(z) else {
            *suivi = VueSasMobile::default();
            return brute;
        };
        let retenir = |pose| VueSasMobile {
            pose,
            tick,
            section,
            face,
            confort,
        };
        if suivi.section != section
            || suivi.face != face
            || suivi.confort != confort
            || tick < suivi.tick
            || tick - suivi.tick > 24
        {
            *suivi = retenir(brute);
            return brute;
        }
        if tick == suivi.tick {
            return suivi.pose;
        }
        let pas = (tick - suivi.tick) as f64;
        let avant = suivi.pose;
        let h = portes::ouvrir((&porte.trous[0]).into(), self.temps(), self.monde());
        let lisse = |u: f64| adoucir(borner(u, 0., 1.));
        let poids = if avant.z < face {
            lisse((z - (face - COURSE)) / (COURSE - TAMPON))
        } else if avant.z > dos {
            lisse((dos + COURSE - avant.z) / (COURSE - TAMPON))
        } else {
            1.
        };
        let (dx, dy) = (
            f64::from(h.x) * poids - avant.x,
            f64::from(h.y) * poids - avant.y,
        );
        let part = min_std(1., 10. * pas / max_std(0.0001, dx.hypot(dy)));
        let mut cible = PointVue {
            x: avant.x + dx * part,
            y: avant.y + dy * part,
            // Rattraper l'avance du vaisseau sur plusieurs pas, sans saut.
            z: avant.z + borner(brute.z - avant.z, -13. * pas, 13. * pas),
        };
        let libre = |o: PointVue| self.oeil_libre(o.z, V::new(o.x, o.y));
        // S'orienter devant la dalle, puis n'avancer que si l'œil passe.
        if !libre(cible) && avant.z <= face - TAMPON {
            cible.z = min_std(cible.z, face - TAMPON);
        }
        if !libre(cible) {
            cible = if libre(avant) { avant } else { brute };
        }
        *suivi = retenir(cible);
        cible
    }
}
