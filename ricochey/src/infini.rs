//! Générateur du mode Infini (`Infini.hpp`).
//!
//! Une section ne dépend que de sa position et de la graine. La difficulté
//! choisie par le joueur n'intervient que dans la simulation. L'ordre des
//! tirages fait partie du résultat : ne rien déplacer.
//! Preuve : `controles/comparer-infini.sh`.
pub use crate::decors::Plateforme;
use crate::decors::galerie;
use crate::nombres::{borner, max_std};
use crate::syncope;
use crate::types::*;
use std::f32::consts::TAU;

/// Graine d'origine, celle des essais.
pub const GRAINE: u64 = 0xa417_c077_b862_905d;

/// Mélange final de SplitMix64, sur 64 bits modulo.
pub(crate) const fn melanger(z: u64) -> u64 {
    let z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9);
    let z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb);
    z ^ (z >> 31)
}
/// Une partie de `etendue`, d'après les 24 bits de poids fort. Le produit passe
/// avant la mise à l'échelle : l'ordre compte aux très grandes valeurs.
pub(crate) fn part(etendue: f32, x: u64) -> f32 {
    etendue * (x >> 40) as f32 * (1. / 16777216.)
}

/// Suite de tirages SplitMix64.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Tirage(pub u64);
impl Tirage {
    pub fn lire(&mut self) -> u64 {
        self.0 = self.0.wrapping_add(0x9e37_79b9_7f4a_7c15);
        melanger(self.0)
    }
    /// Rang entre 0 et `n - 1`. Zéro si `n` est nul, ce que l'original ne
    /// demande jamais.
    pub fn entier(&mut self, n: u32) -> usize {
        self.lire().checked_rem(n.into()).unwrap_or(0) as usize
    }
    pub fn reel(&mut self, a: f32, b: f32) -> f32 {
        a + part(b - a, self.lire())
    }
    fn choix<T: Copy, const N: usize>(&mut self, parmi: [T; N]) -> T {
        parmi[self.entier(N as u32)]
    }
}

/// Ordre des six ateliers d'un groupe, avant la correction du raccord.
pub fn ateliers_bruts(groupe: u64, graine: u64) -> [usize; 6] {
    let mut ordre = [0, 1, 2, 3, 4, 5];
    let sel = groupe.wrapping_mul(0xc842_9e1a_16e9_d8bd);
    let mut lot = Tirage(graine ^ sel.wrapping_add(0xbf5f_45ad_b170_d925));
    for i in (1..6).rev() {
        ordre.swap(i, lot.entier(i as u32 + 1));
    }
    ordre
}
/// Atelier d'une section, jamais le même deux fois de suite. La correction ne
/// touche pas la dernière place : le groupe d'avant se retrouve sans récursion.
pub fn atelier_du_secteur(index: u64, graine: u64) -> usize {
    let groupe = index / 6;
    let mut ordre = ateliers_bruts(groupe, graine);
    if groupe > 0 && ordre[0] == ateliers_bruts(groupe - 1, graine)[5] {
        let sel = groupe.wrapping_mul(0x7a86_7d55_dc26_e40b);
        let mut raccord = Tirage(graine ^ sel.wrapping_add(0xd071_5a61_9f64_d707));
        ordre.swap(0, 1 + raccord.entier(4));
    }
    ordre[(index % 6) as usize]
}

struct Atelier {
    nom: &'static str,
    mur: &'static str,
    sol: &'static str,
    couleur: &'static str,
    ton: f32,
}
const fn atelier(
    nom: &'static str,
    mur: &'static str,
    sol: &'static str,
    couleur: &'static str,
    ton: f32,
) -> Atelier {
    Atelier {
        nom,
        mur,
        sol,
        couleur,
        ton,
    }
}
const ATELIERS: [Atelier; 6] = [
    atelier("QUAI NEON", "brushed_steel", "grid", "69e2ff", 0.54),
    atelier("DIODE", "brushed_steel", "checker", "7dffca", 0.41),
    atelier(
        "CANAL CRT",
        "obsidian_mirror",
        "checker_grid",
        "cc88ff",
        0.78,
    ),
    atelier("SALLE RELAIS", "riveted_steel", "grid", "ffb36e", 0.075),
    atelier(
        "SILOS VECTORIELS",
        "brushed_steel",
        "checker_grid",
        "fb71b2",
        0.89,
    ),
    atelier("HALO ORBITAL", "obsidian_mirror", "grid", "edf480", 0.18),
];

/// Section `index` d'une partie, salles Syncope comprises.
pub fn secteur(index: u64, graine: u64, plateforme: Plateforme) -> Section {
    let section = secteur_ordinaire(index, graine, plateforme);
    match syncope::salle(index, graine) {
        Some(salle) => syncope::construire(section, salle, index, graine),
        None => section,
    }
}

/// `secteur` avec `syncope=false` : la section que remplace une salle Syncope.
pub fn secteur_ordinaire(index: u64, graine: u64, plateforme: Plateforme) -> Section {
    // La cadence des rencontres ne dépend pas de l'atelier.
    let cadence = (index % 6 + 2 * (index / 6 % 3)) as usize;
    let rythme = (cadence + Tirage(graine).entier(6)) % 6;
    let rang = atelier_du_secteur(index, graine);
    let a = &ATELIERS[rang];
    let sel = index.wrapping_mul(0xdeca_fbad_1357_9bdf);
    let r = &mut Tirage(graine.wrapping_add(sel));
    let mut s = Section {
        nom: format!("DERIVE {} / {}", index.wrapping_add(1), a.nom).into(),
        statut: "infini".into(),
        ..Section::default()
    };

    let t = &mut s.theme;
    if plateforme == Plateforme::Mac {
        t.galerie_abyssale = galerie::est_bassin(index, graine);
        t.atelier_magnetique = galerie::est_atelier(index, graine);
        t.arcade_fantome = galerie::est_fantome(index, graine);
    }
    t.atelier_musical = rang as i32;
    let teinte = a.ton + r.reel(-0.19, 0.19);
    t.teinte = teinte - teinte.floor();
    t.saturation = r.reel(0.32, 0.92);
    t.valeur = r.reel(0.34, 0.74);
    // Une fois sur trois l'ambiance de l'atelier, sinon n'importe laquelle.
    t.mur = match r.entier(3) {
        0 => a.mur,
        _ => r.choix(["brushed_steel", "riveted_steel", "obsidian_mirror"]),
    }
    .into();
    t.sol = match r.entier(3) {
        0 => a.sol,
        _ => r.choix(["grid", "checker", "checker_grid"]),
    }
    .into();
    t.lumiere = r.choix(["normal", "bright", "dark"]).into();

    let niveau = index.min(45) as usize;
    let rencontres = 4 + niveau / 15 + r.entier(3);
    let espace = r.reel(760., 1010.);
    s.longueur = 2150. + espace * rencontres as f32;
    for k in 0..rencontres {
        let z = 1300. + k as f32 * espace + r.reel(-125., 125.);
        let motif = if k == 0 {
            r.entier(2)
        } else if k == rencontres - 1 {
            2 + r.entier(2)
        } else {
            (k + r.entier(4) + rythme) % 4
        };
        if motif < 2 {
            s.portes.push(porte(r, a, k, z, motif == 1, index, graine));
        } else {
            formation(r, a, k, z, motif == 3, &mut s.obstacles);
        }
    }
    // Ravitaillement régulier, sur l'axe avant la première rencontre.
    if index.is_multiple_of(3) {
        s.bonus.push(Bonus {
            id: "derive-ravitaillement".into(),
            genre: "life".into(),
            z: 935.,
            ..Bonus::default()
        });
    }
    s
}

/// Cloison à une ouverture : le centre reste libre à toutes les phases.
fn porte(
    r: &mut Tirage,
    a: &Atelier,
    k: usize,
    z: f32,
    coulisse: bool,
    index: u64,
    graine: u64,
) -> Porte {
    let mut p = Porte {
        id: format!("derive-porte-{k}").into(),
        couleur: a.couleur.into(),
        z,
        epaisseur: r.reel(86., 170.),
        ..Porte::default()
    };
    let forme = r.choix(["rect", "round", "losange", "triangle"]);
    let triangle = forme == "triangle";
    let mut t = Trou {
        forme: forme.into(),
        ..Trou::default()
    };
    (t.largeur, t.hauteur) = match forme {
        "rect" | "round" => (r.reel(558., 675.), r.reel(385., 462.)),
        _ => (r.reel(650., 760.), r.reel(447., 502.)),
    };
    t.x = r.reel(-38., 38.);
    t.y = r.reel(-20., 20.);
    if coulisse {
        t.mode = "slider".into();
        (t.axe, t.amplitude) = match r.entier(2) {
            0 => ("y".into(), r.reel(17., 29.)),
            _ => ("x".into(), r.reel(33., 54.)),
        };
        t.periode = r.reel(2.6, 4.7);
        t.phase = r.reel(0., TAU);
    }
    // Le triangle se resserre vers son sommet et le format paysage amplifie
    // encore son déplacement.
    if triangle {
        t.x *= 0.45;
        t.y *= 0.60;
        t.amplitude *= 0.55;
    }
    // Entrée plus large dans les trois premières sections.
    if index < 3 && k == 0 {
        if triangle {
            t.largeur = 865. + 0.22 * (t.largeur - 650.);
            t.hauteur = 555. + 0.22 * (t.hauteur - 447.);
        } else {
            t.largeur = max_std(t.largeur, 650.);
            t.hauteur = max_std(t.hauteur, 420.);
        }
        t.x *= 0.35;
        t.y *= 0.35;
        t.amplitude *= if triangle { 0.22 } else { 0.42 };
    }
    // Réglages lus dans la graine elle-même, sans avancer la suite de tirages.
    let reste = |decalage: u32, n: u64| ((graine >> decalage) % n) as f32;
    if k == 0 && index % 8 == 3 {
        p.id = "derive-ascenseur".into();
        t.forme = "rect".into();
        t.mode = "slider".into();
        t.axe = "y".into();
        t.x *= 0.3;
        t.y = 0.;
        t.largeur = borner(t.largeur, 596., 650.);
        t.hauteur = 306. + 0.12 * t.hauteur;
        t.amplitude = 54. + 5. * reste(0, 17) / 16.;
        t.periode = 6.4 + 0.56 * reste(8, 9) / 8.;
        t.phase = 0.3 + 1.6 * reste(16, 31) / 30.;
    } else if k == 0 && index % 8 == 7 {
        p.id = "derive-double-guillotine".into();
        t.forme = "rect".into();
        t.mode = "double_guillotine".into();
        t.axe = "y".into();
        t.x = 0.;
        t.y = 0.;
        t.amplitude = 0.;
        t.largeur = borner(t.largeur, 589., 648.);
        t.hauteur = 400. + 0.10 * t.hauteur;
        t.periode = 5.9 + 0.8 * reste(24, 23) / 22.;
        t.phase = 0.4 + 1.35 * reste(32, 23) / 22.;
    }
    p.trous.push(t);
    p
}

/// Caisses de part et d'autre de l'axe : une rangée fixe ou deux mobiles.
fn formation(
    r: &mut Tirage,
    a: &Atelier,
    k: usize,
    z: f32,
    mobile: bool,
    obstacles: &mut Vec<Obstacle>,
) {
    for rang in 0..if mobile { 4 } else { 2 } {
        let rangee = rang / 2;
        let signe = |positif: bool| if positif { 1. } else { -1. };
        let forme = r.choix(["cylinder", "box", "sphere", "cone", "pyramid"]);
        let mut o = Obstacle {
            id: format!("derive-cargo-{k}-{rang}").into(),
            forme: forme.into(),
            couleur: a.couleur.into(),
            angle: r.reel(-13., 13.),
            z: z + r.reel(-35., 35.) + (rangee * 120) as f32,
            x: signe(rang % 2 == 1) * r.reel(200., 265.),
            y: signe(rangee == 1) * r.reel(45., 99.),
            largeur: r.reel(78., 128.),
            hauteur: r.reel(111., 153.),
            profondeur: r.reel(45., 106.),
            cassable: true,
            vies: if mobile { 2 } else { 1 },
            ..Obstacle::default()
        };
        if mobile {
            o.mode = "move_x".into();
            o.amplitude = r.reel(16., 44.);
            o.vitesse = r.reel(1.05, 2.1);
            o.phase = r.reel(0., TAU);
        }
        obstacles.push(o);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn ateliers_sans_repetition() {
        for graine in 0..256 {
            for groupe in 0..16 {
                let mut vus: Vec<_> = (0..6)
                    .map(|k| atelier_du_secteur(groupe * 6 + k, graine))
                    .collect();
                let precedent = (groupe * 6).checked_sub(1);
                assert_ne!(
                    precedent.map(|i| atelier_du_secteur(i, graine)),
                    Some(vus[0])
                );
                vus.sort_unstable();
                assert_eq!(vus, [0, 1, 2, 3, 4, 5]);
            }
        }
    }
    #[test]
    fn plateformes() {
        let mut decors = [0; 3];
        for i in 0..400 {
            let mut mac = secteur(i, GRAINE, Plateforme::Mac);
            let t = &mut mac.theme;
            let marques = [
                &mut t.galerie_abyssale,
                &mut t.atelier_magnetique,
                &mut t.arcade_fantome,
            ];
            for (n, marque) in decors.iter_mut().zip(marques) {
                *n += i32::from(std::mem::take(marque));
            }
            assert_eq!(mac, secteur(i, GRAINE, Plateforme::Windows));
        }
        assert!(decors.iter().all(|n| *n > 20), "{decors:?}");
    }
    #[test]
    fn positions_extremes() {
        for i in (u64::MAX - 100..=u64::MAX).chain(1_000_000_000..1_000_000_100) {
            let s = secteur(i, u64::MAX - i, Plateforme::Mac);
            assert!(!s.portes.is_empty() && !s.obstacles.is_empty());
        }
        assert_eq!(Tirage(0).entier(0), 0);
    }
}
