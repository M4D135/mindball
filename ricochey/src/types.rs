//! Types communs des niveaux et des parties (`RicocheyLevelData.h`), et leurs
//! conversions vers les calculs déjà traduits.
//!
//! Les niveaux désignent formes, modes et genres par des mots. L'original les
//! compare tantôt avec la casse (`==`), tantôt sans ([`est`]) : garder à chaque
//! endroit le choix d'origine.
use crate::nombres::{arrondi_i32, borner, max, min_std};
use crate::{bonus, pilote, portes, volumes};
pub use pilote::V;
use std::borrow::Cow;

/// Mot ou titre d'un niveau. Ceux des niveaux fixes ne sont jamais recopiés.
pub type Texte = Cow<'static, str>;

/// Blancs ôtés par `TrimStartAndEnd`.
pub(crate) const BLANCS: [char; 4] = [' ', '\t', '\r', '\n'];

/// `Equals(…, IgnoreCase)` : seules les lettres ASCII changent de casse.
pub fn est(a: &str, b: &str) -> bool {
    a.eq_ignore_ascii_case(b)
}
fn parmi(a: &str, noms: &[&str]) -> bool {
    noms.iter().any(|b| est(a, b))
}

/// Dimensions de la raquette et de la bille (`FRicocheyOriginalArtSpec`).
pub mod gabarit {
    pub const DEMI_RAQUETTE: f32 = 105.;
    pub const TRAIT_RAQUETTE: f32 = 7.;
    pub const EPAISSEUR_RAQUETTE: f32 = 0.6;
    pub const OPACITE_VERRE: f32 = 0.07;
    pub const RAYON_BILLE: f32 = 40.;
}

/// Couleur linéaire (`FLinearColor`).
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Couleur {
    pub r: f32,
    pub v: f32,
    pub b: f32,
    pub a: f32,
}
impl Default for Couleur {
    fn default() -> Self {
        Self::new(0., 0., 0., 1.)
    }
}
impl Couleur {
    pub const BLANC: Self = Self::new(1., 1., 1., 1.);
    pub const fn new(r: f32, v: f32, b: f32, a: f32) -> Self {
        Self { r, v, b, a }
    }
    /// `FromSRGBColor`. L'opacité reste linéaire.
    pub fn srgb8([r, v, b, a]: [u8; 4]) -> Self {
        let lineaire = |c: u8| {
            let x = f32::from(c) / 255.;
            if x <= 0.04045 {
                x / 12.92
            } else {
                ((x + 0.055) / 1.055).powf(2.4)
            }
        };
        Self::new(lineaire(r), lineaire(v), lineaire(b), f32::from(a) / 255.)
    }
    /// `MakeFromHSV8` : teinte, saturation et valeur sur un octet.
    pub fn hsv8(teinte: u8, saturation: u8, valeur: u8) -> Self {
        let phase = f32::from(teinte) * (6. / 255.);
        let composante = |decalage: f32| {
            let k = (phase + decalage) % 6.;
            let creux = borner(min_std(k, 4. - k), 0., 1.);
            f32::from(valeur) / 255. * (1. - f32::from(saturation) / 255. * creux)
        };
        Self::new(composante(5.), composante(3.), composante(1.), 1.)
    }
    /// `ParseHexColor` : six chiffres après un `#` facultatif, sinon rien et
    /// l'appelant garde sa couleur de repli.
    ///
    /// Comme l'original, un autre caractère donne une valeur sans erreur, et
    /// un second `#` donne du noir au lieu du repli.
    pub fn hexa(texte: &str) -> Option<Self> {
        let texte = texte.trim_matches(BLANCS);
        let texte = texte.strip_prefix('#').unwrap_or(texte);
        let c: [u8; 6] = texte.as_bytes().try_into().ok()?;
        if c[0] == b'#' {
            return Some(Self::default());
        }
        // char est signé sur les deux plateformes.
        let chiffre = |c: u8| {
            if c as i8 <= b'9' as i8 {
                i32::from(c as i8) - i32::from(b'0')
            } else {
                i32::from(c.to_ascii_lowercase()) - i32::from(b'a') + 10
            }
        };
        let octet = |i: usize| (chiffre(c[i]) * 16 + chiffre(c[i + 1])) as u8;
        Some(Self::srgb8([octet(0), octet(2), octet(4), 255]))
    }
}

/// Ouverture d'une porte (`FRicocheyHoleData`).
#[derive(Clone, Debug, PartialEq)]
pub struct Trou {
    pub forme: Texte,
    pub mode: Texte,
    pub axe: Texte,
    pub rotation: f32,
    pub x: f32,
    pub y: f32,
    pub largeur: f32,
    pub hauteur: f32,
    pub periode: f32,
    pub amplitude: f32,
    pub phase: f32,
    pub ouverture: f32,
    pub fermeture: f32,
    pub transition: f32,
    /// Ouverture unique et fixe des niveaux restaurés, gardée entière.
    pub contour: bool,
}
impl Default for Trou {
    fn default() -> Self {
        Self {
            forme: "rect".into(),
            mode: "fixed".into(),
            axe: "x".into(),
            rotation: 0.,
            x: 0.,
            y: 0.,
            largeur: 420.,
            hauteur: 420.,
            periode: 3.4,
            amplitude: 0.,
            phase: 0.,
            ouverture: 2.55,
            fermeture: 0.78,
            transition: 0.42,
            contour: false,
        }
    }
}
impl Trou {
    /// Ouverture à découper dans le maillage. Celui-ci tient aussi `circle`
    /// et `ellipse` pour des ronds, alors que la collision y voit un rectangle
    /// sans coins arrondis.
    pub fn percage(&self) -> portes::Trou {
        let mut t = portes::Trou::from(self);
        if parmi(&self.forme, &["circle", "ellipse"]) {
            t.forme = 1;
        }
        t
    }
    /// Reporte les cinq champs que `portes::adapter` et `portes::ouvrir` changent.
    pub fn avec(&self, t: portes::Trou) -> Self {
        Self {
            x: t.x,
            y: t.y,
            largeur: t.largeur,
            hauteur: t.hauteur,
            amplitude: t.amplitude,
            ..self.clone()
        }
    }
}
/// Règles de collision et de mouvement.
impl From<&Trou> for portes::Trou {
    fn from(t: &Trou) -> Self {
        let forme = match &*t.forme {
            f if parmi(f, &["", "rect", "rectangle"]) => 0,
            f if est(f, "round") => 1,
            f if est(f, "triangle") => 2,
            f if parmi(f, &["losange", "diamond"]) => 3,
            _ => 4,
        };
        let mode = match &*t.mode {
            m if parmi(m, &["elevator", "iris"]) => 1,
            m if parmi(m, &["slider", "slide"]) => 2,
            m if est(m, "double_guillotine") => 3,
            m if est(m, "grow") => 4,
            m if parmi(m, &["porte", "door"]) => 5,
            _ => 0,
        };
        let axe = match &*t.axe {
            a if est(a, "x") => 1,
            a if est(a, "y") => 2,
            _ => 0,
        };
        Self {
            forme,
            mode,
            axe,
            contour: t.contour,
            rotation: t.rotation,
            x: t.x,
            y: t.y,
            largeur: t.largeur,
            hauteur: t.hauteur,
            periode: t.periode,
            amplitude: t.amplitude,
            phase: t.phase,
            ouverture: t.ouverture,
            fermeture: t.fermeture,
            transition: t.transition,
        }
    }
}

/// Cloison percée (`FRicocheyGateData`).
#[derive(Clone, Debug, PartialEq)]
pub struct Porte {
    pub id: Texte,
    pub habillage: Texte,
    pub couleur: Texte,
    pub z: f32,
    pub x: f32,
    pub y: f32,
    pub largeur: f32,
    pub hauteur: f32,
    pub epaisseur: f32,
    pub vies: i32,
    pub opaque: bool,
    pub cassable: bool,
    pub trous: Vec<Trou>,
}
impl Default for Porte {
    fn default() -> Self {
        Self {
            id: "".into(),
            habillage: "plein".into(),
            couleur: "".into(),
            z: 1650.,
            x: 0.,
            y: 0.,
            largeur: 720.,
            hauteur: 960.,
            epaisseur: 220.,
            vies: 4,
            opaque: true,
            cassable: false,
            trous: Vec::new(),
        }
    }
}

/// `FRicocheyObstacleData`.
#[derive(Clone, Debug, PartialEq)]
pub struct Obstacle {
    pub id: Texte,
    pub genre: Texte,
    pub mode: Texte,
    pub forme: Texte,
    pub butin: Texte,
    pub couleur: Texte,
    pub z: f32,
    pub x: f32,
    pub y: f32,
    pub x2: f32,
    pub y2: f32,
    pub largeur: f32,
    pub hauteur: f32,
    pub profondeur: f32,
    pub amplitude: f32,
    pub vitesse: f32,
    pub phase: f32,
    pub angle: f32,
    pub rotation_x: f32,
    pub rotation_y: f32,
    pub trajet: f32,
    pub pause: f32,
    pub vies: i32,
    pub cube: bool,
    pub verrouille: bool,
    pub cassable: bool,
}
impl Default for Obstacle {
    fn default() -> Self {
        Self {
            id: "".into(),
            genre: "block".into(),
            mode: "fixed".into(),
            forme: "box".into(),
            butin: "".into(),
            couleur: "".into(),
            z: 2400.,
            x: 0.,
            y: 0.,
            x2: 0.,
            y2: 0.,
            largeur: 160.,
            hauteur: 200.,
            profondeur: 220.,
            amplitude: 0.,
            vitesse: 1.,
            phase: 0.,
            angle: 0.,
            rotation_x: 0.,
            rotation_y: 0.,
            trajet: 1.45,
            pause: 0.,
            vies: 2,
            cube: false,
            verrouille: false,
            cassable: false,
        }
    }
}
impl Obstacle {
    /// Obstacle pour `mobiles::Entree`. Le balayage d'origine ne reconnaît
    /// que les modes en minuscules, au contraire de la position effective ;
    /// `Entree::fixe` vaut de même `mode == "fixed"`.
    pub fn balaye(&self) -> portes::Obstacle {
        portes::Obstacle {
            mode: match &*self.mode {
                "move_ab" => 1,
                "move_x" => 2,
                "move_y" => 3,
                _ => 0,
            },
            ..self.into()
        }
    }
    pub fn taille(&self) -> volumes::P {
        volumes::P {
            x: self.largeur.into(),
            y: self.hauteur.into(),
            z: self.profondeur.into(),
        }
    }
    /// Angles en degrés, dans l'ordre attendu par `volumes::local`.
    pub fn rotation(&self) -> volumes::P {
        volumes::P {
            x: self.rotation_x.into(),
            y: self.rotation_y.into(),
            z: self.angle.into(),
        }
    }
}
/// Position effective et contact avec la bille.
impl From<&Obstacle> for portes::Obstacle {
    fn from(o: &Obstacle) -> Self {
        let mode = match &*o.mode {
            m if est(m, "move_ab") => 1,
            m if est(m, "move_x") => 2,
            m if est(m, "move_y") => 3,
            _ => 0,
        };
        Self {
            prisme: o.genre == "brique-prisme",
            arrondi: parmi(&o.forme, &["sphere", "cylinder", "cone"]),
            mode,
            x: o.x,
            y: o.y,
            x2: o.x2,
            y2: o.y2,
            largeur: o.largeur,
            hauteur: o.hauteur,
            amplitude: o.amplitude,
            vitesse: o.vitesse,
            phase: o.phase,
            angle: o.angle,
            trajet: o.trajet,
            pause: o.pause,
        }
    }
}

/// Famille d'un bonus. Le rang est celui des événements et des sauvegardes.
#[repr(u8)]
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum GenreBonus {
    Vie,
    Grande,
    Petite,
    Double,
    Bouclier,
    Brouillard,
    Colle,
    Lent,
    Rapide,
    Perce,
    Multi,
    Jumelle,
    Autre,
    /// Mêmes règles que `Lent`.
    Ganja,
    /// Les deux réalités ne changent que les effets.
    RealiteRouge,
    RealiteBleue,
}
impl GenreBonus {
    /// Dans l'ordre des rangs, avec le nom donné par les niveaux.
    pub const TOUS: [(Self, &'static str); 16] = [
        (Self::Vie, "life"),
        (Self::Grande, "bigger"),
        (Self::Petite, "smaller"),
        (Self::Double, "x2"),
        (Self::Bouclier, "shield"),
        (Self::Brouillard, "fog"),
        (Self::Colle, "glue"),
        (Self::Lent, "slow"),
        (Self::Rapide, "fast"),
        (Self::Perce, "pierce"),
        (Self::Multi, "multi"),
        (Self::Jumelle, "twin"),
        (Self::Autre, ""),
        (Self::Ganja, "ganja"),
        (Self::RealiteRouge, "realite-rouge"),
        (Self::RealiteBleue, "realite-bleue"),
    ];
    pub fn lire(nom: &str) -> Self {
        let connu = Self::TOUS.iter().find(|(_, n)| est(nom, n));
        connu.map_or(Self::Autre, |(g, _)| *g)
    }
    /// Genre d'un événement de la simulation.
    pub fn du_rang(rang: i32) -> Self {
        let connu = usize::try_from(rang).ok().and_then(|i| Self::TOUS.get(i));
        connu.map_or(Self::Autre, |(g, _)| *g)
    }
}

/// Bonus à ramasser (`FRicocheyPowerUpData`).
#[derive(Clone, Debug, PartialEq)]
pub struct Bonus {
    pub id: Texte,
    pub genre: Texte,
    pub z: f32,
    pub x: f32,
    pub y: f32,
}
impl Default for Bonus {
    fn default() -> Self {
        Self {
            id: "".into(),
            genre: "life".into(),
            z: 3000.,
            x: 0.,
            y: 0.,
        }
    }
}
impl Bonus {
    /// Pour `Simulation::charger`. Un bonus masqué attend sa cloison.
    pub fn objet(&self, masque: bool) -> bonus::Objet {
        bonus::Objet {
            x: self.x,
            y: self.y,
            z: self.z,
            genre: GenreBonus::lire(&self.genre) as u8,
            masque,
        }
    }
}

/// `FRicocheyMagnetData`.
#[derive(Clone, Debug, PartialEq)]
pub struct Aimant {
    pub id: Texte,
    pub z: f32,
    pub cote: i32,
    pub x: f32,
    pub y: f32,
    pub rotation_x: f32,
    pub rotation_y: f32,
    pub rotation_z: f32,
    pub taille: f32,
    pub epaisseur: f32,
    pub portee: f32,
    pub force: f32,
    pub verrouille: bool,
}
impl Default for Aimant {
    fn default() -> Self {
        Self {
            id: "".into(),
            z: 3000.,
            cote: 0,
            x: 0.,
            y: 0.,
            rotation_x: 0.,
            rotation_y: 0.,
            rotation_z: 0.,
            taille: 1.,
            epaisseur: 44.,
            portee: 260.,
            force: 720.,
            verrouille: false,
        }
    }
}
/// Pour `Simulation::charger`. Tout aimant de niveau attire vers son point,
/// quel que soit son `cote`, et porte à 40 au moins.
impl From<&Aimant> for bonus::Aimant {
    fn from(a: &Aimant) -> Self {
        Self {
            x: a.x,
            y: a.y,
            z: a.z,
            cote: -1,
            portee: max(40., a.portee),
            force: a.force,
        }
    }
}

/// `FRicocheyFinishData`.
#[derive(Clone, Debug, PartialEq)]
pub struct Arrivee {
    pub id: Texte,
    pub z: f32,
    pub verrouillee: bool,
}
impl Default for Arrivee {
    fn default() -> Self {
        Self {
            id: "".into(),
            z: 13800.,
            verrouillee: false,
        }
    }
}

/// Ambiance d'une section (`FRicocheyStageTheme`).
#[derive(Clone, Debug, PartialEq)]
pub struct Theme {
    pub teinte: f32,
    pub saturation: f32,
    pub valeur: f32,
    pub arc_en_ciel: bool,
    pub sol: Texte,
    pub lumiere: Texte,
    pub mur: Texte,
    /// Les trois décors n'existent que sur Mac ; faux sous Windows.
    pub galerie_abyssale: bool,
    pub atelier_magnetique: bool,
    pub arcade_fantome: bool,
    /// Fenêtre orbitale, visuel seul, hors RNG et collision.
    pub baie_spatiale: bool,
    /// Grammaire musicale d'Infini, -1 dans les niveaux fixes.
    pub atelier_musical: i32,
}
impl Default for Theme {
    fn default() -> Self {
        Self {
            teinte: 0.58,
            saturation: 0.72,
            valeur: 0.48,
            arc_en_ciel: false,
            sol: "grid".into(),
            lumiere: "normal".into(),
            mur: "auto".into(),
            galerie_abyssale: false,
            atelier_magnetique: false,
            arcade_fantome: false,
            baie_spatiale: false,
            atelier_musical: -1,
        }
    }
}
impl Theme {
    /// `MainColor`. La teinte n'est pas bornée : une valeur négative fait le
    /// tour de l'octet, comme l'original.
    pub fn couleur(&self, valeur: f32) -> Couleur {
        let octet = |x: f32| borner(arrondi_i32(x * 255.), 0, 255) as u8;
        Couleur::hsv8(
            arrondi_i32(self.teinte.fract() * 255.) as u8,
            octet(self.saturation),
            octet(valeur),
        )
    }
}

/// Tronçon de couloir d'un niveau (`FRicocheyStageData`).
#[derive(Clone, Debug, PartialEq)]
pub struct Section {
    pub nom: Texte,
    pub statut: Texte,
    pub orientation: Texte,
    pub conseil: Texte,
    pub temps_auteur: f32,
    pub longueur: f32,
    pub theme: Theme,
    pub portes: Vec<Porte>,
    pub obstacles: Vec<Obstacle>,
    pub bonus: Vec<Bonus>,
    pub aimants: Vec<Aimant>,
    pub arrivees: Vec<Arrivee>,
}
impl Default for Section {
    fn default() -> Self {
        Self {
            nom: "EPISODE 1 - STAGE 01".into(),
            statut: "brouillon".into(),
            orientation: "neutral".into(),
            conseil: "".into(),
            temps_auteur: 0.,
            longueur: 14400.,
            theme: Theme::default(),
            portes: Vec::new(),
            obstacles: Vec::new(),
            bonus: Vec::new(),
            aimants: Vec::new(),
            arrivees: Vec::new(),
        }
    }
}
/// La conduite automatique lit la section sans copie.
impl pilote::Niveau for Section {
    fn longueur(&self) -> f32 {
        self.longueur
    }
    fn nb_aimants(&self) -> usize {
        self.aimants.len()
    }
    fn aimant(&self, i: usize) -> pilote::Aimant {
        let a = &self.aimants[i];
        pilote::Aimant {
            x: a.x,
            y: a.y,
            z: a.z,
            portee: a.portee,
            force: a.force,
        }
    }
    fn nb_portes(&self) -> usize {
        self.portes.len()
    }
    fn porte(&self, i: usize) -> pilote::Porte {
        let p = &self.portes[i];
        pilote::Porte {
            x: p.x,
            y: p.y,
            z: p.z,
            nombre: p.trous.len(),
        }
    }
    fn passage(&self, i: usize, trou: usize, temps: f32, demi: V) -> pilote::Passage {
        pilote::passage((&self.portes[i].trous[trou]).into(), temps, demi)
    }
    fn slider(&self, i: usize, trou: usize) -> Option<pilote::Slider> {
        let trou = self.portes.get(i)?.trous.get(trou)?;
        (&*trou.mode == "slider").then_some(pilote::Slider {
            verticale: &*trou.axe == "y",
            trou: trou.into(),
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn couleurs_ecrites() {
        assert_eq!(Couleur::hexa(" #FFffFF\n"), Some(Couleur::BLANC));
        assert_eq!(Couleur::hexa("##12345"), Some(Couleur::default()));
        for invalide in ["", "#fff", "#12345678", "éàç9"] {
            assert_eq!(Couleur::hexa(invalide), None);
        }
        // Lettres hors de l'hexadécimal : 'g' vaut 16, donc "gg" vaut 16.
        assert_eq!(Couleur::hexa("gg0000"), Couleur::hexa("100000"));
    }
    #[test]
    fn teintes() {
        assert_eq!(Couleur::hsv8(0, 255, 255), Couleur::new(1., 0., 0., 1.));
        assert_eq!(Couleur::hsv8(85, 0, 255), Couleur::BLANC);
        let t = |teinte| Theme {
            teinte,
            ..Theme::default()
        };
        assert_eq!(t(3.25).couleur(1.), t(0.25).couleur(1.));
        assert_ne!(t(-0.25).couleur(1.), t(0.75).couleur(1.));
    }
    #[test]
    fn genres_de_bonus() {
        for (rang, (genre, nom)) in GenreBonus::TOUS.into_iter().enumerate() {
            assert_eq!(genre as usize, rang);
            assert_eq!(GenreBonus::lire(&nom.to_uppercase()), genre);
            assert_eq!(GenreBonus::du_rang(rang as i32), genre);
        }
        assert_eq!(GenreBonus::lire("vie"), GenreBonus::Autre);
        assert_eq!(GenreBonus::du_rang(-1), GenreBonus::Autre);
    }
    #[test]
    fn mots_des_niveaux() {
        let t = Trou {
            forme: "Ellipse".into(),
            mode: "DOOR".into(),
            axe: "Y".into(),
            ..Trou::default()
        };
        let regles = portes::Trou::from(&t);
        assert_eq!((regles.forme, regles.mode, regles.axe), (4, 5, 2));
        assert_eq!(t.percage().forme, 1);
        let o = Obstacle {
            mode: "Move_X".into(),
            ..Obstacle::default()
        };
        assert_eq!(portes::Obstacle::from(&o).mode, 2);
        assert_eq!(o.balaye().mode, 0);
    }
}
