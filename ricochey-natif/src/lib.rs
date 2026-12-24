//! Clients natifs de RICOCHEY, entièrement en Rust.
#[cfg(target_os = "macos")]
pub mod hote_mac;
// Compilé partout : son déroulement se compare à l'original sur Mac.
pub mod hote_win;
#[cfg(target_os = "macos")]
pub mod menu_mac;
// Compilé partout : sa mise en page se compare à l'original sur Mac.
pub mod menu_win;
// Compilé partout : ses appels à Direct3D se comparent à l'original sur Mac.
pub mod rendu_dx;
#[cfg(target_os = "macos")]
pub mod rendu_mac;
