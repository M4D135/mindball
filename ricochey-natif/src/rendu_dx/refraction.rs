//! Zones que la vision d'une capsule ne déforme pas (`windows/Refraction.hpp`,
//! avec les boucles d'`OptiqueBilles.hpp` et d'`OptiquePassage.hpp`) : billes,
//! raquettes et sas restent lisibles. Les projections sont celles de
//! `ricochey::optique`, déjà prouvées par `controles/comparer-optique.sh`.
use ferro_rendu::V4;
use ricochey::effets::Effets;
use ricochey::nombres::max_std;
use ricochey::optique::{
    Camera as Vue, Zone, ricochey_optique_actif, ricochey_optique_bille, ricochey_optique_passage,
    ricochey_optique_raquette, ricochey_optique_union,
};
use ricochey::partie::Partie;
use ricochey::scene::{Camera, Scene, Surface};
use ricochey::types::gabarit::EPAISSEUR_RAQUETTE;
use ricochey::types::{GenreBonus, V};

/// Plafond de billes de la simulation.
pub const BILLES: usize = 6;
pub const SAS: usize = 4;

/// Constantes du nuanceur de vision (224 octets).
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Refraction {
    /// Dose, temps, motif et nombre de billes.
    pub profil: V4,
    pub signature: V4,
    pub billes: [V4; BILLES],
    pub cadres: [V4; 2],
    pub sas: [V4; SAS],
}
const _: () = assert!(size_of::<Refraction>() == 14 * size_of::<V4>());

fn zone(v: V4) -> Zone {
    let [x, y, z, w] = v.0;
    Zone { x, y, z, w }
}
fn vecteur(v: Zone) -> V4 {
    V4([v.x, v.y, v.z, v.w])
}
fn vue(c: &Camera) -> Vue {
    let [largeur, hauteur, focale, _] = c.projection.0;
    Vue {
        oeil: zone(c.oeil),
        largeur,
        hauteur,
        focale,
        monde: c.monde.0[1],
    }
}
/// `optiquebilles::construire` : les premières billes visibles.
fn billes(s: &Scene) -> ([V4; BILLES], usize) {
    let (mut zones, mut nombre) = ([V4::default(); BILLES], 0);
    for objet in &s.objets {
        if nombre == BILLES {
            break;
        }
        if objet.pose.centre.0[3] as i32 != Surface::Chrome as i32 {
            continue;
        }
        let r = ricochey_optique_bille(
            vue(&s.vue),
            zone(objet.pose.centre),
            zone(objet.pose.taille),
        );
        if r.z != 0. {
            zones[nombre] = vecteur(r);
            nombre += 1;
        }
    }
    (zones, nombre)
}
/// `optiquepassage::construire` : les ouvertures hors du centre de l'image,
/// les dernières réunies dans le quatrième rectangle.
fn passages(s: &Scene) -> [V4; SAS] {
    let (mut sortie, mut n) = ([V4::default(); SAS], 0);
    for o in s.objets.iter().filter(|o| o.porte >= 0) {
        // Une porte absente de la scène n'a pas d'ouverture à protéger.
        let Some(g) = s.portes.get(o.porte as usize) else {
            continue;
        };
        for h in &g.trous {
            let cadre = Zone {
                x: h.x,
                y: h.y,
                z: h.largeur,
                w: h.hauteur,
            };
            let face = o.pose.centre.0[2];
            let p = ricochey_optique_passage(vue(&s.vue), cadre, h.rotation, face, g.epaisseur);
            if p.z < 0. {
                continue;
            }
            let r = ricochey_optique_union(zone(sortie[SAS - 1]), p, n >= SAS);
            if r.z < 0. {
                continue;
            }
            if n < SAS {
                sortie[n] = vecteur(r);
                n += 1;
            } else {
                sortie[SAS - 1] = vecteur(r);
            }
        }
    }
    sortie
}

/// Constantes de vision de l'image `plan`. Tout reste nul sans dose, ou si la
/// caméra ne projette rien.
pub fn refraction(
    plan: &Scene,
    jeu: &Partie,
    e: &Effets,
    confort: bool,
    forte: bool,
) -> Refraction {
    let mut r = Refraction::default();
    let dose = e.dose_capsule(confort);
    if dose <= 0.001 {
        return r;
    }
    let c = &plan.vue;
    let ([largeur, hauteur, focale, _], monde, oeil) = (c.projection.0, c.monde.0, c.oeil.0);
    if monde[1] <= 0. || largeur <= 0. || hauteur <= 0. {
        return r;
    }
    let (masques, nombre) = billes(plan);
    let variante = match e.capsule_son {
        GenreBonus::Colle if forte => 8,
        GenreBonus::Brouillard if forte => 16,
        _ => 0,
    };
    r.profil = V4([
        dose,
        jeu.temps(),
        (e.motif as i32 + variante) as f32,
        nombre as f32,
    ]);
    r.signature = e.signature_vision;
    r.billes = masques;
    r.sas = passages(plan);
    let simulation = jeu.etat();
    let a = jeu.demi_raquette();
    let d = simulation.travel as f32 + EPAISSEUR_RAQUETTE - oeil[2];
    if d > 2. {
        let h = 0.5 * focale / (monde[1] * d);
        let l = h * hauteur / largeur;
        let projeter = |p: V| {
            let x = p.x as f32 * max_std(40., monde[0] - a);
            let y = -(p.y as f32) * max_std(40., monde[1] - a);
            let z = simulation.travel as f32 + EPAISSEUR_RAQUETTE;
            if ricochey_optique_actif(vue(c), z + EPAISSEUR_RAQUETTE * 0.5) {
                let cadre = Zone { x, y, z: a, w: a };
                return vecteur(ricochey_optique_raquette(
                    vue(c),
                    cadre,
                    z,
                    EPAISSEUR_RAQUETTE * 0.5,
                ));
            }
            V4([
                0.5 + (x - oeil[0]) * l,
                0.5 + (y - oeil[1]) * h,
                a * l,
                a * h,
            ])
        };
        let [px, py] = simulation.paddle;
        r.cadres[0] = projeter(V::new(px, py));
        if simulation.twin_active {
            let [px, py] = simulation.twin_paddle;
            r.cadres[1] = projeter(V::new(px, py));
        }
    }
    r
}
