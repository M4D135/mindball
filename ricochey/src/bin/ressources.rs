//! Prépare les ressources calculées de RICOCHEY.
use ricochey::ressources;
use std::{env, ffi::OsString, io, path::Path, process::ExitCode};

const USAGE: &str = "Usage : ressources mac FERRO SORTIE
        ressources windows FERRO SORTIE [RECU]
        ressources maillages ORIGINE SORTIE
        ressources environnement NEONS
        ressources masque ORME.PNG SORTIE.RGBA
        ressources surfaces ENTREE NOUVEAU_DOSSIER";

fn main() -> ExitCode {
    let arguments: Vec<OsString> = env::args_os().skip(1).collect();
    let Some((action, chemins)) = arguments.split_first() else {
        eprintln!("{USAGE}");
        return ExitCode::from(2);
    };
    let chemins: Vec<&Path> = chemins.iter().map(Path::new).collect();
    let journal = &mut io::stdout().lock();
    let resultat = match (action.to_str(), chemins.as_slice()) {
        (Some("mac"), [ferro, sortie]) => ressources::preparer_mac(ferro, sortie, journal),
        (Some("windows"), [ferro, sortie]) => {
            ressources::preparer_windows(ferro, sortie, None, journal)
        }
        (Some("windows"), [ferro, sortie, recu]) => {
            ressources::preparer_windows(ferro, sortie, Some(recu), journal)
        }
        (Some("maillages"), [origine, sortie]) => ressources::maillages(origine, sortie, journal),
        (Some("environnement"), [sortie]) => ressources::environnement(sortie, journal),
        (Some("masque"), [source, sortie]) => ressources::fichier_masque(source, sortie)
            .map_err(|e| format!("{}: {e}", source.display())),
        (Some("surfaces"), [entree, sortie]) => {
            match ressources::preparer_surfaces(entree, sortie, journal) {
                Ok(0) => return ExitCode::from(3),
                autre => autre.map(|_| ()),
            }
        }
        _ => {
            eprintln!("{USAGE}");
            return ExitCode::from(2);
        }
    };
    match resultat {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("{e}");
            ExitCode::FAILURE
        }
    }
}
