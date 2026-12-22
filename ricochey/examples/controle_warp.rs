//! Diagnostic Windows hors ligne. Aucun chargement de sauvegarde du jeu.
#[cfg(windows)]
fn main() -> Result<(), String> {
    ricochey::verifier_warp()?;
    println!("RICOCHEY Voyage C1, 8 programmes Direct3D et format de sommets validés par WARP");
    Ok(())
}
#[cfg(not(windows))]
fn main() {
    eprintln!("Ce contrôle requiert Direct3D 11 sous Windows.");
    std::process::exit(2)
}
