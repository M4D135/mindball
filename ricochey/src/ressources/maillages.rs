//! Maillages FERRO tirés des GLB, d’après `moteur/maillages.py`.
//!
//! Huit f32 par sommet : position en mètres, 0, normale, 0. Les triangles sont
//! développés sans indices. GLB : +Y vers le haut ; FERRO : Y vers le bas.
use super::json::Valeur;

pub const NOMS: [&str; 12] = [
    "Ball",
    "Cylinder",
    "Cone",
    "Pyramid",
    "Brick",
    "MagnetBody",
    "MagnetTips",
    "Bumper",
    "PickupLife",
    "PickupShield",
    "PickupX2",
    "PickupGeneric",
];
/// Un triangle : trois sommets de 32 octets.
pub const TRIANGLE: usize = 96;

/// Type d’une composante, avec la distinction entier / flottant de Python.
#[derive(Clone, Copy, PartialEq)]
enum Format {
    U8,
    U16,
    U32,
    F32,
}
impl Format {
    fn taille(self) -> usize {
        match self {
            Format::U8 => 1,
            Format::U16 => 2,
            Format::U32 | Format::F32 => 4,
        }
    }
    fn lire(self, o: &[u8]) -> f64 {
        match self {
            Format::U8 => o[0].into(),
            Format::U16 => u16::from_le_bytes([o[0], o[1]]).into(),
            Format::U32 => u32::from_le_bytes([o[0], o[1], o[2], o[3]]).into(),
            Format::F32 => f32::from_le_bytes([o[0], o[1], o[2], o[3]]).into(),
        }
    }
}

struct Accesseur {
    format: Format,
    dimension: usize,
    /// `dimension` valeurs par élément, exactes en f64.
    valeurs: Vec<f64>,
}
impl Accesseur {
    fn nombre(&self) -> usize {
        self.valeurs.len() / self.dimension
    }
    fn triplet(&self, i: usize) -> Option<[f64; 3]> {
        self.valeurs.get(i * 3..i * 3 + 3)?.try_into().ok()
    }
    /// L’opposé d’un zéro entier reste +0 en Python.
    fn oppose(&self, x: f64) -> f64 {
        if self.format == Format::F32 {
            -x
        } else {
            0. - x
        }
    }
}

/// `struct.unpack_from`, y compris un décalage négatif compté depuis la fin.
fn extrait(donnees: &[u8], debut: i128, taille: usize) -> Option<&[u8]> {
    let debut = if debut < 0 {
        if debut + taille as i128 > 0 {
            return None;
        }
        debut + donnees.len() as i128
    } else {
        debut
    };
    let debut = usize::try_from(debut).ok()?;
    donnees.get(debut..debut.checked_add(taille)?)
}

fn accesseur(j: &Valeur, donnees: &[u8], index: &Valeur) -> Option<Accesseur> {
    let a = j.exiger("accessors")?.element(index)?;
    let vue = j.exiger("bufferViews")?.element(a.exiger("bufferView")?)?;
    let composante = a.exiger("componentType")?;
    let format = [
        (5121, Format::U8),
        (5123, Format::U16),
        (5125, Format::U32),
        (5126, Format::F32),
    ]
    .into_iter()
    .find(|(code, _)| composante.vaut(*code))?
    .1;
    let dimension = match a.exiger("type")? {
        Valeur::Texte(t) if t == "SCALAR" => 1,
        Valeur::Texte(t) if t == "VEC3" => 3,
        _ => return None,
    };
    if ["sparse", "normalized"]
        .iter()
        .any(|cle| a.exiger(cle).is_some_and(Valeur::vrai))
    {
        return None;
    }
    let taille = format.taille() * dimension;
    let nombre = a.exiger("count")?.entier()?;
    if nombre <= 0 {
        // Rien n’est lu : Python admet alors un décalage ou un pas flottant.
        let reel_ou = |v: &Valeur, cle, defaut| match v.champ(cle)? {
            Some(n) => n.reel(),
            None => Some(defaut),
        };
        let debut = reel_ou(vue, "byteOffset", 0.)? + reel_ou(a, "byteOffset", 0.)?;
        let pas = reel_ou(vue, "byteStride", taille as f64)?;
        let fin = debut + pas * (nombre as f64 - 1.) + taille as f64;
        return (pas >= taille as f64 && fin <= donnees.len() as f64).then_some(Accesseur {
            format,
            dimension,
            valeurs: Vec::new(),
        });
    }
    let nombre_ou = |v: &Valeur, cle, defaut| match v.champ(cle)? {
        Some(n) => n.entier(),
        None => Some(defaut),
    };
    let debut = nombre_ou(vue, "byteOffset", 0)?.saturating_add(nombre_ou(a, "byteOffset", 0)?);
    let pas = nombre_ou(vue, "byteStride", taille as i128)?;
    let fin = pas
        .saturating_mul(nombre - 1)
        .saturating_add(debut)
        .saturating_add(taille as i128);
    if pas < taille as i128 || fin > donnees.len() as i128 {
        return None;
    }
    let mut valeurs = Vec::new();
    for i in 0..nombre {
        let element = extrait(donnees, debut.saturating_add(i.saturating_mul(pas)), taille)?;
        valeurs.extend(
            element
                .chunks_exact(format.taille())
                .map(|o| format.lire(o)),
        );
    }
    Some(Accesseur {
        format,
        dimension,
        valeurs,
    })
}

/// Un seul nœud, sans transformation : `set(nœud) - {"mesh", "name"}` est vide.
fn noeud_neutre(j: &Valeur) -> Option<bool> {
    let permis = |t: &str| t == "mesh" || t == "name";
    let Valeur::Liste(noeuds) = j.exiger("nodes")? else {
        return None;
    };
    let [noeud] = noeuds.as_slice() else {
        return None;
    };
    Some(match noeud {
        Valeur::Objet(champs) => champs.iter().all(|(cle, _)| permis(cle)),
        Valeur::Texte(t) => t.is_empty(),
        Valeur::Liste(l) => l.iter().all(|v| matches!(v, Valeur::Texte(t) if permis(t))),
        _ => false,
    })
}

fn triangles(j: &Valeur, donnees: &[u8]) -> Option<Vec<u8>> {
    let Valeur::Liste(maillages) = j.exiger("meshes")? else {
        return None;
    };
    let [maillage] = maillages.as_slice() else {
        return None;
    };
    if !noeud_neutre(j)? || donnees.is_empty() {
        return None;
    }
    let Valeur::Liste(parties) = maillage.exiger("primitives")? else {
        return None;
    };
    let mut sortie = Vec::new();
    for partie in parties {
        if partie.champ("mode")?.is_some_and(|mode| !mode.vaut(4)) {
            return None;
        }
        let attributs = partie.exiger("attributes")?;
        let positions = accesseur(j, donnees, attributs.exiger("POSITION")?)?;
        let normales = accesseur(j, donnees, attributs.exiger("NORMAL")?)?;
        let indices = accesseur(j, donnees, partie.exiger("indices")?)?;
        if indices.nombre() % 3 != 0 || positions.nombre() != normales.nombre() {
            return None;
        }
        if indices.valeurs.is_empty() {
            continue;
        }
        if indices.dimension != 1
            || indices.format == Format::F32
            || positions.dimension != 3
            || normales.dimension != 3
        {
            return None;
        }
        for &k in &indices.valeurs {
            let [x, y, z] = positions.triplet(k as usize)?;
            let [nx, ny, nz] = normales.triplet(k as usize)?;
            if ![x, y, z, nx, ny, nz].iter().all(|v| v.is_finite()) {
                return None;
            }
            for v in [
                x / 100.,
                positions.oppose(y) / 100.,
                z / 100.,
                0.,
                nx,
                normales.oppose(ny),
                nz,
                0.,
            ] {
                sortie.extend((v as f32).to_le_bytes());
            }
        }
    }
    (!sortie.is_empty() && sortie.len() % TRIANGLE == 0).then_some(sortie)
}

/// Contenu d’un fichier `.sommets`. `None` là où le script d’origine s’arrête.
pub fn exporter(glb: &[u8]) -> Option<Vec<u8>> {
    let mot = |i: usize| {
        let o = glb.get(i..i + 4)?;
        Some(u32::from_le_bytes([o[0], o[1], o[2], o[3]]) as usize)
    };
    if glb.get(..4)? != b"glTF" || mot(4)? != 2 || mot(8)? != glb.len() {
        return None;
    }
    let mut json = None;
    let mut donnees: &[u8] = &[];
    let mut i = 12;
    while i < glb.len() {
        let taille = mot(i)?;
        let genre = glb.get(i + 4..i + 8)?;
        let fin = i.checked_add(8)?.checked_add(taille)?;
        // Une tranche Python trop longue s’arrête à la fin du fichier.
        let corps = &glb[i + 8..fin.min(glb.len())];
        match genre {
            b"JSON" => json = Some(Valeur::lire(corps)?),
            b"BIN\0" => donnees = corps,
            _ => {}
        }
        i = fin;
    }
    triangles(&json?, donnees)
}
