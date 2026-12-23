//! Niveaux de C1, côté Rust de `controles/niveaux-c1.cpp` : même tirage, mêmes
//! calculs et même flux binaire. Lancer `controles/comparer-niveaux.sh`.
use ricochey::niveaux::*;
use ricochey::niveaux_donnees::{CHAMPS, EPISODES, TEXTES};
use ricochey::portes;
use ricochey::types::*;
use std::io::{BufWriter, StdoutLock, Write};
use std::ops::Range;

/// Mots absents des épisodes, à la suite de leurs textes.
const MOTS: &str = include_str!("../../controles/niveaux-mots.txt");

trait Valeur {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()>;
}
macro_rules! valeurs {
    ($($t:ty),*) => {$(impl Valeur for $t {
        fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
            f.write_all(&self.to_le_bytes())
        }
    })*};
}
valeurs!(i32, u32);
// Le signe et la charge d'un NaN calculé ne sont fixés ni par C++ ni par Rust :
// les deux côtés écrivent alors le même NaN. Rien d'autre n'est ramené.
macro_rules! reels {
    ($($t:ident),*) => {$(impl Valeur for $t {
        fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
            let bits = if self.is_nan() { $t::NAN.to_bits() } else { self.to_bits() };
            f.write_all(&bits.to_le_bytes())
        }
    })*};
}
reels!(f32, f64);
impl Valeur for bool {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        f.write_all(&[u8::from(*self)])
    }
}
impl Valeur for usize {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        (*self as i32).ecrire(f)
    }
}
impl Valeur for str {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        self.len().ecrire(f)?;
        f.write_all(self.as_bytes())
    }
}
impl Valeur for V {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        self.x.ecrire(f)?;
        self.y.ecrire(f)
    }
}

impl Valeur for Couleur {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        [self.r, self.v, self.b, self.a]
            .iter()
            .try_for_each(|x| x.ecrire(f))
    }
}

struct Banc {
    graine: u64,
    sortie: BufWriter<StdoutLock<'static>>,
}
macro_rules! sortir {
    ($b:expr, $($x:expr),+ $(,)?) => {$(
        Valeur::ecrire(&$x, &mut $b.sortie).expect("écriture du flux");
    )+};
}

const MONDES: [V; 8] = [
    V::new(360., 480.),
    V::new(640., 360.),
    V::new(624., 260.),
    V::new(390., 260.),
    V::new(480., 360.),
    V::new(853.3333, 480.),
    V::new(100., 300.),
    V::new(400., 90.),
];

/// Mêmes seuils que `limites` dans le témoin.
#[rustfmt::skip]
const LIMITES: [f32; 42] = [
    -0., 1e-8, 1.1e-8, 0.05, 0.1, 0.49999997, 0.5, -0.5, 1.5, 2.5, -2.5, -0.50000006, 0.72, 0.72000005,
    35., 86., 86.00001, 208., 231.11111, 235., 235.00002, 360., 360.00003, 370., 399.99997, 400.,
    470., 470.00003, 720., 960., 4799.9995, 4800., 43200., 43200.004, 90., 45., 180., -90.,
    3e9, -3e9, 1e12, -1e12,
];

impl Banc {
    fn tirer(&mut self) -> u64 {
        self.graine = self.graine.wrapping_add(0x9e37_79b9_7f4a_7c15);
        let mut z = self.graine;
        z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb);
        z ^ (z >> 31)
    }
    fn entier(&mut self, n: usize) -> usize {
        (self.tirer() % n as u64) as usize
    }
    fn reel(&mut self, a: f32, b: f32) -> f32 {
        a + (b - a) * ((self.tirer() >> 40) as f32 / 16777216.)
    }

    #[rustfmt::skip]
    fn trou(&mut self, h: &Trou) {
        sortir!(self, *h.forme, *h.mode, *h.axe, h.rotation, h.x, h.y, h.largeur, h.hauteur, h.periode,
            h.amplitude, h.phase, h.ouverture, h.fermeture, h.transition, h.contour);
    }
    #[rustfmt::skip]
    fn section(&mut self, n: &Section) {
        let t = &n.theme;
        sortir!(self, *n.nom, *n.statut, *n.orientation, *n.conseil, n.temps_auteur, n.longueur);
        sortir!(self, t.teinte, t.saturation, t.valeur, t.arc_en_ciel, *t.sol, *t.lumiere, *t.mur,
            t.atelier_musical, t.galerie_abyssale, t.atelier_magnetique, t.arcade_fantome);
        sortir!(self, t.couleur(1.), t.couleur(t.valeur));
        let repli = t.couleur(0.5);
        let couleurs = n.portes.iter().map(|p| &p.couleur);
        for c in couleurs.chain(n.obstacles.iter().map(|o| &o.couleur)) {
            sortir!(self, Couleur::hexa(c).unwrap_or(repli));
        }
        sortir!(self, n.portes.len(), n.obstacles.len(), n.bonus.len(), n.aimants.len(), n.arrivees.len());
        for p in &n.portes {
            sortir!(self, *p.id, *p.habillage, *p.couleur, p.z, p.x, p.y, p.largeur, p.hauteur, p.epaisseur,
                p.vies, p.opaque, p.cassable, p.trous.len());
            for h in &p.trous {
                self.trou(h);
            }
        }
        for o in &n.obstacles {
            sortir!(self, *o.id, *o.genre, *o.mode, *o.forme, *o.butin, *o.couleur, o.z, o.x, o.y, o.x2, o.y2,
                o.largeur, o.hauteur, o.profondeur, o.amplitude, o.vitesse, o.phase, o.angle, o.rotation_x,
                o.rotation_y, o.trajet, o.pause, o.vies, o.cube, o.verrouille, o.cassable);
        }
        for b in &n.bonus {
            sortir!(self, *b.id, *b.genre, b.z, b.x, b.y);
        }
        for a in &n.aimants {
            sortir!(self, *a.id, a.z, a.cote, a.x, a.y, a.rotation_x, a.rotation_y, a.rotation_z, a.taille,
                a.epaisseur, a.portee, a.force, a.verrouille);
        }
        for f in &n.arrivees {
            sortir!(self, *f.id, f.z, f.verrouillee);
        }
    }
    fn pack(&mut self, pack: &PackNiveaux) {
        sortir!(self, *pack.titre, pack.nombre());
        for i in 0..pack.nombre() {
            self.section(pack.section(i).expect("section comptée"));
        }
        for i in 0..pack.nombre() + 3 {
            sortir!(self, pack.debut(i));
        }
        sortir!(self, pack.longueur_totale());
    }

    fn autour(&mut self, c: V, l: f32, h: f32) -> V {
        let x = f64::from(self.reel(-0.75, 0.75) * l);
        let y = f64::from(self.reel(-0.75, 0.75) * h);
        V::new(c.x + x, c.y + y)
    }
    fn bouger_trou(&mut self, h: &Trou, m: V, t: f32) {
        let e = portes::ouvrir(h.into(), t, m);
        let c = portes::centre(e);
        sortir!(self, e.x, e.y, e.largeur, e.hauteur, e.amplitude);
        sortir!(self, c, portes::rayon_coin(e));
        let points = [
            c,
            V::new(e.x.into(), e.y.into()),
            V::NUL,
            self.autour(c, e.largeur, e.hauteur),
            self.autour(c, e.largeur, e.hauteur),
            self.autour(c, h.largeur, h.hauteur),
        ];
        for p in points {
            for r in [0., 21., 42., 64.] {
                sortir!(self, portes::admet(e, p, r));
            }
        }
    }
    fn bouger_obstacle(&mut self, o: &Obstacle, m: V, t: f32) {
        let regles = portes::Obstacle::from(o);
        let c = portes::deplacer(regles, t, m);
        sortir!(self, c);
        let points = [
            c,
            V::NUL,
            self.autour(c, o.largeur, o.hauteur),
            self.autour(c, o.largeur + 80., o.hauteur + 80.),
            self.autour(c, o.largeur + 80., o.hauteur + 80.),
        ];
        for p in points {
            for r in [0., 21., 40.] {
                sortir!(self, portes::contient(regles, t, m, p, r));
            }
        }
    }
    fn instant(&mut self, k: usize) -> f32 {
        match k {
            0 => 0.,
            k if k % 4 != 0 => self.reel(0., 60.),
            _ => self.reel(-5., 5000.),
        }
    }
    /// Un seul monde et un seul instant au hasard, ou tous les mondes.
    fn lieux(&mut self, instants: Option<usize>, mut f: impl FnMut(&mut Self, V, f32)) {
        if let Some(instants) = instants {
            for m in MONDES {
                for k in 0..instants {
                    let t = self.instant(k);
                    f(self, m, t);
                }
            }
        } else {
            let m = MONDES[self.entier(8)];
            let k = self.entier(5);
            let t = self.instant(k);
            f(self, m, t);
        }
    }
    /// Contour gardé entier sur n'importe quelle ouverture, même vide.
    fn varier(&mut self, h: &Trou) {
        let mut v = h.clone();
        v.contour = true;
        for m in MONDES {
            for k in 0..4 {
                v.largeur = match k {
                    1 => -h.largeur,
                    3 => self.reel(-40., 900.),
                    _ => h.largeur,
                };
                v.hauteur = match k {
                    2 => 0.,
                    3 => self.reel(-40., 900.),
                    _ => h.hauteur,
                };
                let t = self.instant(k);
                self.bouger_trou(&v, m, t);
            }
        }
        let e = portes::ouvrir((&v).into(), 1.5, MONDES[0]);
        sortir!(self, e.x, e.y, e.largeur, e.hauteur, e.amplitude);
    }
    fn mouvements(&mut self, pack: &PackNiveaux, instants: Option<usize>) {
        for n in &pack.sections {
            for h in n.portes.iter().flat_map(|p| &p.trous) {
                self.lieux(instants, |s, m, t| s.bouger_trou(h, m, t));
                if instants.is_some() {
                    self.varier(h);
                }
            }
            for o in &n.obstacles {
                self.lieux(instants, |s, m, t| s.bouger_obstacle(o, m, t));
            }
        }
    }

    fn livres(&mut self) {
        for t in TEXTES {
            sortir!(self, *t);
        }
        for (cle, genre, valeur) in CHAMPS.iter().chain(&EPISODES) {
            sortir!(self, i32::from(*cle), i32::from(*genre), *valeur);
        }
        for n in -9..80 {
            sortir!(self, trous_mobiles_permis(n), obstacles_mobiles_permis(n));
        }
        self.pack(&PackNiveaux::default());
        for n in [i32::MIN, -1, 0, 1, 2, 3, 4, i32::MAX] {
            let pack = PackNiveaux::charger(n);
            sortir!(self, episode_present(n), pack.is_some());
            if let Some(pack) = pack {
                self.pack(&pack);
                self.mouvements(&pack, Some(30));
            }
        }
    }

    fn alterer(&mut self, champs: &mut [Champ], i: usize, a: &Alterations) {
        let c = champs[i];
        let genre = usize::from(c.1);
        let texte = |rang: usize| (c.0, 1, rang as u32);
        champs[i] = match self.entier(8) {
            0 => {
                if genre > 3 && self.entier(4) == 0 {
                    // orientation, puis pref ou hint
                    let enfant = c.2 as usize + self.entier(genre - 3);
                    champs[enfant].0 = (TEXTES.len() + 1 + self.entier(2)) as u16;
                    (TEXTES.len() as u16, c.1, c.2)
                } else if self.entier(2) != 0 {
                    ((TEXTES.len() + self.entier(a.mots)) as u16, c.1, c.2)
                } else {
                    (CHAMPS[self.entier(CHAMPS.len())].0, c.1, c.2)
                }
            }
            1 | 2 => {
                let semblables = &a.meme_cle[usize::from(CHAMPS[i].0)];
                let (_, genre, valeur) = CHAMPS[semblables[self.entier(semblables.len())]];
                (c.0, genre, valeur)
            }
            3 => {
                let x = if genre == 0 { f32::from_bits(c.2) } else { 1. };
                let x = match self.entier(8) {
                    0 => 0.,
                    1 => self.reel(-500., 500.),
                    2 => self.reel(-20., 20.),
                    3 => self.reel(0., 50000.),
                    4 => -x,
                    5 => x * self.reel(0., 2.),
                    _ => LIMITES[self.entier(LIMITES.len())],
                };
                (c.0, 0, x.to_bits())
            }
            4 => texte(self.entier(a.textes.len())),
            5 => texte(TEXTES.len() + self.entier(a.mots)),
            6 => (c.0, 2, self.entier(2) as u32),
            _ if genre >= 3 => (c.0, 3 + self.entier(genre - 2) as u16, c.2),
            _ => {
                let (_, genre, valeur) = CHAMPS[self.entier(CHAMPS.len())];
                if genre < 50 { (c.0, genre, valeur) } else { c }
            }
        };
    }
    /// Altère au hasard le contenu d'un épisode, parfois aussi sa tête.
    fn derouter(
        &mut self,
        champs: &mut [Champ],
        genre: &mut u16,
        mut contenu: Range<usize>,
        a: &Alterations,
    ) {
        let (sections, tete) = (contenu.start - 50, contenu.start - 52);
        let pas = match self.entier(4) {
            0 => 3,
            1 => 40,
            2 => 600,
            _ => {
                let choix = [0, 6, 8, 36, 38, self.entier(50)];
                let n = choix[self.entier(6)];
                contenu.start = CHAMPS[sections + n].2 as usize;
                if n < 49 {
                    contenu.end = CHAMPS[sections + n + 1].2 as usize;
                }
                12
            }
        };
        if self.entier(6) == 0 {
            for i in tete..sections + 50 {
                if self.entier(12) == 0 {
                    self.alterer(champs, i, a);
                }
            }
        }
        if self.entier(40) == 0 {
            *genre = self.entier(6) as u16;
        }
        for i in contenu {
            if self.entier(pas) == 0 {
                self.alterer(champs, i, a);
            }
        }
    }
    fn alteres(&mut self, tours: usize) {
        let mut textes = TEXTES.to_vec();
        textes.extend(MOTS.lines());
        let mut a = Alterations {
            meme_cle: vec![Vec::new(); textes.len()],
            mots: MOTS.lines().count(),
            textes: textes.leak(),
        };
        for (i, c) in CHAMPS.iter().enumerate() {
            a.meme_cle[usize::from(c.0)].push(i);
        }
        let mut champs = CHAMPS.to_vec();
        for tour in 0..tours {
            champs.copy_from_slice(&CHAMPS);
            let cible = tour < 24;
            let e = if cible { tour % 3 } else { self.entier(3) };
            let mut racine = EPISODES[e];
            let tete = racine.2 as usize;
            let sections = tete + 2;
            let contenu = sections + 50..EPISODES.get(e + 1).map_or(CHAMPS.len(), |c| c.2 as usize);
            if cible {
                cibler(tour / 3, &mut champs, contenu, a.textes);
            } else {
                self.derouter(&mut champs, &mut racine.1, contenu, &a);
            }
            let table = Table {
                textes: a.textes,
                champs: &champs,
            };
            let pack = PackNiveaux::lire(table, racine);
            sortir!(self, pack.is_some());
            let Some(mut pack) = pack else { continue };
            self.pack(&pack);
            self.mouvements(&pack, None);
            // Une seconde passe repart d'ouvertures déjà corrigées.
            for i in 0..pack.nombre() {
                let n = pack.section_mut(i).expect("section comptée");
                ajuster_passages(n);
                for h in n.portes.iter().flat_map(|p| &p.trous) {
                    sortir!(self, h.x, h.y, h.largeur, h.hauteur, h.amplitude);
                }
            }
        }
    }
}
/// Cas trop rares pour le hasard, essayés sur chaque épisode.
fn cibler(cas: usize, champs: &mut [Champ], contenu: Range<usize>, textes: &[&str]) {
    let (sections, tete) = (contenu.start - 50, contenu.start - 52);
    match cas {
        0 => champs[tete + 1].1 = 3, // aucune section
        1 => champs[tete + 1].0 = 0, // pas de liste
        // sections illisibles
        2 => champs[sections..sections + 50]
            .iter_mut()
            .for_each(|c| c.1 = 0),
        3 => champs[tete].0 = 0, // pas de titre
        // Bouclier de la section 7 déjà là, puis casse que seules les
        // collisions ignorent.
        _ => {
            let (debut, mot) = [
                ("l07_p", "l07_p_safety"),
                ("slider", "SLIDER"),
                ("triangle", "TRIANGLE"),
                ("y", "Y"),
            ][cas - 4];
            let rang = textes.iter().position(|t| *t == mot);
            let rang = rang.expect("mot de remplacement") as u32;
            for c in &mut champs[contenu] {
                if c.1 == 1 && textes[c.2 as usize].starts_with(debut) {
                    c.2 = rang;
                }
            }
        }
    }
}

/// Matière des altérations.
struct Alterations {
    textes: &'static [&'static str],
    /// Combien de textes viennent de `MOTS`.
    mots: usize,
    /// Rangs des champs de chaque nom.
    meme_cle: Vec<Vec<usize>>,
}

fn main() {
    let arguments: Vec<_> = std::env::args().skip(1).collect();
    let nombre = |i: usize, defaut: u64| {
        let lu = arguments.get(i);
        lu.map_or(defaut, |n| n.parse().expect("nombre entier"))
    };
    let sortie = BufWriter::with_capacity(1 << 20, std::io::stdout().lock());
    let mut banc = Banc {
        graine: nombre(1, 54),
        sortie,
    };
    match arguments.first().map(String::as_str) {
        Some("livres") => banc.livres(),
        Some("alteres") => banc.alteres(nombre(2, 1200) as usize),
        _ => panic!("Usage : niveaux_c1 livres|alteres [graine] [tours]"),
    }
    banc.sortie.flush().expect("fin du flux");
}
