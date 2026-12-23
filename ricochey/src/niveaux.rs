//! Chargement et règles des niveaux (`Niveaux.cpp` et `Regles.inc`).
//!
//! Corrections, dans l'ordre d'origine : tri, confort de passage, ouvertures
//! gardées entières, retouches de l'épisode 1, puis introduction progressive.
//! La difficulté choisie par le joueur n'intervient pas ici.
use crate::niveaux_donnees as donnees;
use crate::nombres::{arrondi_i32, borner, max, min};
use crate::portes;
use crate::types::*;
use std::cmp::Ordering;

/// Champ d'un objet ou d'une liste : rang du nom, genre, valeur. Le genre vaut
/// 0 pour un nombre (bits d'un `f32`), 1 pour un texte, 2 pour un booléen et
/// 3 + n pour une collection de n champs consécutifs.
pub type Champ = (u16, u16, u32);

/// Tables d'où se lisent les épisodes.
#[derive(Clone, Copy)]
pub struct Table<'a> {
    pub textes: &'static [&'static str],
    pub champs: &'a [Champ],
}

/// Objet ou liste en cours de lecture. Un champ absent ou d'un autre genre
/// que celui demandé laisse la valeur par défaut.
#[derive(Clone, Copy)]
struct Objet<'a> {
    table: Table<'a>,
    contenu: &'a [Champ],
}
impl<'a> Objet<'a> {
    fn ouvrir(table: Table<'a>, (_, genre, debut): Champ) -> Option<Self> {
        let nombre = usize::from(genre.checked_sub(3)?);
        let contenu = table.champs.get(debut as usize..)?.get(..nombre)?;
        Some(Self { table, contenu })
    }
    fn mot(&self, rang: usize) -> Option<&'static str> {
        self.table.textes.get(rang).copied()
    }
    fn champ(&self, nom: &str) -> Option<Champ> {
        let trouve = |c: &&Champ| self.mot(c.0.into()) == Some(nom);
        self.contenu.iter().find(trouve).copied()
    }
    fn nombre(&self, nom: &str, defaut: f32) -> f32 {
        match self.champ(nom) {
            Some((_, 0, bits)) => f32::from_bits(bits),
            _ => defaut,
        }
    }
    fn entier(&self, nom: &str, defaut: i32) -> i32 {
        arrondi_i32(self.nombre(nom, defaut as f32))
    }
    fn booleen(&self, nom: &str, defaut: bool) -> bool {
        match self.champ(nom) {
            Some((_, 2, valeur)) => valeur != 0,
            _ => defaut,
        }
    }
    fn texte_lu(&self, nom: &str) -> Option<Texte> {
        match self.champ(nom) {
            Some((_, 1, rang)) => self.mot(rang as usize).map(Texte::Borrowed),
            _ => None,
        }
    }
    fn texte(&self, nom: &str, defaut: impl Into<Texte>) -> Texte {
        self.texte_lu(nom).unwrap_or_else(|| defaut.into())
    }
    /// Identifiant, ou à défaut la lettre du genre et le rang.
    fn id(&self, lettre: char, rang: usize) -> Texte {
        let defaut = || format!("{lettre}{rang}").into();
        self.texte_lu("id").unwrap_or_else(defaut)
    }
    fn objet(&self, nom: &str) -> Self {
        let ouvert = self.champ(nom).and_then(|c| Self::ouvrir(self.table, c));
        ouvert.unwrap_or(Self {
            contenu: &[],
            ..*self
        })
    }
    /// Lit chaque objet d'une liste, avec son rang parmi ceux qui sont valides.
    fn liste<T>(&self, nom: &str, lire: impl Fn(Self, usize) -> T) -> Vec<T> {
        let champs = self.objet(nom).contenu.iter();
        let objets = champs.filter_map(|c| Self::ouvrir(self.table, *c));
        objets.enumerate().map(|(i, o)| lire(o, i)).collect()
    }
}

fn trou(o: Objet, _rang: usize) -> Trou {
    let d = Trou::default();
    Trou {
        forme: o.texte("shape", d.forme),
        mode: o.texte("mode", d.mode),
        axe: o.texte("axis", d.axe),
        rotation: o.nombre("rot", d.rotation),
        x: o.nombre("x", d.x),
        y: o.nombre("y", d.y),
        largeur: o.nombre("w", d.largeur),
        hauteur: o.nombre("h", d.hauteur),
        periode: o.nombre("period", d.periode),
        amplitude: o.nombre("amp", d.amplitude),
        phase: o.nombre("phase", d.phase),
        ouverture: o.nombre("open_t", d.ouverture),
        fermeture: o.nombre("close_t", d.fermeture),
        transition: o.nombre("trans_t", d.transition),
        contour: d.contour,
    }
}
fn porte(o: Objet, rang: usize) -> Porte {
    let d = Porte::default();
    Porte {
        id: o.id('g', rang),
        habillage: o.texte("cover", d.habillage),
        couleur: o.texte("color", ""),
        z: o.nombre("z", d.z),
        x: o.nombre("x", d.x),
        y: o.nombre("y", d.y),
        largeur: o.nombre("w", d.largeur),
        hauteur: o.nombre("h", d.hauteur),
        epaisseur: o.nombre("thick", d.epaisseur),
        vies: o.entier("hp", d.vies),
        opaque: o.booleen("opaque", true),
        cassable: o.booleen("cassable", false),
        trous: o.liste("holes", trou),
    }
}
fn obstacle(o: Objet, rang: usize) -> Obstacle {
    let d = Obstacle::default();
    let (x, y) = (o.nombre("x", d.x), o.nombre("y", d.y));
    Obstacle {
        id: o.id('o', rang),
        genre: o.texte("kind", d.genre),
        mode: o.texte("mode", d.mode),
        forme: o.texte("shape", d.forme),
        // Un booléen dans les épisodes 2 et 3 : leurs obstacles ne lâchent rien.
        butin: o.texte("drop", ""),
        couleur: o.texte("color", ""),
        z: o.nombre("z", d.z),
        x,
        y,
        x2: o.nombre("x2", x),
        y2: o.nombre("y2", y),
        largeur: o.nombre("w", d.largeur),
        hauteur: o.nombre("h", d.hauteur),
        profondeur: o.nombre("d", d.profondeur),
        amplitude: o.nombre("amp", d.amplitude),
        vitesse: o.nombre("speed", d.vitesse),
        phase: o.nombre("phase", d.phase),
        angle: o.nombre("angle", d.angle),
        rotation_x: o.nombre("rx", d.rotation_x),
        rotation_y: o.nombre("ry", d.rotation_y),
        trajet: o.nombre("travel_t", d.trajet),
        pause: o.nombre("pause_t", d.pause),
        vies: o.entier("hp", d.vies),
        cube: o.booleen("cube", false),
        verrouille: o.booleen("locked", false),
        cassable: o.booleen("cassable", false),
    }
}
fn bonus(o: Objet, rang: usize) -> Bonus {
    let d = Bonus::default();
    Bonus {
        id: o.id('p', rang),
        genre: o.texte("kind", d.genre),
        z: o.nombre("z", d.z),
        x: o.nombre("x", d.x),
        y: o.nombre("y", d.y),
    }
}
fn aimant(o: Objet, rang: usize) -> Aimant {
    let d = Aimant::default();
    // Un texte dans les épisodes 2 et 3 : tous leurs aimants ont le côté 0.
    let cote = o.entier("side", d.cote);
    let (x, y, rotation) = match cote {
        ..=0 => (-DEMI_ECRAN.0, 0., 90.),
        1 => (DEMI_ECRAN.0, 0., -90.),
        2 => (0., -DEMI_ECRAN.1, 180.),
        _ => (0., DEMI_ECRAN.1, 0.),
    };
    Aimant {
        id: o.id('m', rang),
        z: o.nombre("z", d.z),
        cote,
        x: o.nombre("x", x),
        y: o.nombre("y", y),
        rotation_x: o.nombre("rx", d.rotation_x),
        rotation_y: o.nombre("ry", d.rotation_y),
        rotation_z: o.nombre("rz", rotation),
        taille: o.nombre("size", d.taille),
        epaisseur: o.nombre("thick", d.epaisseur),
        portee: o.nombre("zr", d.portee),
        force: o.nombre("strength", d.force),
        verrouille: o.booleen("locked", false),
    }
}
fn arrivee(o: Objet, rang: usize) -> Arrivee {
    Arrivee {
        id: o.id('f', rang),
        z: o.nombre("z", Arrivee::default().z),
        verrouillee: o.booleen("locked", false),
    }
}
fn theme(o: Objet) -> Theme {
    let d = Theme::default();
    Theme {
        teinte: o.nombre("hue", d.teinte),
        saturation: o.nombre("sat", d.saturation),
        valeur: o.nombre("valK", d.valeur),
        arc_en_ciel: o.booleen("rainbow", false),
        sol: o.texte("floor", d.sol),
        lumiere: o.texte("light", d.lumiere),
        mur: o.texte("wall", d.mur),
        ..d
    }
}
/// `rang` compte aussi les sections illisibles, contrairement aux autres objets.
fn section(o: Objet, rang: usize) -> Section {
    let orientation = o.objet("orientation");
    let nom = || format!("EPISODE 1 - STAGE {:02}", rang + 1).into();
    let mut s = Section {
        nom: o.texte_lu("name").unwrap_or_else(nom),
        statut: o.texte("status", "brouillon"),
        orientation: orientation.texte("pref", "neutral"),
        conseil: orientation.texte("hint", ""),
        temps_auteur: o.nombre("author_time", 0.),
        longueur: borner(o.nombre("span", 14400.), 4800., 43200.),
        theme: theme(o.objet("theme")),
        portes: o.liste("gates", porte),
        obstacles: o.liste("obstacles", obstacle),
        bonus: o.liste("powerups", bonus),
        aimants: o.liste("magnets", aimant),
        arrivees: o.liste("finishes", arrivee),
    };
    // Le tri de libc++ garde l'ordre des égaux tant qu'il y en a moins de 24.
    let ordre = |a: f32, b: f32| a.partial_cmp(&b).unwrap_or(Ordering::Equal);
    s.portes.sort_by(|a, b| ordre(a.z, b.z));
    s.obstacles.sort_by(|a, b| ordre(a.z, b.z));
    ajuster_passages(&mut s);
    garder_contours(&mut s);
    s
}

/// Demi-écran de l'atelier, tenu en portrait.
const DEMI_ECRAN: (f32, f32) = (360., 480.);
/// Bille et marge de visée.
const RAYON_PASSAGE: f32 = 40. + 64.;
/// Centres de passage à portée de la raquette : demi-écran moins la
/// demi-raquette et 90 de marge.
const PORTEE: (f32, f32) = (
    DEMI_ECRAN.0 - 210. * 0.5 - 90.,
    DEMI_ECRAN.1 - 210. * 0.5 - 90.,
);

/// `ApplyPassageComfort` : élargit les ouvertures trop étroites pour la bille,
/// les ramène à portée de la raquette et borne leur course. Ici les mots se
/// comparent avec leur casse, au contraire des collisions.
pub fn ajuster_passages(section: &mut Section) {
    for t in section.portes.iter_mut().flat_map(|p| &mut p.trous) {
        if t.forme == "triangle" {
            t.largeur = max(t.largeur, 400.);
            t.hauteur = max(t.hauteur, 360.);
        }
        for _ in 0..14 {
            let regles = portes::Trou::from(&*t);
            if portes::admet(regles, portes::centre(regles), RAYON_PASSAGE) {
                break;
            }
            t.largeur = min(DEMI_ECRAN.0 * 2., t.largeur * 1.08 + 4.);
            t.hauteur = min(DEMI_ECRAN.1 * 2., t.hauteur * 1.08 + 4.);
        }
        let ramener = |c: f64, limite: f32| {
            let atteint = borner(c as f32, -limite, limite);
            (f64::from(atteint) - c) as f32
        };
        let centre = portes::centre((&*t).into());
        t.x += ramener(centre.x, PORTEE.0);
        t.y += ramener(centre.y, PORTEE.1);
        if t.mode == "slider" {
            let centre = portes::centre((&*t).into());
            let course = if t.axe == "y" {
                PORTEE.1 - (centre.y as f32).abs()
            } else {
                PORTEE.0 - (centre.x as f32).abs()
            };
            t.amplitude = min(t.amplitude, max(0., course - 4.));
        }
    }
}

/// Une ouverture unique et fixe, à coins arrondis, reste entière sur tous les
/// écrans. Près d'un bord, sa porte s'amincit.
fn garder_contours(section: &mut Section) {
    for p in &mut section.portes {
        let [t] = &mut p.trous[..] else { continue };
        t.contour = portes::rayon_coin((&*t).into()) > 0. && est(&t.mode, "fixed");
        if t.contour && t.y.abs() + t.hauteur * 0.5 > 235. {
            p.epaisseur = min(p.epaisseur, 86.);
        }
    }
}

/// `IsOfficialEpisodeOnePack`.
fn est_premier_episode(titre: &str, sections: &[Section]) -> bool {
    titre == "Ricochey Episode 1"
        && sections.len() == 50
        && sections[8].portes.len() >= 5
        && sections[8].portes[4].id == "l09_g04"
}

/// Obstacles des sections 37 et 39 écartés l'un de l'autre : section, nom et Z.
/// Leur profondeur devient 230. Ils ne sont pas triés de nouveau.
const ECARTES: [(usize, &str, f32); 6] = [
    (36, "l37_o09", 4840.),
    (36, "l37_o03", 5160.),
    (36, "l37_o10", 6060.),
    (36, "l37_o04", 6380.),
    (38, "l39_o10", 6350.),
    (38, "l39_o04", 6670.),
];

/// `ApplyOfficialMobileFirstCorrections`, pour l'épisode 1 seulement.
fn retoucher_premier_episode(sections: &mut [Section]) {
    if let Some(s) = sections.first_mut() {
        s.theme.saturation = 0.62;
        s.theme.valeur = 0.62;
        s.theme.lumiere = "bright".into();
        s.theme.mur = "brushed_steel".into();
        // Premier sas : l'ouverture s'écarte de l'angle du toit.
        if let Some(p) = s.portes.iter_mut().find(|p| p.id == "l01_g00")
            && let [t] = &mut p.trous[..]
        {
            t.x = -96.;
            t.y = -25.;
            p.epaisseur = 60.;
        }
    }
    if let Some(s) = sections.get_mut(6)
        && !s.bonus.iter().any(|b| b.id == "l07_p_safety")
    {
        s.bonus.push(Bonus {
            id: "l07_p_safety".into(),
            genre: "shield".into(),
            z: 7300.,
            x: -85.,
            y: -20.,
        });
    }
    let neuvieme = sections.get_mut(8).and_then(|s| s.portes.get_mut(4));
    if let Some(t) = neuvieme.and_then(|p| p.trous.first_mut()) {
        t.y = min(t.y, 235.);
        t.largeur = max(t.largeur, 400.);
        t.hauteur = max(t.hauteur, 370.);
    }
    for (i, id, z) in ECARTES {
        let obstacles = sections.get_mut(i).map(|s| &mut s.obstacles);
        if let Some(o) = obstacles.and_then(|l| l.iter_mut().find(|o| o.id == id)) {
            o.z = z;
            o.profondeur = 230.;
        }
    }
}

/// `RicocheyMovingHoleBudget` : trous mobiles permis dans une section comptée
/// à partir de 1. `i32::MAX` quand plus rien n'est bridé.
pub fn trous_mobiles_permis(numero: i32) -> i32 {
    match numero {
        ..=4 => 0,
        5..=8 => 1,
        9..=12 => 2,
        13..=16 => 3,
        17..=21 => 4,
        22..=25 => 5,
        26..=29 => 6,
        _ => i32::MAX,
    }
}
/// `RicocheyMovingObstacleBudget`.
pub fn obstacles_mobiles_permis(numero: i32) -> i32 {
    match numero {
        ..=6 => 0,
        7..=10 => 1,
        11..=14 => 2,
        15..=19 => 3,
        20..=25 => 4,
        _ => i32::MAX,
    }
}
/// Fige les mobiles au-delà des premiers permis.
fn figer<'a>(objets: impl Iterator<Item = (&'a mut Texte, &'a mut f32)>, permis: i32) {
    let mobiles = objets.filter(|(mode, _)| !est(mode, "fixed"));
    for (mode, amplitude) in mobiles.skip(permis as usize) {
        *mode = "fixed".into();
        *amplitude = 0.;
    }
}
/// `ApplyProgressiveIntroduction` : mécaniques et ambiances dosées selon la
/// section. Un trou figé ici ne devient pas un contour gardé entier.
fn doser(sections: &mut [Section]) {
    for (s, numero) in sections.iter_mut().zip(1..) {
        let trous = s.portes.iter_mut().flat_map(|p| &mut p.trous);
        figer(
            trous.map(|t| (&mut t.mode, &mut t.amplitude)),
            trous_mobiles_permis(numero),
        );
        let obstacles = s.obstacles.iter_mut();
        figer(
            obstacles.map(|o| (&mut o.mode, &mut o.amplitude)),
            obstacles_mobiles_permis(numero),
        );
        if numero <= 9 {
            s.aimants.clear();
        }
        let t = &mut s.theme;
        match numero {
            ..=6 => {
                if !est(&t.lumiere, "bright") {
                    t.lumiere = "normal".into();
                }
                if ["disco", "casino", "lava"].iter().any(|s| est(&t.sol, s)) {
                    t.sol = "grid".into();
                }
                t.saturation = min(t.saturation, 0.72);
                t.arc_en_ciel = false;
            }
            7..=14 => {
                if est(&t.lumiere, "strobe") || est(&t.lumiere, "disco") {
                    t.lumiere = "pulse".into();
                }
                t.arc_en_ciel = false;
            }
            15..=24 if est(&t.lumiere, "strobe") => t.lumiere = "disco".into(),
            _ => {}
        }
    }
}

/// `FRicocheyLevelPack::IsEpisodeAvailable`.
pub fn episode_present(numero: i32) -> bool {
    rang_episode(numero).is_some()
}
fn rang_episode(numero: i32) -> Option<usize> {
    let rang = usize::try_from(numero).ok()?.checked_sub(1)?;
    (rang < donnees::EPISODES.len()).then_some(rang)
}

/// Suite de sections jouées à la file (`FRicocheyLevelPack`). Vide au départ :
/// les autres parties y posent leurs propres sections.
#[derive(Clone, Debug, PartialEq)]
pub struct PackNiveaux {
    pub titre: Texte,
    pub sections: Vec<Section>,
}
impl Default for PackNiveaux {
    fn default() -> Self {
        Self {
            titre: "Ricochey Episode 1".into(),
            sections: Vec::new(),
        }
    }
}
impl PackNiveaux {
    /// `LoadBundledEpisode` : épisode 1, 2 ou 3.
    pub fn charger(numero: i32) -> Option<Self> {
        let table = Table {
            textes: &donnees::TEXTES,
            champs: &donnees::CHAMPS,
        };
        Self::lire(table, donnees::EPISODES[rang_episode(numero)?])
    }
    /// Lit et corrige un épisode. Aucune section lisible : rien.
    pub fn lire(table: Table, racine: Champ) -> Option<Self> {
        let racine = Objet::ouvrir(table, racine)?;
        let niveaux = racine.objet("levels").contenu.iter().enumerate();
        let mut sections: Vec<_> = niveaux
            .filter_map(|(i, c)| Some(section(Objet::ouvrir(table, *c)?, i)))
            .collect();
        if sections.is_empty() {
            return None;
        }
        let titre = racine.texte("title", Self::default().titre);
        if est_premier_episode(&titre, &sections) {
            retoucher_premier_episode(&mut sections);
        }
        doser(&mut sections);
        Some(Self { titre, sections })
    }
    pub fn nombre(&self) -> usize {
        self.sections.len()
    }
    pub fn section(&self, i: usize) -> Option<&Section> {
        self.sections.get(i)
    }
    pub fn section_mut(&mut self, i: usize) -> Option<&mut Section> {
        self.sections.get_mut(i)
    }
    /// `StageStart` : distance au début d'une section, cumulée en `f32`.
    pub fn debut(&self, i: usize) -> f32 {
        let avant = self.sections.iter().take(i);
        avant.fold(0., |total, s| total + s.longueur)
    }
    /// `TotalSpan`.
    pub fn longueur_totale(&self) -> f32 {
        self.debut(self.nombre())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    const ECRANS: [V; 3] = [V::new(624., 260.), V::new(390., 260.), V::new(360., 480.)];
    fn pack(numero: i32) -> PackNiveaux {
        PackNiveaux::charger(numero).expect("épisode livré")
    }

    /// Relevés de tests/Niveaux.cpp, bouclier de la section 7 compris.
    #[test]
    fn inventaire() {
        let attendus = [
            ([374, 395, 325, 71, 16], 686430.),
            ([410, 410, 375, 125, 42], 735000.),
            ([410, 410, 375, 125, 38], 735000f32),
        ];
        for (numero, (nombres, longueur)) in (1..).zip(attendus) {
            let p = pack(numero);
            assert_eq!(p.titre, format!("Ricochey Episode {numero}"));
            assert_eq!(p.nombre(), 50);
            let somme = |f: fn(&Section) -> usize| p.sections.iter().map(f).sum::<usize>();
            let actuels = [
                somme(|s| s.portes.len()),
                somme(|s| s.portes.iter().map(|p| p.trous.len()).sum()),
                somme(|s| s.obstacles.len()),
                somme(|s| s.bonus.len()),
                somme(|s| s.aimants.len()),
            ];
            assert_eq!(actuels, nombres);
            assert!((p.longueur_totale() - longueur).abs() <= 0.0625);
            for (i, s) in p.sections.iter().enumerate() {
                assert_eq!(s.arrivees.len(), usize::from(i == 49));
            }
        }
        for absent in [i32::MIN, -1, 0, 4, i32::MAX] {
            assert!(!episode_present(absent) && PackNiveaux::charger(absent).is_none());
        }
    }
    #[test]
    fn premier_sas() {
        let p = &pack(1).sections[0].portes[0];
        assert_eq!((&*p.id, p.trous.len(), p.epaisseur), ("l01_g00", 1, 60.));
        for e in ECRANS {
            let t = portes::ouvrir((&p.trous[0]).into(), 0., e);
            assert!(e.x - f64::from(t.x.abs() + t.largeur * 0.5) >= 50.);
            assert!(e.y - f64::from(t.y.abs() + t.hauteur * 0.5) >= 50.);
            assert!(portes::admet(t, V::new(t.x.into(), t.y.into()), 40.));
        }
    }
    #[test]
    fn contours_entiers() {
        let mut vus = 0;
        for numero in 1..=3 {
            let sections = pack(numero).sections;
            let trous = sections.iter().flat_map(|s| &s.portes);
            for t in trous.flat_map(|p| &p.trous).filter(|t| t.contour) {
                vus += 1;
                for e in ECRANS {
                    let t = portes::ouvrir(t.into(), 0., e);
                    let (s, c) = t.rotation.to_radians().sin_cos();
                    let (s, c) = (s.abs(), c.abs());
                    let demi_x = 0.5 * (t.largeur * c + t.hauteur * s);
                    let demi_y = 0.5 * (t.hauteur * c + t.largeur * s);
                    assert!(f64::from(t.x.abs() + demi_x) <= e.x - 37.9);
                    assert!(f64::from(t.y.abs() + demi_y) <= e.y - 37.9);
                    assert!(portes::admet(t, V::new(t.x.into(), t.y.into()), 64.));
                }
            }
        }
        assert!(vus > 100);
    }
    #[test]
    fn tables_abimees() {
        let lire = |champs: &[Champ], racine| {
            let textes = &donnees::TEXTES;
            PackNiveaux::lire(Table { textes, champs }, racine)
        };
        let levels = donnees::TEXTES.iter().position(|t| *t == "levels");
        let levels = levels.expect("clé levels") as u16;
        // Racine hors de la table, scalaire, puis liste sans aucun objet.
        assert_eq!(lire(&[], (0, 5, 9)), None);
        assert_eq!(lire(&[], (0, 0, 0)), None);
        assert_eq!(lire(&[(levels, 4, 1), (0, 1, 60_000)], (0, 4, 0)), None);
        // Un objet vide prend toutes les valeurs par défaut.
        let p = lire(&[(levels, 5, 1), (0, 0, 0), (0, 3, 0)], (0, 4, 0));
        let p = p.expect("une section");
        let nom = "EPISODE 1 - STAGE 02".into();
        let attendue = Section {
            nom,
            ..Section::default()
        };
        assert_eq!(p.sections, [attendue]);
    }
}
