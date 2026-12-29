//! ImageTrip : lecture des poses d'essai et construction du tampon envoyé
//! aux nuanceurs. L'état de pose et le battement sont explicites.

use crate::poses::{ParametresPose, analyser};
use crate::progression::*;

pub use crate::progression::cycle::film;

#[repr(C, align(16))]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Uniformes {
    pub genre: f32,
    pub phase: f32,
    pub base: f32,
    pub niveau: f32,
    pub envol: f32,
    pub retour: f32,
    pub penombre: f32,
    pub temps: f32,
    pub battement: f32,
    pub confort: f32,
    pub voyages: f32,
    pub libre: f32,
    pub vers: [f32; FRONTS],
    pub fronts: [[f32; 4]; FRONTS],
    pub sortie: f32,
    pub fin: f32,
    pub effroi: f32,
    pub horloge: f32,
    pub lanterne: f32,
    pub chose: f32,
    pub noir: f32,
    pub chemin: f32,
}

#[repr(C, align(16))]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Tampon {
    pub u: Uniformes,
    pub boule: [f32; 4],
    pub vitre: [f32; 4],
    pub reglages: [f32; 4],
    pub tour: [f32; 4],
    pub cloison: [[f32; 4]; 2],
    pub baie: [[f32; 4]; 2],
    pub feu: [f32; 4],
    pub rideau: [f32; 4],
    pub choc: [f32; 4],
    pub solides: [[[f32; 4]; 2]; 12],
    pub rencontre: [f32; 4],
    pub objets: [[[f32; 4]; 2]; 16],
    pub loge: [f32; 4],
    pub oeil_chose: [f32; 4],
    pub axe_chose: [f32; 4],
}

impl Default for Tampon {
    fn default() -> Self {
        Self {
            u: Uniformes::default(),
            boule: [0.0; 4],
            vitre: [0.0; 4],
            reglages: [0.0; 4],
            tour: [0.0, 0.0, 0.0, -1.0],
            cloison: [[0.0, 0.0, 0.0, -1.0], [0.0, 0.0, 0.0, -1.0]],
            baie: [[0.0; 4], [0.0; 4]],
            feu: [1.0, 0.0, 0.0, 0.0],
            rideau: [0.0, 0.0, -1.0, 0.0],
            choc: [0.0; 4],
            solides: [[[0.0; 4], [0.0; 4]]; 12],
            rencontre: [0.0; 4],
            objets: [[[0.0; 4], [0.0; 4]]; 16],
            loge: [0.0; 4],
            oeil_chose: [0.0; 4],
            axe_chose: [0.0; 4],
        }
    }
}

const _: () = {
    use core::mem::offset_of;
    assert!(core::mem::size_of::<Uniformes>() == 160);
    assert!(core::mem::size_of::<Tampon>() == 1296);
    assert!(offset_of!(Uniformes, vers) == 48);
    assert!(offset_of!(Uniformes, fronts) == 64);
    assert!(offset_of!(Tampon, boule) == 160);
    assert!(offset_of!(Tampon, tour) == 208);
    assert!(offset_of!(Tampon, axe_chose) == 1280);
    assert!(offset_of!(Tampon, feu) == 288);
    assert!(offset_of!(Tampon, solides) == 336);
    assert!(offset_of!(Tampon, objets) == 736);
    assert!(offset_of!(Tampon, oeil_chose) == 1264);
};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(i32)]
pub enum Presences {
    Astral,
    AstralEtChair,
    Chair,
    ChairEtGouffre,
    AstralEtGouffre,
    Tout,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(i32)]
pub enum Panneau {
    #[default]
    Aucun,
    Verre,
    Opaque,
    Plat,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct VuePose {
    pub astral: bool,
    pub sobre: bool,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Pose {
    pub etat: Etat,
    pub confort: bool,
    pub astral: bool,
    pub panneau: Panneau,
    pub parametres: ParametresPose,
}

impl Pose {
    pub fn vue(&self) -> VuePose {
        VuePose {
            astral: self.astral,
            sobre: self.parametres.mode == 0,
        }
    }
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Battement {
    pub pulsation: f32,
    pub mesure: f32,
}

fn lisse(x: f32) -> f32 {
    let x = x.clamp(0.0, 1.0);
    x * x * (3.0 - 2.0 * x)
}
fn rampe(a: f32, b: f32, x: f32) -> f32 {
    lisse((x - a) / (b - a))
}
fn entre(a: f32, b: f32, k: f32) -> f32 {
    a + (b - a) * k
}

#[unsafe(export_name = "trip_image_chose")]
pub extern "C" fn chose(e: &Etat) -> f32 {
    e.presence.clamp(0.0, 1.0)
}
#[unsafe(export_name = "trip_image_noir")]
pub extern "C" fn noir(e: &Etat) -> f32 {
    if e.effroi < 0.0 {
        return 0.0;
    }
    let a = (e.effroi / 0.10).clamp(0.0, 1.0);
    let b = ((e.effroi - 0.10 - NOIR) / 0.35).clamp(0.0, 1.0);
    a * a * (3.0 - 2.0 * a) * (1.0 - b * b * (3.0 - 2.0 * b))
}
#[unsafe(export_name = "trip_image_niveau_au")]
pub extern "C" fn niveau_au(e: &Etat, x: f32, y: f32, z: f32) -> f32 {
    let mut n = e.base;
    for f in &e.fronts {
        if f.rayon < 0.0 {
            break;
        }
        let dx = x - f.x;
        let dy = y - f.y;
        let dz = z - f.z;
        if dx * dx + dy * dy + dz * dz < f.rayon * f.rayon {
            n = f.vers;
        }
    }
    n
}
#[allow(clippy::field_reassign_with_default)]
pub fn uniformes(e: &Etat, battement: f32, confort: bool) -> Uniformes {
    let mut u = Uniformes::default();
    u.genre = e.genre as f32;
    u.phase = e.phase as f32;
    u.base = e.base;
    u.niveau = e.niveau;
    u.envol = e.envol;
    u.retour = e.retour;
    u.penombre = e.penombre;
    u.temps = e.temps;
    u.battement = battement;
    u.confort = if confort { 1.0 } else { 0.0 };
    u.voyages = (e.variante + 4 * e.avant + 16 * e.varianteAvant) as f32;
    for i in 0..FRONTS {
        let f = &e.fronts[i];
        u.vers[i] = f.vers;
        u.fronts[i] = [f.x, f.y, f.z, f.rayon];
    }
    u.sortie = e.sortie;
    u.fin = if e.phase == FIN_DE_NUIT { e.fin } else { 0.0 };
    u.effroi = e.effroi;
    u.horloge = e.horloge;
    u.lanterne = e.lueur;
    u.chose = chose(e);
    u.noir = noir(e);
    u.chemin = e.chemin;
    u
}
#[unsafe(export_name = "trip_image_sol_noir")]
pub extern "C" fn sol_noir(e: &Etat, confort: bool) -> bool {
    if (confort && e.variante == 0) || e.genre != ENFER || e.base < 1.0 || e.lueur < 0.9995 {
        return false;
    }
    if confort && e.phase != MONTEE {
        return false;
    }
    if e.phase != MONTEE && e.phase != ENVOL {
        return false;
    }
    !e.fronts.iter().any(|f| f.rayon >= 0.0 && f.vers < 1.0)
}
#[unsafe(export_name = "trip_image_ouverture")]
pub extern "C" fn ouverture(e: &Etat, confort: bool) -> bool {
    e.sortie < if confort { CHEZ_LUI } else { 1.0 }
}
#[unsafe(export_name = "trip_image_matin")]
pub extern "C" fn matin(e: &Etat) -> bool {
    e.phase == FIN_DE_NUIT && e.matin
}
#[unsafe(export_name = "trip_image_couloir_cache")]
pub extern "C" fn couloir_cache(e: &Etat, confort: bool) -> bool {
    (ouverture(e, confort) && e.sortie < 0.50) || (matin(e) && e.fin > 0.12)
}
#[unsafe(export_name = "trip_image_astral_couvert")]
pub extern "C" fn astral_couvert(e: &Etat) -> bool {
    e.genre != AUCUN
        && e.base >= 1.0
        && e.penombre < 0.002
        && e.sortie >= 1.0
        && (e.phase == MONTEE || e.phase == ENVOL)
        && !e.fronts.iter().any(|f| f.rayon >= 0.0 && f.vers < 1.0)
}
#[unsafe(export_name = "trip_image_genre_presences")]
pub extern "C" fn genre_presences(e: &Etat, confort: bool) -> Presences {
    if e.avant == ENFER && e.genre != ENFER {
        return if confort || e.retour > 0.83 {
            Presences::Astral
        } else {
            Presences::AstralEtGouffre
        };
    }
    if e.genre != ENFER {
        return Presences::Astral;
    }
    if confort {
        return if astral_couvert(e) {
            Presences::Chair
        } else {
            Presences::AstralEtChair
        };
    }
    if e.phase == RETOUR_AU_COULOIR {
        return if e.retour > 0.345 {
            Presences::Astral
        } else {
            Presences::AstralEtGouffre
        };
    }
    if e.phase == ENVOL {
        return if e.envol > 0.161 {
            Presences::AstralEtGouffre
        } else if astral_couvert(e) {
            Presences::ChairEtGouffre
        } else {
            Presences::Tout
        };
    }
    if astral_couvert(e) {
        Presences::Chair
    } else {
        Presences::AstralEtChair
    }
}
#[unsafe(export_name = "trip_image_part_presences")]
pub extern "C" fn part_presences(e: &Etat, confort: bool) -> f32 {
    if confort {
        return 1.0;
    }
    if e.avant == ENFER && e.genre != ENFER {
        return entre(
            entre(0.85, 0.72, rampe(0.0, 0.10, e.retour)),
            1.0,
            rampe(0.74, 0.83, e.retour),
        );
    }
    if e.genre != ENFER {
        return 1.0;
    }
    if e.phase == ENVOL {
        return entre(
            entre(
                entre(1.0, 0.62, rampe(0.0, 0.018, e.envol)),
                1.0,
                rampe(0.085, 0.16, e.envol),
            ),
            0.85,
            rampe(0.60, 0.76, e.envol),
        );
    }
    if e.phase == RETOUR_AU_COULOIR {
        return entre(
            entre(0.85, 0.72, rampe(0.0, 0.10, e.retour)),
            1.0,
            rampe(0.36, 0.46, e.retour),
        );
    }
    1.0
}
#[unsafe(no_mangle)]
extern "C" fn trip_vue_pose(vue: &VuePose, imposee: bool, en_partie: bool, cockpit: bool) -> bool {
    let mode = imposee.then_some(*vue);
    if cockpit {
        cockpit_pour(mode, en_partie)
    } else {
        astral_pour(mode, en_partie)
    }
}

pub fn astral_pour(vue: Option<VuePose>, en_partie_trip: bool) -> bool {
    vue.map_or(en_partie_trip, |v| v.astral)
}
pub fn cockpit_pour(vue: Option<VuePose>, en_partie_trip: bool) -> bool {
    vue.map_or(!en_partie_trip, |v| v.sobre)
}
#[unsafe(export_name = "trip_image_ouverture_fin")]
pub extern "C" fn ouverture_fin(e: &Etat, confort: bool) -> f32 {
    if confort || e.phase != FIN_DE_NUIT {
        return 1.0;
    }
    let u = ((e.fin - 0.14) / 0.48).clamp(0.0, 1.0);
    1.0 - 0.28 * u * u * u * (u * (u * 6.0 - 15.0) + 10.0)
}
#[unsafe(export_name = "trip_image_voile")]
pub extern "C" fn voile(e: &Etat, astral: bool) -> bool {
    if e.genre == AUCUN
        && e.avant == AUCUN
        && e.phase == SOBRE
        && e.sortie >= 1.0
        && e.penombre <= 0.0
    {
        return false;
    }
    if e.genre == ENFER || e.avant == ENFER {
        return true;
    }
    astral && !astral_couvert(e)
}
#[unsafe(export_name = "trip_image_en_trip")]
pub extern "C" fn en_trip(e: &Etat) -> bool {
    e.genre != AUCUN
}
#[unsafe(export_name = "trip_image_film_pose")]
pub extern "C" fn film_pose(e: &Etat) -> bool {
    let arrive = e.sortie > 0.56 && e.sortie < 1.0;
    (hors_jeu(e) && !arrive) || e.phase == RETOUR_AU_COULOIR
}
#[unsafe(export_name = "trip_image_actif")]
pub extern "C" fn actif(e: &Etat) -> bool {
    en_trip(e) || e.penombre > 0.0005 || e.phase == PENOMBRE || e.phase == FIN_DE_NUIT
}
#[unsafe(export_name = "trip_image_sommet")]
pub extern "C" fn sommet(e: &Etat) -> f32 {
    let mut n = e.base.max(e.niveau);
    for f in &e.fronts {
        if f.rayon >= 0.0 {
            n = n.max(f.vers);
        }
    }
    n
}
#[unsafe(export_name = "trip_image_plat")]
pub extern "C" fn plat(e: &Etat) -> bool {
    e.genre == DUB && e.variante == 1
}
#[unsafe(export_name = "trip_image_relief")]
pub extern "C" fn relief(e: &Etat) -> bool {
    en_trip(e) && sommet(e) > 2.0 && !plat(e)
}
#[unsafe(export_name = "trip_image_lieu")]
pub extern "C" fn lieu(e: &Etat) -> bool {
    en_trip(e) && (sommet(e) > 3.0 || e.avant != AUCUN)
}
#[unsafe(export_name = "trip_image_reste_vitre")]
pub extern "C" fn reste_vitre(e: &Etat) -> f32 {
    if e.phase == ENVOL {
        let s = e.envol * duree_envol(e.genre);
        let choix = s - objets::seuil_choix_vol(e) * duree_envol(e.genre);
        return (1.0 - lisse(s / 0.6)).max(lisse(choix / 0.4));
    }
    if e.phase == RETOUR_AU_COULOIR {
        return lisse((e.retour - 0.15) / 0.40);
    }
    1.0
}
#[unsafe(export_name = "trip_image_envol_plein")]
pub extern "C" fn envol_plein(e: &Etat, confort: bool) -> bool {
    if !en_trip(e) || confort || e.phase != ENVOL || e.base < SOMMET {
        return false;
    }
    !e.fronts.iter().any(|f| f.rayon >= 0.0 && f.vers < SOMMET)
}
#[unsafe(export_name = "trip_image_reflet_sol")]
pub extern "C" fn reflet_sol(e: &Etat, confort: bool) -> bool {
    !envol_plein(e, confort) && !sol_noir(e, confort)
}
pub fn battement(phase_temps: f32, phase_mesure: f32, presence: f32, genre: i32) -> Battement {
    let mut phase = if genre == DUB {
        phase_mesure * 2.0
    } else {
        phase_temps
    };
    phase -= phase.floor();
    let p = presence.clamp(0.0, 1.0);
    Battement {
        pulsation: p * (-4.5 * phase).exp(),
        mesure: if p > 0.01 { phase } else { 0.0 },
    }
}

#[allow(clippy::too_many_arguments)]
pub fn tampon(
    e: &Etat,
    b: Battement,
    confort: bool,
    boule: [f32; 4],
    vitre: [f32; 4],
    pixel: f32,
    astral: bool,
    format: f32,
) -> Tampon {
    let mut t = Tampon {
        u: uniformes(e, if confort { 0.0 } else { b.pulsation }, confort),
        boule,
        vitre,
        ..Default::default()
    };
    t.u.libre = if confort { 0.0 } else { b.mesure };
    t.feu[0] = e.feu * e.feu * (3.0 - 2.0 * e.feu);
    if confort && !ouverture(e, true) {
        t.u.horloge = 20.0;
    }
    t.reglages = [
        if astral || actif(e) { 1.0 } else { 0.0 },
        pixel,
        if astral { 1.0 } else { 0.0 },
        format,
    ];
    t.baie[0][3] = reste_vitre(e);
    t
}

pub fn lire_pose(texte: &str, vx: f32, vy: f32, vz: f32) -> Option<Pose> {
    if texte.len() > 1024 || texte.as_bytes().contains(&0) {
        return None;
    }
    let q = analyser(texte)?;
    let mut pose = Pose {
        etat: Etat::default(),
        confort: q.confort != 0,
        astral: q.astral != 0,
        panneau: match q.panneau {
            1 => Panneau::Verre,
            2 => Panneau::Opaque,
            3 => Panneau::Plat,
            _ => Panneau::Aucun,
        },
        parametres: q,
    };
    let e = &mut pose.etat;
    e.horloge = q.horloge;
    e.chemin = q.chemin;
    e.scene = q.scene;
    e.delire = q.delire;
    if q.mode == 0 || q.mode == 1 {
        return Some(pose);
    }
    if q.mode == 3 {
        e.sortie = q.position;
        e.horloge = film(e.sortie);
        return Some(pose);
    }
    if q.mode == 4 || q.mode == 5 {
        e.phase = FIN_DE_NUIT;
        e.matin = q.mode == 4;
        if !e.matin {
            e.penombre = 1.0;
        }
        e.fin = q.position;
        e.horloge += e.fin * if e.matin { MATIN } else { FIN };
        return Some(pose);
    }
    if q.mode == 2 {
        e.phase = PENOMBRE;
        e.penombre = q.position;
        return Some(pose);
    }
    e.genre = q.genre;
    e.variante = q.variante;
    e.phase = MONTEE;
    e.temps = q.temps;
    e.lueur = if e.genre == ENFER { 1.0 } else { 0.0 };
    e.nuit = e.lueur;
    let onde = |e: &mut Etat, de: f32, vers: f32, depuis: f32| {
        e.base = de;
        e.palier = vers.floor();
        e.monte = vers - e.palier;
        e.niveau = vers;
        let rayon = VITESSE_ONDE * depuis;
        if rayon > PORTEE {
            e.base = vers;
        } else {
            e.fronts[0] = Front {
                x: vx,
                y: vy,
                z: vz,
                rayon,
                vers,
            };
        }
        e.presence = if q.chose >= 0.0 {
            q.chose
        } else {
            trip_choseVisee(e)
        };
    };
    if q.mode == 8 {
        e.avant = q.avant;
        e.varianteAvant = q.variante_avant;
        e.base = NIVEAU_POSE;
        e.palier = NIVEAU_POSE;
        e.niveau = NIVEAU_POSE;
        e.monte = 0.0;
        e.retour = q.position;
        e.envol = 0.66;
        let age = e.retour * duree_pose(e.avant);
        e.lueur = if e.genre == ENFER {
            (age / 0.5).clamp(0.0, 1.0)
        } else {
            0.0
        };
        e.nuit = if e.genre == ENFER {
            (age / 0.5).clamp(0.0, 1.0)
        } else if e.avant == ENFER {
            (1.0 - age / 0.9).clamp(0.0, 1.0)
        } else {
            0.0
        };
        e.presence = q.chose.max(0.0);
        return Some(pose);
    }
    if q.mode == 9 {
        e.base = 3.0;
        e.palier = 3.0;
        e.niveau = 3.0;
        e.monte = 0.0;
        e.presence = trip_choseVisee(e);
        e.renvois = 4;
        trip_rate(e, vx, vy, vz);
        let mut r = q.position;
        while r > 0.0 {
            let dt = 1.0 / 120.0;
            trip_pas(e, dt);
            r -= dt;
        }
        if q.chose >= 0.0 {
            e.presence = q.chose;
        }
        return Some(pose);
    }
    if q.mode == 10 {
        e.phase = ENVOL;
        e.lueur = 0.0;
        e.envol = q.position;
        onde(e, 4.5, 5.0, e.envol * duree_envol(e.genre));
        e.temps += e.envol * duree_envol(e.genre);
        return Some(pose);
    }
    if q.mode == 11 {
        e.phase = RETOUR_AU_COULOIR;
        e.lueur = 0.0;
        e.nuit = 0.0;
        e.envol = 1.0;
        e.base = 5.0;
        e.palier = 5.0;
        e.niveau = 5.0;
        e.monte = 0.0;
        e.presence = if q.chose >= 0.0 {
            q.chose
        } else {
            trip_choseVisee(e)
        };
        e.retour = q.position;
        e.temps += duree_envol(e.genre) + e.retour * RETOUR;
        return Some(pose);
    }
    if q.mode == 7 {
        onde(e, q.de, q.vers, q.position);
        if q.vers <= 0.0 {
            e.phase = SOBRE;
        }
    } else {
        e.base = q.de;
        e.niveau = q.de;
        e.palier = q.de.floor();
        e.monte = q.de - e.palier;
        e.presence = if q.chose >= 0.0 {
            q.chose
        } else {
            trip_choseVisee(e)
        };
    }
    if e.niveau <= 0.0 && e.base <= 0.0 && e.fronts[0].rayon < 0.0 {
        *e = Etat::default();
        e.horloge = q.horloge;
        e.chemin = q.chemin;
    }
    Some(pose)
}

const _: () = {
    assert!(size_of::<Pose>() == 368 && std::mem::offset_of!(Pose, parametres) == 276);
    assert!(size_of::<Battement>() == 8);
};

#[unsafe(no_mangle)]
extern "C" fn trip_image_uniformes(e: &Etat, rythme: f32, confort: bool, sortie: &mut Uniformes) {
    *sortie = uniformes(e, rythme, confort);
}

#[unsafe(no_mangle)]
extern "C" fn trip_image_battement(
    temps: f32,
    mesure: f32,
    presence: f32,
    genre: i32,
    sortie: &mut Battement,
) {
    *sortie = battement(temps, mesure, presence, genre);
}

#[unsafe(no_mangle)]
extern "C" fn trip_image_tampon(
    e: &Etat,
    b: &Battement,
    confort: bool,
    boule: &[f32; 4],
    vitre: &[f32; 4],
    pixel: f32,
    astral: bool,
    format: f32,
    sortie: &mut Tampon,
) {
    *sortie = tampon(e, *b, confort, *boule, *vitre, pixel, astral, format);
}

#[unsafe(no_mangle)]
unsafe extern "C" fn trip_image_pose(
    texte: *const u8,
    taille: usize,
    vx: f32,
    vy: f32,
    vz: f32,
    sortie: &mut Pose,
) -> bool {
    if texte.is_null() || taille > 1024 {
        return false;
    }
    // SAFETY : l'hôte garde la chaîne contiguë en vie pendant la lecture.
    let octets = unsafe { std::slice::from_raw_parts(texte, taille) };
    let Ok(t) = std::str::from_utf8(octets) else {
        return false;
    };
    let Some(p) = lire_pose(t, vx, vy, vz) else {
        return false;
    };
    *sortie = p;
    true
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn tailles_et_offsets() {
        assert_eq!(core::mem::size_of::<Uniformes>(), 160);
        assert_eq!(core::mem::size_of::<Tampon>(), 1296);
        assert_eq!(core::mem::align_of::<Uniformes>(), 16);
        assert_eq!(core::mem::align_of::<Tampon>(), 16);
    }

    #[test]
    fn poses_de_base() {
        let p = lire_pose("sobre", 0.0, 0.0, 350.0).unwrap();
        let e = p.etat;
        assert_eq!((e.phase, p.astral), (0, false));
        let e = lire_pose("sortie:0.5", 0.0, 0.0, 350.0).unwrap().etat;
        assert_eq!(e.sortie, 0.5);
        assert_eq!(e.horloge, film(0.5));
        let e = lire_pose("prisme:3", 0.0, 0.0, 350.0).unwrap().etat;
        assert_eq!((e.genre, e.base, e.niveau), (1, 3.0, 3.0));
        let e = lire_pose("dub:2>3@0.6", 10.0, 20.0, 350.0).unwrap().etat;
        assert_eq!(e.fronts[0].x, 10.0);
        assert_eq!(e.fronts[0].rayon, 2100.0);
        assert!(lire_pose("dub:6", 0.0, 0.0, 0.0).is_none());
    }

    #[test]
    fn tampon_reglages() {
        let e = lire_pose("prisme:3", 0.0, 0.0, 350.0).unwrap().etat;
        let t = tampon(
            &e,
            Battement {
                pulsation: 0.5,
                mesure: 0.25,
            },
            false,
            [1.0, 2.0, 3.0, 4.0],
            [5.0, 6.0, 7.0, 8.0],
            0.01,
            true,
            1.6,
        );
        assert_eq!(t.u.battement, 0.5);
        assert_eq!(t.u.libre, 0.25);
        assert_eq!(t.reglages, [1.0, 0.01, 1.0, 1.6]);
        assert_eq!(t.boule, [1.0, 2.0, 3.0, 4.0]);
        assert_eq!(t.vitre, [5.0, 6.0, 7.0, 8.0]);
        assert_eq!(t.baie[0][3], 1.0);
    }

    #[test]
    fn presences() {
        let e = Etat {
            genre: ENFER,
            phase: MONTEE,
            base: 1.0,
            ..Default::default()
        };
        assert_eq!(genre_presences(&e, false), Presences::Chair);
        assert_eq!(part_presences(&e, true), 1.0);
    }
}
