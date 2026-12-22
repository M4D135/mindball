//! Catalogue des surfaces.
use crate::types::Couleur;

/// Aspect d'une surface et timbre de ses chocs.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Matiere {
    pub nom: &'static str,
    pub teinte: Couleur,
    pub influence_theme: f32,
    pub motif: f32,
    pub rugosite: f32,
    pub metal: f32,
    pub emission: f32,
    pub reflexion_sonore: f32,
    pub fondamentale: f32,
    pub harmonique: f32,
    pub bruit: f32,
    pub extinction: f32,
    pub chute: f32,
}

const fn matiere(nom: &'static str, [r, v, b]: [f32; 3], p: [f32; 11]) -> Matiere {
    Matiere {
        nom,
        teinte: Couleur::new(r, v, b, 1.),
        influence_theme: p[0],
        motif: p[1],
        rugosite: p[2],
        metal: p[3],
        emission: p[4],
        reflexion_sonore: p[5],
        fondamentale: p[6],
        harmonique: p[7],
        bruit: p[8],
        extinction: p[9],
        chute: p[10],
    }
}

/// L'ordre compte : c'est celui de l'attribution automatique par section.
#[rustfmt::skip]
pub static MATIERES: [Matiere; 20] = [
    matiere("riveted_steel", [0.78, 0.82, 0.88], [0.12, 0.82, 1., 1., 0., 0.92, 760., 2.73, 0.1, 0.62, 0.]),
    matiere("brushed_steel", [0.72, 0.78, 0.86], [0.18, 0.7, 0.82, 1., 0., 0.9, 980., 2.06, 0.07, 0.54, 0.]),
    matiere("rusted_steel", [0.88, 0.58, 0.34], [0.08, 0.92, 1.08, 0.82, 0., 0.62, 410., 2.21, 0.34, 0.31, 0.]),
    matiere("oak_planks", [0.92, 0.72, 0.46], [0.08, 0.78, 1., 0., 0., 0.34, 176., 2.02, 0.48, 0.19, 0.]),
    matiere("walnut_planks", [0.58, 0.32, 0.18], [0.1, 0.82, 1.08, 0., 0., 0.3, 142., 2.18, 0.42, 0.23, 0.]),
    matiere("bamboo_slats", [0.96, 0.82, 0.54], [0.12, 0.9, 0.92, 0., 0., 0.37, 224., 1.84, 0.38, 0.16, 0.]),
    matiere("stained_glass", [1., 0.88, 1.], [0.42, 0.72, 0.76, 0., 0.48, 0.88, 1680., 1.51, 0.04, 0.72, 0.]),
    matiere("mosaic_glass", [0.88, 0.96, 1.], [0.55, 0.86, 0.88, 0., 0.28, 0.78, 1320., 1.73, 0.08, 0.51, 0.]),
    matiere("neon_liquid", [0.68, 0.88, 1.], [0.68, 0.62, 0.7, 0.24, 2.8, 0.66, 126., 3.1, 0.18, 0.42, 0.72]),
    matiere("glazed_brick", [1., 0.72, 0.22], [0.2, 0.88, 0.8, 0., 0., 0.58, 820., 1.79, 0.15, 0.29, 0.]),
    matiere("led_tiles", [0.64, 0.86, 1.], [0.78, 0.62, 0.74, 0.28, 4.2, 0.72, 740., 2., 0.06, 0.37, 0.]),
    matiere("gold_foil", [1., 0.77, 0.34], [0.08, 0.9, 0.82, 1., 0., 0.95, 560., 2.41, 0.13, 0.74, 0.]),
    matiere("molten_gold", [1., 0.68, 0.22], [0.16, 0.66, 0.66, 1., 0.35, 0.94, 392., 2.62, 0.1, 0.83, 0.28]),
    matiere("gold_plaster", [1., 0.76, 0.28], [0.1, 0.84, 1.02, 0.22, 0., 0.48, 286., 2.12, 0.39, 0.25, 0.]),
    matiere("chrome_panels", [0.92, 0.96, 1.], [0.24, 0.74, 0.66, 1., 0., 0.98, 1180., 2.49, 0.04, 0.81, 0.]),
    matiere("ceramic_pearl", [1., 0.86, 0.96], [0.44, 0.82, 0.78, 0., 0.08, 0.62, 1040., 1.64, 0.11, 0.34, 0.]),
    matiere("wet_concrete", [0.38, 0.44, 0.52], [0.18, 0.76, 1.04, 0., 0., 0.46, 238., 2.34, 0.62, 0.18, 0.]),
    matiere("copper_patina", [0.68, 0.78, 0.66], [0.12, 0.82, 0.94, 0.9, 0., 0.82, 470., 2.54, 0.22, 0.47, 0.]),
    matiere("carbon_fiber", [0.22, 0.26, 0.34], [0.28, 1.12, 0.76, 0.32, 0., 0.55, 318., 2.86, 0.19, 0.22, 0.]),
    matiere("obsidian_mirror", [0.12, 0.08, 0.18], [0.38, 0.72, 0.58, 0., 0.04, 0.96, 920., 1.91, 0.03, 0.68, 0.]),
];

const ALIAS: [(&str, &str); 13] = [
    ("fer", "riveted_steel"),
    ("acier", "brushed_steel"),
    ("metal", "brushed_steel"),
    ("rouille", "rusted_steel"),
    ("bois", "oak_planks"),
    ("verre", "stained_glass"),
    ("mosaique", "mosaic_glass"),
    ("brique", "glazed_brick"),
    ("or", "gold_foil"),
    ("chrome", "chrome_panels"),
    ("beton", "wet_concrete"),
    ("cuivre", "copper_patina"),
    ("carbone", "carbon_fiber"),
];

/// Un nom écrit dans un niveau se lit sans blancs autour ni casse ; tiret et
/// espace valent un souligné.
fn designe(ecrit: &str, nom: &str) -> bool {
    let normal = |c: u8| match c {
        b'-' | b' ' => b'_',
        c => c.to_ascii_lowercase(),
    };
    let ecrit = ecrit.trim_matches(crate::types::BLANCS);
    ecrit.bytes().map(normal).eq(nom.bytes())
}

/// Matière d'un nom ou d'un alias. Un nom inconnu donne l'acier brossé.
pub fn resoudre(ecrit: &str) -> &'static Matiere {
    let alias = ALIAS.iter().find(|(a, _)| designe(ecrit, a));
    let nom = alias.map_or(ecrit, |(_, nom)| nom);
    let connue = MATIERES.iter().find(|m| designe(nom, m.nom));
    connue.unwrap_or(&MATIERES[1])
}

/// Matière d'une section entière, d'après le mur de son thème. Ni la porte ni
/// son habillage n'interviennent, bien que l'original les reçoive encore.
pub fn effective(mur: &str, section: i32) -> &'static Matiere {
    if !["", "plein", "auto"].iter().any(|n| designe(mur, n)) {
        resoudre(mur)
    } else if section == 49 {
        resoudre("molten_gold")
    } else {
        &MATIERES[section.unsigned_abs() as usize % MATIERES.len()]
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn noms_alias_et_defaut() {
        assert_eq!(resoudre(" Led-Tiles\n").nom, "led_tiles");
        assert_eq!(resoudre("OR").nom, "gold_foil");
        for inconnu in ["", "béton", "-or", "gold__foil"] {
            assert_eq!(resoudre(inconnu).nom, "brushed_steel");
        }
        for (_, nom) in ALIAS {
            assert_eq!(resoudre(nom).nom, nom);
        }
    }
    #[test]
    fn attribution_automatique() {
        assert_eq!(effective("auto", 49).nom, "molten_gold");
        assert_eq!(effective(" Plein ", 21).nom, "brushed_steel");
        assert_eq!(effective("", -3).nom, "oak_planks");
        assert_eq!(effective("verre", 49).nom, "stained_glass");
        effective("", i32::MIN);
    }
}
