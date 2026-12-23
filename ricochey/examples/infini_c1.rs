//! Mode Infini de C1, côté Rust de `controles/infini-c1.cpp` : même tirage,
//! mêmes appels et même flux binaire. Lancer `controles/comparer-infini.sh`.
use ricochey::infini::{self, Plateforme, Tirage};
use ricochey::loot::{self, P};
use ricochey::niveaux::PackNiveaux;
use ricochey::types::*;
use ricochey::{cloison, syncope, trame, vitrine};
use std::io::{BufWriter, StdoutLock, Write};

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
valeurs!(i32, u64);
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
impl Valeur for P {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        [self.x, self.y, self.z]
            .iter()
            .try_for_each(|x| x.ecrire(f))
    }
}

struct Banc {
    graine: u64,
    plateforme: Plateforme,
    sortie: BufWriter<StdoutLock<'static>>,
}
macro_rules! sortir {
    ($b:expr, $($x:expr),+ $(,)?) => {$(
        Valeur::ecrire(&$x, &mut $b.sortie).expect("écriture du flux");
    )+};
}

const LARGEURS: [i32; 7] = [0, 403, 407, 414, 422, 427, 404];
#[rustfmt::skip]
const LIMITES: [f64; 21] = [
    0., -0., 1., -1., 16., 56., 68., 105., 121., 165., 180., 220., 1e-300, 1e-12, 1e12, -1e12, 1e200, -1e200,
    f64::INFINITY, f64::NEG_INFINITY, f64::NAN,
];
#[rustfmt::skip]
const HASARDS: [f32; 16] = [
    0., -0., 39.9, 40., 68., 700., 700.1, 220., 440., 180., 1e-30, 1e20, -1e20, 3e38, f32::INFINITY, f32::NAN,
];
#[rustfmt::skip]
const MOTS: [&str; 18] = [
    "prisme-briques", "cloison-briques", "alternateur", "dephaseur-sortie", "brique-prisme", "Alternateur",
    "BRIQUE-PRISME", "", "l02_g00", "l02_g01", "l03_g01", "l04_g01", "L02_G00", "amiga-dalle", "amiga-volets",
    "amiga-pilier", "amiga", "fog",
];
const PAS: [f32; 4] = [0., 5., 60., 600.];
#[rustfmt::skip]
const ECARTS: [f64; 13] = [
    0., 1e-12, -1e-12, 3e-12, 3.2e-12, 1e-11, -1e-11, 1e-9, -1e-9, 1e-6, -1e-6, 0.01, -0.01,
];

fn axe(p: &mut P, k: usize) -> &mut f64 {
    match k {
        0 => &mut p.x,
        1 => &mut p.y,
        _ => &mut p.z,
    }
}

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
    fn parmi<T: Copy>(&mut self, valeurs: &[T]) -> T {
        valeurs[self.entier(valeurs.len())]
    }
    /// Une valeur au hasard ou l'un des cas limites.
    fn bornes(&mut self) -> f32 {
        if self.entier(5) != 0 {
            self.reel(-500., 500.)
        } else {
            self.parmi(&HASARDS)
        }
    }

    #[rustfmt::skip]
    fn trou(&mut self, h: &Trou) {
        sortir!(self, *h.forme, *h.mode, *h.axe, h.rotation, h.x, h.y, h.largeur, h.hauteur, h.periode,
            h.amplitude, h.phase, h.ouverture, h.fermeture, h.transition, h.contour);
    }
    fn bonus(&mut self, n: &Section) {
        sortir!(self, n.bonus.len());
        for b in &n.bonus {
            sortir!(self, *b.id, *b.genre, b.z, b.x, b.y);
        }
    }
    #[rustfmt::skip]
    fn section(&mut self, n: &Section) {
        let t = &n.theme;
        sortir!(self, *n.nom, *n.statut, *n.orientation, *n.conseil, n.temps_auteur, n.longueur);
        sortir!(self, t.teinte, t.saturation, t.valeur, t.arc_en_ciel, *t.sol, *t.lumiere, *t.mur,
            t.atelier_musical, t.galerie_abyssale, t.atelier_magnetique, t.arcade_fantome);
        sortir!(self, n.portes.len(), n.obstacles.len(), n.aimants.len(), n.arrivees.len());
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
        self.bonus(n);
    }

    fn secteur(&mut self, index: u64, g: u64) {
        for a in infini::ateliers_bruts(index / 6, g) {
            sortir!(self, a);
        }
        let salle = syncope::salle(index, g);
        let atelier = infini::atelier_du_secteur(index, g);
        sortir!(self, atelier, salle.map_or(-1, |s| s as i32));
        let n = infini::secteur(index, g, self.plateforme);
        self.section(&n);
        if salle.is_some() {
            self.section(&infini::secteur_ordinaire(index, g, self.plateforme));
        }
        let (mut a, mut b) = (n.clone(), n);
        loot::placer(&mut a, g, index);
        self.bonus(&a);
        loot::placer_infini(&mut b, g, index);
        self.bonus(&b);
        for l in LARGEURS {
            if ![5, 8, 11].contains(&index) && l != 0 {
                break;
            }
            let mut c = a.clone();
            vitrine::ajouter(&mut c, index as i32, l);
            self.bonus(&c);
        }
    }
    fn secteurs(&mut self, graines: u64, nombre: u64, isoles: u64) {
        for k in 0..graines {
            let g = match k {
                0 => infini::GRAINE,
                k if k < graines / 2 => k - 1,
                _ => self.tirer(),
            };
            for i in 0..nombre {
                self.secteur(i, g);
            }
        }
        for _ in 0..isoles {
            let g = self.tirer();
            let mut i = self.tirer();
            match self.entier(4) {
                0 => i %= 1_000_000_002,
                1 => i %= 5000,
                2 => i = u64::MAX - i % 200,
                _ => {}
            }
            self.secteur(i, g);
        }
        for b in 0..64 {
            for e in 0..3 {
                let v = (1u64 << b).wrapping_add(e).wrapping_sub(1);
                self.secteur(v, infini::GRAINE);
                let i = self.tirer() % 64;
                self.secteur(i, v);
                self.secteur(v, v);
                self.secteur(!v, v);
            }
        }
    }

    fn point(&mut self, e: f32) -> P {
        let [x, y, z] = [(); 3].map(|()| f64::from(self.reel(-e, e)));
        P { x, y, z }
    }
    fn grille(&mut self) -> P {
        let [x, y, z] = [(); 3].map(|()| 8. * (self.entier(29) as f64 - 14.));
        P { x, y, z }
    }
    fn contacts(&mut self, tours: usize) {
        for _ in 0..tours {
            let (x, y, z) = (105., 105., 0.3);
            let mut demi = P { x, y, z };
            let mut rayon = 56.;
            let [mut a, mut b, mut o];
            match self.entier(8) {
                0 => {
                    [a, b, o] = [(); 3].map(|()| self.grille());
                    let [x, y, z] = [16, 16, 3].map(|n| 8. * self.entier(n) as f64);
                    demi = P { x, y, z };
                    rayon = 8. * self.entier(12) as f64;
                }
                1 => {
                    a = self.grille();
                    (b, o) = (a, a);
                    let (n, v) = (self.entier(3), self.entier(3));
                    let sens = if self.entier(2) != 0 { 1. } else { -1. };
                    let ecart = self.parmi(&ECARTS);
                    *axe(&mut b, v) += if n == v {
                        -sens * 8. * self.entier(9) as f64
                    } else {
                        8. * self.entier(40) as f64
                    };
                    let chemin = *axe(&mut b, v) - *axe(&mut a, v);
                    let dedans = f64::from(self.reel(-0.2, 1.2)) * chemin;
                    if n != v {
                        *axe(&mut o, v) += dedans;
                    }
                    let portee = if self.entier(2) != 0 {
                        rayon
                    } else {
                        *axe(&mut demi, n) + 16.
                    };
                    *axe(&mut o, n) += sens * (portee + ecart);
                }
                genre => {
                    a = self.point(300.);
                    let pas = self.parmi(&PAS);
                    let d = self.point(pas);
                    b = P {
                        x: a.x + d.x,
                        y: a.y + d.y,
                        z: a.z + d.z,
                    };
                    let t = f64::from(self.reel(-0.2, 1.2));
                    let e = if self.entier(2) != 0 { 130. } else { 60. };
                    let e = self.point(e);
                    o = P {
                        x: a.x + d.x * t + e.x,
                        y: a.y + d.y * t + e.y,
                        z: a.z + d.z * t + e.z,
                    };
                    if genre < 5 {
                        let r = self.reel(20., 200.).into();
                        let z = self.reel(0., 2.).into();
                        demi = P { x: r, y: r, z };
                    }
                    if genre < 4 {
                        rayon = self.reel(0., 120.).into();
                    }
                    if genre == 7 {
                        let cible = [&mut a, &mut b, &mut o, &mut demi];
                        let k = self.entier(4);
                        let i = self.entier(3);
                        *axe(cible.into_iter().nth(k).expect("quatre points"), i) =
                            self.parmi(&LIMITES);
                        if self.entier(4) == 0 {
                            rayon = self.parmi(&LIMITES);
                        }
                    }
                }
            }
            let t = if self.entier(8) != 0 {
                self.reel(-0.5, 1.5).into()
            } else {
                self.entier(2) as f64
            };
            sortir!(self, loot::premier_contact(a, b, o, rayon));
            sortir!(self, loot::contact_raquette(a, b, o, demi));
            sortir!(self, loot::position(a, b, t), loot::proche(a, o, demi));
        }
    }

    fn mot(&mut self) -> Texte {
        self.parmi(&MOTS).into()
    }
    fn alterer(&mut self, n: &mut Section) {
        match self.entier(12) {
            0 => n.statut = self.mot(),
            1 if !n.portes.is_empty() => {
                let i = if self.entier(2) != 0 {
                    0
                } else {
                    n.portes.len() - 1
                };
                n.portes[i].id = self.mot();
            }
            2 if !n.portes.is_empty() => {
                let i = self.entier(n.portes.len());
                n.portes[i].habillage = self.mot();
            }
            3 if !n.portes.is_empty() => {
                let i = self.entier(n.portes.len());
                n.portes[i].epaisseur = if self.entier(2) != 0 {
                    self.parmi(&HASARDS)
                } else {
                    self.reel(0., 1500.)
                };
            }
            4 if !n.obstacles.is_empty() => {
                let i = self.entier(n.obstacles.len());
                n.obstacles[i].genre = self.mot();
            }
            5 if !n.obstacles.is_empty() => {
                let i = self.entier(n.obstacles.len());
                let o = &mut n.obstacles[i];
                let cote = if self.entier(3) == 0 {
                    &mut o.largeur
                } else if self.entier(2) != 0 {
                    &mut o.hauteur
                } else {
                    &mut o.profondeur
                };
                *cote = if self.entier(4) != 0 {
                    self.reel(0., 2500.)
                } else {
                    self.parmi(&HASARDS)
                };
            }
            6 => {
                n.longueur = if self.entier(4) != 0 {
                    self.reel(300., 9000.)
                } else {
                    self.parmi(&HASARDS)
                };
            }
            7 => n.portes.clear(),
            8 => n.obstacles.clear(),
            9 => n.bonus.clear(),
            10 | 11 => {
                for _ in 0..1 + self.entier(9) {
                    let (id, genre) = (self.mot(), self.mot());
                    let z = if self.entier(12) != 0 {
                        self.reel(0., n.longueur)
                    } else {
                        self.parmi(&HASARDS)
                    };
                    n.bonus.push(Bonus {
                        id,
                        genre,
                        z,
                        ..Bonus::default()
                    });
                }
            }
            _ => {}
        }
    }
    fn regles(&mut self, n: &Section) {
        sortir!(self, cloison::est_prisme(n), cloison::presente(n));
        for c in -2..4 {
            sortir!(self, cloison::dependance(n, c));
        }
        for o in &n.obstacles {
            sortir!(self, cloison::est_brique(o));
        }
        for p in &n.portes {
            sortir!(self, trame::est_habillee(p));
        }
    }
    fn places(&mut self, n: &Section) {
        let longueur = f64::from(n.longueur);
        for _ in 0..12 {
            let x = self.reel(-180., 180.).into();
            let y = self.reel(-180., 180.).into();
            let z = self.reel(0., n.longueur).into();
            sortir!(self, loot::emplacement_libre(n, P { x, y, z }));
            let (x, y) = (0., 0.);
            sortir!(self, loot::emplacement_libre(n, P { x, y, z }));
        }
        let mut essai = |x, y, z| {
            sortir!(self, loot::emplacement_libre(n, P { x, y, z }));
        };
        for e in [0., 1e-9, -1e-9] {
            let milieu = longueur * 0.5;
            for c in [165., -165.] {
                essai(c + e, 0., milieu);
                essai(0., c + e, milieu);
            }
            essai(0., 0., 180. + e);
            essai(0., 0., longueur - 180. + e);
            for g in &n.portes {
                let (z, epaisseur) = (f64::from(g.z), f64::from(g.epaisseur));
                essai(0., 0., z - 68. + e);
                essai(0., 0., z + epaisseur + 68. + e);
                essai(0., 0., z + 40. + 68. + e);
                essai(0., 0., z + 700. + 68. + e);
            }
            for o in &n.obstacles {
                let [l, h, p] = [o.largeur, o.hauteur, o.profondeur].map(f64::from);
                let c = f64::from(o.z) + p * 0.5;
                let r = (l * l + h * h + p * p).sqrt() * 0.5 + 68.;
                essai(0., 0., c - r + e);
                essai(0., 0., c + r + e);
            }
        }
    }
    fn epreuve(&mut self, mut n: Section) {
        let g = self.tirer();
        let section = if self.entier(2) != 0 {
            self.entier(24) as u64
        } else {
            self.tirer()
        };
        self.regles(&n);
        self.places(&n);
        for salle in 0..3 {
            let (index, autre) = (self.tirer(), self.tirer());
            self.section(&syncope::construire(n.clone(), salle, index, autre));
        }
        let [mut a, mut b, mut c, mut d, mut e] = [(); 5].map(|()| n.clone());
        loot::placer(&mut a, g, section);
        self.bonus(&a);
        loot::placer_infini(&mut b, g, section);
        self.bonus(&b);
        for i in [5, 8, 11, self.entier(14) as i32] {
            let largeur = self.parmi(&LARGEURS);
            vitrine::ajouter(&mut c, i, largeur);
            self.bonus(&c);
        }
        if d.portes.last().is_some_and(|p| !p.trous.is_empty()) {
            cloison::ajouter(&mut d);
            self.section(&d);
            self.regles(&d);
            self.places(&d);
        }
        cloison::ajouter_prisme(&mut e);
        self.section(&e);
        self.regles(&e);
        let prochain = self.entier(7);
        trame::adapter(&mut n, prochain);
        self.section(&n);
        self.regles(&n);
    }
    #[rustfmt::skip]
    fn constantes(&mut self) {
        use cloison as c;
        sortir!(self, c::Z, c::EPAISSEUR, c::LARGEUR, c::HAUTEUR, c::CASES, c::NB_CAPSULES, c::CIBLES[0],
            c::CIBLES[1], c::SECTION_PRISME, c::Z_PRISME, c::Y_PRISME, c::PAS_PRISME, c::CASES_PRISME,
            loot::RAYON_OBJET, infini::GRAINE);
        let plans = (-1..500).flat_map(vitrine::composition);
        for c in vitrine::CAPSULES.into_iter().chain(plans) {
            sortir!(self, c.section, *c.nom, *c.genre, c.x, c.y, c.z);
        }
    }
    fn divers(&mut self, tours: usize) {
        self.constantes();
        for _ in 0..tours {
            let mut t = Tirage(self.tirer());
            let n = if self.entier(2) != 0 {
                1 + self.entier(12) as u32
            } else {
                (self.tirer() >> 33) as u32 + 1
            };
            let (a, b) = (self.bornes(), self.bornes());
            let (brut, e, r) = (t.lire(), t.entier(n), t.reel(a, b));
            sortir!(self, brut, e, r, t.0);
            self.trou(&trame::decoupe(a, b, r, a));
        }
        self.contacts(tours * 20);
        let packs = (1..4).map(|n| PackNiveaux::charger(n).expect("épisode livré"));
        let livrees: Vec<_> = packs.flat_map(|p| p.sections).collect();
        for n in &livrees {
            for prochain in 0..7 {
                let mut c = n.clone();
                trame::adapter(&mut c, prochain);
                self.section(&c);
                self.regles(&c);
            }
        }
        for n in &livrees {
            self.epreuve(n.clone());
        }
        for _ in 0..tours / 4 {
            let mut n = if self.entier(2) != 0 {
                livrees[self.entier(livrees.len())].clone()
            } else if self.entier(8) != 0 {
                let (i, g) = (self.tirer() % 300, self.tirer());
                infini::secteur(i, g, self.plateforme)
            } else {
                Section::default()
            };
            for _ in 0..self.entier(8) {
                self.alterer(&mut n);
            }
            self.epreuve(n);
        }
    }
}

fn main() {
    let mut mots = std::env::args().skip(1);
    let plateforme = match mots.next().as_deref() {
        Some("mac") => Plateforme::Mac,
        Some("win") => Plateforme::Windows,
        _ => panic!("mac ou win attendu"),
    };
    let [graine, tours, graines, nombre, isoles] = [(); 5].map(|()| {
        let mot = mots.next().expect("cinq nombres attendus");
        mot.parse::<u64>().expect("nombre")
    });
    let sortie = BufWriter::with_capacity(1 << 20, std::io::stdout().lock());
    let mut banc = Banc {
        graine,
        plateforme,
        sortie,
    };
    banc.divers(tours as usize);
    banc.secteurs(graines, nombre, isoles);
    sortir!(banc, *"fin");
    banc.sortie.flush().expect("fin du flux");
}
