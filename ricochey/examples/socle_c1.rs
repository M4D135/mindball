//! Socle de C1, côté Rust de `controles/socle-c1.cpp` : même tirage, mêmes
//! calculs et même flux binaire. Lancer `controles/comparer-socle.sh`.
use ricochey::nombres::*;
use ricochey::pilote::{Etat, piloter};
use ricochey::portes::{self, Trou as Regles};
use ricochey::types::*;
use ricochey::volumes::{self, P};
use ricochey::{bonus, maillage, matieres, mobiles, reglages};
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
valeurs!(i32, u32, i64);
// Le signe et la charge d'un NaN calculé ne sont fixés ni par C++ ni par Rust :
// les deux côtés écrivent alors le même NaN. Rien d'autre n'est ramené.
macro_rules! reels {
    ($($t:ident),*) => {$(
        impl Valeur for $t {
            fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
                let bits = if self.is_nan() { $t::NAN.to_bits() } else { self.to_bits() };
                f.write_all(&bits.to_le_bytes())
            }
        }
        impl Valeur for Brut<$t> {
            fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
                f.write_all(&self.0.to_le_bytes())
            }
        }
    )*};
}
/// Tous les bits, NaN compris : pour les fonctions qui choisissent un argument.
struct Brut<T>(T);
reels!(f32, f64);
impl Valeur for bool {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        f.write_all(&[u8::from(*self)])
    }
}
impl Valeur for str {
    fn ecrire(&self, f: &mut dyn Write) -> std::io::Result<()> {
        (self.len() as i32).ecrire(f)?;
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
        let c = [self.r, self.v, self.b, self.a];
        c.iter().try_for_each(|x| x.ecrire(f))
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

/// Tirages propres à chaque type réel.
trait Tire: Reel {
    const MANTISSE: u32;
    const DEMI: u64;
    const BIAIS: u64;
    fn de_bits(b: u64) -> Self;
    fn bits(self) -> u64;
    fn de(x: f64) -> Self;
    fn oppose(self) -> Self;
}
macro_rules! tire {
    ($t:ident, $b:ident, $m:expr, $d:expr, $i:expr) => {
        impl Tire for $t {
            const MANTISSE: u32 = $m;
            const DEMI: u64 = $d;
            const BIAIS: u64 = $i;
            fn de_bits(b: u64) -> Self {
                $t::from_bits(b as $b)
            }
            fn bits(self) -> u64 {
                self.to_bits() as u64
            }
            fn de(x: f64) -> Self {
                x as $t
            }
            fn oppose(self) -> Self {
                -self
            }
        }
    };
}
tire!(f32, u32, 23, 64, 127);
tire!(f64, u64, 52, 512, 1023);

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
    fn reel64(&mut self, a: f32, b: f32) -> f64 {
        self.reel(a, b).into()
    }
    fn voisin<T: Tire>(&mut self, x: T) -> T {
        let pas = self.tirer() % 3;
        T::de_bits(x.bits().wrapping_add(pas).wrapping_sub(1))
    }
    fn hasard<T: Tire>(&mut self) -> T {
        let r = self.tirer();
        let demi = |n: i32| T::de(f64::from((r % 4001) as i32 - n) * 0.5);
        match self.tirer() % 8 {
            0 | 1 => T::de_bits(r),
            2 => {
                let (m, max) = (T::MANTISSE, 2 * T::BIAIS + 1);
                let bits = [
                    0,
                    1,
                    (1 << m) - 1,
                    1 << m,
                    T::de(0.5).bits(),
                    T::de(1.).bits(),
                    T::de(2.).bits(),
                    (T::BIAIS + T::DEMI) << m,
                    (T::BIAIS - T::DEMI) << m,
                    (max << m) - 1,
                    max << m,
                    max << m | 1 << (m - 1),
                    T::de(2147483648.).bits(),
                    T::de(1e-8).bits(),
                    T::de(1e-4).bits(),
                    T::de(3.).bits(),
                ];
                let x = self.voisin(T::de_bits(bits[(r % 16) as usize]));
                if (r >> 32) & 1 != 0 { x.oppose() } else { x }
            }
            3 => demi(2000),
            4 => self.voisin(demi(1999)),
            5 => T::de((r as i32).into()) * T::de(1. / 65536.),
            _ => T::de((r as i32).into()) * T::de(1. / 1073741824.),
        }
    }
    fn proche<T: Tire>(&mut self, x: T) -> T {
        match self.tirer() % 4 {
            0 => self.hasard(),
            1 => x.oppose() * T::de(((self.tirer() % 65) as i32 - 32).into()) * T::de(0.125),
            2 => x,
            _ => x * T::de(((self.tirer() % 65) as i32).into()) * T::de(0.0625),
        }
    }
    fn mot(&mut self, choix: &[&str]) -> String {
        let mut r = choix[self.entier(choix.len())].as_bytes().to_vec();
        if self.entier(2) != 0 {
            for c in &mut r {
                if self.entier(2) != 0 && c.is_ascii_alphabetic() {
                    *c ^= 32;
                }
            }
        }
        if self.entier(12) == 0 && !r.is_empty() {
            let c = b" _-xz"[self.entier(5)];
            let i = self.entier(r.len());
            if r[i].is_ascii() {
                r[i] = c;
            }
        }
        String::from_utf8(r).expect("mot en UTF-8")
    }
    fn melange(&mut self, morceaux: &[&str], max: usize) -> String {
        let n = self.entier(max + 1);
        (0..n)
            .map(|_| morceaux[self.entier(morceaux.len())])
            .collect()
    }
}

macro_rules! nombres {
    ($nom:ident, $t:ident, |$b:ident, $x:ident, $y:ident, $u:ident| $propre:block) => {
        fn $nom($b: &mut Banc, n: usize) {
            for i in 0..n {
                let a = $b.hasard::<$t>();
                let b = $b.proche(a);
                let c = $b.proche(b);
                let t = if i % 4 != 0 {
                    ((($b.tirer() % 49) as i32 - 8) as $t) * 0.03125
                } else {
                    $b.hasard()
                };
                sortir!($b, Brut(max(a, b)), Brut(min(a, b)), Brut(borner(a, b, c)));
                sortir!($b, Brut(max_std(a, b)), Brut(min_std(a, b)));
                sortir!($b, lerp_simple(a, b, t), lerp_std(a, b, t));
                sortir!($b, hypot3(a, b, c), smoothstep(a, b, c));
                sortir!($b, smoothstep(0., 1., t));
                sortir!($b, arrondi_i32(a), plancher_i32(a), plafond_i32(a));
                sortir!($b, presque_nul(a));
                // Fonctions laissées à la bibliothèque standard.
                sortir!($b, a.fract(), a % b, a.round(), a.round() as i64);
                sortir!($b, a.floor(), a.trunc(), a.to_radians(), a.hypot(b));
                sortir!($b, a.sqrt(), a.copysign(b), a.abs(), a.is_finite());
                sortir!($b, a.sin(), b.cos(), t.exp(), a.abs().powf(t));
                sortir!($b, a.log2(), a.atan2(b), t.tan(), t.tanh(), a.atan());
                let (sinus, cosinus) = sinus_cosinus(c);
                sortir!($b, sinus, cosinus);
                let ($x, $y, $u) = (a, b, t);
                $propre
            }
        }
    };
}
nombres!(nombres32, f32, |s, a, b, t| {
    sortir!(s, arrondi_f32(a), a.floor(), 2f32.powf(t), 110f32.powf(t));
    let (x, y) = (s.tirer() as u32, s.tirer() as u32);
    sortir!(s, combiner(x, y));
    // Promotions mêlées : b - a reste en simple précision.
    let ecart = f64::from(b - a);
    let (a, b) = (f64::from(a), f64::from(b));
    let d = s.proche(a);
    sortir!(s, max(a, d), min(d, b), borner(d, a, b));
    sortir!(s, lerp_std(a, b, d), hypot3(a, b, d), a + ecart * d);
});
nombres!(nombres64, f64, |s, a, _b, _t| {
    sortir!(s, arrondi_i64(a), a.floor());
});

fn vecteurs(s: &mut Banc, n: usize) {
    for _ in 0..n {
        let (ax, ay) = (s.hasard(), s.hasard());
        let a = V::new(ax, ay);
        let (bx, by) = (s.proche(ax), s.proche(ay));
        let b = V::from([bx, by]);
        let k: f64 = s.hasard();
        sortir!(s, a + b, a - b, a * k, a * k, a / k);
        sortir!(s, a.norme2(), a.norme(), (a - b).norme());
        sortir!(s, a.limite(k), a.limite(1.), a.tourne(k));
        sortir!(s, a.presque_nul(), a == b, lerp_simple(a, b, k));
        let mut c = a;
        c += b;
        c *= k;
        c -= a;
        sortir!(s, V::from(bonus::Plan::from(c)));
    }
}

fn couleurs(s: &mut Banc, n: usize) {
    for h in 0..=255 {
        for sat in 0..=255 {
            for v in 0..=255 {
                let c = Couleur::hsv8(h, sat, v);
                sortir!(s, c.r, c.v, c.b);
            }
        }
    }
    sortir!(s, Couleur::BLANC, Couleur::default());
    for i in 0..=255u8 {
        let c = [i, 255 - i, i.wrapping_mul(7), i.wrapping_mul(31)];
        sortir!(s, Couleur::srgb8(c));
        let texte = format!("#{:02x}{:02X}{:02x}", c[0], c[1], c[2]);
        sortir!(s, Couleur::hexa(&texte).unwrap_or(Couleur::BLANC));
    }
    let repli = Couleur::new(0.1, 0.2, 0.3, 0.4);
    for i in 0..n {
        let mut t = s.melange(&[" ", "\t", "\n", "\r"], if i % 3 != 0 { 0 } else { 2 });
        t += if s.entier(2) != 0 { "#" } else { "" };
        t += if s.entier(9) != 0 { "" } else { "#" };
        let longueur = if s.entier(4) != 0 { 6 } else { s.entier(9) };
        while t.len() < longueur + 1 {
            if s.entier(12) != 0 {
                t.push(b"0123456789abcdefABCDEF"[s.entier(22)].into());
            } else {
                t += &s.melange(&["g", "Z", "@", "/", ":", "_", "é", " ", "-", "~"], 1);
            }
        }
        if s.entier(8) == 0 {
            t += " \n";
        }
        sortir!(s, *t, Couleur::hexa(&t).unwrap_or(repli));
    }
    for i in 0..n {
        let quelconque = |s: &mut Banc, pas: usize, a: f32, b: f32| {
            if i % pas != 0 {
                s.reel(a, b)
            } else {
                s.hasard()
            }
        };
        let theme = Theme {
            teinte: quelconque(s, 8, -3., 3.),
            saturation: quelconque(s, 5, -0.2, 1.3),
            ..Theme::default()
        };
        let valeur = quelconque(s, 7, -0.2, 1.3);
        sortir!(s, theme.couleur(valeur), theme.couleur(1.));
    }
}

fn textes(s: &mut Banc, n: usize) {
    let lettre = |c: u8| char::from(c).to_string();
    for a in 0..=255 {
        for b in 0..=255 {
            sortir!(s, est(&lettre(a), &lettre(b)));
        }
    }
    for _ in 0..n {
        let a = s.mot(&["rect", "sphere", "move_ab", "Édredon", "", "x"]);
        let b = s.mot(&["rect", "sphere", "move_ab", "édredon", "", "x"]);
        sortir!(s, *a, est(&a, &b));
    }
}

fn matiere(s: &mut Banc, m: &matieres::Matiere) {
    sortir!(s, *m.nom, m.teinte, m.influence_theme, m.motif, m.rugosite);
    sortir!(s, m.metal, m.emission, m.reflexion_sonore, m.fondamentale);
    sortir!(s, m.harmonique, m.bruit, m.extinction, m.chute);
}
#[rustfmt::skip]
const NOMS: [&str; 38] = [
    "riveted_steel", "brushed_steel", "rusted_steel", "oak_planks", "walnut_planks", "bamboo_slats",
    "stained_glass", "mosaic_glass", "neon_liquid", "glazed_brick", "led_tiles", "gold_foil", "molten_gold",
    "gold_plaster", "chrome_panels", "ceramic_pearl", "wet_concrete", "copper_patina", "carbon_fiber",
    "obsidian_mirror", "fer", "acier", "metal", "rouille", "bois", "verre", "mosaique", "brique", "or", "chrome",
    "beton", "cuivre", "carbone", "plein", "auto", "", "béton", "inconnu",
];
fn catalogue(s: &mut Banc, n: usize) {
    for m in &matieres::MATIERES {
        sortir!(s, *m.nom);
    }
    for nom in NOMS {
        matiere(s, matieres::resoudre(nom));
        for k in -60..200 {
            sortir!(s, *matieres::effective(nom, k).nom);
        }
    }
    for i in 0..n {
        let mut t = s.mot(&NOMS).into_bytes();
        for c in &mut t {
            if *c == b'_' && s.entier(3) == 0 {
                *c = if s.entier(2) != 0 { b'-' } else { b' ' };
            }
        }
        let t = String::from_utf8(t).expect("nom en UTF-8");
        let max = if s.entier(3) != 0 { 0 } else { 2 };
        let avant = s.melange(&[" ", "\t", "\r", "\n", "-"], max);
        let max = if s.entier(3) != 0 { 0 } else { 2 };
        let apres = s.melange(&[" ", "\t", "\r", "\n", "\u{b}", "_"], max);
        let t = avant + &t + &apres;
        let k = if i % 9 != 0 {
            s.entier(400) as i32 - 150
        } else if i % 2 != 0 {
            i32::MAX - s.entier(99) as i32
        } else {
            -i32::MAX + s.entier(99) as i32
        };
        sortir!(s, *t);
        matiere(s, matieres::resoudre(&t));
        // L'habillage et le rang de la porte, sans effet dans l'original.
        s.tirer();
        s.tirer();
        sortir!(s, *matieres::effective(&t, k).nom);
    }
}

fn reglages(s: &mut Banc) {
    let r = reglages::Reglages::default();
    sortir!(s, r.musique, r.effets, r.sensibilite, r.langue);
    sortir!(s, reglages::SENSIBILITE_MIN, reglages::SENSIBILITE_MAX);
    sortir!(s, gabarit::DEMI_RAQUETTE, gabarit::TRAIT_RAQUETTE);
    sortir!(s, gabarit::EPAISSEUR_RAQUETTE, gabarit::OPACITE_VERRE);
    sortir!(s, gabarit::RAYON_BILLE);
    for p in -50..=1000 {
        let effets = reglages::depuis_pourcent(p);
        sortir!(s, effets, reglages::en_pourcent(effets));
        let sensibilite = s.reel(-1., 4.);
        sortir!(s, reglages::en_pourcent(sensibilite));
    }
}

#[rustfmt::skip]
fn champs(s: &mut Banc, h: &Trou) {
    sortir!(s, *h.forme, *h.mode, *h.axe, h.rotation, h.x, h.y, h.largeur, h.hauteur, h.periode,
        h.amplitude, h.phase, h.ouverture, h.fermeture, h.transition, h.contour);
}
#[rustfmt::skip]
fn defauts(s: &mut Banc) {
    champs(s, &Trou::default());
    let p = Porte::default();
    sortir!(s, *p.id, *p.habillage, *p.couleur, p.z, p.x, p.y, p.largeur, p.hauteur, p.epaisseur,
        p.vies, p.opaque, p.cassable, p.trous.len() as i32);
    let o = Obstacle::default();
    sortir!(s, *o.id, *o.genre, *o.mode, *o.forme, *o.butin, *o.couleur, o.z, o.x, o.y, o.x2, o.y2,
        o.largeur, o.hauteur, o.profondeur, o.amplitude, o.vitesse, o.phase, o.angle, o.rotation_x,
        o.rotation_y, o.trajet, o.pause, o.vies, o.cube, o.verrouille, o.cassable);
    let b = Bonus::default();
    sortir!(s, *b.id, *b.genre, b.z, b.x, b.y);
    let a = Aimant::default();
    sortir!(s, *a.id, a.z, a.cote, a.x, a.y, a.rotation_x, a.rotation_y, a.rotation_z, a.taille,
        a.epaisseur, a.portee, a.force, a.verrouille);
    let f = Arrivee::default();
    sortir!(s, *f.id, f.z, f.verrouillee);
    let n = Section::default();
    sortir!(s, *n.nom, *n.statut, *n.orientation, *n.conseil, n.temps_auteur, n.longueur);
    let t = &n.theme;
    sortir!(s, t.teinte, t.saturation, t.valeur, t.arc_en_ciel, *t.sol, *t.lumiere, *t.mur,
        t.atelier_musical, t.galerie_abyssale, t.atelier_magnetique, t.arcade_fantome);
    sortir!(s, n.portes.len() as i32, n.obstacles.len() as i32, n.bonus.len() as i32,
        n.aimants.len() as i32, n.arrivees.len() as i32);
}

#[rustfmt::skip]
fn trou(s: &mut Banc) -> Trou {
    let forme = s.mot(&["rect", "rectangle", "round", "triangle", "losange", "diamond", "circle", "ellipse",
        "", "autre"]);
    let mode = s.mot(&["fixed", "hole", "elevator", "iris", "slider", "slide", "double_guillotine", "grow",
        "porte", "door", ""]);
    let axe = s.mot(&["x", "y", "", "z"]);
    Trou {
        forme: forme.into(), mode: mode.into(), axe: axe.into(),
        rotation: if s.entier(3) != 0 { s.reel(-360., 360.) } else { 0. },
        x: s.reel(-375., 375.), y: s.reel(-510., 510.),
        largeur: s.reel(1., 990.), hauteur: s.reel(1., 990.),
        periode: if s.entier(9) != 0 { s.reel(0.1, 4.) } else { 0. },
        amplitude: s.reel(0., 400.), phase: s.reel(-10., 10.),
        ouverture: s.reel(-1., 4.), fermeture: s.reel(-1., 3.), transition: s.reel(-0.5, 2.),
        contour: s.entier(5) < 2,
    }
}
#[rustfmt::skip]
fn obstacle(s: &mut Banc) -> Obstacle {
    let mut o = Obstacle {
        genre: s.mot(&["block", "brique-prisme", "bumper", "drone"]).into(),
        mode: s.mot(&["fixed", "move_ab", "move_x", "move_y"]).into(),
        forme: s.mot(&["box", "sphere", "cylinder", "cone", "pyramid"]).into(),
        x: s.reel(-375., 375.), y: s.reel(-510., 510.), x2: s.reel(-500., 500.), y2: s.reel(-500., 500.),
        largeur: s.reel(10., 500.), hauteur: s.reel(10., 500.), profondeur: s.reel(10., 500.),
        amplitude: s.reel(-50., 400.), vitesse: s.reel(-1., 3.), phase: s.reel(-10., 10.),
        ..Obstacle::default()
    };
    if s.entier(3) != 0 {
        o.angle = s.reel(-200., 200.);
        o.rotation_x = s.reel(-200., 200.);
        o.rotation_y = s.reel(-200., 200.);
    }
    o.trajet = s.reel(-1., 5.);
    o.pause = s.reel(-1., 1.);
    o
}
fn ecran(i: usize) -> V {
    if i.is_multiple_of(2) {
        V::new(640., 360.)
    } else {
        V::new(360., 480.)
    }
}
fn point(x: f64, y: f64, z: f64) -> P {
    P { x, y, z }
}
fn conversions(s: &mut Banc, n: usize) {
    for i in 0..n {
        let h = trou(s);
        let d = ecran(i);
        let t = s.reel(-2., 180.);
        champs(s, &h.avec(portes::adapter((&h).into(), d)));
        let e = portes::ouvrir((&h).into(), t, d);
        champs(s, &h.avec(e));
        sortir!(s, portes::centre(e), portes::rayon_coin(e));
        let p = V::new(s.reel64(-500., 500.), s.reel64(-500., 500.));
        for r in [0., 21., 42.] {
            sortir!(s, portes::admet(Regles::from(&h), p, r));
            sortir!(s, portes::admet(e, p, r));
        }
        let o = obstacle(s);
        let regles = portes::Obstacle::from(&o);
        let c = portes::deplacer(regles, t, d);
        sortir!(s, c, portes::contient(regles, t, d, p, 40.));
        let (ex, ey, ez) = (s.reel64(-1., 1.), s.reel64(-1., 1.), s.reel64(-600., 600.));
        let (fx, fy) = (s.reel64(-300., 300.), s.reel64(-300., 300.));
        let fz = s.reel64(-600., 600.);
        let (taille, rotation) = (o.taille(), o.rotation());
        let a = point(c.x + ex * taille.x, c.y + ey * taille.y, ez);
        let l = volumes::local(point(c.x, c.y, 20.), taille, rotation, a);
        sortir!(s, l.x, l.y, l.z);
        let r = mobiles::sphere(mobiles::Entree {
            o: o.balaye(),
            monde: d,
            z_centre: 20.,
            taille,
            rotation,
            a,
            b: point(c.x + fx, c.y + fy, fz),
            t0: t.into(),
            t1: f64::from(t) + 0.05,
            debut: 0.,
            fin: 1.,
            fixe: o.mode == "fixed",
            autoriser_fixe: false,
        });
        sortir!(s, r.touche, r.intervalles, r.incertain);
        if r.touche {
            sortir!(s, r.fraction, r.temps, r.centre);
        }
        if i % 16 != 0 {
            continue;
        }
        let mut trous = vec![h.percage()];
        if i % 32 != 0 {
            trous.push(trou(s).percage());
        }
        let epaisseur = s.reel(20., 300.);
        let m = maillage::maillage(d.x as f32, d.y as f32, epaisseur, &trous);
        sortir!(s, m.len() as i32);
        for x in m.iter().flat_map(|v| [v.p, v.n, v.t]).flatten() {
            sortir!(s, x);
        }
    }
}

#[rustfmt::skip]
const BONUS: [&str; 17] = [
    "life", "bigger", "smaller", "x2", "shield", "fog", "glue", "slow", "fast", "pierce", "multi", "twin",
    "ganja", "realite-rouge", "realite-bleue", "", "autre",
];
fn charges(s: &mut Banc, n: usize) {
    for _ in 0..n {
        let b = Bonus {
            genre: s.mot(&BONUS).into(),
            x: s.reel(-300., 300.),
            y: s.reel(-300., 300.),
            z: s.reel(0., 14000.),
            ..Bonus::default()
        };
        let o = b.objet(false);
        sortir!(s, o.x, o.y, o.z, i32::from(o.genre));
    }
    for i in 0..n {
        let a = Aimant {
            x: s.reel(-300., 300.),
            y: s.reel(-300., 300.),
            z: s.reel(0., 14000.),
            cote: s.entier(6) as i32 - 1,
            portee: if i % 5 != 0 {
                s.reel(-10., 400.)
            } else {
                s.hasard()
            },
            force: s.reel(-900., 900.),
            ..Aimant::default()
        };
        let a = bonus::Aimant::from(&a);
        sortir!(s, a.x, a.y, a.z, a.cote, a.portee, a.force);
    }
}

fn conduite(s: &mut Banc, n: usize) {
    for i in 0..n {
        let mut section = Section {
            longueur: s.reel(4800., 14400.),
            ..Section::default()
        };
        let mut z = s.reel(300., 1200.);
        for _ in 0..s.entier(5) {
            let mut p = Porte {
                z,
                ..Porte::default()
            };
            z += s.reel(400., 2500.);
            p.x = s.reel(-60., 60.);
            p.y = s.reel(-60., 60.);
            p.trous = (0..s.entier(4)).map(|_| trou(s)).collect();
            section.portes.push(p);
        }
        for _ in 0..s.entier(3) {
            section.aimants.push(Aimant {
                z: s.reel(0., 8000.),
                x: s.reel(-300., 300.),
                y: s.reel(-300., 300.),
                portee: s.reel(0., 500.),
                force: s.reel(-2000., 2000.),
                ..Aimant::default()
            });
        }
        let e = Etat {
            niveau: s.entier(60) as i32,
            tick: s.entier(20000) as i64,
            renvois: s.entier(90) as i32,
            balle: V::new(s.reel64(-0.92, 0.92), s.reel64(-0.78, 0.78)),
            vitesse_balle: V::new(s.reel64(-1.7, 1.7), s.reel64(-1.4, 1.4)),
            distance: s.reel64(0., 6000.),
            profondeur: s.reel(0., if i % 3 != 0 { 2000. } else { 55. }),
            vitesse_profondeur: s.reel(620., 3000.) * if i % 4 != 0 { -1. } else { 1. },
            vitesse: s.reel(0., 650.),
            reste: s.reel(0., 140.),
            bonus: s.reel(0.5, 1.5),
            mode: 0,
        };
        let c = piloter(&e, &section, ecran(i), V::NUL, 1. / 120.);
        sortir!(s, c.x, c.y, c.avance, c.turbo);
    }
}

/// Cas déterministes du palier A : slider unique évalué en double au bord
/// de la paroi, et bande de prise à l'arrêt en Infini.
fn conduite_palier_a(s: &mut Banc) {
    for infini in 0..2 {
        for ecran in 0..2 {
            for axe in 0..2 {
                for forme in 0..2 {
                    for borne_x in 0..3 {
                        for borne_y in 0..3 {
                            for vitesse in 0..2 {
                                let mut section = Section {
                                    longueur: 14400.,
                                    ..Section::default()
                                };
                                let mut g = Porte {
                                    z: 1200.,
                                    ..Porte::default()
                                };
                                let mut h = Trou {
                                    forme: if forme == 1 { "triangle" } else { "rect" }.into(),
                                    mode: "slider".into(),
                                    axe: if axe == 1 { "y" } else { "x" }.into(),
                                    largeur: 400.,
                                    hauteur: 400.,
                                    periode: if axe == 1 { 0. } else { 3.4 },
                                    amplitude: 100.,
                                    phase: if axe == 1 { -1. } else { 2. },
                                    ..Trou::default()
                                };
                                h.x = 0.;
                                h.y = 0.;
                                g.trous = vec![h];
                                section.portes = vec![g];
                                let demi = if ecran == 1 {
                                    V::new(360., 480.)
                                } else {
                                    V::new(640., 360.)
                                };
                                let e = Etat {
                                    niveau: 7,
                                    tick: 1000,
                                    renvois: 3,
                                    balle: V::new(
                                        match borne_x {
                                            0 => 0.,
                                            1 => 0.92,
                                            _ => -0.92,
                                        },
                                        match borne_y {
                                            0 => 0.,
                                            1 => 0.78,
                                            _ => -0.78,
                                        },
                                    ),
                                    distance: 1000.,
                                    profondeur: 100.,
                                    vitesse_profondeur: -1200.,
                                    vitesse: if vitesse == 1 { 100. } else { 0. },
                                    reste: 60.,
                                    bonus: 1.,
                                    mode: if infini == 1 { 3 } else { 0 },
                                    ..Default::default()
                                };
                                let c = piloter(&e, &section, demi, V::NUL, 1. / 120.);
                                sortir!(s, c.x, c.y, c.avance, c.turbo);
                            }
                        }
                    }
                }
            }
        }
    }
    for axe in 0..2 {
        let mut section = Section {
            longueur: 14400.,
            ..Section::default()
        };
        let mut g = Porte {
            z: 1200.,
            ..Porte::default()
        };
        let h = Trou {
            forme: "rect".into(),
            mode: "slide".into(),
            axe: if axe == 1 { "y" } else { "x" }.into(),
            largeur: 400.,
            hauteur: 400.,
            periode: 3.4,
            amplitude: 100.,
            phase: 2.,
            ..Trou::default()
        };
        g.trous = vec![h];
        section.portes = vec![g];
        let e = Etat {
            distance: 1000.,
            profondeur: 100.,
            vitesse_profondeur: -1200.,
            balle: V::new(0.92, 0.78),
            reste: 60.,
            bonus: 1.,
            mode: 3,
            ..Default::default()
        };
        let c = piloter(&e, &section, V::new(462., 260.), V::NUL, 1. / 120.);
        sortir!(s, c.x, c.y, c.avance, c.turbo);
    }
}

/// Tous les triplets de valeurs limites, sans tirage.
macro_rules! triplets {
    ($s:expr, $t:ident) => {{
        const HAUT: $t = <$t as Reel>::SEUIL;
        const BAS: $t = 1. / HAUT;
        const INF: $t = $t::INFINITY;
        #[rustfmt::skip]
        let v: [$t; 26] = [
            0., -0., 1., -1., 0.5, 2., 3., -3., 1e-4, 1e-8, 1. + $t::EPSILON, 1. - $t::EPSILON / 2.,
            HAUT, -HAUT, HAUT.next_up(), HAUT.next_down(), BAS, BAS.next_up(), BAS.next_down(),
            $t::MAX, $t::MIN, $t::MIN_POSITIVE, $t::from_bits(1), INF, -INF, $t::NAN,
        ];
        for a in v {
            for b in v {
                for c in v {
                    sortir!($s, Brut(max(a, b)), Brut(min(a, b)), Brut(borner(a, b, c)));
                    sortir!($s, Brut(max_std(a, b)), Brut(min_std(a, b)));
                    sortir!($s, lerp_simple(a, b, c), lerp_std(a, b, c));
                    sortir!($s, hypot3(a, b, c), smoothstep(a, b, c));
                }
            }
        }
    }};
}
/// Place chaque caractère de U+0000 à U+00FF devant ou à la place de chaque
/// caractère du texte.
fn alterer(texte: &str, lettre: char, mut f: impl FnMut(String)) {
    for i in 0..=texte.len() {
        for n in 0..2 {
            if i + n <= texte.len() {
                f(format!("{}{lettre}{}", &texte[..i], &texte[i + n..]));
            }
        }
    }
}
fn limites(s: &mut Banc) {
    triplets!(s, f32);
    triplets!(s, f64);
    // Demis de l'arrondi sur un octet et leurs deux voisins.
    for k in -300..600 {
        for pas in [u32::MAX, 0, 1] {
            let x = f32::from_bits(((k as f32 + 0.5) / 255.).to_bits().wrapping_add(pas));
            let theme = |teinte, saturation| Theme {
                teinte,
                saturation,
                ..Theme::default()
            };
            sortir!(s, theme(x, 0.75).couleur(0.5));
            sortir!(s, theme(0.3, x).couleur(0.5), theme(0.3, x).couleur(x));
        }
    }
    let repli = Couleur::new(0.1, 0.2, 0.3, 0.4);
    for lettre in (0..=255).map(char::from) {
        for nom in ["or", "gold_foil", "auto"] {
            alterer(nom, lettre, |t| {
                sortir!(s, *matieres::resoudre(&t).nom);
                sortir!(s, *matieres::effective(&t, 7).nom);
            });
        }
        for couleur in ["#1a2B3c", "1a2B3c", "1a2B"] {
            alterer(couleur, lettre, |t| {
                sortir!(s, Couleur::hexa(&t).unwrap_or(repli));
            });
        }
    }
    for k in -3000..3000 {
        sortir!(s, *matieres::effective("", k).nom);
    }
}

fn main() {
    let graine = std::env::args().nth(1);
    let graine = graine.map_or(54, |g| g.parse().expect("graine entière"));
    let sortie = BufWriter::with_capacity(1 << 20, std::io::stdout().lock());
    let mut s = Banc { graine, sortie };
    nombres32(&mut s, 400_000);
    nombres64(&mut s, 400_000);
    vecteurs(&mut s, 200_000);
    couleurs(&mut s, 200_000);
    textes(&mut s, 20_000);
    catalogue(&mut s, 100_000);
    reglages(&mut s);
    defauts(&mut s);
    conversions(&mut s, 60_000);
    charges(&mut s, 20_000);
    conduite(&mut s, 60_000);
    conduite_palier_a(&mut s);
    limites(&mut s);
    s.sortie.flush().expect("fin du flux");
}
