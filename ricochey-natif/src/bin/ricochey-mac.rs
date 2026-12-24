//! RICOCHEY C1 pour Mac (`main` de `Mac.mm`). Avec `--essai`, les contrôles
//! décrits par l'environnement (voir `hote_mac::captures`).
#[cfg(target_os = "macos")]
fn main() {
    let essai = std::env::args_os().nth(1).is_some_and(|a| a == "--essai");
    std::process::exit(ricochey_natif::hote_mac::fenetre::principal(essai));
}
#[cfg(not(target_os = "macos"))]
fn main() {
    eprintln!("Cette application est celle du Mac : ricochey-win pour Windows.");
    std::process::exit(2);
}
