//! Clients natifs de RICOCHEY, entièrement en Rust.
#[cfg(target_os = "macos")]
pub mod hote_mac;
#[cfg(windows)]
pub mod hote_win;
#[cfg(target_os = "macos")]
pub mod menu_mac;
#[cfg(windows)]
pub mod menu_win;
#[cfg(windows)]
pub mod rendu_dx;
#[cfg(target_os = "macos")]
pub mod rendu_mac;
