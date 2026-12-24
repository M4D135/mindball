//! RICOCHEY C1 pour Windows (`wWinMain` de `Fenetre.cpp`).
#![cfg_attr(windows, windows_subsystem = "windows")]

#[cfg(windows)]
fn main() {
    use ricochey_natif::hote_win::{principal, windows::Windows};
    let code = principal(&Windows::default(), Windows::montrer());
    std::process::exit(code);
}
#[cfg(not(windows))]
fn main() {
    eprintln!("Cette application est celle de Windows : ricochey-mac pour ce Mac.");
    std::process::exit(2);
}
