//! Lecture du JSON des GLB avec les règles du module `json` de Python.
//!
//! La dernière clé en double l’emporte, `NaN` et `Infinity` sont admis, un
//! entier reste distinct d’un flottant. Seul l’UTF-8 est pris en charge.

#[derive(Clone, Debug, PartialEq)]
pub enum Valeur {
    Nul,
    Booleen(bool),
    /// Borné à i128, bien au-delà de toute taille de fichier.
    Entier(i128),
    Flottant(f64),
    Texte(String),
    Liste(Vec<Valeur>),
    Objet(Vec<(String, Valeur)>),
}
use Valeur::*;

const PROFONDEUR: usize = 500;

impl Valeur {
    pub fn lire(octets: &[u8]) -> Option<Self> {
        let texte = std::str::from_utf8(octets).ok()?;
        let texte = texte.strip_prefix('\u{feff}').unwrap_or(texte);
        let mut l = Lecteur {
            o: texte.as_bytes(),
            i: 0,
        };
        l.blancs();
        let v = l.valeur(0)?;
        l.blancs();
        (l.i == l.o.len()).then_some(v)
    }
    /// `objet.get(cle)` : `None` si ce n’est pas un objet.
    pub fn champ(&self, cle: &str) -> Option<Option<&Valeur>> {
        let Objet(champs) = self else { return None };
        Some(champs.iter().rev().find(|(c, _)| c == cle).map(|(_, v)| v))
    }
    pub fn exiger(&self, cle: &str) -> Option<&Valeur> {
        self.champ(cle)?
    }
    /// `conteneur[cle]`, indices négatifs et booléens compris.
    pub fn element(&self, cle: &Valeur) -> Option<&Valeur> {
        match (self, cle) {
            (Liste(l), _) => {
                let i = cle.entier()?;
                let i = if i < 0 { i + l.len() as i128 } else { i };
                l.get(usize::try_from(i).ok()?)
            }
            (Objet(_), Texte(t)) => self.exiger(t),
            _ => None,
        }
    }
    /// Une valeur admise comme indice par Python.
    pub fn entier(&self) -> Option<i128> {
        match *self {
            Entier(n) => Some(n),
            Booleen(b) => Some(b.into()),
            _ => None,
        }
    }
    /// Une valeur admise dans un calcul flottant par Python.
    pub fn reel(&self) -> Option<f64> {
        match *self {
            Flottant(f) => Some(f),
            _ => self.entier().map(|n| n as f64),
        }
    }
    /// Égalité numérique de Python : 4, 4.0 et `True` == 1.
    pub fn vaut(&self, n: i128) -> bool {
        match *self {
            Flottant(f) => f == n as f64,
            _ => self.entier() == Some(n),
        }
    }
    pub fn vrai(&self) -> bool {
        match self {
            Nul => false,
            Booleen(b) => *b,
            Entier(n) => *n != 0,
            Flottant(f) => *f != 0.,
            Texte(t) => !t.is_empty(),
            Liste(l) => !l.is_empty(),
            Objet(o) => !o.is_empty(),
        }
    }
}

struct Lecteur<'a> {
    o: &'a [u8],
    i: usize,
}
impl Lecteur<'_> {
    fn blancs(&mut self) {
        while matches!(self.o.get(self.i), Some(b' ' | b'\t' | b'\n' | b'\r')) {
            self.i += 1;
        }
    }
    fn avaler(&mut self, texte: &[u8]) -> bool {
        let oui = self.o[self.i..].starts_with(texte);
        if oui {
            self.i += texte.len();
        }
        oui
    }
    fn valeur(&mut self, profondeur: usize) -> Option<Valeur> {
        if profondeur > PROFONDEUR {
            return None;
        }
        match self.o.get(self.i)? {
            b'"' => {
                self.i += 1;
                self.texte().map(Texte)
            }
            b'{' => {
                self.i += 1;
                self.objet(profondeur)
            }
            b'[' => {
                self.i += 1;
                self.liste(profondeur)
            }
            _ => {
                for (mot, v) in [
                    ("null", Nul),
                    ("true", Booleen(true)),
                    ("false", Booleen(false)),
                    ("NaN", Flottant(f64::NAN)),
                    ("Infinity", Flottant(f64::INFINITY)),
                    ("-Infinity", Flottant(f64::NEG_INFINITY)),
                ] {
                    if self.avaler(mot.as_bytes()) {
                        return Some(v);
                    }
                }
                self.nombre()
            }
        }
    }
    fn liste(&mut self, profondeur: usize) -> Option<Valeur> {
        let mut l = Vec::new();
        self.blancs();
        if self.avaler(b"]") {
            return Some(Liste(l));
        }
        loop {
            l.push(self.valeur(profondeur + 1)?);
            self.blancs();
            if self.avaler(b"]") {
                return Some(Liste(l));
            }
            if !self.avaler(b",") {
                return None;
            }
            self.blancs();
        }
    }
    fn objet(&mut self, profondeur: usize) -> Option<Valeur> {
        let mut champs = Vec::new();
        self.blancs();
        if self.avaler(b"}") {
            return Some(Objet(champs));
        }
        loop {
            if !self.avaler(b"\"") {
                return None;
            }
            let cle = self.texte()?;
            self.blancs();
            if !self.avaler(b":") {
                return None;
            }
            self.blancs();
            champs.push((cle, self.valeur(profondeur + 1)?));
            self.blancs();
            if self.avaler(b"}") {
                return Some(Objet(champs));
            }
            if !self.avaler(b",") {
                return None;
            }
            self.blancs();
        }
    }
    fn chiffres(&mut self) -> bool {
        let debut = self.i;
        while self.o.get(self.i).is_some_and(u8::is_ascii_digit) {
            self.i += 1;
        }
        self.i > debut
    }
    fn nombre(&mut self) -> Option<Valeur> {
        let debut = self.i;
        self.avaler(b"-");
        if !self.avaler(b"0") && !self.chiffres() {
            return None;
        }
        let mut flottant = false;
        let mut fin = self.i;
        if self.avaler(b".") && self.chiffres() {
            flottant = true;
            fin = self.i;
        }
        self.i = fin;
        if self.avaler(b"e") || self.avaler(b"E") {
            let _ = self.avaler(b"+") || self.avaler(b"-");
            if self.chiffres() {
                flottant = true;
                fin = self.i;
            }
        }
        self.i = fin;
        let texte = std::str::from_utf8(&self.o[debut..fin]).ok()?;
        if flottant {
            return texte.parse().ok().map(Flottant);
        }
        // Python refuse de convertir plus de 4300 chiffres.
        if texte.trim_start_matches('-').len() > 4300 {
            return None;
        }
        let borne = if texte.starts_with('-') {
            i128::MIN
        } else {
            i128::MAX
        };
        Some(Entier(texte.parse().unwrap_or(borne)))
    }
    fn hexa(&mut self) -> Option<u16> {
        let chiffres = self.o.get(self.i..self.i + 4)?;
        if !chiffres.iter().all(u8::is_ascii_hexdigit) {
            return None;
        }
        self.i += 4;
        u16::from_str_radix(std::str::from_utf8(chiffres).ok()?, 16).ok()
    }
    fn texte(&mut self) -> Option<String> {
        let mut t = Vec::new();
        loop {
            let octet = *self.o.get(self.i)?;
            self.i += 1;
            match octet {
                b'"' => return String::from_utf8(t).ok(),
                b'\\' => {
                    let c = *self.o.get(self.i)?;
                    self.i += 1;
                    let c = match c {
                        b'"' | b'\\' | b'/' => c.into(),
                        b'b' => '\u{8}',
                        b'f' => '\u{c}',
                        b'n' => '\n',
                        b'r' => '\r',
                        b't' => '\t',
                        b'u' => self.unicode()?,
                        _ => return None,
                    };
                    t.extend_from_slice(c.encode_utf8(&mut [0; 4]).as_bytes());
                }
                0..=31 => return None,
                _ => t.push(octet),
            }
        }
    }
    /// Un demi-codet isolé, admis par Python, devient U+FFFD.
    fn unicode(&mut self) -> Option<char> {
        let haut = self.hexa()?;
        if (0xd800..0xdc00).contains(&haut) {
            let retour = self.i;
            if self.avaler(b"\\u")
                && let Some(bas) = self.hexa()
                && let Some(Ok(c)) = char::decode_utf16([haut, bas]).next()
            {
                return Some(c);
            }
            self.i = retour;
        }
        Some(char::from_u32(haut.into()).unwrap_or('\u{fffd}'))
    }
}

#[cfg(test)]
mod essais {
    use super::*;
    #[test]
    fn regles_de_python() {
        let v =
            Valeur::lire(br#" {"a":1,"a":[true,-2,4.0,"\u00e9\ud83d\ude00"],"b":NaN} "#).unwrap();
        let a = v.exiger("a").unwrap();
        assert_eq!(a.element(&Entier(-1)), Some(&Texte("é😀".into())));
        assert_eq!(a.element(&Entier(-5)), None);
        assert!(a.element(&Entier(0)).unwrap().vaut(1));
        assert!(a.element(&Entier(2)).unwrap().vaut(4));
        for faux in [
            "",
            "01",
            "1.",
            "[1,]",
            "{\"a\":1,}",
            "\"\t\"",
            "{} x",
            "\"\\x\"",
            "-",
        ] {
            assert_eq!(Valeur::lire(faux.as_bytes()), None, "{faux}");
        }
        assert_eq!(Valeur::lire("[".repeat(100_000).as_bytes()), None);
    }
}
