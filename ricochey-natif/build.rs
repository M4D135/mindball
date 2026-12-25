//! Version minimale de macOS des clients et des bancs : celle de l'original.
//! AppKit, CoreGraphics et CoreText en tiennent compte.
//!
//! Sous Windows, joint à `ricochey-win` seul l'icône et la version de
//! l'original compilé avec `-DRICOCHEY_CANDIDAT_VOYAGE=1`. L'icône vient du
//! dossier `ressources` de l'original, désigné par `RICOCHEY_RESSOURCES` ;
//! `windres` vient de `WINDRES_WINDOWS`, sinon du dossier de `CXX_WINDOWS`.
//! Sans l'un ou l'autre, un avertissement est affiché et la compilation
//! continue sans ressource, pour que `cargo check` marche partout.
use std::{env, path::PathBuf, process::Command};

fn avertir(message: &str) {
    println!("cargo::warning={message}");
}

fn windres() -> Option<PathBuf> {
    if let Ok(windres) = env::var("WINDRES_WINDOWS")
        && !windres.is_empty()
    {
        let chemin = PathBuf::from(&windres);
        if chemin.is_file() {
            return Some(chemin);
        }
        avertir(&format!(
            "WINDRES_WINDOWS={windres} introuvable : ressource Windows non jointe"
        ));
        return None;
    }
    let cxx = env::var("CXX_WINDOWS").ok().filter(|c| !c.is_empty())?;
    let candidat = PathBuf::from(&cxx);
    let tige = candidat.file_stem().and_then(|s| s.to_str())?;
    let dossier = candidat
        .parent()
        .map(PathBuf::from)
        .unwrap_or_else(|| PathBuf::from("."));
    let nom = tige
        .strip_suffix("clang++")
        .map(|tige| format!("{tige}windres"))
        .unwrap_or_else(|| "x86_64-w64-mingw32-windres".to_string());
    let chemin = dossier.join(&nom);
    if chemin.is_file() {
        Some(chemin)
    } else {
        avertir(&format!(
            "windres {nom} introuvable près de CXX_WINDOWS={cxx} : ressource Windows non jointe"
        ));
        None
    }
}

fn main() {
    println!("cargo::rerun-if-changed=build.rs");
    println!("cargo::rerun-if-changed=windows/Ricochey.rc");
    println!("cargo::rerun-if-changed=windows/Identite.h");
    println!("cargo::rerun-if-env-changed=RICOCHEY_RESSOURCES");
    println!("cargo::rerun-if-env-changed=WINDRES_WINDOWS");
    println!("cargo::rerun-if-env-changed=CXX_WINDOWS");
    if env::var("CARGO_CFG_TARGET_OS").as_deref() == Ok("macos") {
        println!("cargo::rustc-link-arg-bin=ricochey-mac=-mmacosx-version-min=15.0");
    }
    if env::var("CARGO_CFG_TARGET_OS").as_deref() != Ok("windows") {
        return;
    }
    // L'icône vit hors du dépôt : sans ce suivi, une modification sur place
    // ne régénérerait pas la ressource liée. Déclaré même si l'icône est
    // absente, pour qu'une première compilation sans icône régénère quand
    // elle apparaît, sans changement d'environnement.
    let Some(ressources) = env::var("RICOCHEY_RESSOURCES")
        .ok()
        .filter(|r| !r.is_empty())
    else {
        avertir("RICOCHEY_RESSOURCES absent ou sans Ricochey.ico : ressource Windows non jointe");
        return;
    };
    println!(
        "cargo::rerun-if-changed={}",
        PathBuf::from(&ressources).join("Ricochey.ico").display()
    );
    if !PathBuf::from(&ressources).join("Ricochey.ico").is_file() {
        avertir("RICOCHEY_RESSOURCES absent ou sans Ricochey.ico : ressource Windows non jointe");
        return;
    }
    let Some(windres) = windres() else {
        avertir(
            "windres indisponible (WINDRES_WINDOWS ou CXX_WINDOWS) : ressource Windows non jointe",
        );
        return;
    };
    let manifeste = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("windows");
    let rc = manifeste.join("Ricochey.rc");
    let sortie = PathBuf::from(env::var("OUT_DIR").unwrap()).join("ricochey-win-resource.o");
    let statut = Command::new(&windres)
        .arg("-DRICOCHEY_CANDIDAT_VOYAGE=1")
        .arg("-I")
        .arg(&manifeste)
        .arg("-I")
        .arg(&ressources)
        .arg("-i")
        .arg(&rc)
        .arg("-o")
        .arg(&sortie)
        .arg("-O")
        .arg("coff")
        .status();
    match statut {
        Ok(statut) if statut.success() => {
            println!(
                "cargo::rustc-link-arg-bin=ricochey-win={}",
                sortie.display()
            );
        }
        Ok(statut) => avertir(&format!(
            "windres a échoué ({statut}) sur {} : ressource Windows non jointe",
            rc.display()
        )),
        Err(e) => avertir(&format!(
            "windres {} introuvable ({e}) : ressource Windows non jointe",
            windres.display()
        )),
    }
}
