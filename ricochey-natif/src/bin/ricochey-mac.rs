//! RICOCHEY pour Mac (`main` de `Mac.mm`). Avec `--essai`, les contrôles
//! décrits par l'environnement (voir `hote_mac::captures`) ; avec
//! `--verifier-demarrage`, quatre images du titre sans fenêtre.
#[cfg(target_os = "macos")]
fn main() {
    use ricochey_natif::hote_mac::fenetre::Demarrage;
    use std::ffi::OsStr;
    // Comme `strcmp` sur argv : aucun argument n'est converti en texte, un
    // octet non UTF-8 ne fait donc pas échouer le programme.
    let mut args = std::env::args_os();
    let _programme = args.next();
    let premier = args.next();
    let demarrage = match premier.as_deref() {
        Some(a) if a == OsStr::new("--essai") => Demarrage::Essai,
        Some(a) if a == OsStr::new("--verifier-demarrage") => {
            if args.next().is_some() {
                std::process::exit(2);
            }
            Demarrage::Verification
        }
        _ => Demarrage::Normal,
    };
    std::process::exit(ricochey_natif::hote_mac::fenetre::principal(demarrage));
}
#[cfg(not(target_os = "macos"))]
fn main() {
    eprintln!("Cette application est celle du Mac : ricochey-win pour Windows.");
    std::process::exit(2);
}
