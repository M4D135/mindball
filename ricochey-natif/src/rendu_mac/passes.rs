//! Ce qui se trace dans une image, sans Metal : constantes des nuanceurs,
//! ordre des objets et choix des maillages (`dessinerViragesOuJeu:`).
//! Une [`Passe`] reçoit les tracés dans l'ordre du client d'origine.
use super::{Jeu, Options, Vol};
use crate::menu_mac::verre;
use ferro_rendu::V4;
use ricochey::decors::vitrail::{self, Appui, Famille};
use ricochey::decors::{
    Plateforme, Pose, cockpit, navette, prisme, relief, relief_solide, transe,
};
use ricochey::effets::{Lumiere, Relief, relief_capsule, variante_optique, vision_sculptee};
use ricochey::nombres::{max_std, min_std};
use ricochey::optique::{
    self, Zone, ricochey_optique_actif, ricochey_optique_bille, ricochey_optique_passage,
    ricochey_optique_raquette, ricochey_optique_union,
};
use ricochey::paroi;
use ricochey::scene::{Dessin, Forme, PorteActive, Scene, Surface, sas};
use ricochey::simulation::PAS;
use ricochey::types::gabarit::EPAISSEUR_RAQUETTE;
use ricochey::types::{GenreBonus, V};
use std::f32::consts::PI;

/// Programme de la passe du tunnel ; le moteur prend sa version du miroir.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Programme {
    Rendu,
    /// Variante propre à une matière : paroi, sol ou porte.
    Matiere(usize),
    Transparent,
    /// Profondeur seule, sans couleur.
    Masque,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Profondeur {
    Ecrite,
    Egale,
    /// Comparée, jamais écrite.
    Verre,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Maillage {
    Forme(Forme),
    /// Rang dans les portes de la scène.
    Porte(usize),
    Relief,
    Peau,
    /// Version densifiée d'une forme d'obstacle.
    PeauDense(Forme),
    Ferrures,
    Prisme(Famille),
    Arche {
        rond: bool,
    },
    Cristaux,
    Navette(usize),
}
/// Tracés d'une passe du tunnel.
pub trait Passe {
    fn programme(&mut self, p: Programme);
    fn profondeur(&mut self, p: Profondeur);
    /// Cartes de matière de la section jouée (0) ou de la suivante.
    fn cartes(&mut self, secteur: i32);
    /// Prépare le maillage d'une porte, densifié si `dense` ; faux s'il est vide.
    fn porte(&mut self, rang: usize, porte: &PorteActive, dense: bool) -> bool;
    fn maillage(&mut self, m: Maillage);
    /// Trace le maillage courant ; le fragment garde la pose de l'objet entier.
    fn tracer(&mut self, sommet: &Pose, fragment: &Pose);
}

/// Dose et repères de la vision d'une capsule, lus par les nuanceurs.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Volume {
    /// Dose, âge, motif et relief, nombre de sas.
    pub dose: V4,
    /// Profondeur des sas, du plus proche de l'œil au plus lointain.
    pub sas: [f32; 16],
}
const _: () = assert!(size_of::<Volume>() == 80);

/// Tri par insertion : c'est celui de la bibliothèque du client pour ces
/// petites listes, et il garde l'ordre des éléments égaux. Il ne s'arrête sur
/// aucune valeur, NaN compris.
fn trier<T: Copy>(v: &mut [T], avant: impl Fn(&T, &T) -> bool) {
    for i in 1..v.len() {
        let t = v[i];
        let mut j = i;
        while j > 0 && avant(&t, &v[j - 1]) {
            v[j] = v[j - 1];
            j -= 1;
        }
        v[j] = t;
    }
}
fn matiere(pose: &Pose) -> i32 {
    pose.centre.0[3] as i32
}
/// Exposition de l'étalonnage et du verre.
pub fn exposition(vol: &Vol) -> f32 {
    if vol.arcade {
        -0.20
    } else if vol.secteur == 0 || vol.clair {
        0.34
    } else if vol.sombre {
        -0.05
    } else {
        0.10
    }
}

/// Décisions communes aux passes d'une image.
#[derive(Clone, Debug)]
pub struct Preparation<'a> {
    /// Portes et obstacles en fondu, du plus lointain au plus proche.
    pub fondus: Vec<&'a Dessin>,
    pub lumiere: Lumiere,
    pub reflets: bool,
    /// Hauteur du miroir du sol.
    pub sol: f32,
    prisme: Option<Appui<'a>>,
    dose_sas: f32,
    famille_sas: Famille,
    pub illusion: V4,
    pub volume: Volume,
    dose_capsule: f32,
    /// Vision sculptée : les formes denses et les portes densifiées.
    pub sculpter: bool,
    conte: bool,
    prisme_fractal: bool,
    /// Glyphes de la réalité bleue, âge de la vision, temps musical et tempo.
    pub matrice: V4,
}
impl<'a> Preparation<'a> {
    pub fn calculer(jeu: &Jeu<'a>, confort: bool, o: &Options) -> Self {
        let (scene, effets, collecte, vol) = (jeu.scene, jeu.effets, jeu.collecte, &jeu.vol);
        let mut fondus: Vec<&Dessin> = scene
            .objets
            .iter()
            .filter(|d| {
                let m = matiere(&d.pose);
                d.pose.teinte.0[3] < 1.
                    && (m == Surface::Porte as i32 || m == Surface::Obstacle as i32)
            })
            .collect();
        let fond = |d: &Dessin| {
            d.pose.centre.0[2]
                + if d.porte >= 0 {
                    0.5 * d.pose.angles.0[3]
                } else {
                    0.
                }
        };
        trier(&mut fondus, |x, y| fond(x) > fond(y));

        let dose_capsule = effets.dose_capsule(confort);
        let dose_collecte = collecte.dose(effets.capsule_son, dose_capsule, confort);
        let oeil = scene.vue.oeil.0[2];
        let mut prisme = None;
        let mut dose_sas = 0.;
        if o.prismes_sas && dose_collecte > 0.001 {
            let objets = || scene.objets.iter().map(|d| (&d.pose, d.porte));
            let trous = |i: usize| scene.portes.get(i).map(|p| &p.trous[..]);
            if vol.reacteur {
                prisme = vitrail::appui(objets(), trous, oeil, 0.);
            } else if vol.reacteur_suivant {
                prisme = vitrail::appui(objets(), trous, oeil, vol.portee);
            }
            if prisme.is_some() {
                dose_sas = dose_collecte;
            }
        }
        let famille_sas = if dose_sas > 0.001 {
            vitrail::vision(collecte.genre)
        } else {
            Famille::Aucune
        };
        // Le pas de la partie devient non signé, comme dans la comparaison d'origine.
        let tick = vol.tick as u64;
        let age_vision = if tick < collecte.tick_collecte {
            0.
        } else {
            ((tick - collecte.tick_collecte) as f64 * PAS) as f32
        };
        let illusion = if o.illusion_sol {
            sas::illusion_sol(collecte, effets, &scene.vue, confort, age_vision)
        } else {
            V4::default()
        };

        let genre = effets.capsule_son;
        let mut variante = relief_capsule(genre, o.reliefs_precoces) as i32;
        let sculpter = dose_capsule > 0.001 && vision_sculptee(genre);
        let conte = dose_capsule > 0.001 && variante == Relief::Conte as i32;
        let prisme_fractal = dose_capsule > 0.001 && variante == Relief::Cristaux as i32;
        if genre == GenreBonus::Ganja && !o.dub_visuel {
            variante = 0;
        }
        let mut volume = Volume::default();
        if dose_capsule > 0.001 {
            let mut repere: Vec<(f32, f32)> = scene
                .objets
                .iter()
                .filter(|d| d.porte >= 0)
                .map(|d| {
                    let z = d.pose.centre.0[2];
                    ((z - oeil).abs(), z)
                })
                .collect();
            #[expect(
                clippy::neg_cmp_op_on_partial_ord,
                reason = "Ordre des paires de l'original, NaN compris"
            )]
            trier(&mut repere, |a, b| a.0 < b.0 || (!(b.0 < a.0) && a.1 < b.1));
            let n = repere.len().min(volume.sas.len());
            for (sas, r) in volume.sas.iter_mut().zip(&repere) {
                *sas = r.1;
            }
            volume.dose = V4([
                dose_capsule,
                effets.duree_vision * (1. - effets.arcade),
                (effets.motif as i32 + variante) as f32,
                n as f32,
            ]);
            if !o.teinte_volume {
                // Même volume, lumière normale : pour les comparaisons.
                volume.dose.0[2] += 4.;
            }
        }
        // Vrai choix bleu seulement : une matière de paroi, pas un écran.
        let glyphes = o.glyphes
            && collecte.active
            && collecte.genre == GenreBonus::RealiteBleue
            && genre == GenreBonus::RealiteBleue
            && dose_capsule > 0.001;
        let [temps, _, tempo, _] = scene.reflet.rythme.0;
        Self {
            fondus,
            lumiere: effets.lumiere(confort),
            reflets: o.reflets && jeu.navette.is_none(),
            sol: scene.vue.monde.0[1] - 3.5,
            prisme,
            dose_sas,
            famille_sas,
            illusion,
            volume,
            dose_capsule,
            sculpter,
            conte,
            prisme_fractal,
            matrice: V4([
                if glyphes { dose_capsule } else { 0. },
                age_vision,
                temps,
                tempo,
            ]),
        }
    }
    /// Plan du sol pour les sommets puis pour les fragments : côté du miroir,
    /// hauteur, et taille de la cible quand le sol reçoit le reflet.
    pub fn plans(&self, jeu: &Jeu, miroir: bool, largeur: usize, hauteur: usize) -> [V4; 2] {
        let direct = self.reflets && !miroir;
        let plan = V4([
            if miroir { 1. } else { 0. },
            self.sol,
            if direct { largeur as f32 } else { 0. },
            if direct { hauteur as f32 } else { 0. },
        ]);
        match jeu.navette {
            Some(n) if !miroir => [V4([-1., self.sol, n.lacet, n.tangage]), plan],
            _ => [plan, plan],
        }
    }
}

fn emettre(passe: &mut impl Passe, m: Maillage, sommet: &Pose, fragment: &Pose) {
    passe.maillage(m);
    passe.tracer(sommet, fragment);
}
fn dessiner(p: &Preparation, scene: &Scene, o: &Options, d: &Dessin, passe: &mut impl Passe) {
    passe.cartes(d.secteur);
    let pose = &d.pose;
    let mut maillage = match usize::try_from(d.porte) {
        Ok(rang) => {
            let Some(porte) = scene.portes.get(rang) else {
                return;
            };
            let dense = p.sculpter
                || relief_solide::dalle(pose.centre.0[2], porte.epaisseur, scene.reflet.onde)
                || relief_solide::dalle(pose.centre.0[2], porte.epaisseur, scene.reflet.onde_bis);
            if !passe.porte(rang, porte, dense) {
                return;
            }
            Maillage::Porte(rang)
        }
        Err(_) => Maillage::Forme(d.forme),
    };
    let (c, t) = (pose.centre.0, pose.taille.0);
    let paroi = d.forme == Forme::Bloc && matiere(pose) <= Surface::Sol as i32;
    let centre_z = pose.centre.0[2] - scene.vue.oeil.0[2];
    let demi_z = 0.5 * t[2];
    let musical = scene.reflet.pulsation.0[0] > 0.001 && centre_z + demi_z > 105. && centre_z - demi_z < 4400.;
    let mut dessiner_peau = || -> bool {
        if !paroi || t[2] <= 180. {
            return false;
        }
        let m = scene.vue.monde.0;
        let colle = |i: usize| t[i] <= 5. && (c[i].abs() - m[i]).abs() < 8.;
        let face = if colle(0) {
            if c[0] < 0. { -1 } else { 1 }
        } else if colle(1) {
            if c[1] < 0. { -2 } else { 2 }
        } else {
            0
        };
        if face == 0 {
            return false;
        }
        let mut q = *pose;
        q.ouvertures[1][1].0[3] = face as f32;
        emettre(passe, Maillage::Peau, &q, pose);
        true
    };
    if p.volume.dose.0[0] > 0.001 && dessiner_peau() {
        return;
    }
    if matiere(pose) == Surface::Obstacle as i32
        && (p.sculpter
            || relief_solide::atteint(pose.centre, pose.taille, scene.reflet.onde)
            || relief_solide::atteint(pose.centre, pose.taille, scene.reflet.onde_bis))
    {
        maillage = Maillage::PeauDense(d.forme);
    }
    if o.relief && paroi {
        let mut face = 0;
        let mut zone = relief::Intervalle::default();
        for onde in [scene.reflet.onde, scene.reflet.onde_bis] {
            let f = relief::face(pose.centre, pose.taille, scene.vue.monde, onde);
            if f == 0 {
                continue;
            }
            let z = relief::zone(pose.centre, pose.taille, f, onde);
            if face != 0 {
                zone.debut = min_std(zone.debut, z.debut);
                zone.fin = max_std(zone.fin, z.fin);
            } else {
                zone = z;
                face = f;
            }
        }
        if face != 0 && zone.fin - zone.debut > 0.01 {
            let demi = t[2] * 0.5;
            for (a, b, courbe) in [
                (c[2] - demi, zone.debut, false),
                (zone.debut, zone.fin, true),
                (zone.fin, c[2] + demi, false),
            ] {
                if b - a <= 0.01 {
                    continue;
                }
                let mut q = *pose;
                q.centre.0[2] = (a + b) * 0.5;
                q.taille.0[2] = b - a;
                q.ouvertures[1][1].0[3] = if courbe || musical {
                    face as f32
                } else {
                    0.
                };
                let m = if courbe || musical {
                    Maillage::Relief
                } else {
                    maillage
                };
                emettre(passe, m, &q, pose);
            }
            return;
        }
    }
    if musical && dessiner_peau() {
        return;
    }
    emettre(passe, maillage, pose, pose);
}
fn dessiner_navette(jeu: &Jeu, k: usize, passe: &mut impl Passe) {
    let (Some(vue), Some(m)) = (jeu.navette, navette::MATERIAUX.get(k)) else {
        return;
    };
    let pose = Pose {
        centre: V4([0., 0., vue.position, 21.]),
        taille: V4([1., 1., 1., 0.]),
        teinte: V4(m.couleur),
        matiere: V4([m.rugosite, m.metal, m.emission, k as f32]),
        ..Pose::default()
    };
    emettre(passe, Maillage::Navette(k), &pose, &pose);
}

/// Passe du tunnel : le miroir du sol, puis la scène.
pub fn tunnel(
    p: &Preparation,
    jeu: &Jeu,
    confort: bool,
    o: &Options,
    variantes: bool,
    miroir: bool,
    passe: &mut impl Passe,
) {
    let scene = jeu.scene;
    let verriere = navette::Matiere::Verriere as usize;
    passe.programme(Programme::Rendu);
    passe.profondeur(Profondeur::Ecrite);
    let mut variante = -1;
    for d in &scene.objets {
        let m = matiere(&d.pose);
        if m == Surface::Verre as i32 || m == Surface::Fissure as i32 || d.pose.teinte.0[3] < 1. {
            continue;
        }
        if miroir && (m == Surface::Sol as i32 || m == Surface::Cadre as i32) {
            continue;
        }
        let demandee = if variantes && (Surface::Paroi as i32..=Surface::Porte as i32).contains(&m)
        {
            m
        } else {
            -1
        };
        if demandee != variante {
            passe.programme(match usize::try_from(demandee) {
                Ok(m) => Programme::Matiere(m),
                Err(_) => Programme::Rendu,
            });
            variante = demandee;
        }
        dessiner(p, scene, o, d, passe);
    }
    if variante >= 0 {
        passe.programme(Programme::Rendu);
    }
    if jeu.navette.is_some() && !miroir {
        for k in 0..verriere {
            dessiner_navette(jeu, k, passe);
        }
    }
    // Les ferrures restent devant l'œil : ni collision, ni reflet au sol.
    if !miroir && o.cockpit && jeu.navette.is_none() {
        let mut pose = cockpit::montage(&scene.vue, confort);
        pose.matiere.0[3] = if o.eclairage_cockpit { 1. } else { 0. };
        emettre(passe, Maillage::Ferrures, &pose, &pose);
    }
    // La face visible de chaque obstacle en fondu entre seule dans la
    // profondeur, puis exactement ces échantillons sont coloriés.
    for d in &p.fondus {
        passe.programme(Programme::Masque);
        passe.profondeur(Profondeur::Ecrite);
        dessiner(p, scene, o, d, passe);
        passe.programme(Programme::Transparent);
        passe.profondeur(Profondeur::Egale);
        dessiner(p, scene, o, d, passe);
    }
    if miroir {
        return;
    }
    passe.programme(Programme::Transparent);
    passe.profondeur(Profondeur::Verre);
    if p.famille_sas != Famille::Aucune
        && let Some(appui) = p.prisme
    {
        let pose = vitrail::montage(appui, p.famille_sas, p.dose_sas);
        emettre(passe, Maillage::Prisme(p.famille_sas), &pose, &pose);
    }
    for traits in [
        sas::oeil(scene, jeu.effets, confort, Plateforme::Mac),
        sas::ramure(scene, jeu.effets, confort),
    ] {
        if !traits.is_empty() {
            passe.maillage(Maillage::Forme(Forme::Bloc));
            for pose in &traits {
                passe.tracer(pose, pose);
            }
        }
    }
    if p.conte {
        for d in &scene.objets {
            let Some(porte) = usize::try_from(d.porte)
                .ok()
                .and_then(|i| scene.portes.get(i))
            else {
                continue;
            };
            let pose = transe::montage(&d.pose, &porte.trous, &scene.vue, p.dose_capsule);
            if pose.teinte.0[3] <= 0.001 {
                continue;
            }
            let rond = porte.trous.first().is_some_and(|h| h.forme == "round");
            emettre(passe, Maillage::Arche { rond }, &pose, &pose);
        }
    }
    if p.prisme_fractal {
        veines(p, scene, passe);
    }
    for d in &scene.objets {
        let m = matiere(&d.pose);
        if m == Surface::Verre as i32 || m == Surface::Fissure as i32 {
            dessiner(p, scene, o, d, passe);
        }
    }
    if jeu.navette.is_some() {
        dessiner_navette(jeu, verriere, passe);
    }
}
/// Veines de cristal le long des parois, ancrées au tunnel. Les colliers des
/// sas restent libres.
fn veines(p: &Preparation, scene: &Scene, passe: &mut impl Passe) {
    const DISTANCE: f32 = 720.;
    let oeil = scene.vue.oeil.0[2];
    let repere = ((oeil + 350.) / DISTANCE).floor() * DISTANCE;
    let sas = (p.volume.dose.0[3] as i32).clamp(0, p.volume.sas.len() as i32) as usize;
    for i in 0..prisme::LIMITE / 2 {
        let z = repere + (i + 1) as f32 * DISTANCE;
        if p.volume.sas[..sas].iter().any(|s| (z - s).abs() < 205.) {
            continue;
        }
        for cote in [-1f32, 1.] {
            let x = cote * scene.vue.monde.0[0];
            let paroi = scene.objets.iter().any(|d| {
                let (c, t) = (d.pose.centre.0, d.pose.taille.0);
                matiere(&d.pose) == Surface::Paroi as i32
                    && t[0] <= 5.
                    && (c[0] - x).abs() < 8.
                    && (c[2] - z).abs() < t[2] * 0.5
            });
            if !paroi {
                continue;
            }
            let h = 0.24 + 0.19 * (z * 0.008 + cote).sin();
            let pose = prisme::montage(z, cote, h, &scene.vue, p.dose_capsule);
            if pose.teinte.0[3] <= 0.001 {
                continue;
            }
            emettre(passe, Maillage::Cristaux, &pose, &pose);
        }
    }
}

fn zone(v: V4) -> Zone {
    let [x, y, z, w] = v.0;
    Zone { x, y, z, w }
}
fn vecteur(z: Zone) -> V4 {
    V4([z.x, z.y, z.z, z.w])
}
fn camera(scene: &Scene) -> optique::Camera {
    let c = &scene.vue;
    optique::Camera {
        oeil: zone(c.oeil),
        largeur: c.projection.0[0],
        hauteur: c.projection.0[1],
        focale: c.projection.0[2],
        monde: c.monde.0[1],
    }
}
/// Nombre de billes que l'optique protège au plus.
pub const BILLES: usize = 6;
/// Couloirs de lisibilité des billes visibles (`OptiqueBilles.hpp`).
fn billes(scene: &Scene, limite: usize) -> ([V4; BILLES], usize) {
    let mut zones = [V4::default(); BILLES];
    let mut nombre = 0;
    let vue = camera(scene);
    for d in &scene.objets {
        if nombre == limite.min(BILLES) {
            break;
        }
        if matiere(&d.pose) != Surface::Chrome as i32 {
            continue;
        }
        let r = ricochey_optique_bille(vue, zone(d.pose.centre), zone(d.pose.taille));
        if r.z != 0. {
            zones[nombre] = vecteur(r);
            nombre += 1;
        }
    }
    (zones, nombre)
}
/// Ouvertures des sas à protéger de la réfraction (`OptiquePassage.hpp`) : au
/// plus quatre rectangles, le dernier grandit pour englober les suivants.
fn passages(scene: &Scene) -> [V4; 4] {
    let mut sortie = [V4::default(); 4];
    let mut n = 0;
    let vue = camera(scene);
    for d in &scene.objets {
        let Some(porte) = usize::try_from(d.porte)
            .ok()
            .and_then(|i| scene.portes.get(i))
        else {
            continue;
        };
        for h in &porte.trous {
            let ouverture = Zone {
                x: h.x,
                y: h.y,
                z: h.largeur,
                w: h.hauteur,
            };
            let p = ricochey_optique_passage(
                vue,
                ouverture,
                h.rotation,
                d.pose.centre.0[2],
                porte.epaisseur,
            );
            if p.z < 0. {
                continue;
            }
            let r = ricochey_optique_union(zone(sortie[3]), p, n >= sortie.len());
            if r.z < 0. {
                continue;
            }
            if n < sortie.len() {
                sortie[n] = vecteur(r);
                n += 1;
            } else {
                sortie[3] = vecteur(r);
            }
        }
    }
    sortie
}
/// Constantes de l'étalonnage : exposition, onde et vision, puis les zones que
/// l'optique laisse nettes (billes, raquettes, sas).
pub fn reglage(jeu: &Jeu, confort: bool, o: &Options) -> [V4; 15] {
    let (scene, effets, vol) = (jeu.scene, jeu.effets, &jeu.vol);
    let mut onde = scene.reflet.arcade.0;
    let ecran = if jeu.navette.is_some() || !o.ecran {
        0.
    } else {
        1.
    };
    // Le monde continue de se déformer ; la perception ne distord que le
    // décor déjà rendu autour.
    if effets.capsule_active() {
        onde[0] = 0.;
    }
    let [temps, _, tempo, _] = scene.reflet.rythme.0;
    let ox = onde[0]
        * ecran
        * (1. - 0.12 * tempo + 0.12 * tempo * (0.5 + 0.5 * (2. * PI * temps).cos()));
    let oy = onde[1] * ecran;
    let dose = if o.refraction {
        effets.dose_capsule(confort) * ecran
    } else {
        0.
    };
    let (zones, nombre) = if 0.89 * ox + 0.61 * oy + dose > 0.001 {
        billes(scene, if o.masques_multiples { BILLES } else { 1 })
    } else {
        ([V4::default(); BILLES], 0)
    };
    let mut cadres = [V4::default(); 2];
    let mut sas = [V4::default(); 4];
    if dose > 0.001 {
        let c = &scene.vue;
        let a = vol.demi_raquette;
        let d = vol.trajet as f32 + EPAISSEUR_RAQUETTE - c.oeil.0[2];
        if d > 2. {
            let projeter = |p: V| {
                let x = p.x as f32 * max_std(40., c.monde.0[0] - a);
                let y = -(p.y as f32) * max_std(40., c.monde.0[1] - a);
                let z = vol.trajet as f32 + EPAISSEUR_RAQUETTE;
                let vue = camera(scene);
                if ricochey_optique_actif(vue, z + EPAISSEUR_RAQUETTE * 0.5) {
                    let q = Zone { x, y, z: a, w: a };
                    return vecteur(ricochey_optique_raquette(
                        vue,
                        q,
                        z,
                        EPAISSEUR_RAQUETTE * 0.5,
                    ));
                }
                paroi::cadre(c.oeil, c.monde, c.projection, d, a, [p.x, p.y])
            };
            cadres[0] = projeter(vol.raquette);
            if let Some(jumelle) = vol.jumelle {
                cadres[1] = projeter(jumelle);
            }
        }
        sas = passages(scene);
    }
    let forte = if dose > 0.001 {
        variante_optique(effets.capsule_son) as f32
    } else {
        0.
    };
    let mut r = [V4::default(); 15];
    r[0] = V4([
        exposition(vol),
        if confort { 0.04 } else { 0.06 },
        nombre as f32,
        dose,
    ]);
    r[1] = V4([ox, oy, vol.temps, onde[3] + forte]);
    r[2] = scene.reflet.optique;
    r[3..9].copy_from_slice(&zones);
    r[9..11].copy_from_slice(&cadres);
    r[11..].copy_from_slice(&sas);
    r
}
/// Cadre normalisé du dialogue de verre, puis sa taille et son rayon en
/// pixels de la cible et l'exposition de la scène.
pub fn panneau(
    largeur: f64,
    hauteur: f64,
    cible: (usize, usize),
    exposition: f32,
) -> ([f32; 4], [f32; 4]) {
    let portrait = hauteur > largeur;
    let p = verre::dialogue(portrait);
    let (w, h) = if portrait { (440., 956.) } else { (956., 440.) };
    let (sx, sy) = (cible.0 as f32 / w, cible.1 as f32 / h);
    (
        [p.x / w, p.y / h, p.w / w, p.h / h],
        [p.w * sx, p.h * sy, p.rayon * min_std(sx, sy), exposition],
    )
}
/// Taille du tableau de bord, en points entiers.
pub fn taille_tableau(largeur: f64, hauteur: f64) -> (i32, i32) {
    let entier = |x: f64| max_std(1., x.round()) as i32;
    (entier(largeur), entier(hauteur))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::rendu_mac::Navette;
    use ricochey::decors::vitrail::Collecte;
    use ricochey::effets::Effets;

    #[derive(Default)]
    struct Journal(Vec<String>);
    impl Passe for Journal {
        fn programme(&mut self, p: Programme) {
            self.0.push(format!("{p:?}"));
        }
        fn profondeur(&mut self, p: Profondeur) {
            self.0.push(format!("{p:?}"));
        }
        fn cartes(&mut self, secteur: i32) {
            self.0.push(format!("cartes {secteur}"));
        }
        fn porte(&mut self, rang: usize, porte: &PorteActive, dense: bool) -> bool {
            self.0.push(format!("porte {rang} dense={dense}"));
            !porte.trous.is_empty()
        }
        fn maillage(&mut self, m: Maillage) {
            self.0.push(format!("{m:?}"));
        }
        fn tracer(&mut self, sommet: &Pose, _: &Pose) {
            self.0.push(format!("tracé z={}", sommet.centre.0[2]));
        }
    }
    fn objet(
        surface: Surface,
        forme: Forme,
        centre: [f32; 3],
        taille: [f32; 3],
        alpha: f32,
    ) -> Dessin {
        Dessin {
            pose: Pose {
                centre: V4([centre[0], centre[1], centre[2], surface as i32 as f32]),
                taille: V4([taille[0], taille[1], taille[2], 0.]),
                teinte: V4([1., 1., 1., alpha]),
                ..Pose::default()
            },
            forme,
            secteur: 0,
            porte: -1,
        }
    }
    fn scene() -> Scene {
        let mut s = Scene::default();
        s.vue.monde = V4([400., 260., 0., 0.]);
        s.vue.projection = V4([640., 414., 500., 0.]);
        s.objets = vec![
            objet(
                Surface::Paroi,
                Forme::Bloc,
                [-400., 0., 900.],
                [4., 520., 1800.],
                1.,
            ),
            objet(
                Surface::Sol,
                Forme::Bloc,
                [0., 260., 900.],
                [800., 4., 1800.],
                1.,
            ),
            objet(
                Surface::Chrome,
                Forme::Bille,
                [0., 0., 600.],
                [80., 80., 80.],
                1.,
            ),
            objet(
                Surface::Obstacle,
                Forme::Brique,
                [0., 0., 700.],
                [90., 60., 40.],
                0.5,
            ),
            objet(
                Surface::Obstacle,
                Forme::Brique,
                [0., 0., 1200.],
                [90., 60., 40.],
                0.5,
            ),
            objet(
                Surface::Verre,
                Forme::Bloc,
                [0., 0., 300.],
                [200., 200., 1.],
                0.07,
            ),
        ];
        s
    }
    fn tracer(
        s: &Scene,
        e: &Effets,
        o: &Options,
        navette: Option<Navette>,
        miroir: bool,
    ) -> Vec<String> {
        let collecte = Collecte::default();
        let jeu = Jeu {
            scene: s,
            effets: e,
            collecte: &collecte,
            vol: Vol::default(),
            navette,
        };
        let p = Preparation::calculer(&jeu, false, o);
        let mut j = Journal::default();
        tunnel(&p, &jeu, false, o, true, miroir, &mut j);
        j.0
    }

    #[test]
    fn tri_stable_et_sans_arret() {
        let mut v = [(2., 'a'), (1., 'b'), (2., 'c'), (f32::NAN, 'd'), (3., 'e')];
        trier(&mut v, |x, y| x.0 > y.0);
        assert_eq!(v.map(|x| x.1), ['a', 'c', 'b', 'd', 'e']);
    }
    #[test]
    fn ordre_du_tunnel() {
        let s = scene();
        let e = Effets::default();
        let j = tracer(&s, &e, &Options::default(), None, false);
        // Paroi et sol par leur variante, la bille par le programme commun.
        assert_eq!(j[..4], ["Rendu", "Ecrite", "Matiere(0)", "cartes 0"]);
        let rang = |texte: &str| j.iter().position(|l| l == texte).unwrap();
        assert!(rang("Matiere(1)") < rang("Forme(Bille)"));
        assert!(rang("Forme(Bille)") < rang("Ferrures"));
        // Fondus du plus lointain au plus proche, masque puis couleur.
        let fondus: Vec<_> = j.iter().filter(|l| l.starts_with("tracé z=")).collect();
        let lointain = fondus.iter().position(|l| *l == "tracé z=1200").unwrap();
        let proche = fondus.iter().position(|l| *l == "tracé z=700").unwrap();
        assert!(lointain < proche);
        assert_eq!(j.iter().filter(|l| *l == "Masque").count(), 2);
        assert_eq!(j.iter().filter(|l| *l == "Egale").count(), 2);
        // Le verre vient en dernier, sans écrire la profondeur.
        assert!(rang("Verre") < rang("tracé z=300"));
        assert_eq!(j.last().unwrap(), "tracé z=300");
    }
    #[test]
    fn miroir_sans_sol_ni_cockpit() {
        let s = scene();
        let e = Effets::default();
        let j = tracer(&s, &e, &Options::default(), None, true);
        assert!(
            !j.iter()
                .any(|l| l == "Matiere(1)" || l == "Ferrures" || l == "Verre")
        );
        assert!(j.iter().any(|l| l == "Matiere(0)"));
        assert_eq!(j.last().unwrap(), "tracé z=700");
    }
    #[test]
    fn navette_a_la_place_du_cockpit() {
        let s = scene();
        let e = Effets::default();
        let vue = Navette {
            lacet: 0.3,
            tangage: -0.1,
            position: 420.,
        };
        let j = tracer(&s, &e, &Options::default(), Some(vue), false);
        assert!(!j.iter().any(|l| l == "Ferrures"));
        assert_eq!(j.iter().filter(|l| l.starts_with("Navette(")).count(), 7);
        assert_eq!(j[j.len() - 2], "Navette(6)");
        let collecte = Collecte::default();
        let jeu = Jeu {
            scene: &s,
            effets: &e,
            collecte: &collecte,
            vol: Vol::default(),
            navette: Some(vue),
        };
        let p = Preparation::calculer(&jeu, false, &Options::default());
        assert!(!p.reflets);
        assert_eq!(
            p.plans(&jeu, false, 1280, 828),
            [V4([-1., 256.5, 0.3, -0.1]), V4([0., 256.5, 0., 0.])]
        );
    }
    #[test]
    fn paroi_decoupee_par_une_onde() {
        let mut s = scene();
        s.reflet.onde = V4([-398., 0., 900., 0.05]);
        let e = Effets::default();
        let j = tracer(&s, &e, &Options::default(), None, false);
        let relief = j.iter().position(|l| l == "Relief").unwrap();
        assert_eq!(j[relief - 2], "Forme(Bloc)");
        assert_eq!(j[relief + 2], "Forme(Bloc)");
        let sans = Options {
            relief: false,
            ..Options::default()
        };
        assert!(
            !tracer(&s, &e, &sans, None, false)
                .iter()
                .any(|l| l == "Relief")
        );
    }
    #[test]
    fn exposition_et_panneau() {
        let mut v = Vol {
            secteur: 3,
            ..Vol::default()
        };
        assert_eq!(exposition(&v), 0.10);
        v.sombre = true;
        assert_eq!(exposition(&v), -0.05);
        v.clair = true;
        assert_eq!(exposition(&v), 0.34);
        v.arcade = true;
        assert_eq!(exposition(&v), -0.20);
        let (cadre, mesures) = panneau(956., 440., (1912, 880), 0.1);
        assert_eq!(cadre, [191. / 956., 87. / 440., 574. / 956., 266. / 440.]);
        assert_eq!(mesures, [1148., 532., 58., 0.1]);
        assert_eq!(taille_tableau(640.4, 0.2), (640, 1));
        assert_eq!(taille_tableau(f64::NAN, -3.), (1, 1));
    }
    #[test]
    fn reglage_au_repos() {
        let s = scene();
        let e = Effets::default();
        let collecte = Collecte::default();
        let jeu = Jeu {
            scene: &s,
            effets: &e,
            collecte: &collecte,
            vol: Vol {
                temps: 2.5,
                ..Vol::default()
            },
            navette: None,
        };
        let r = reglage(&jeu, true, &Options::default());
        assert_eq!(r[0], V4([0.34, 0.04, 0., 0.]));
        assert_eq!(r[1], V4([0., 0., 2.5, 0.]));
        assert!(r[2..].iter().all(|v| *v == V4::default()));
    }
}
