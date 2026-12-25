//! Fabrication de la scène d'une image : objets à dessiner, portes actives,
//! caméra, reflets et ombres de contact (`Scene.hpp` des deux clients).
//! Preuve : `controles/comparer-scene.sh`.
//!
//! Les maillages sont normalisés dans [-0,5 ; 0,5]. L'origine de z est le
//! début de la section jouée, Y va vers le bas. L'ordre des objets fait partie
//! du résultat : il décide des mélanges transparents.
//!
//! Les deux clients suivent le même code. Le Mac y ajoute ses décors de
//! galerie, l'habillage de trois cloisons et l'oculus du Vortex (`mac.rs`) ; il
//! numérote aussi autrement les formes ([`Forme::rang`]). Le client Windows de
//! C1 n'a pas d'outils d'atelier : la serre n'y est jamais montrée.
use crate::decors::bonus::{self, Silhouette};
use crate::effets::{self, Effets};
use crate::nombres::{borner, lerp_std, max_std, min_std, sinus_cosinus};
use crate::partie::{Partie, PointVue, VueSasMobile};
use crate::types::gabarit::{EPAISSEUR_RAQUETTE, OPACITE_VERRE, RAYON_BILLE, TRAIT_RAQUETTE};
use crate::types::{Couleur, GenreBonus, Section, Theme, Trou, V, est};
use crate::{matieres, portes};
use ferro_rendu::V4;
use std::f32::consts::PI;

pub mod format;
mod mac;
pub mod sas;
mod section;

pub use crate::decors::{Camera, Plateforme, Pose};

/// Maillage d'un objet.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Forme {
    Bille,
    Bloc,
    Cylindre,
    Cone,
    Pyramide,
    Brique,
    Aimant,
    Embouts,
    Rebond,
    Vie,
    Bouclier,
    Double,
    BonusGenerique,
    Capsule,
    Comprime,
    ArbreSerre,
    FougereSerre,
    MeduseAbyssale,
    BobineAtelier,
    MasselotteAtelier,
    BobineAtelierLoin,
    ArcadeVitrine,
    LootPastille,
    LootFiole,
    LootCristal,
}
impl Forme {
    /// Rang du maillage dans le client d'origine. Windows n'a pas les cinq
    /// formes des galeries, et ses objets à ramasser viennent donc plus tôt.
    pub fn rang(self, plateforme: Plateforme) -> i32 {
        let rang = self as i32;
        match plateforme {
            Plateforme::Mac => rang,
            Plateforme::Windows if rang < Self::MeduseAbyssale as i32 => rang,
            Plateforme::Windows if rang < Self::LootPastille as i32 => -1,
            Plateforme::Windows => rang - 5,
        }
    }
    /// Nombre de maillages du client.
    pub fn nombre(plateforme: Plateforme) -> i32 {
        Self::LootCristal.rang(plateforme) + 1
    }
}
/// Matière d'un objet, portée par `centre.w` jusqu'aux nuanceurs.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Surface {
    Paroi,
    Sol,
    Porte,
    Obstacle,
    Chrome,
    Cadre,
    Verre,
    Bonus,
    Fer,
    Ligne,
    Etincelle,
    Fissure,
    Ruban,
    Tube,
    Vegetal,
    FerrureReserve,
    VitrailReserve,
    Meduse,
    EauProfond,
    MachineAtelier,
    Fantome,
    NavetteReserve,
    CielSpatial,
}

/// Couleurs et matières des deux sections, raquette, atmosphère et vision,
/// tels que les lisent les nuanceurs (272 octets).
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Reflet {
    pub tint: [V4; 2],
    pub mat: [V4; 2],
    pub neon: [V4; 2],
    pub sections: V4,
    pub raquette: V4,
    pub glow: V4,
    pub atmosphere: V4,
    pub arcade: V4,
    pub chroma: V4,
    pub optique: V4,
    pub onde: V4,
    pub onde_bis: V4,
    pub rythme: V4,
    pub pulsation: V4,
}
const _: () = assert!(size_of::<Reflet>() == 272);

pub const CONTACTS: usize = 12;
/// Ombres posées sur le sol par les objets proches (432 octets).
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct ContactsSol {
    /// xy : centre en x et en profondeur ; z : rayon en x ; w : en profondeur.
    pub empreintes: [V4; CONTACTS],
    /// x : intensité.
    pub parametres: [V4; CONTACTS],
    pub compteur: V4,
    /// Profondeurs et opacités des portes qui touchent la coque.
    pub appuis: V4,
    pub poids_appuis: V4,
}
const _: () = assert!(size_of::<ContactsSol>() == 432);

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Dessin {
    pub pose: Pose,
    pub forme: Forme,
    /// 0 pour la section jouée, 1 pour la suivante.
    pub secteur: i32,
    /// Rang dans [`Scene::portes`], -1 pour tout autre objet.
    pub porte: i32,
}
/// Porte de l'image, avec ses ouvertures à l'instant du pas.
#[derive(Clone, Debug, PartialEq)]
pub struct PorteActive {
    /// Mille fois le secteur, plus le rang de la porte dans sa section.
    pub cle: i32,
    pub largeur: f32,
    pub hauteur: f32,
    pub epaisseur: f32,
    pub trous: Vec<Trou>,
}

/// Réglages d'une image. Ceux d'après `spectacle` n'existent que dans le
/// client Mac, où ils servent aux captures de contrôle.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Options {
    /// Couleurs accessibles.
    pub palette: bool,
    pub confort: bool,
    /// Les obstacles s'effacent devant la raquette.
    pub fondu: bool,
    pub profondeur: bool,
    /// Signal de mouvement des ouvertures.
    pub repere: bool,
    pub spectacle: bool,
    /// Garde l'enveloppe de jeu entière dans une fenêtre en hauteur.
    pub ajuster_portrait: bool,
    pub condensation: bool,
    /// Serre et galeries vitrées : faux en jeu.
    pub galeries: bool,
    pub lod_atelier: bool,
    /// Balayage de vitesse et baie à densité réduite.
    pub qualite_basse: bool,
    /// Baie spatiale activée, comme le thème.
    pub activer_baie: bool,
    /// Anciens objets à ramasser, et leur taille de la version 43.
    pub temoin_loot: bool,
    pub loot_v43: bool,
}
impl Default for Options {
    /// Ce que dessine le jeu, hors Confort.
    fn default() -> Self {
        Self {
            palette: false,
            confort: false,
            fondu: true,
            profondeur: true,
            repere: true,
            spectacle: true,
            ajuster_portrait: false,
            condensation: true,
            galeries: false,
            lod_atelier: true,
            qualite_basse: false,
            activer_baie: true,
            temoin_loot: false,
            loot_v43: false,
        }
    }
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct Scene {
    pub vue: Camera,
    /// Voyage : l'œil reste sur l'axe du couloir.
    pub vue_axiale: bool,
    pub reflet: Reflet,
    pub contacts_sol: ContactsSol,
    /// Matière des murs des deux sections, vide sans section visible.
    pub textures: [&'static str; 2],
    pub objets: Vec<Dessin>,
    pub portes: Vec<PorteActive>,
}

const fn v4(x: f32, y: f32, z: f32, w: f32) -> V4 {
    V4([x, y, z, w])
}
/// Conversion d'un réel vers un octet telle que la fait le processeur du Mac :
/// vers un entier non signé, dont il reste l'octet bas. Hors de [0 ; 255],
/// que le jeu n'atteint pas, la conversion d'origine est indéfinie.
fn octet(x: f32) -> u8 {
    x.round() as u32 as u8
}
/// Couleur d'un thème, à une valeur et une saturation minimale données.
pub fn teinte(t: &Theme, valeur: f32, saturation: f32, decalage: f32) -> V4 {
    let h = t.teinte + decalage;
    let c = Couleur::hsv8(
        octet((h - h.floor()) * 255.),
        octet(max_std(saturation, t.saturation) * 255.),
        octet(valeur * 255.),
    );
    v4(c.r, c.v, c.b, 1.)
}
/// Couleur des rails et des néons d'une section.
pub fn palette_neon(t: &Theme, accessible: bool) -> V4 {
    if accessible {
        v4(0.04, 0.78, 1., 1.)
    } else {
        teinte(t, 1., 0.82, 0.)
    }
}
/// Opacité d'un obstacle devant la raquette. Celle-ci amorce le fondu ; seul
/// l'œil, encore en retrait, peut le terminer après la sortie.
pub fn opacite_obstacle(raquette: f32, oeil: f32, entree: f32, sortie: f32) -> f32 {
    const RAYON: f32 = 150.;
    const PROCHE: f32 = 20.;
    const MINIMUM: f32 = 0.48;
    let distance = max_std(max_std(entree - raquette, oeil - sortie), 0.);
    let u = borner((distance - PROCHE) / (RAYON - PROCHE), 0., 1.);
    MINIMUM + (1. - MINIMUM) * u * u * (3. - 2. * u)
}
/// Ouverture à l'instant `temps` (`EffectiveOpening`).
fn ouverture(h: &Trou, temps: f32, monde: V) -> Trou {
    h.avec(portes::ouvrir(h.into(), temps, monde))
}
/// Mouvement d'une ouverture : direction, vitesse et variation de taille,
/// dérivées du contour même que suit la simulation.
pub fn tempo(source: &Trou, actuel: &Trou, temps: f32, monde: V) -> V4 {
    if source.mode.is_empty() || est(&source.mode, "fixed") || est(&source.mode, "hole") {
        return V4::default();
    }
    let suite = ouverture(source, temps + 1. / 30., monde);
    let (dx, dy) = (suite.x - actuel.x, suite.y - actuel.y);
    let taille = 0.5 * ((suite.largeur - actuel.largeur) + (suite.hauteur - actuel.hauteur));
    let t = dx.hypot(dy);
    let mouvement = borner(t / 6., 0., 1.);
    let variation = borner(taille / 9., -1., 1.);
    let unitaire = |d: f32| if t > 0.0001 { d / t } else { 0. };
    v4(unitaire(dx), unitaire(dy), mouvement, variation)
}
/// Contour d'une ouverture pour les nuanceurs : cadre, puis rotation, forme et
/// rayon des coins.
pub fn passage(h: &Trou) -> [V4; 2] {
    let (sinus, cosinus) = sinus_cosinus(h.rotation * PI / 180.);
    let forme = match &*h.forme {
        "round" => 1.,
        "triangle" => 2.,
        "losange" | "diamond" => 3.,
        _ => 0.,
    };
    [
        v4(h.x, h.y, h.largeur * 0.5, h.hauteur * 0.5),
        v4(cosinus, sinus, forme, portes::rayon_coin(h.into())),
    ]
}

/// Empreinte au sol d'un objet, atténuée avec la hauteur au-dessus du sol.
fn ajouter_contact(sol: &mut ContactsSol, p: &Pose, h: f32, prioritaire: bool) {
    let index = sol.compteur.0[0] as usize;
    if index >= CONTACTS {
        return;
    }
    let hauteur = max_std(0., h - 3.5 - (p.centre.0[1] + p.taille.0[1] * 0.5));
    let relache = 1. - borner((hauteur - 60.) / 220., 0., 1.);
    let poids = p.teinte.0[3]
        * (if prioritaire { 0.52 } else { 0.44 })
        * (-hauteur / 165.).exp()
        * (relache * relache * (3. - 2. * relache));
    if poids <= 0.008 {
        return;
    }
    let rayon = max_std(p.taille.0[0] * 0.56, 22.) + hauteur * 0.16;
    let prof = max_std(p.taille.0[2] * 0.56, 22.) + hauteur * 0.18;
    sol.empreintes[index] = v4(p.centre.0[0], p.centre.0[2], rayon, prof);
    sol.parametres[index] = v4(poids, 0., 0., 0.);
    sol.compteur.0[0] = (index + 1) as f32;
}

/// Ce que la partie montre à l'image : la lecture seule suffit.
struct Regard<'a> {
    jeu: &'a Partie,
    o: &'a Options,
    mac: bool,
}

impl Scene {
    /// Opacité d'une porte dépassée, pendant le Voyage : une fois la raquette
    /// au-delà du dos, le fondu finit avant que l'œil atteigne la face avant,
    /// et avant le raccord.
    pub fn opacite_sortie(&self, face: f32, dos: f32, fin_section: f32) -> f32 {
        let z = self.vue.monde.0[2];
        let recul = z - self.vue.oeil.0[2];
        let limite = min_std(fin_section, face + recul - 24.);
        let u = borner((z - dos) / borner(limite - dos, 1., 120.), 0., 1.);
        1. - u * u * (3. - 2. * u)
    }
    fn ajouter(
        &mut self,
        forme: Forme,
        surface: Surface,
        [x, y, z]: [f32; 3],
        [l, h, p]: [f32; 3],
        teinte: V4,
        secteur: usize,
    ) -> &mut Dessin {
        self.objets.push(Dessin {
            pose: Pose {
                centre: v4(x, y, z, surface as i32 as f32),
                taille: v4(l, h, p, 0.),
                teinte,
                ..Pose::default()
            },
            forme,
            secteur: secteur as i32,
            porte: -1,
        });
        let dernier = self.objets.len() - 1;
        &mut self.objets[dernier]
    }
    fn poser(
        &mut self,
        forme: Forme,
        surface: Surface,
        centre: [f32; 3],
        taille: [f32; 3],
        teinte: V4,
        secteur: usize,
    ) -> &mut Pose {
        &mut self
            .ajouter(forme, surface, centre, taille, teinte, secteur)
            .pose
    }

    /// Refait la scène pour l'état présent de la partie.
    ///
    /// `suivi` garde d'une image à l'autre la vue qui accompagne un sas
    /// mobile ; sans lui (démo, pause, titre), la vue est celle du repos.
    pub fn construire(
        &mut self,
        jeu: &Partie,
        largeur: f32,
        hauteur: f32,
        o: &Options,
        effets: Option<&Effets>,
        suivi: Option<&mut VueSasMobile>,
    ) {
        self.objets.clear();
        self.objets.reserve(70);
        self.portes.clear();
        self.reflet = Reflet::default();
        self.textures = [""; 2];
        self.contacts_sol = ContactsSol::default();
        let (e, s) = (jeu.etat(), jeu.section());
        let regard = Regard {
            jeu,
            o,
            mac: jeu.plateforme() == Plateforme::Mac,
        };
        let confort = o.confort;
        // L'axe d'Infini reste libre, y compris dans la présentation.
        self.vue_axiale =
            jeu.mode() == crate::modes::Mode::INFINI || (suivi.is_some() && jeu.voyage_long());
        // Un arrêt contre la coque coupe la poussée d'un coup : la focale de
        // repos évite que cette coupure recule l'œil.
        let focale = jeu.focale(confort || self.vue_axiale);
        let oeil = if self.vue_axiale {
            if let Some(suivi) = suivi {
                *suivi = VueSasMobile::default();
            }
            PointVue {
                x: 0.,
                y: 0.,
                z: e.travel - f64::from(focale),
            }
        } else {
            match suivi {
                Some(suivi) => jeu.vue_jeu_securisee(suivi, confort),
                None => jeu.vue_securisee(confort),
            }
        };
        let (w, h) = (jeu.monde().x as f32, jeu.monde().y as f32);
        let mut energie = 1.;
        if !confort {
            let lumiere = &*s.theme.lumiere;
            if matches!(lumiere, "pulse" | "disco" | "strobe") {
                let cadence = if lumiere == "pulse" { 3. } else { 7. };
                energie += 0.14 * (jeu.temps() * cadence).sin();
            }
        }
        let focale_vue = if o.ajuster_portrait {
            let aspect = if hauteur > 0. {
                f64::from(largeur) / f64::from(hauteur)
            } else {
                1.
            };
            let raquette = e.travel + f64::from(EPAISSEUR_RAQUETTE) - oeil.z;
            let demi = [f64::from(w), f64::from(h)];
            format::focale_affichee(focale, aspect, demi, [oeil.x, oeil.y], raquette)
        } else {
            focale
        };
        let drapeau = |b: bool| if b { 1. } else { 0. };
        self.vue = Camera {
            projection: v4(largeur, hauteur, focale_vue, jeu.temps()),
            monde: v4(w, h, e.travel as f32, jeu.boost()),
            ambiance: v4(
                drapeau(e.fog_time > 0.),
                energie,
                drapeau(o.palette),
                drapeau(confort),
            ),
            neon: palette_neon(&s.theme, o.palette),
            oeil: v4(oeil.x as f32, oeil.y as f32, oeil.z as f32, 0.),
        };
        let clair = (!jeu.arcade() && e.stage == 0) || s.theme.lumiere == "bright";
        self.reflet.atmosphere = v4(
            if clair { 0.00016 } else { 0.00022 },
            borner(e.fog_time / 1.5, 0., 1.),
            if clair { 0.64 } else { 0.55 },
            if o.profondeur {
                if o.qualite_basse { 2. } else { 1. }
            } else {
                0.
            },
        );
        self.reflet.sections = v4(s.longueur, 0., 0., 0.);
        self.vue.oeil.0[3] = jeu.debut_virage() as f32;
        self.section(&regard, s, e.stage, 0, 0.);
        if let Some(apres) = jeu.suivante() {
            self.section(&regard, apres, jeu.indice_suivant(), 1, s.longueur);
        }
        self.reflet.sections.0[1] = drapeau(self.reflet.neon[1].0[3] > 0.);
        if jeu.arcade() && e.stage == 0 {
            self.timonerie(jeu.sortie_arcade());
        }
        let trajet = e.travel as f32;
        let secteur = |profondeur: f32| {
            usize::from(jeu.suivante().is_some() && trajet + profondeur >= s.longueur)
        };
        let diametre = 2. * RAYON_BILLE;
        let mut bille = |b: [f64; 2], profondeur: f32| {
            let centre = [
                b[0] as f32 * (w - RAYON_BILLE),
                -(b[1] as f32) * (h - RAYON_BILLE),
                trajet + profondeur,
            ];
            let blanc = v4(1., 1., 1., 1.);
            self.poser(
                Forme::Bille,
                Surface::Chrome,
                centre,
                [diametre; 3],
                blanc,
                secteur(profondeur),
            );
        };
        // Une position d'attente n'est pas une bille en vol.
        if !e.service_differe {
            bille(e.ball, e.ball_depth);
        }
        for b in e.extras.actives() {
            bille(b.p, b.z);
        }
        if e.twin_active {
            self.raquette(jeu, e.twin_paddle, v4(0.12, 1., 0.45, 1.), false, confort);
        }
        // Raquette réelle : verre froid et liseré constant, distinct des
        // couleurs des bonus.
        let mut cadre = if o.palette {
            v4(0.81, 0.46, 0.19, 1.)
        } else {
            v4(0.14, 0.57, 0.72, 1.)
        };
        if let Some(effets) = effets.filter(|_| !confort) {
            let verre = effets.teinte_palette(cadre);
            for (i, plafond) in [0.82, 0.83, 0.91].into_iter().enumerate() {
                cadre.0[i] = min_std(plafond, lerp_std(cadre.0[i], verre.0[i], 0.15));
            }
        }
        self.raquette(jeu, e.paddle, cadre, true, confort);
        if o.spectacle {
            let boost = jeu.boost();
            let a = effets.map_or_else(
                || v4(0., if confort { 0. } else { boost * boost }, 0., 0.),
                |f| f.intensite_arcade(boost, confort),
            );
            self.reflet.arcade = a;
            if let Some(f) = effets.filter(|_| a.0[0] > 0.) {
                self.reflet.optique = f.signature_vision;
            }
            self.reflet.chroma = if o.palette {
                v4(0.10, 0.78, 1., 1.)
            } else {
                effets.map_or(V4::default(), |f| f.couleur_arcade)
            };
            // La déformation tient aux murs, pas à la coque.
            if let Some(f) = effets.filter(|_| !confort) {
                self.reflet.onde = f.onde(false, 0);
                self.reflet.onde_bis = f.onde(false, 1);
            }
        }
        if let Some(f) = effets.filter(|_| !confort) {
            self.etincelles(f);
        }
        self.ombres(trajet, w, h);
        if let Some(f) = effets {
            self.fissures(f, confort, w, h);
        }
    }

    /// Timonerie du vaisseau, dans la salle d'entrée : écrans encastrés,
    /// rails de câblage, voyants et cartouches de données.
    fn timonerie(&mut self, sortie: bool) {
        use Forme::Bloc;
        use Surface::{Fer, Ligne, Tube};
        let chassis = v4(0.095, 0.13, 0.25, 1.);
        let cadmium = v4(0.31, 0.36, 0.52, 1.);
        let cyan = v4(0.09, 0.78, 1., 1.);
        let ambre = v4(1., 0.43, 0.17, 1.);
        let menthe = v4(0.30, 1., 0.72, 1.);
        let mauve = v4(0.57, 0.29, 1., 1.);
        let [w, h, ..] = self.vue.monde.0;
        let oeil = self.vue.oeil.0[2];
        for x in [-1f32, 1.] {
            for j in 0..3 {
                let z = 680. + 470. * j as f32;
                if z + 130. < oeil {
                    continue;
                }
                let y = 29f32;
                let col = if j == 1 { ambre } else { cyan };
                self.poser(
                    Bloc,
                    Fer,
                    [x * (w - 10.), y, z],
                    [20., 124., 228.],
                    chassis,
                    0,
                );
                self.poser(
                    Bloc,
                    Fer,
                    [x * (w - 22.), y - 12., z],
                    [7., 80., 194.],
                    cadmium,
                    0,
                );
                let fond = v4(0.023, 0.043, 0.075, 1.);
                self.poser(
                    Bloc,
                    Fer,
                    [x * (w - 27.), y - 13., z],
                    [6., 69., 164.],
                    fond,
                    0,
                );
                self.poser(
                    Bloc,
                    Tube,
                    [x * (w - 31.), y - 13., z],
                    [2., 59., 147.],
                    col,
                    0,
                );
                self.poser(
                    Bloc,
                    Ligne,
                    [x * (w - 23.), y - 52., z],
                    [2., 3., 202.],
                    col,
                    0,
                );
                for k in 0..4 {
                    let voyant = if k < 2 { menthe } else { ambre };
                    let centre = [x * (w - 23.), y + 43., z - 55. + 37. * k as f32];
                    self.poser(Bloc, Ligne, centre, [2., 5., 12.], voyant, 0);
                }
            }
            // Les traits continus guident vers la porte.
            for j in 0..2 {
                let y = -h + 20. + j as f32 * 17.;
                let (a, b) = (max_std(100., oeil - 50.), 3300.);
                if b > a {
                    let ton = if j != 0 { mauve } else { cyan };
                    let centre = [x * (w - 10.), y, (a + b) * 0.5];
                    self.poser(Bloc, Ligne, centre, [6., 3., b - a], ton, 0);
                }
            }
            for j in 0..2 {
                let z = 2790. + j as f32 * 255.;
                if z + 100. < oeil {
                    continue;
                }
                self.poser(
                    Bloc,
                    Fer,
                    [x * (w - 15.), h - 39., z],
                    [30., 52., 214.],
                    chassis,
                    0,
                );
                self.poser(
                    Bloc,
                    Ligne,
                    [x * (w - 32.), h - 64., z],
                    [3., 4., 190.],
                    mauve,
                    0,
                );
                for k in 0..6 {
                    let ton = if k % 2 != 0 { cadmium } else { chassis };
                    let centre = [x * (w - 32.), h - 39., z - 80. + (32 * k) as f32];
                    self.poser(Bloc, Fer, centre, [8., 36., 24.], ton, 0);
                }
            }
            let voyant = if sortie { menthe } else { ambre };
            self.poser(
                Bloc,
                Ligne,
                [x * (w - 16.), -h + 56., 3466.],
                [9., 20., 7.],
                voyant,
                0,
            );
        }
    }

    /// Cadre et verre d'une raquette ; la vraie porte aussi les fêlures d'un
    /// choc de la coque.
    fn raquette(&mut self, jeu: &Partie, p: [f64; 2], mut c: V4, principale: bool, confort: bool) {
        use Forme::Bloc;
        let [w, h, trajet, _] = self.vue.monde.0;
        let (a, b) = (jeu.demi_raquette(), TRAIT_RAQUETTE);
        let x = p[0] as f32 * max_std(40., w - a);
        let y = -(p[1] as f32) * max_std(40., h - a);
        const D: f32 = EPAISSEUR_RAQUETTE;
        let z = trajet + D;
        if principale {
            self.reflet.raquette = v4(x, y, trajet + D + 60., if confort { 0.56 } else { 1. });
            self.reflet.glow = c;
        }
        for signe in [-1f32, 1.] {
            let bord = signe * (a - b / 2.);
            self.poser(Bloc, Surface::Cadre, [x + bord, y, z], [b, a * 2., D], c, 0);
            self.poser(Bloc, Surface::Cadre, [x, y + bord, z], [a * 2., b, D], c, 0);
        }
        c.0[3] = OPACITE_VERRE;
        let verre = (a - b) * 2.;
        self.poser(Bloc, Surface::Verre, [x, y, z], [verre, verre, D], c, 0);
        let choc = if principale { jeu.choc_coque() } else { 0. };
        if choc > 0.01 {
            const TRAITS: [[f32; 4]; 7] = [
                [-0.76, -0.41, -0.38, -0.17],
                [-0.38, -0.17, -0.21, -0.09],
                [-0.38, -0.17, -0.35, 0.13],
                [0.72, 0.67, 0.33, 0.38],
                [0.33, 0.38, 0.17, 0.17],
                [0.33, 0.38, 0.45, 0.68],
                [0.33, 0.38, 0.63, 0.22],
            ];
            let f = if confort { 0.23 } else { 0.72 };
            for [x0, y0, x1, y1] in TRAITS {
                let (ax, ay) = ((x1 - x0) * a, (y1 - y0) * a);
                let centre = [
                    x + (x0 + x1) * 0.5 * a,
                    y + (y0 + y1) * 0.5 * a,
                    trajet + D * 0.48,
                ];
                let ton = v4(0.64, 0.77, 0.94, f * choc);
                let felure = self.poser(
                    Bloc,
                    Surface::Fissure,
                    centre,
                    [ax.hypot(ay), 1.25, 1.],
                    ton,
                    0,
                );
                felure.angles.0[2] = ay.atan2(ax) * 180. / PI;
            }
        }
    }

    // Une distance qui n'est pas un nombre garde l'étincelle, comme l'original.
    #[allow(clippy::manual_range_contains)]
    fn etincelles(&mut self, effets: &Effets) {
        let oeil = self.vue.oeil.0[2];
        for p in &effets.elements {
            if p.reste <= 0. {
                continue;
            }
            let [x, y, z, _] = p.p.0;
            let distance = z - oeil;
            if distance < 60. || distance > 9000. {
                continue;
            }
            let f = p.reste / p.duree;
            // Le volume n'est que le support du point rond dessiné par le
            // shader : entrée progressive, sans surbrillance blanche HDR.
            let t = p.taille * 0.64 * (0.35 + 0.65 * f) * min_std(1., (p.duree - p.reste) / 0.045);
            if t < 0.05 {
                continue;
            }
            let intensite = 0.65 + 0.68 * f;
            let [r, v, b, _] = p.c.0;
            let ton = v4(r * intensite, v * intensite, b * intensite, 1.);
            self.poser(Forme::Bloc, Surface::Etincelle, [x, y, z], [t; 3], ton, 0);
        }
    }

    /// Ombres de contact : les corps mobiles d'abord, puis les portes et les
    /// obstacles, avec relâchement net en vol libre.
    #[allow(clippy::manual_range_contains)]
    fn ombres(&mut self, trajet: f32, w: f32, h: f32) {
        const PORTEE: f32 = 4500.;
        for objet in &self.objets {
            let p = &objet.pose;
            let matiere = p.centre.0[3] as i32;
            if matiere != Surface::Chrome as i32 && matiere != Surface::Cadre as i32 {
                continue;
            }
            let d = p.centre.0[2] - trajet;
            if d < -250. || d > PORTEE {
                continue;
            }
            ajouter_contact(&mut self.contacts_sol, p, h, true);
        }
        for objet in &self.objets {
            let p = &objet.pose;
            let [x, _, z, matiere] = p.centre.0;
            let matiere = matiere as i32;
            if matiere != Surface::Porte as i32
                && matiere != Surface::Obstacle as i32
                && matiere != Surface::Fer as i32
            {
                continue;
            }
            let d = z - trajet;
            if d < -250. || d > PORTEE {
                continue;
            }
            let porte = usize::try_from(objet.porte)
                .ok()
                .and_then(|i| self.portes.get(i))
                .filter(|_| matiere == Surface::Porte as i32);
            let sol = &mut self.contacts_sol;
            let opacite = p.teinte.0[3];
            if let Some(g) = porte.filter(|_| sol.appuis.0[3] < 3.) {
                // Une ouverture qui mord la coque n'est pas un appui sur tout
                // le pourtour.
                let mord = |trou: &Trou| {
                    let (s, c) = sinus_cosinus(trou.rotation * PI / 180.);
                    let (s, c) = (s.abs(), c.abs());
                    let u = c * trou.largeur * 0.5 + s * trou.hauteur * 0.5;
                    let v = s * trou.largeur * 0.5 + c * trou.hauteur * 0.5;
                    trou.x.abs() + u >= w - 12. || trou.y.abs() + v >= h - 12.
                };
                if !g.trous.iter().any(mord) {
                    let rang = match sol.appuis.0[3] {
                        0. => 0,
                        1. => 1,
                        _ => 2,
                    };
                    sol.appuis.0[rang] = z;
                    sol.poids_appuis.0[rang] = opacite;
                    sol.appuis.0[3] += 1.;
                }
            }
            if let Some(g) = porte {
                let index = sol.compteur.0[0] as usize;
                if index >= CONTACTS {
                    continue;
                }
                sol.empreintes[index] = v4(
                    x,
                    z + g.epaisseur * 0.5,
                    w * 0.96,
                    g.epaisseur * 0.55 + 45.,
                );
                sol.parametres[index] = v4(opacite * 0.45, 0., 0., 0.);
                sol.compteur.0[0] = (index + 1) as f32;
            } else {
                ajouter_contact(sol, p, h, false);
            }
        }
    }

    /// Fissures du pare-brise, posées devant l'œil. En Confort, l'impact
    /// laisse le tracé sans pic lumineux.
    fn fissures(&mut self, effets: &Effets, confort: bool, w: f32, h: f32) {
        let [ox, oy, oz, _] = self.vue.oeil.0;
        let focale = self.vue.projection.0[2];
        let proj = max_std(60., focale - 24.) / max_std(1., focale);
        let monde = V::new(w.into(), h.into());
        let flash = if confort { 0. } else { 0.68 };
        let alpha = if confort { 0.45 } else { 0.84 };
        let mut indice = 0u32;
        for (i, f) in effets.fissures.iter().enumerate() {
            let gain = 0.22 + flash * f.flash * f.flash;
            for fente in effets::segments(f, i as i32, monde) {
                let milieu = (fente.a + fente.b) * f64::from(0.5 * proj);
                let delta = (fente.b - fente.a) * f64::from(proj);
                let a = (indice.wrapping_mul(2654435761) % 1000) as f32 / 1000.;
                let b = (indice.wrapping_mul(40503).wrapping_add(17) % 1000) as f32 / 1000.;
                let centre = [
                    milieu.x as f32 + ox,
                    milieu.y as f32 + oy,
                    oz + focale * proj - 0.8 + fente.relief * 3.2 + (b - 0.5) * 5.,
                ];
                let taille = [
                    delta.norme() as f32,
                    fente.largeur * proj,
                    (0.9 + fente.largeur * 0.8) * (0.8 + 0.4 * a),
                ];
                let ton = v4(0.52 * gain, 0.76 * gain, 0.96 * gain, alpha);
                let angle = delta.y.atan2(delta.x) * 180. / f64::from(PI);
                let p = self.poser(Forme::Bloc, Surface::Fissure, centre, taille, ton, 0);
                p.angles = v4((a - 0.5) * 26., (b - 0.5) * 20., angle as f32, 0.);
                indice = indice.wrapping_add(1);
            }
        }
    }
}

/// Maillage d'un objet à ramasser.
fn forme_loot(s: Silhouette) -> Forme {
    match s {
        Silhouette::Gelule => Forme::Capsule,
        Silhouette::Cachet => Forme::Comprime,
        Silhouette::Pastille => Forme::LootPastille,
        Silhouette::Fiole => Forme::LootFiole,
        Silhouette::Cristal => Forme::LootCristal,
    }
}
/// Silhouette et encombrement d'un bonus, selon les réglages d'atelier du Mac.
fn dessin_loot(regard: &Regard, genre: GenreBonus, capsule: bool) -> (bonus::Dessin, bool) {
    let temoin = regard.mac && regard.o.temoin_loot;
    let facteur = if regard.mac && regard.o.loot_v43 {
        bonus::FACTEUR_V43
    } else {
        bonus::FACTEUR
    };
    (bonus::dessin(genre, capsule, temoin, facteur), temoin)
}
/// Matière des murs d'une section.
fn matiere(s: &Section, index: i32) -> &'static matieres::Matiere {
    matieres::effective(&s.theme.mur, index)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::modes::Mode;

    fn partie(plateforme: Plateforme) -> Partie {
        let mut p = Partie::new(true, plateforme);
        assert!(p.demarrer(Mode::EPISODE_1, 3, 1));
        p
    }
    #[test]
    fn formes_des_deux_clients() {
        use Plateforme::*;
        assert_eq!((Forme::nombre(Mac), Forme::nombre(Windows)), (25, 20));
        assert_eq!(Forme::FougereSerre.rang(Windows), 16);
        assert_eq!(Forme::LootPastille.rang(Windows), 17);
        assert_eq!(Forme::LootPastille.rang(Mac), 22);
        assert_eq!(Forme::ArcadeVitrine.rang(Windows), -1);
    }
    #[test]
    fn scene_d_une_campagne() {
        for plateforme in [Plateforme::Mac, Plateforme::Windows] {
            let p = partie(plateforme);
            let mut s = Scene::default();
            s.construire(&p, 1280., 720., &Options::default(), None, None);
            assert!(!s.textures[0].is_empty());
            assert_eq!(s.vue.monde.0[..2], [462., 260.]);
            // Bille en attente, cadre et verre de la raquette.
            let chrome = |d: &&Dessin| d.pose.centre.0[3] == Surface::Chrome as i32 as f32;
            assert_eq!(s.objets.iter().filter(chrome).count(), 1);
            let portes = s.objets.iter().filter(|d| d.porte >= 0).count();
            assert_eq!(portes, s.portes.len());
            assert!(s.contacts_sol.compteur.0[0] >= 1.);
            // La même scène, refaite, ne garde rien de la précédente.
            let avant = s.clone();
            s.construire(&p, 1280., 720., &Options::default(), None, None);
            assert_eq!(s, avant);
        }
    }
    #[test]
    fn confort_et_palette() {
        let p = partie(Plateforme::Mac);
        let mut s = Scene::default();
        let o = Options {
            confort: true,
            palette: true,
            ..Options::default()
        };
        let mut effets = Effets::default();
        effets.pertes(5, 1);
        effets.pertes(3, 1);
        effets.contact(v4(0., 0., 900., 0.), v4(1., 1., 1., 1.), 20, 1., 3, false);
        s.construire(&p, 1280., 720., &o, Some(&effets), None);
        assert_eq!(s.vue.ambiance.0[2..], [1., 1.]);
        assert_eq!(s.vue.neon, v4(0.04, 0.78, 1., 1.));
        assert_eq!(s.reflet.arcade, V4::default());
        let de = |surface: Surface| {
            let code = surface as i32 as f32;
            s.objets
                .iter()
                .filter(|d| d.pose.centre.0[3] == code)
                .count()
        };
        // Le tracé des fissures reste, pas les étincelles.
        assert!(de(Surface::Fissure) > 0 && de(Surface::Etincelle) == 0);
    }
    #[test]
    fn fondu_devant_la_raquette() {
        let plein = |v: f32| (v - 1.).abs() < 1e-6;
        assert!(plein(opacite_obstacle(0., -400., 500., 600.)));
        assert_eq!(opacite_obstacle(480., 80., 500., 600.), 0.48);
        assert_eq!(opacite_obstacle(700., 300., 500., 600.), 0.48);
        assert!(plein(opacite_obstacle(1300., 900., 500., 600.)));
        assert_eq!(octet(255.4), 255);
        assert_eq!(octet(f32::NAN), 0);
    }
    /// La conversion vers l'octet d'une couleur n'est définie qu'entre 0 et
    /// 255, et la graine des décors d'Infini que pour une teinte positive :
    /// tous les thèmes du jeu s'y tiennent.
    #[test]
    fn themes_du_jeu_convertibles() {
        let convertible = |s: &Section| {
            let t = &s.theme;
            (0. ..=1.).contains(&t.saturation) && t.teinte.is_finite()
        };
        for episode in 1..=3 {
            let pack = crate::niveaux::PackNiveaux::charger(episode).expect("épisode");
            assert!(pack.sections.iter().all(convertible));
        }
        let mut p = Partie::new(true, Plateforme::Mac);
        assert!(p.demarrer_voyage(0, 0));
        assert!(p.releve().sections.iter().all(convertible));
        for index in (0..400).chain([999_999_999, 1_000_000_000]) {
            for plateforme in [Plateforme::Mac, Plateforme::Windows] {
                let s = crate::infini::secteur(index, 0x1234_5678_9abc_def0 ^ index, plateforme);
                assert!(convertible(&s) && (0. ..1.).contains(&s.theme.teinte));
            }
        }
    }
    #[test]
    fn contour_et_mouvement_d_une_ouverture() {
        let mut h = Trou {
            forme: "round".into(),
            rotation: 90.,
            largeur: 300.,
            hauteur: 200.,
            ..Trou::default()
        };
        let [cadre, rotation] = passage(&h);
        assert_eq!(cadre, v4(0., 0., 150., 100.));
        assert_eq!(rotation.0[1..], [1., 1., 0.]);
        let monde = V::new(462., 260.);
        assert_eq!(tempo(&h, &h, 3., monde), V4::default());
        h.mode = "slider".into();
        h.amplitude = 80.;
        let actuel = ouverture(&h, 3., monde);
        let t = tempo(&h, &actuel, 3., monde);
        assert!(t.0[0].abs() == 1. && t.0[1] == 0. && t.0[2] > 0.);
    }
}
