//! Les chocs sont bornés au voisinage de l'écran. La traînée, elle, peut
//! sortir du cadre. Un point derrière l'œil n'a pas de rayon visible.
use super::super::VITESSE_ONDE;
use super::piste::EchBille;
use super::virage::Courbe;

#[derive(Default)]
#[repr(C, align(16))]
pub struct Vue {
    pub projection: [f32; 4],
    pub monde: [f32; 4],
    pub oeil: [f32; 4],
}

#[inline]
pub(super) fn projeter(
    vue: &Vue,
    points: &[EchBille; 8],
    impact: &[f32; 4],
    fronts: &[[f32; 4]; 4],
    trainee: &mut [[f32; 4]; 8],
    chocs: &mut [[f32; 4]; 4],
) {
    let [ox, oy, oz, debut] = vue.oeil;
    let [largeur, hauteur, focale, _] = vue.projection;
    let h = vue.monde[1];
    let valide = largeur > 0. && hauteur > 0. && h > 0.;
    let ecran = Ecran {
        valide,
        echelle: if valide { focale / h } else { 0. },
        aspect: if valide { hauteur / largeur } else { 0. },
        rayon: 0.5 * focale / h.max(1.),
    };

    // Choisir la transformation une seule fois pour les douze points.
    let droit = |x: f32, y: f32, z: f32| [x - ox, y - oy, z - oz];
    let longueur = if vue.monde[3] >= 10. {
        crate::couloir::LONGUEUR as f32
    } else {
        1600.
    };
    if debut > 0. && oz < debut + longueur {
        let c = Courbe::nouvelle(vue);
        let relatif = |x, y, z| {
            if z <= debut {
                return droit(x, y, z);
            }
            let [px, py, pz] = c.relatif(c.section(z), x, y, z);
            // Conserver l'arrondi du moteur dans le repère du couloir.
            [ox + px - ox, oy + py - oy, pz]
        };
        ecran.remplir(points, impact, fronts, trainee, chocs, relatif);
    } else {
        ecran.remplir(points, impact, fronts, trainee, chocs, droit);
    }
}

struct Ecran {
    valide: bool,
    echelle: f32,
    aspect: f32,
    rayon: f32,
}

impl Ecran {
    #[inline]
    fn remplir(
        &self,
        points: &[EchBille; 8],
        impact: &[f32; 4],
        fronts: &[[f32; 4]; 4],
        trainee: &mut [[f32; 4]; 8],
        chocs: &mut [[f32; 4]; 4],
        relatif: impl Fn(f32, f32, f32) -> [f32; 3],
    ) {
        let point = |x, y, z| {
            let [x, y, z] = relatif(x, y, z);
            if !self.valide || z <= 2. {
                return None;
            }
            let u = 0.5 + 0.5 * x * self.echelle * self.aspect / z;
            let v = 0.5 + 0.5 * y * self.echelle / z;
            Some((u, v, z))
        };
        for (sortie, p) in trainee.iter_mut().zip(points) {
            *sortie = if p.valide
                && let Some((u, v, z)) = point(p.x, p.y, p.z)
            {
                [u, v, self.rayon * p.r / z, p.age]
            } else {
                [0.; 4]
            };
        }
        *chocs = [[0., 0., -1., 0.]; 4];
        let mut places = chocs.iter_mut();
        let mut ajouter = |[x, y, z, _]: [f32; 4], age: f32, sorte: f32| {
            if age <= 1.6
                && let Some(choc) = places.next()
            {
                let (u, v, _) = point(x, y, z).unwrap_or((0.5, 0.5, 0.));
                *choc = [u.clamp(-0.5, 1.5), v.clamp(-0.5, 1.5), age, sorte];
            }
        };
        if impact[3] >= 0. {
            ajouter(*impact, impact[3], 1.);
        }
        for f in fronts {
            if f[3] >= 0. {
                ajouter(*f, f[3] / VITESSE_ONDE, 3.);
            }
        }
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    const LIBRE: [f32; 4] = [0., 0., -1., 0.];
    fn vue() -> Vue {
        Vue {
            projection: [800., 800., 520., 0.],
            monde: [462., 260., 0., 0.],
            oeil: [0.; 4],
        }
    }
    fn bille(z: f32) -> EchBille {
        EchBille {
            x: -90.,
            y: 180.,
            z,
            r: 5.,
            age: 0.25,
            valide: true,
        }
    }

    #[test]
    fn seuls_les_chocs_sont_bornes() {
        let mut traces = [[9.; 4]; 8];
        let mut chocs = [[9.; 4]; 4];
        let mut points = [bille(10.); 8];
        points[0].valide = false;
        points[1].z = 2.;
        projeter(
            &vue(),
            &points,
            &[-90., 180., 10., 1.6],
            &[[4., 4., 2., 0.]; 4],
            &mut traces,
            &mut chocs,
        );
        assert_eq!(traces[0], [0.; 4]);
        assert_eq!(traces[1], [0.; 4]);
        assert_eq!(traces[2], [-8.5, 18.5, 0.5, 0.25]);
        assert_eq!(chocs[0], [-0.5, 1.5, 1.6, 1.]);
        assert_eq!(chocs[3], [0.5, 0.5, 0., 3.]);
    }

    #[test]
    fn les_fronts_trop_vieux_ou_libres_ne_prennent_aucune_place() {
        let impact = [0., 0., 25., 1.6_f32.next_up()];
        let fronts = [
            [1., 0., 8., -1.],
            [2., 0., 8., 5601.],
            [3., 0., 8., 5600.],
            [4., 0., 8., 1750.],
        ];
        let mut chocs = [[0.; 4]; 4];
        projeter(
            &vue(),
            &[EchBille::default(); 8],
            &impact,
            &fronts,
            &mut [[0.; 4]; 8],
            &mut chocs,
        );
        assert_eq!(
            chocs,
            [[0.875, 0.5, 1.6, 3.], [1., 0.5, 0.5, 3.], LIBRE, LIBRE]
        );
    }

    #[test]
    fn redimensionnement_sans_surface() {
        for k in 0..3 {
            let mut v = vue();
            if k < 2 {
                v.projection[k] = 0.;
            } else {
                v.monde[1] = 0.;
            }
            let mut traces = [[1.; 4]; 8];
            let mut chocs = [[0.; 4]; 4];
            projeter(
                &v,
                &[bille(600.); 8],
                &[55., -44., 600., 0.],
                &[[0., 0., 0., -1.]; 4],
                &mut traces,
                &mut chocs,
            );
            assert_eq!(traces, [[0.; 4]; 8]);
            assert_eq!(chocs, [[0.5, 0.5, 0., 1.], LIBRE, LIBRE, LIBRE]);
        }
    }
}
