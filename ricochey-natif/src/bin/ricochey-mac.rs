//! RICOCHEY pour Mac (`main` de `Mac.mm`). Avec `--essai`, les contrôles
//! décrits par l'environnement (voir `hote_mac::captures`) ; avec
//! `--verifier-demarrage`, quatre images du titre sans fenêtre.
#[cfg(target_os = "macos")]
fn main() {
    use ricochey_natif::hote_mac::fenetre::Demarrage;
    let args: Vec<String> = std::env::args().collect();
    let demarrage = match args.get(1).map(String::as_str) {
        Some("--essai") if args.len() == 2 => Demarrage::Essai,
        Some("--verifier-demarrage") if args.len() == 2 => Demarrage::Verification,
        _ if args.len() == 1 => Demarrage::Normal,
        _ => {
            eprintln!("Usage : ricochey-mac [--essai | --verifier-demarrage]");
            std::process::exit(2);
        }
    };
    std::process::exit(ricochey_natif::hote_mac::fenetre::principal(demarrage));
}
#[cfg(not(target_os = "macos"))]
fn main() {
    eprintln!("Cette application est celle du Mac : ricochey-win pour Windows.");
    std::process::exit(2);
}
