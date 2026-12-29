//! Fonctions extraites de RicocheySimulation.cpp, version 0.1.9 (54).
pub mod core;
pub use core::{Ball, cap, launch};
/// Interface de transition vers les deux hôtes natifs du build 54.
/// Les structures passent par valeur, sans vue sur la mémoire du moteur.
#[repr(C)]
pub struct StepResult {
    pub ball: Ball,
    pub mask: u8,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_step(
    mut ball: Ball,
    speed: f32,
    hx: f64,
    hy: f64,
    dt: f32,
) -> StepResult {
    let mask = ball.step_dt(speed, hx, hy, dt);
    StepResult { ball, mask }
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_launch(stage: i32, difficulty: i32) -> f32 {
    core::launch_for(stage.max(0) as usize, difficulty)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_cap(stage: i32, difficulty: i32) -> f32 {
    core::cap_for(stage.max(0) as usize, difficulty)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_time(stage: i32) -> f32 {
    match stage {
        ..=0 => 140.,
        1..=2 => 135.,
        3..=7 => 130.,
        _ => (135. - ((stage - 7) as f32 / 4.).floor()).max(120.),
    }
}
#[cfg(target_os = "macos")]
mod metal;
pub mod paroi;

/// Vue empruntée du code généré, valide jusqu'à la fin du processus.
#[cfg(target_os = "windows")]
#[repr(C)]
pub struct SourceDx {
    pub data: *const u8,
    pub size: usize,
}

#[cfg(target_os = "windows")]
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_hlsl() -> SourceDx {
    let source = ferro_nuanceurs::ricochey_dx::jeu();
    SourceDx {
        data: source.as_ptr(),
        size: source.len(),
    }
}

/// La branche avec la courbe au sas 2 appelle explicitement cette variante.
#[cfg(target_os = "windows")]
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_hlsl_virages() -> SourceDx {
    let source = ferro_nuanceurs::ricochey_dx::voyage();
    SourceDx {
        data: source.as_ptr(),
        size: source.len(),
    }
}
pub mod voyage;

pub mod maillage;
pub use ferro_arcade::manette;
pub use ferro_arcade::pilote;
pub use ferro_arcade::portes;
pub mod reprise;

pub mod bonus;
pub mod impacts;

#[cfg(any(windows, test))]
mod programmes;

#[cfg(windows)]
pub use programmes::verifier_warp;
pub mod boss;
pub mod mirage;
pub mod musique;
pub mod optique;
pub mod raquette;

#[cfg(any(windows, target_os = "macos"))]
pub use ferro::manettes as manettes_ferro;

mod surfaces;
pub mod volumes;
mod volumes_ffi;

pub mod mobiles;
mod mobiles_ffi;

pub mod simulation;
mod simulation_ffi;

pub mod bruitages;
mod bruitages_ffi;

// Modules du portage intégral, un lot par agent.
pub mod attract;
pub mod bille_tenue;
pub mod cloison;
pub mod consigne;
pub mod decors;
pub mod demo_cronus;
pub mod depot;
#[cfg(target_os = "macos")]
pub use ferro_arcade::depot_mac;
#[cfg(windows)]
pub mod depot_win;
pub mod effets;
pub mod infini;
pub mod loot;
pub mod matieres;
pub mod modes;
pub mod niveaux;
pub mod niveaux_donnees;
pub use ferro_arcade::nombres;
pub mod partie;
pub use ferro_arcade::progression;
pub mod realisation;
pub use ferro_arcade::reglages;
pub mod ressources;
pub use ferro_arcade::route_voyage;
pub mod scene;
pub mod sequenceur;
pub mod son;
pub use ferro_arcade::sortie;
#[cfg(target_os = "macos")]
pub use ferro_arcade::sortie_mac;
#[cfg(any(windows, target_os = "macos"))]
pub use ferro_arcade::sortie_win;
pub mod syncope;
pub mod textes;
pub mod trame;
pub mod types;
pub mod vitrine;
