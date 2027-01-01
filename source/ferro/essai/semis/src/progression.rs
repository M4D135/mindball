//! Progression de Trip à 120 Hz. Les hôtes Metal et Direct3D partagent les mêmes
//! champs et les mêmes codes de phase que Trip.hpp, sans conversion à chaque pas.
#![allow(non_snake_case)]

pub mod anneaux;
pub mod cibles;
pub mod conduite;
pub mod cycle;
pub mod echange;
pub mod envol;
mod main_simulee;
pub mod objets;
pub mod perception;
pub mod robot;

pub(crate) const AUCUN: i32 = 0;
pub(crate) const PRISME: i32 = 1;
pub(crate) const DUB: i32 = 2;
pub(crate) const ENFER: i32 = 3;

pub(crate) const SOBRE: i32 = 0;
pub(crate) const MONTEE: i32 = 1;
pub(crate) const ENVOL: i32 = 2;
pub(crate) const RETOUR_AU_COULOIR: i32 = 3;
pub(crate) const PENOMBRE: i32 = 4;
pub(crate) const FIN_DE_NUIT: i32 = 5;

const SANS_GARDIEN: i32 = 0;
pub(crate) const ATTENDU: i32 = 1;
const EN_ARENE: i32 = 2;
pub(crate) const VAINCU: i32 = 3;

const DELIRES: i32 = 3;
pub(crate) const SOMMET: f32 = 5.0;
const RENVOIS: f32 = 10.0;
const RENVOIS_PREMIER: f32 = 7.0;
const DUREE_PALIER: f32 = 27.0;
const DUREE_PALIER_PREMIER: f32 = 14.0;
const MONTE: f32 = 0.45;
const MONTE_VITE: f32 = 0.05;
const MONTE_TOMBE: f32 = 0.12;
const PERTE: f32 = 0.15;
const PEINE: f32 = 110.0;
const PEINE_PLEINE: f32 = 90.0;
const ELAN_GARDE: f32 = 0.5;
pub(crate) const NIVEAU_POSE: f32 = 2.0;
const TABLEAUX: [i32; 4] = [1, 4, 4, 3];
pub(crate) const VITESSE_ONDE: f32 = 3500.0;
pub(crate) const PORTEE: f32 = 9000.0;
const REPOS: f32 = 0.75;
pub(crate) use ferro_arcade::decor::tampon::FRONTS;
pub(crate) const CHEZ_LUI: f32 = 0.30;
const DUREE_CHEZ_LUI: f32 = 3.6;
const DUREE_SORTIE: f32 = 3.5;
const SORTIE_PASSEE: f32 = 0.45;
pub(crate) const NOIR: f32 = 0.5;
const EFFROI: f32 = 2.4;
pub(crate) const MATIN: f32 = 14.0;
pub(crate) const FIN: f32 = 2.0;
pub(crate) const RETOUR: f32 = 3.0;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Front {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub rayon: f32,
    pub vers: f32,
}

impl Default for Front {
    fn default() -> Self {
        Self {
            x: 0.0,
            y: 0.0,
            z: 0.0,
            rayon: -1.0,
            vers: 0.0,
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Etat {
    pub genre: i32,
    pub phase: i32,
    pub niveau: f32,
    pub palier: f32,
    pub elan: f32,
    pub monte: f32,
    pub palierDepuis: f32,
    pub ratesDeSuite: i32,
    pub peine: f32,
    pub base: f32,
    pub envol: f32,
    pub retour: f32,
    pub variante: i32,
    pub delire: i32,
    pub delireAvant: i32,
    pub avant: i32,
    pub varianteAvant: i32,
    pub visites: [i32; 4],
    pub decalage: i32,
    pub lieuImpose: bool,
    pub penombre: f32,
    pub temps: f32,
    pub depuisPas: f32,
    pub sortie: f32,
    pub courte: bool,
    pub passee: bool,
    pub scene: i32,
    pub dernier: i32,
    pub matin: bool,
    pub fin: f32,
    pub effroi: f32,
    pub presence: f32,
    pub lueur: f32,
    pub feu: f32,
    pub boule: bool,
    pub nuit: f32,
    pub eclairee: bool,
    pub horloge: f32,
    pub chemin: f32,
    pub voyages: i32,
    pub renvois: i32,
    pub rates: i32,
    pub aube: i32,
    pub gardiens: bool,
    pub gardien: i32,
    pub fronts: [Front; FRONTS],
}

const _: () = {
    use std::mem::{offset_of, size_of};
    assert!(size_of::<Front>() == 20 && size_of::<Etat>() == 268);
    assert!(offset_of!(Etat, visites) == 68 && offset_of!(Etat, penombre) == 92);
    assert!(offset_of!(Etat, scene) == 112 && offset_of!(Etat, horloge) == 156);
    assert!(offset_of!(Etat, gardien) == 184 && offset_of!(Etat, fronts) == 188);
};

#[unsafe(export_name = "trip_cycle_hors_jeu")]
pub extern "C" fn hors_jeu(e: &Etat) -> bool {
    e.sortie < 1.0 || e.phase == FIN_DE_NUIT
}

impl Default for Etat {
    fn default() -> Self {
        Self {
            genre: AUCUN,
            phase: SOBRE,
            niveau: 0.0,
            palier: 0.0,
            elan: 0.0,
            monte: 0.0,
            palierDepuis: 0.0,
            ratesDeSuite: 0,
            peine: 0.0,
            base: 0.0,
            envol: 0.0,
            retour: 0.0,
            variante: 0,
            delire: 0,
            delireAvant: 0,
            avant: 0,
            varianteAvant: 0,
            visites: [0; 4],
            decalage: 0,
            lieuImpose: false,
            penombre: 0.0,
            temps: 0.0,
            depuisPas: 1e9,
            sortie: 1.0,
            courte: false,
            passee: false,
            scene: 0,
            dernier: 0,
            matin: false,
            fin: 0.0,
            effroi: -1.0,
            presence: 0.0,
            lueur: 0.0,
            feu: 1.0,
            boule: true,
            nuit: 0.0,
            eclairee: false,
            horloge: 0.0,
            chemin: 0.0,
            voyages: 0,
            renvois: 0,
            rates: 0,
            aube: 0,
            gardiens: false,
            gardien: SANS_GARDIEN,
            fronts: [Front::default(); FRONTS],
        }
    }
}

pub(crate) fn duree_pose(avant: i32) -> f32 {
    if avant == ENFER { 2.6 } else { 1.6 }
}

pub(crate) fn duree_envol(g: i32) -> f32 {
    if g == DUB {
        10.0
    } else if g == ENFER {
        9.0
    } else {
        8.0
    }
}

// Le front le plus ancien a parcouru le couloir. Son niveau devient la base.
fn ranger(e: &mut Etat) {
    e.base = e.fronts[0].vers;
    e.fronts.rotate_left(1);
    e.fronts[FRONTS - 1] = Front::default();
}

fn emettre(e: &mut Etat, x: f32, y: f32, z: f32, vers: f32) {
    if e.fronts[FRONTS - 1].rayon >= 0.0 {
        ranger(e);
    }
    for f in e.fronts.iter_mut() {
        if f.rayon < 0.0 {
            *f = Front {
                x,
                y,
                z,
                rayon: 0.0,
                vers,
            };
            return;
        }
    }
}

fn calme(e: &Etat) -> bool {
    e.niveau == 0.0 && e.base == 0.0 && e.fronts[0].rayon < 0.0
}

fn dernier(e: &mut Etat) -> &mut f32 {
    for f in e.fronts.iter_mut().rev() {
        if f.rayon >= 0.0 {
            return &mut f.vers;
        }
    }
    &mut e.base
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_lieuVoulu(e: &Etat, g: i32) -> i32 {
    if !(0..=3).contains(&g) {
        return 0;
    }
    // Les premières prises mènent à Kingston et à l'asile. Le Prisme alterne les produits.
    let n = TABLEAUX[g as usize];
    let visite = e.visites[g as usize];
    let debut = e.decalage.rem_euclid(n);
    if e.lieuImpose || g == AUCUN {
        return (debut + visite) % n;
    }
    if g != PRISME {
        return (2 + visite) % n;
    }
    const SUIVANT: [i32; 4] = [2, 3, 1, 0];
    let mut v = debut;
    for _ in 0..visite % 4 {
        v = SUIVANT[v as usize];
    }
    v
}

fn onde(e: &mut Etat, x: f32, y: f32, z: f32, palier: f32, elan: f32) {
    e.palier = palier;
    e.elan = elan;
    e.monte = MONTE * elan;
    e.palierDepuis = 0.0;
    e.niveau = palier + e.monte;
    let niveau = e.niveau;
    emettre(e, x, y, z, niveau);
}

fn commencer(e: &mut Etat, g: i32, lieu: i32) {
    if !(0..=3).contains(&g) {
        return;
    }
    e.dernier = g;
    e.genre = g;
    e.variante = if lieu < 0 { trip_lieuVoulu(e, g) } else { lieu };
    e.delire = (e.visites[g as usize] + e.decalage / 4) % DELIRES;
    e.visites[g as usize] += 1;
    e.gardien = if e.gardiens { ATTENDU } else { SANS_GARDIEN };
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_atterrir(e: &mut Etat, g: i32, lieu: i32) {
    e.avant = e.genre;
    e.varianteAvant = e.variante;
    e.delireAvant = e.delire;
    commencer(e, g, lieu);
    e.temps = 0.0;
    e.phase = MONTEE;
    e.base = NIVEAU_POSE;
    e.niveau = NIVEAU_POSE;
    e.palier = NIVEAU_POSE;
    e.monte = 0.0;
    e.elan = 0.0;
    e.depuisPas = 0.0;
    e.palierDepuis = 0.0;
    e.ratesDeSuite = 0;
    e.fronts.fill(Front::default());
    e.retour = 1e-4;
    e.presence = 0.0;
    e.effroi = -1.0;
    e.voyages += 1;
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_derniere(e: &Etat) -> bool {
    e.aube > 0 && e.voyages + 1 >= e.aube
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_prendre(e: &mut Etat, g: i32, x: f32, y: f32, z: f32, lieu: i32) -> bool {
    if g == AUCUN || e.sortie < 1.0 || e.phase == RETOUR_AU_COULOIR || e.phase == FIN_DE_NUIT {
        return false;
    }
    if !(0..=3).contains(&g) {
        return false;
    }
    if lieu < -1 || lieu >= TABLEAUX[g as usize] || e.gardien == EN_ARENE {
        return false;
    }
    if e.phase == ENVOL && trip_derniere(e) {
        return false;
    }
    if e.phase == ENVOL {
        trip_atterrir(e, g, lieu);
        return true;
    }
    let neuf = e.phase != MONTEE;
    if neuf && e.genre != AUCUN && !calme(e) {
        return false;
    }
    // En cours de montée, la prise change le décor au point de contact et conserve le palier.
    if !neuf && lieu >= 0 && (e.genre != g || e.variante != lieu) {
        if e.avant != AUCUN || e.gardien == VAINCU {
            return false;
        }
        commencer(e, g, lieu);
        e.depuisPas = 0.0;
        e.temps = 0.0;
        e.effroi = -1.0;
        e.presence = 0.0;
        e.fronts.fill(Front::default());
        e.base = 0.0;
        let niveau = e.niveau;
        emettre(e, x, y, z, niveau);
        return true;
    }
    if !neuf && e.genre != g {
        return false;
    }
    if neuf {
        commencer(e, g, lieu);
        e.temps = 0.0;
        e.ratesDeSuite = 0;
    }
    e.phase = MONTEE;
    e.depuisPas = 0.0;
    let palier = if neuf {
        1.0
    } else {
        f32::min(SOMMET - 1.0, e.palier + 1.0)
    };
    onde(e, x, y, z, palier, 0.0);
    true
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_mainTendue(e: &Etat) -> f32 {
    ((e.peine - PEINE) / PEINE_PLEINE).clamp(0.0, 1.0)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_renvoisVoulus(e: &Etat) -> f32 {
    (if e.voyages == 0 {
        RENVOIS_PREMIER
    } else {
        RENVOIS
    }) / (1.0 + trip_mainTendue(e))
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_dureeVoulue(e: &Etat) -> f32 {
    (if e.voyages == 0 {
        DUREE_PALIER_PREMIER
    } else {
        DUREE_PALIER
    }) * (1.0 - 0.4 * trip_mainTendue(e))
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_ratesPermis(e: &Etat) -> i32 {
    2 + (e.palier <= 1.0) as i32 + (trip_mainTendue(e) >= 0.5) as i32
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_renvoi(e: &mut Etat, x: f32, y: f32, z: f32) -> bool {
    e.renvois += 1;
    e.ratesDeSuite = 0;
    if e.phase == PENOMBRE {
        e.phase = SOBRE;
        return true;
    }
    if e.phase != MONTEE || e.depuisPas < REPOS || e.gardien == EN_ARENE {
        return false;
    }
    e.depuisPas = 0.0;
    e.elan = f32::min(1.0, e.elan + 1.0 / trip_renvoisVoulus(e));
    if e.elan < 0.999 || e.palierDepuis < trip_dureeVoulue(e) {
        return false;
    }
    if e.palier + 1.0 >= SOMMET && e.gardien == ATTENDU {
        e.gardien = EN_ARENE;
        return false;
    }
    let palier = f32::min(SOMMET, e.palier + 1.0);
    onde(e, x, y, z, palier, 0.0);
    if e.palier >= SOMMET {
        e.phase = ENVOL;
        e.envol = 0.0;
        e.peine = 0.0;
    }
    true
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_elancer(e: &mut Etat, part: f32) {
    if e.phase == MONTEE {
        e.elan = f32::min(1.0, e.elan + part);
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_rate(e: &mut Etat, x: f32, y: f32, z: f32) {
    e.rates += 1;
    match e.phase {
        MONTEE => {
            if e.gardien == EN_ARENE {
                return;
            }
            if e.genre == ENFER {
                e.effroi = 0.0;
            }
            e.depuisPas = 0.0;
            e.ratesDeSuite += 1;
            if e.ratesDeSuite < trip_ratesPermis(e) {
                e.elan = f32::max(0.0, e.elan - PERTE * (1.0 - 0.6 * trip_mainTendue(e)));
                return;
            }
            e.ratesDeSuite = 0;
            if e.palier > 1.0 {
                let palier = e.palier - 1.0;
                onde(e, x, y, z, palier, ELAN_GARDE);
            } else {
                onde(e, x, y, z, 0.0, 0.0);
                e.phase = SOBRE;
            }
        }
        SOBRE => {
            e.phase = PENOMBRE;
        }
        PENOMBRE => {
            e.phase = FIN_DE_NUIT;
            e.fin = 0.0;
        }
        _ => {}
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_choseVisee(e: &Etat) -> f32 {
    if e.genre != ENFER {
        return 0.0;
    }
    if e.phase == ENVOL || e.phase == RETOUR_AU_COULOIR {
        return 1.0;
    }
    if e.phase == MONTEE {
        ((e.niveau - 1.0) / 4.0).clamp(0.0, 1.0)
    } else {
        0.0
    }
}

fn bouger_chose(e: &mut Etat, dt: f32) {
    let mut vers = trip_choseVisee(e);
    let mut vite = 0.45;
    if e.effroi >= 0.0 {
        e.effroi += dt;
        if e.effroi < NOIR + 0.45 {
            vers = 1.0;
            vite = 12.0;
        } else {
            vite = 1.1;
        }
        if e.effroi > EFFROI {
            e.effroi = -1.0;
        }
    } else if vers > e.presence && e.eclairee {
        return;
    }
    let lo = if e.effroi >= 0.0 {
        -1.1 * dt
    } else {
        -0.9 * dt
    };
    e.presence += (vers - e.presence).clamp(lo, vite * dt);
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_lanterne(e: &Etat) -> bool {
    e.genre == ENFER && e.phase == MONTEE
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_pas(e: &mut Etat, dt: f32) {
    avancer(e, dt);
}

// Même règle pour le pas isolé et le couloir, y compris au moment d’une prise.
#[inline(always)]
fn avancer(e: &mut Etat, dt: f32) {
    if !dt.is_finite() || dt < 0.0 {
        return;
    }
    e.horloge += dt;
    if e.sortie < 1.0 {
        let inc = if e.passee {
            1.0 / SORTIE_PASSEE
        } else if e.sortie < CHEZ_LUI {
            CHEZ_LUI / DUREE_CHEZ_LUI
        } else {
            (1.0 - CHEZ_LUI) / DUREE_SORTIE
        };
        e.sortie = f32::min(1.0, e.sortie + dt * inc);
        return;
    }
    e.temps += dt;
    e.depuisPas += dt;
    if e.gardien != EN_ARENE
        && (e.phase == MONTEE || ((e.phase == SOBRE || e.phase == PENOMBRE) && e.dernier != AUCUN))
    {
        e.peine += dt;
    }
    for f in e.fronts.iter_mut() {
        if f.rayon >= 0.0 {
            f.rayon += VITESSE_ONDE * dt;
        }
    }
    while e.fronts[0].rayon > PORTEE {
        ranger(e);
    }
    let sombre = if e.phase == PENOMBRE || (e.phase == FIN_DE_NUIT && !e.matin) {
        1.0
    } else {
        0.0
    };
    e.penombre += (sombre - e.penombre) * (1.0 - (-dt / 0.35).exp());
    bouger_chose(e, dt);
    e.lueur += ((if trip_lanterne(e) { 1.0 } else { 0.0 }) - e.lueur).clamp(-dt / 0.8, dt / 0.5);
    e.feu = if e.boule {
        f32::min(1.0, e.feu + dt / 0.7)
    } else {
        0.0
    };
    e.nuit += ((if e.genre == ENFER && (e.phase == MONTEE || e.phase == ENVOL) {
        1.0
    } else {
        0.0
    }) - e.nuit)
        .clamp(-dt / 0.9, dt / 0.5);
    if e.phase == FIN_DE_NUIT {
        let duree = if e.matin { MATIN } else { FIN };
        e.fin = f32::min(1.0, e.fin + dt / duree);
    }
    if e.phase == MONTEE {
        e.palierDepuis += dt;
        e.monte += (MONTE * e.elan - e.monte).clamp(-MONTE_TOMBE * dt, MONTE_VITE * dt);
        let niveau = e.palier + e.monte;
        e.niveau = niveau;
        *dernier(e) = niveau;
    }
    if e.phase == ENVOL {
        e.envol += dt / duree_envol(e.genre);
        if e.envol >= 1.0 {
            e.envol = 1.0;
            if trip_derniere(e) {
                e.phase = FIN_DE_NUIT;
                e.fin = 0.0;
                e.matin = true;
            } else {
                e.retour = 0.0;
                e.phase = RETOUR_AU_COULOIR;
            }
        }
    } else if e.avant != AUCUN {
        e.envol = f32::min(1.0, e.envol + dt / duree_envol(e.avant));
        e.retour += dt / duree_pose(e.avant);
        if e.retour >= 1.0 {
            e.envol = 0.0;
            e.retour = 0.0;
            e.avant = AUCUN;
            e.varianteAvant = 0;
        }
    } else if e.phase == RETOUR_AU_COULOIR {
        e.retour += dt / RETOUR;
        if e.retour >= 1.0 {
            *e = Etat {
                voyages: e.voyages + 1,
                renvois: e.renvois,
                rates: e.rates,
                penombre: e.penombre,
                horloge: e.horloge,
                chemin: e.chemin,
                visites: e.visites,
                decalage: e.decalage,
                lieuImpose: e.lieuImpose,
                gardiens: e.gardiens,
                aube: e.aube,
                scene: e.scene,
                dernier: e.dernier,
                ..Etat::default()
            };
        }
    }
    if e.phase != MONTEE && e.phase != ENVOL && e.phase != RETOUR_AU_COULOIR && calme(e) {
        e.genre = AUCUN;
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn pas_de_choix_implicite() {
        let mut e = Etat::default();
        for genre in [-1, AUCUN, 4, i32::MAX] {
            assert!(!trip_prendre(&mut e, genre, 0., 0., 0., -1));
        }
        assert!(!trip_prendre(&mut e, ENFER, 0., 0., 0., 3));
        assert_eq!(e.visites, [0; 4]);
        assert_eq!(trip_lieuVoulu(&e, DUB), 2);
        assert_eq!(trip_lieuVoulu(&e, ENFER), 2);
        assert_eq!((e.genre, e.phase), (AUCUN, SOBRE));
    }

    #[test]
    fn bifurcation_sur_la_vitre_sans_perdre_le_palier() {
        let mut e = Etat::default();
        assert!(trip_prendre(&mut e, DUB, 0., 0., 0., 2));
        trip_elancer(&mut e, 0.35);
        trip_pas(&mut e, 1.);
        let avant = (e.palier, e.elan, e.niveau, e.palierDepuis);
        assert!(trip_prendre(&mut e, PRISME, 40., -20., 350., 1));
        assert_eq!(avant, (e.palier, e.elan, e.niveau, e.palierDepuis));
        assert_eq!((e.genre, e.variante, e.voyages), (PRISME, 1, 0));
        let f = e.fronts[0];
        assert_eq!(
            (f.x, f.y, f.z, f.rayon, f.vers),
            (40., -20., 350., 0., e.niveau)
        );
        assert_eq!(e.fronts[1].rayon, -1.);
        trip_pas(&mut e, 3.);
        assert_eq!(e.fronts[0].rayon, -1.);
        assert_eq!(e.base, e.niveau);
    }

    #[test]
    fn le_gardien_suspend_la_montee_et_la_derniere_heure_mene_au_matin() {
        let mut e = Etat {
            phase: MONTEE,
            genre: PRISME,
            palier: 4.,
            niveau: 4.,
            elan: 1.,
            palierDepuis: 28.,
            gardien: ATTENDU,
            aube: 1,
            ..Etat::default()
        };
        assert!(!trip_renvoi(&mut e, 0., 0., 0.));
        assert_eq!(e.gardien, EN_ARENE);
        trip_pas(&mut e, 4.);
        assert_eq!(e.peine, 0.);
        assert!(!trip_prendre(&mut e, DUB, 0., 0., 0., 2));
        e.gardien = VAINCU;
        assert!(trip_renvoi(&mut e, 0., 0., 0.));
        assert_eq!(e.phase, ENVOL);
        assert!(!trip_prendre(&mut e, ENFER, 0., 0., 0., 2));
        trip_pas(&mut e, duree_envol(PRISME));
        assert!(e.matin && e.phase == FIN_DE_NUIT);
    }

    #[test]
    fn sans_prise_le_retour_conserve_uniquement_le_parcours() {
        let mut e = Etat {
            phase: ENVOL,
            genre: DUB,
            dernier: DUB,
            visites: [0, 0, 1, 0],
            niveau: SOMMET,
            voyages: 3,
            renvois: 47,
            rates: 4,
            chemin: 80.,
            ..Etat::default()
        };
        trip_pas(&mut e, duree_envol(DUB));
        assert_eq!(e.phase, RETOUR_AU_COULOIR);
        trip_pas(&mut e, RETOUR);
        assert_eq!((e.genre, e.phase, e.niveau), (AUCUN, SOBRE, 0.));
        assert_eq!((e.voyages, e.renvois, e.rates, e.chemin), (4, 47, 4, 80.));
        assert_eq!(e.visites, [0, 0, 1, 0]);
        assert_eq!(e.horloge, 13.);
    }
}
