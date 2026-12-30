//! Fonctions extraites de RicocheySimulation.cpp, version 0.1.9 (54).
pub use ferro_arcade::{
    Ball, StepResult, cap, core, launch, ricochey_cap, ricochey_launch, ricochey_step,
    ricochey_time,
};
#[cfg(target_os = "macos")]
mod metal;
#[cfg(target_os = "macos")]
pub use ferro_arcade::quartz;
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
pub use ferro_arcade::voyage;

pub use ferro_arcade::maillage;
pub use ferro_arcade::manette;
pub use ferro_arcade::pilote;
pub use ferro_arcade::portes;
pub mod reprise;

pub use ferro_arcade::bonus;
pub use ferro_arcade::impacts;

#[cfg(any(windows, test))]
mod programmes;

#[cfg(windows)]
pub use programmes::verifier_warp;
pub use ferro_arcade::boss;
pub use ferro_arcade::mirage;
pub use ferro_arcade::musique;
pub mod optique;
pub use ferro_arcade::raquette;

#[cfg(any(windows, target_os = "macos"))]
pub use ferro::manettes as manettes_ferro;

pub use ferro_arcade::solides as volumes;

pub use ferro_arcade::mobiles;

pub use ferro_arcade::simulation;

pub use ferro_arcade::bruitages;

// Modules du portage intégral, un lot par agent.
pub mod attract;
pub use ferro_arcade::bille_tenue;
pub use ferro_arcade::cloison;
pub mod consigne;
pub mod decors;
pub use ferro_arcade::demo_cronus;
pub mod depot;
#[cfg(target_os = "macos")]
pub use ferro_arcade::depot_mac;
#[cfg(windows)]
pub mod depot_win;
pub mod effets;
pub use ferro_arcade::infini;
pub use ferro_arcade::loot;
pub use ferro_arcade::matieres;
pub use ferro_arcade::modes;
pub use ferro_arcade::niveaux;
pub use ferro_arcade::niveaux_donnees;
pub use ferro_arcade::nombres;
pub mod partie;
pub use ferro_arcade::progression;
pub mod realisation;
pub use ferro_arcade::reglages;
pub mod ressources;
pub use ferro_arcade::route_voyage;
pub mod scene;
pub use ferro_arcade::sequenceur;
pub mod son;
pub use ferro_arcade::sortie;
#[cfg(target_os = "macos")]
pub use ferro_arcade::sortie_mac;
#[cfg(any(windows, target_os = "macos"))]
pub use ferro_arcade::sortie_win;
pub use ferro_arcade::syncope;
pub use ferro_arcade::textes;
pub use ferro_arcade::trame;
pub use ferro_arcade::types;
pub use ferro_arcade::vitrine;
