//! Effets visuels d'une partie : étincelles, lumière d'impact, ondes sur les
//! parois, fissures du pare-brise et vision des capsules (`Effets.hpp`).
//! Preuve : `controles/comparer-scene.sh`.
//!
//! Les effets lisent la partie après chaque pas et ne la changent jamais. Les
//! positions sont celles de la scène : Y vers le bas, profondeur depuis le
//! début de la section jouée.
use crate::nombres::{borner, hypot3, lerp_std, max_std, min_std, sinus_cosinus};
use crate::partie::{ContactVisuel, GenreContact, Partie};
use crate::simulation::{Evenement, PAS, genre};
use crate::types::gabarit::RAYON_BILLE;
use crate::types::{GenreBonus, V};
use ferro_rendu::V4;
use std::f32::consts::TAU;

fn plus(a: V4, b: V4) -> V4 {
    V4(std::array::from_fn(|i| a.0[i] + b.0[i]))
}
fn fois(a: V4, k: f32) -> V4 {
    V4(a.0.map(|x| x * k))
}

/// Lumière locale du dernier impact ; `position.w` porte son intensité.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Lumiere {
    pub position: V4,
    pub teinte: V4,
}
/// Trait d'une fissure, dans le plan du pare-brise.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Fente {
    pub a: V,
    pub b: V,
    pub largeur: f32,
    pub relief: f32,
}
/// Fissure laissée par une bille perdue.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Fissure {
    /// Position normalisée de la bille perdue.
    pub bille: V,
    pub graine: u32,
    pub flash: f32,
}
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Etincelle {
    pub p: V4,
    pub v: V4,
    pub c: V4,
    pub reste: f32,
    pub duree: f32,
    pub taille: f32,
}
impl Default for Etincelle {
    fn default() -> Self {
        Self {
            p: V4::default(),
            v: V4::default(),
            c: V4::default(),
            reste: 0.,
            duree: 1.,
            taille: 0.,
        }
    }
}
/// Onde qui court sur les parois depuis un choc, d'âge 0 à 1.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Front {
    pub origine: V4,
    pub age: f32,
}
impl Default for Front {
    fn default() -> Self {
        Self {
            origine: V4::default(),
            age: 1.,
        }
    }
}

/// Motif de la vision d'une capsule ; le rang est lu par les nuanceurs.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Motif {
    Prisme,
    Rangee,
    Orbites,
    Courant,
}
/// Mise en scène d'un bonus : couleur, optique (réfraction radiale signée,
/// torsion, dispersion, fréquence spatiale) et part du son déformé.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Capsule {
    pub couleur: V4,
    pub vision: V4,
    pub radio: f32,
    pub motif: Motif,
    pub capsule: bool,
}
const fn profil(c: [f32; 3], vision: [f32; 4], radio: f32, motif: Motif, capsule: bool) -> Capsule {
    Capsule {
        couleur: V4([c[0], c[1], c[2], 1.]),
        vision: V4(vision),
        radio,
        motif,
        capsule,
    }
}
/// Dans l'ordre des rangs de [`GenreBonus`].
#[rustfmt::skip]
const PROFILS: [Capsule; 16] = {
    use Motif::*;
    [
        profil([0.35, 1., 0.35], [0.35, 0.31, 0.36, 16.], 0.29, Prisme, false),
        profil([0.11, 0.81, 1.], [0.96, 0.20, 0.60, 11.], 0.33, Prisme, true),
        profil([1., 0.51, 0.23], [-0.79, 0.27, 0.48, 22.], 0., Prisme, false),
        profil([1., 0.79, 0.14], [0.22, 0.09, 0.84, 34.], 0., Rangee, false),
        profil([0.13, 1., 0.73], [0.54, 0.48, 0.25, 19.], 0., Prisme, false),
        profil([0.59, 0.44, 0.91], [0.32, 0.82, 0.61, 12.], 0.43, Courant, false),
        profil([0.96, 0.25, 0.53], [0.62, -0.65, 0.34, 14.], 0.27, Orbites, true),
        profil([0.24, 0.57, 1.], [0.28, -0.29, 0.26, 8.], 0.34, Courant, false),
        profil([1., 0.30, 0.16], [0.79, 0.80, 0.93, 31.], 0.27, Courant, true),
        profil([0.19, 1., 0.60], [0.42, 0.15, 1., 40.], 0.31, Rangee, true),
        profil([0.55, 0.24, 1.], [0.53, 0.88, 0.89, 26.], 0.36, Orbites, true),
        profil([0.35, 0.90, 1.], [-0.33, -0.86, 0.74, 29.], 0.21, Orbites, false),
        profil([1., 0.19, 0.67], [0.39, 0.60, 0.70, 17.], 0., Prisme, true),
        profil([0.43, 0.98, 0.30], [0.34, -0.35, 0.31, 8.], 0.34, Courant, true),
        profil([1., 0.17, 0.09], [-0.21, 0.31, 0.29, 13.], 0.32, Rangee, true),
        profil([0.09, 0.57, 1.], [0.53, 0.12, 0.18, 9.], 0.32, Orbites, true),
    ]
};
/// Genre d'un bonus d'après le mot du niveau (`typeCapsule`).
pub fn type_capsule(mot: &str) -> GenreBonus {
    GenreBonus::lire(mot)
}
pub fn profil_capsule(genre: GenreBonus) -> Capsule {
    PROFILS[genre as usize]
}
/// Relief que le volume de la capsule donne à l'image ; la valeur est celle
/// qu'attendent les nuanceurs.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Relief {
    Optique = 0,
    Conte = 8,
    Cassure = 16,
    Caustique = 24,
    Cristaux = 32,
    Dub = 40,
    Voute = 48,
    Damier = 56,
}
/// `fortunes` : les cinq bonus ordinaires ont aussi leur relief.
pub const fn relief_capsule(genre: GenreBonus, fortunes: bool) -> Relief {
    use GenreBonus as G;
    let ordinaire = match genre {
        G::Vie => Relief::Conte,
        G::Multi => Relief::Cristaux,
        G::Grande => Relief::Dub,
        G::Bouclier => Relief::Voute,
        G::Double => Relief::Damier,
        G::Colle => return Relief::Conte,
        G::Brouillard => return Relief::Cristaux,
        G::Ganja => return Relief::Dub,
        G::RealiteRouge => return Relief::Cassure,
        G::RealiteBleue => return Relief::Caustique,
        _ => return Relief::Optique,
    };
    if fortunes { ordinaire } else { Relief::Optique }
}
/// Les quatre premiers motifs restent communs aux accents brefs ; 32
/// sélectionne le traitement optique des trois capsules persistantes.
pub const fn vision_sculptee(genre: GenreBonus) -> bool {
    matches!(
        genre,
        GenreBonus::RealiteRouge | GenreBonus::RealiteBleue | GenreBonus::Ganja
    )
}
/// Variante optique d'une capsule : 32, 8, 16 ou 0.
pub const fn variante_optique(genre: GenreBonus) -> i32 {
    match genre {
        GenreBonus::RealiteRouge | GenreBonus::RealiteBleue | GenreBonus::Ganja => 32,
        GenreBonus::Colle => 8,
        GenreBonus::Brouillard => 16,
        _ => 0,
    }
}
/// Durée de la déformation du son, sans lien avec celle du bonus en jeu.
pub fn duree_audio(genre: GenreBonus) -> f32 {
    const DUREES: [f32; 16] = [
        5.5, 6.6, 6., 6.4, 7.2, 9.5, 8.5, 9., 7., 8., 9., 8.5, 6.5, 9., 10., 10.,
    ];
    DUREES[genre as usize]
}
/// Durée de la vision.
pub fn duree_capsule(genre: GenreBonus) -> f32 {
    duree_audio(genre) + 3.5
}
/// Palier lisse de 0 à 1.
pub fn lisse(u: f32) -> f32 {
    let a = borner(u, 0., 1.);
    a * a * (3. - 2. * a)
}
/// Point de la scène d'une position normalisée de bille.
pub fn position(bille: V, profondeur: f64, monde: V) -> V4 {
    let r = f64::from(RAYON_BILLE);
    V4([
        (bille.x * max_std(40., monde.x - r)) as f32,
        (-bille.y * max_std(40., monde.y - r)) as f32,
        profondeur as f32,
        0.,
    ])
}
/// Point de la bille qui a touché la paroi. `aux` donne les axes heurtés :
/// le bord visible du tunnel est parfois en retrait de ce plan de jeu.
pub fn impact_paroi(e: &Evenement, trajet: f64, monde: V) -> V4 {
    let mut p = position(e.ball.into(), trajet + f64::from(e.depth), monde);
    let (x, y) = (monde.x as f32, monde.y as f32);
    // Un seul point sur la sphère, même à la jonction de deux murs.
    let bras = if e.aux & 3 == 3 {
        RAYON_BILLE * 0.5f32.sqrt()
    } else {
        RAYON_BILLE
    };
    if e.aux & 1 != 0 {
        p.0[0] = borner(p.0[0] + bras.copysign(p.0[0]), -x, x);
    }
    if e.aux & 2 != 0 {
        p.0[1] = borner(p.0[1] + bras.copysign(p.0[1]), -y, y);
    }
    p
}
/// La simulation résout une bille de rayon non nul. Quand son axe tombe
/// dans un trou, chercher la matière sur les triangles réels de la face,
/// sans toucher à la position ni au rebond de la bille.
pub fn sur_dalle(p: V4, v: &[crate::maillage::Sommet]) -> V4 {
    let mut proche = p;
    let mut meilleur = 1.0e30;
    let mut i = 0;
    while i + 2 < v.len() {
        if v[i].n[2] < -0.5 {
            let (mut positif, mut negatif) = (false, false);
            for j in 0..3 {
                let a = v[i + j].p;
                let b = v[i + (j + 1) % 3].p;
                let (dx, dy) = (b[0] - a[0], b[1] - a[1]);
                let (x, y) = (p.0[0] - a[0], p.0[1] - a[1]);
                let signe = dx * y - dy * x;
                positif |= signe > 0.;
                negatif |= signe < 0.;
                let t = borner(
                    (dx * x + dy * y) / max_std(1.0e-14, dx * dx + dy * dy),
                    0.,
                    1.,
                );
                let (u, w) = (x - t * dx, y - t * dy);
                let d = u * u + w * w;
                if d < meilleur {
                    meilleur = d;
                    proche = V4([a[0] + t * dx, a[1] + t * dy, p.0[2], 0.]);
                }
            }
            if positif != negatif {
                return p;
            }
        }
        i += 3;
    }
    proche
}
/// Même empreinte XY orientée que le masque physique, sans sa marge de
/// rayon. Aucune hypothèse de collision sur le relief.
pub fn sur_obstacle(p: V4, b: &crate::types::Obstacle, centre: V) -> V4 {
    let a = b.angle * std::f32::consts::PI / 180.;
    let (c, s) = (a.cos(), a.sin());
    let (x, y) = (p.0[0] - centre.x as f32, p.0[1] - centre.y as f32);
    let (w, h) = (max_std(1., 0.5 * b.largeur), max_std(1., 0.5 * b.hauteur));
    let (mut u, mut v) = (x * c + y * s, y * c - x * s);
    if crate::types::est(&b.forme, "sphere")
        || crate::types::est(&b.forme, "cylinder")
        || crate::types::est(&b.forme, "cone")
    {
        let r = (u / w).hypot(v / h);
        if r <= 1. {
            return p;
        }
        u /= r;
        v /= r;
    } else {
        if u.abs() <= w && v.abs() <= h {
            return p;
        }
        u = borner(u, -w, w);
        v = borner(v, -h, h);
    }
    V4([
        centre.x as f32 + u * c - v * s,
        centre.y as f32 + u * s + v * c,
        p.0[2],
        0.,
    ])
}
/// Point d'impact sur le décor : sur la dalle d'une porte, sur l'empreinte
/// d'un obstacle, sinon le point de la bille.
pub fn impact_decor(j: &Partie, hit: &ContactVisuel, decalage: f32) -> V4 {
    let m = j.monde();
    let p = position(hit.bille, hit.surface - f64::from(decalage), m);
    let secteur = hit.origine.secteur - j.etat().stage;
    let section = if secteur == 0 {
        Some(j.section())
    } else if secteur == 1 {
        j.suivante()
    } else {
        None
    };
    let Some(section) = section else {
        return p;
    };
    let i = hit.origine.indice;
    if hit.genre == GenreContact::Porte {
        let Some(g) = section.portes.get(usize::try_from(i).unwrap_or(usize::MAX)) else {
            return p;
        };
        if g.trous.is_empty() {
            return p;
        }
        // `percage` : le maillage voit `circle` et `ellipse` comme des ronds,
        // là où la conversion de collision les garde rectangulaires.
        let trous: Vec<crate::portes::Trou> = g
            .trous
            .iter()
            .map(|h| crate::portes::ouvrir(h.percage(), j.temps(), m))
            .collect();
        return sur_dalle(
            p,
            &crate::maillage::maillage(
                m.x as f32,
                m.y as f32,
                borner(g.epaisseur, 40., 700.),
                &trous,
            ),
        );
    }
    if let Some(b) = section
        .obstacles
        .get(usize::try_from(i).unwrap_or(usize::MAX))
    {
        return sur_obstacle(p, b, crate::portes::deplacer(b.into(), j.temps(), m));
    }
    p
}

pub const MAX: usize = 96;
/// La lumière locale a un fondu, et un délai entre deux départs.
const DUREE_IMPACT: f32 = 0.42;
const ATTENTE_IMPACT: f32 = 0.56;
const MONTEE_IMPACT: f32 = 0.075;

#[derive(Clone, Debug, PartialEq)]
pub struct Effets {
    pub elements: [Etincelle; MAX],
    pub impact: Lumiere,
    pub fronts: [Front; 2],
    pub fissures: Vec<Fissure>,
    pub derniere_perte: V,
    /// Vies au dernier pas, -1 avant le premier.
    pub vies: i32,
    pub age_impact: f32,
    pub danger: f32,
    pub passage: f32,
    pub victoire: f32,
    pub prise: f32,
    pub force: f32,
    /// Qualité de la dernière prise à la raquette, de 0 à 2.
    pub qualite: i32,
    /// Section du dernier pas, -1 avant le premier, et sa longueur.
    pub ancien: i32,
    pub span_ancien: f32,
    pub curseur: u32,
    pub generation: u32,
    /// Vision en cours, de 1 à 0.
    pub arcade: f32,
    pub quantite_radio: f32,
    pub duree_vision: f32,
    /// Vision d'une capsule ramassée, pas un simple accent.
    pub vision_ramassee: bool,
    pub capsule_son: GenreBonus,
    pub motif: Motif,
    pub couleur_arcade: V4,
    pub signature_vision: V4,
    pub bonus_visuels: u32,
}
impl Default for Effets {
    fn default() -> Self {
        Self {
            elements: [Etincelle::default(); MAX],
            impact: Lumiere::default(),
            fronts: [Front::default(); 2],
            fissures: Vec::new(),
            derniere_perte: V::NUL,
            vies: -1,
            age_impact: ATTENTE_IMPACT,
            danger: 0.,
            passage: 0.,
            victoire: 0.,
            prise: 0.,
            force: 0.,
            qualite: 0,
            ancien: -1,
            span_ancien: 0.,
            curseur: 0,
            generation: 0,
            arcade: 0.,
            quantite_radio: 0.,
            duree_vision: 0.,
            vision_ramassee: false,
            capsule_son: GenreBonus::Autre,
            motif: Motif::Prisme,
            couleur_arcade: V4::default(),
            signature_vision: V4::default(),
            bonus_visuels: 0,
        }
    }
}

impl Effets {
    fn commencer_vision(&mut self, genre: GenreBonus, ramassee: bool) {
        let p = profil_capsule(genre);
        self.motif = p.motif;
        self.couleur_arcade = p.couleur;
        self.signature_vision = p.vision;
        self.quantite_radio = if ramassee { p.radio } else { 0. };
        self.capsule_son = genre;
        self.vision_ramassee = ramassee;
        self.duree_vision = if ramassee { duree_capsule(genre) } else { 1.34 };
        self.arcade = 1.;
        self.bonus_visuels = self.bonus_visuels.wrapping_add(1);
    }
    /// Capsule ramassée : la vision complète.
    pub fn bonus(&mut self, genre: GenreBonus) {
        self.commencer_vision(genre, true);
    }
    pub fn capsule_active(&self) -> bool {
        self.vision_ramassee && self.arcade > 0.
    }
    /// Accent bref, qui ne coupe jamais la vision d'une capsule.
    pub fn accent_arcade(&mut self, genre: GenreBonus) {
        if !self.capsule_active() {
            self.commencer_vision(genre, false);
        }
    }
    pub fn dose_capsule(&self, confort: bool) -> f32 {
        if !confort && self.capsule_active() {
            self.dose_vision()
        } else {
            0.
        }
    }
    /// Part du son déformé : entrée brève, puis une queue lisible jusqu'au
    /// dernier reflet.
    pub fn deformation_son(&self, confort: bool) -> f32 {
        if confort || !self.capsule_active() || self.quantite_radio <= 0. {
            return 0.;
        }
        let age = (1. - self.arcade) * self.duree_vision;
        let reste = duree_audio(self.capsule_son) - age;
        self.quantite_radio * lisse(age / 0.28) * lisse((reste - 0.12) / 0.72)
    }
    pub fn dose_vision(&self) -> f32 {
        if self.arcade <= 0. {
            return 0.;
        }
        let age = (1. - self.arcade) * self.duree_vision;
        let reste = self.arcade * self.duree_vision;
        let (montee, descente) = if self.vision_ramassee {
            (0.43, 3.2)
        } else {
            (0.25, 0.80)
        };
        lisse(age / montee) * lisse(reste / descente)
    }
    /// Dose, carré de la poussée, phase de la vision et motif.
    pub fn intensite_arcade(&self, boost: f32, confort: bool) -> V4 {
        if confort {
            return V4::default();
        }
        let phase = 1. - borner(self.arcade, 0., 1.);
        let vitesse = borner(boost, 0., 1.);
        V4([
            self.dose_vision(),
            vitesse * vitesse,
            phase,
            self.motif as i32 as f32,
        ])
    }

    /// En Confort, les fronts et les étincelles en cours sont abandonnés : ils
    /// ne reparaissent pas en quittant ce mode.
    pub fn avancer(&mut self, dt: f32, confort: bool) {
        self.age_impact = if confort {
            ATTENTE_IMPACT
        } else {
            min_std(ATTENTE_IMPACT, self.age_impact + dt)
        };
        for f in &mut self.fronts {
            f.age = if confort {
                1.
            } else {
                min_std(1., f.age + dt / 1.18)
            };
        }
        self.danger = max_std(0., self.danger - dt / 0.30);
        self.passage = max_std(0., self.passage - dt / 0.16);
        self.victoire = max_std(0., self.victoire - dt / 0.80);
        self.prise = max_std(0., self.prise - dt / 0.35);
        if self.arcade > 0. {
            self.arcade = max_std(0., self.arcade - dt / self.duree_vision);
        }
        for f in &mut self.fissures {
            f.flash = if confort {
                0.
            } else {
                max_std(0., f.flash - dt / 0.20)
            };
        }
        for e in &mut self.elements {
            if confort {
                e.reste = 0.;
                continue;
            }
            if e.reste <= 0. {
                continue;
            }
            e.reste = max_std(0., e.reste - dt);
            // La pesanteur tire vers +Y.
            e.v.0[1] += 860. * dt;
            e.v = fois(e.v, 1. / (1. + 2.1 * dt));
            e.p = plus(e.p, fois(e.v, dt));
        }
    }
    /// Étincelles encore visibles.
    pub fn nombre(&self) -> u32 {
        self.elements.iter().filter(|e| e.reste > 0.).count() as u32
    }
    pub fn lancer(&mut self, p: V4, c: V4, compte: i32, force: f32, graine: u32, confort: bool) {
        if confort {
            return;
        }
        let mut s = if graine != 0 { graine } else { 1 };
        let mut alea = || {
            s ^= s << 13;
            s ^= s >> 17;
            s ^= s << 5;
            (s & 0xff_ffff) as f32 / 8388607.5 - 1.
        };
        for _ in 0..compte {
            let e = &mut self.elements[self.curseur as usize % MAX];
            self.curseur = self.curseur.wrapping_add(1);
            let v = (240. + 540. * alea().abs()) * (0.55 + 0.75 * force);
            let x = alea();
            let y = -alea();
            let z = alea() * 0.9 - 0.55;
            let len = max_std(0.0001, (x * x + y * y + z * z).sqrt());
            e.v = fois(V4([x, y, z, 0.]), v / len);
            let x = 8. * alea();
            let y = -8. * alea();
            let z = 8. * alea();
            e.p = plus(p, V4([x, y, z, 0.]));
            e.reste = 0.30 + 0.28 * alea().abs();
            e.duree = e.reste;
            e.taille = 3.2 + 5. * alea().abs();
            e.c = c;
        }
    }
    /// Un front encore visible n'est pas déplacé sur le choc suivant : avec
    /// deux fronts en cours, les deux se terminent. Une seule naissance si
    /// deux résolutions décrivent le même choc.
    pub fn amorcer_onde(&mut self, p: V4) -> bool {
        for f in &self.fronts {
            if f.age == 0.
                && hypot3(
                    p.0[0] - f.origine.0[0],
                    p.0[1] - f.origine.0[1],
                    p.0[2] - f.origine.0[2],
                ) < 0.001
            {
                return false;
            }
        }
        if let Some(libre) = self.fronts.iter_mut().find(|f| f.age >= 1.) {
            *libre = Front {
                origine: p,
                age: 0.,
            };
            return true;
        }
        false
    }
    /// Origine d'un des deux fronts, et son âge décalé dans `w` ; nul s'il est
    /// éteint.
    pub fn onde(&self, confort: bool, indice: usize) -> V4 {
        let f = &self.fronts[usize::from(indice == 1)];
        if confort || f.age >= 1. {
            return V4::default();
        }
        let [x, y, z, _] = f.origine.0;
        V4([x, y, z, 0.001 + f.age])
    }
    pub fn contact(&mut self, p: V4, c: V4, compte: i32, force: f32, t: u32, confort: bool) {
        if !confort && self.age_impact >= ATTENTE_IMPACT {
            self.impact.position = p;
            self.impact.teinte = plus(fois(c, 0.74), fois(V4([1., 1., 1., 0.]), 0.26));
            self.age_impact = 0.;
            self.force = borner(force, 0.2, 1.);
        }
        self.generation = self.generation.wrapping_add(1);
        // Un choc rapproché ne rajoute pas de gerbe devant la bille
        // lorsque les deux fronts sont déjà visibles.
        if !confort && self.amorcer_onde(p) {
            self.lancer(
                p,
                c,
                i32::min(5, compte),
                force,
                t.wrapping_mul(7).wrapping_add(13),
                false,
            );
        }
    }
    /// Balayage de vitesse : étincelles qui passent devant le vaisseau quand
    /// il va vite, à une cadence moindre en qualité basse.
    pub fn balayage_vitesse(&mut self, j: &Partie, neon: V4, confort: bool, qualite_basse: bool) {
        if confort {
            return;
        }
        let a = j.etat();
        let elan = borner((a.speed - 420.) / 620. + j.boost() * 0.85, 0., 1.5);
        if elan <= 0.18 {
            return;
        }
        let cadence: u32 = if qualite_basse {
            10
        } else if j.boost() > 0.15 {
            3
        } else {
            6
        };
        if !(a.tick as u32).is_multiple_of(cadence) {
            return;
        }
        let m = j.monde();
        // L'original écrit `*2654435761u^0x9e3779b9u` : le XOR est évalué
        // après la multiplication.
        let mut s = (a.tick as u32).wrapping_mul(2654435761) ^ 0x9e37_79b9;
        s ^= s >> 16;
        s = s.wrapping_mul(0x7feb_352d);
        s ^= s >> 15;
        let cote = if s & 1 != 0 { 1. } else { -1. };
        let fy = ((s >> 8) & 255) as f32 * (2. / 255.) - 1.;
        let fz = ((s >> 16) & 255) as f32 * (1. / 255.);
        let e = &mut self.elements[self.curseur as usize % MAX];
        e.p = V4([
            cote * (m.x as f32 - 24.),
            fy * (m.y as f32 - 34.),
            a.travel as f32 + 580. + 1250. * fz,
            0.,
        ]);
        e.v = V4([0., 0., -(680. + 1150. * elan), 0.]);
        e.duree = 0.19 + 0.14 * (1. - min_std(1., elan * 0.5));
        e.reste = e.duree;
        e.taille = 2.1 + 1.6 * min_std(1., elan);
        e.c = plus(fois(neon, 0.58), V4([0.42, 0.48, 0.58, 0.]));
        self.curseur = self.curseur.wrapping_add(1);
    }
    /// Après chaque pas de la partie. `neon` est la couleur des rails.
    ///
    /// Un événement de bonus d'un rang inconnu, que la simulation n'émet pas,
    /// compte ici pour `Autre` ; l'original prenait le dernier profil.
    pub fn pas(&mut self, j: &Partie, neon: V4, confort: bool, qualite_basse: bool) {
        self.avancer(PAS as f32, confort);
        self.balayage_vitesse(j, neon, confort, qualite_basse);
        let a = j.etat();
        let monde = j.monde();
        let t = a.tick as u32;
        let franchi = self.ancien >= 0 && self.ancien != a.stage;
        let decalage = if franchi { self.span_ancien } else { 0. };
        if franchi {
            for e in self.elements.iter_mut().filter(|e| e.reste > 0.) {
                e.p.0[2] -= decalage;
            }
            self.impact.position.0[2] -= decalage;
            for f in &mut self.fronts {
                f.origine.0[2] -= decalage;
            }
            // Jamais de voile blanc au passage normal.
            self.passage = max_std(0.4, self.passage);
        }
        self.ancien = a.stage;
        self.span_ancien = j.section().longueur;
        for c in j.contacts() {
            let (compte, force) = match c.genre {
                GenreContact::Porte => (16, 1.),
                GenreContact::Casse => (26, 1.),
                GenreContact::Obstacle => (10, 0.75),
            };
            let p = if confort {
                position(c.bille, c.surface - f64::from(decalage), monde)
            } else {
                impact_decor(j, c, decalage)
            };
            self.contact(p, neon, compte, force, t, confort);
        }
        for e in j.evenements() {
            let mut p = position(e.ball.into(), a.travel + f64::from(e.depth), monde);
            match e.genre {
                genre::PAROI => {
                    p = impact_paroi(e, a.travel, monde);
                    if !confort && self.amorcer_onde(p) {
                        self.lancer(p, neon, 3, 0.45, t, false);
                    }
                }
                genre::FOND => self.lancer(p, neon, 8, 0.55, t.wrapping_mul(3), confort),
                genre::PRISE => {
                    let rapprochee = self.prise > 0.55;
                    self.prise = 1.;
                    self.qualite = if e.clutch || e.aux == 2 {
                        2
                    } else {
                        i32::from(e.aux == 1)
                    };
                    // Conserver la prise, éviter le cumul devant la raquette.
                    if !rapprochee {
                        let graine = t.wrapping_mul(5);
                        match self.qualite {
                            2 => self.lancer(p, V4([0.95, 0.98, 1., 0.]), 7, 1., graine, confort),
                            1 => self.lancer(p, V4([0.35, 1., 0.74, 0.]), 5, 0.76, graine, confort),
                            _ => self.lancer(p, neon, 3, 0.58, graine, confort),
                        }
                    }
                }
                genre::MANQUE => {
                    self.derniere_perte = e.ball.into();
                    self.danger = 1.;
                }
                genre::TEMPS | genre::PORTE => {
                    if e.genre == genre::TEMPS {
                        self.derniere_perte = V::new(0., 0.12);
                    }
                    self.danger = max_std(0.85, self.danger);
                }
                genre::PASSAGE => self.passage = max_std(0.55, self.passage),
                genre::BONUS => {
                    self.bonus(GenreBonus::du_rang(e.aux));
                    self.prise = max_std(0.8, self.prise);
                    self.passage = max_std(0.5, self.passage);
                    p.0[2] = a.travel as f32;
                    let graine = t.wrapping_mul(11);
                    self.lancer(p, V4([0.35, 1., 0.52, 0.]), 12, 0.8, graine, confort);
                }
                genre::BOUCLIER => self.passage = 1.,
                genre::VICTOIRE => {
                    self.victoire = 1.;
                    self.passage = 1.;
                }
                _ => {}
            }
        }
        self.pertes(a.lives, t);
    }
    /// Une vie perdue fissure le pare-brise ; il garde une fissure par vie
    /// manquante sous cinq.
    pub fn pertes(&mut self, vies: i32, graine: u32) {
        if self.vies >= 0 && vies < self.vies {
            self.fissures.push(Fissure {
                bille: self.derniere_perte,
                graine: graine & 0x7fff_ffff,
                flash: 1.,
            });
        }
        self.vies = vies;
        let garde = 5i32.saturating_sub(vies).clamp(0, 5) as usize;
        if self.fissures.len() > garde {
            self.fissures.drain(..self.fissures.len() - garde);
        }
    }
    pub fn lumiere(&self, confort: bool) -> Lumiere {
        let mut l = self.impact;
        // Le rayon de lumière ne peut pas devancer le front géométrique.
        l.teinte.0[3] = min_std(125., self.age_impact * (2030. / 1.18));
        l.position.0[3] = if confort {
            0.
        } else {
            0.84 * self.force
                * lisse(self.age_impact / MONTEE_IMPACT)
                * lisse((DUREE_IMPACT - self.age_impact) / (DUREE_IMPACT - MONTEE_IMPACT))
        };
        l
    }
    /// Couleur de la raquette, éclaircie juste après une prise.
    pub fn teinte_palette(&self, base: V4) -> V4 {
        if self.prise <= 0. {
            return base;
        }
        let blanc = V4([1.; 4]);
        let (cible, eclat) = match self.qualite {
            2 => (blanc, 1.2),
            1 => (V4([0.35, 1., 0.74, 1.]), 0.9),
            _ => (plus(fois(base, 0.45), fois(blanc, 0.55)), 0.65),
        };
        let melange = plus(fois(base, 1. - self.prise), fois(cible, self.prise));
        let mut c = fois(melange, 1. + eclat * self.prise);
        c.0[3] = base.0[3];
        c
    }
}

/// Tracé d'une fissure en cours.
struct Trace {
    segments: Vec<Fente>,
    etat: u32,
    monde: V,
}
impl Trace {
    fn hasard(&mut self, a: f32, b: f32) -> f32 {
        self.etat = self.etat.wrapping_mul(196314165).wrapping_add(907633515);
        a + (b - a) * ((self.etat & 0x7f_ffff) as f32 / 8388608.)
    }
    /// Garde le trait une fois ramené dans le pare-brise, s'il reste assez long.
    fn ajouter(&mut self, a: V, b: V, largeur: f32) {
        if self.segments.len() >= 30 {
            return;
        }
        let m = self.monde;
        let limite = |p: V| V::new(borner(p.x, -m.x, m.x), borner(p.y, -m.y, m.y));
        let (a, b) = (limite(a), limite(b));
        if (a - b).norme() >= 4. {
            let relief = self.hasard(-2.4, 2.4);
            self.segments.push(Fente {
                a,
                b,
                largeur,
                relief,
            });
        }
    }
}
fn direction(angle: f32) -> V {
    let (s, c) = sinus_cosinus(angle);
    V::new(c.into(), s.into())
}
/// Traits d'une fissure : sept rayons brisés, puis deux anneaux incomplets.
/// `indice` est son rang parmi celles du pare-brise, `monde` les
/// demi-dimensions du couloir.
pub fn segments(f: &Fissure, indice: i32, monde: V) -> Vec<Fente> {
    let mut t = Trace {
        segments: Vec::with_capacity(30),
        etat: f.graine,
        monde,
    };
    let origine = position(f.bille, 0., monde);
    let centre = V::new(
        borner(f64::from(origine.0[0]), -0.82 * monde.x, 0.82 * monde.x),
        borner(f64::from(origine.0[1]), -0.82 * monde.y, 0.82 * monde.y),
    );
    let ampleur = lerp_std(0.42, 0.95, min_std(1., indice as f32 / 3.));
    let rayon = lerp_std(16., 30., ampleur);
    let base = t.hasard(0., TAU);
    for j in 0..7 {
        let mut angle = base + TAU * j as f32 / 7. + t.hasard(-0.18, 0.18);
        let longueur = rayon * t.hasard(0.75, 1.35) / 3.;
        let mut a = centre;
        for n in 0..3 {
            angle += t.hasard(-0.2, 0.2);
            let b = a + direction(angle) * f64::from(longueur);
            t.ajouter(a, b, lerp_std(0.85, 0.18, n as f32 * 0.5));
            a = b;
        }
    }
    for anneau in [false, true] {
        let arcs = if anneau { 8 } else { 6 };
        for n in 0..arcs {
            if t.hasard(0., 1.) < 0.34 {
                continue;
            }
            let a = TAU * n as f32 / arcs as f32;
            let b = TAU * (n as f32 + 0.72) / arcs as f32;
            let r = rayon * if anneau { 0.62 } else { 0.34 };
            let p = centre + direction(a) * f64::from(r * t.hasard(0.9, 1.1));
            let q = centre + direction(b) * f64::from(r * t.hasard(0.9, 1.1));
            t.ajouter(p, q, if anneau { 0.24 } else { 0.42 });
        }
    }
    t.segments
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn vision_et_accent() {
        let mut e = Effets::default();
        e.accent_arcade(GenreBonus::Double);
        assert!(!e.capsule_active() && e.duree_vision == 1.34);
        e.bonus(GenreBonus::Brouillard);
        assert!(e.capsule_active() && e.quantite_radio == 0.43);
        // Un accent ne coupe pas la vision d'une capsule.
        e.accent_arcade(GenreBonus::Bouclier);
        assert_eq!(
            (e.capsule_son, e.bonus_visuels),
            (GenreBonus::Brouillard, 2)
        );
        e.avancer(6., false);
        assert!(e.dose_capsule(false) > 0.7 && e.dose_capsule(true) == 0.);
        assert!(e.deformation_son(false) > 0.);
        e.avancer(20., false);
        assert_eq!(
            (e.arcade, e.dose_vision(), e.capsule_active()),
            (0., 0., false)
        );
    }
    #[test]
    fn confort_eteint_tout() {
        let mut e = Effets::default();
        let p = V4([10., 20., 300., 0.]);
        e.contact(p, V4([1.; 4]), 12, 1., 7, false);
        assert_eq!((e.nombre(), e.generation, e.fronts[0].age), (5, 1, 0.));
        assert!(e.lumiere(false).position.0[3] == 0. && e.onde(false, 0).0[3] == 0.001);
        e.avancer(0.1, false);
        assert!(e.lumiere(false).position.0[3] > 0.);
        e.avancer(0.1, true);
        assert_eq!((e.nombre(), e.fronts[0].age), (0, 1.));
        assert_eq!(e.onde(false, 0), V4::default());
        e.contact(p, V4([1.; 4]), 12, 1., 7, true);
        assert_eq!((e.nombre(), e.generation), (0, 2));
    }
    #[test]
    fn fissures_selon_les_vies() {
        let mut e = Effets::default();
        for vies in [5, 4, 3, 3, 2] {
            e.pertes(vies, 0xffff_ffff);
        }
        assert_eq!(e.fissures.len(), 3);
        assert_eq!(e.fissures[0].graine, 0x7fff_ffff);
        e.pertes(4, 1);
        assert_eq!(e.fissures.len(), 1);
        e.pertes(i32::MIN, 1);
        assert_eq!(e.fissures.len(), 2);
        let monde = V::new(462., 260.);
        for (i, f) in e.fissures.iter().enumerate() {
            let traits = segments(f, i as i32, monde);
            assert!(!traits.is_empty() && traits.len() <= 30);
            for t in traits {
                assert!(t.a.x.abs() <= 462. && t.b.y.abs() <= 260.);
            }
        }
    }
    #[test]
    fn profils_et_reliefs() {
        for (genre, nom) in GenreBonus::TOUS {
            assert_eq!(type_capsule(nom), genre);
            assert_eq!(duree_capsule(genre), duree_audio(genre) + 3.5);
            assert_eq!(relief_capsule(genre, false) as i32 % 8, 0);
        }
        assert_eq!(profil_capsule(GenreBonus::Ganja).motif, Motif::Courant);
        assert_eq!(relief_capsule(GenreBonus::Vie, true), Relief::Conte);
        assert_eq!(relief_capsule(GenreBonus::Vie, false), Relief::Optique);
        assert_eq!(relief_capsule(GenreBonus::Colle, false), Relief::Conte);
        assert_eq!(
            (
                vision_sculptee(GenreBonus::Ganja),
                variante_optique(GenreBonus::Ganja)
            ),
            (true, 32)
        );
        assert_eq!(
            (
                variante_optique(GenreBonus::Colle),
                variante_optique(GenreBonus::Brouillard),
                variante_optique(GenreBonus::Vie)
            ),
            (8, 16, 0)
        );
        let mut e = Effets::default();
        let p = V4([10., 20., 300., 0.]);
        assert!(e.amorcer_onde(p) && !e.amorcer_onde(p));
        assert!(!e.amorcer_onde(p));
    }
}
