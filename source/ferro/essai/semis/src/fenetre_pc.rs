//! Préférences persistées de la fenêtre Windows.
use std::path::{Path, PathBuf};
#[cfg(target_os = "windows")]
const FIN_LIGNE: &str = "\r\n";
#[cfg(not(target_os = "windows"))]
const FIN_LIGNE: &str = "\n";

unsafe fn chemin_depuis(octets: *const u8, taille: usize) -> Option<PathBuf> {
    if octets.is_null() {
        return None;
    }
    // SAFETY : l'appelant garantit `taille` octets lisibles à `octets`.
    let brut = unsafe { std::slice::from_raw_parts(octets, taille) };
    let texte = std::str::from_utf8(brut).ok()?;
    Some(PathBuf::from(texte))
}

fn chemin_tmp(chemin: &Path) -> PathBuf {
    let mut nom = chemin.as_os_str().to_owned();
    nom.push(".tmp");
    PathBuf::from(nom)
}
fn lire_entiers(texte: &str) -> Vec<i32> {
    texte
        .split_ascii_whitespace()
        .take(15)
        .map_while(|m| m.parse::<i32>().ok())
        .collect()
}

fn ecrire_options(chemin: &Path, o: &Options) -> bool {
    if chemin.as_os_str().is_empty() || o.version == 0 {
        return false;
    }
    if let Some(parent) = chemin.parent()
        && !parent.as_os_str().is_empty()
        && std::fs::create_dir_all(parent).is_err()
    {
        return false;
    }
    let tmp = chemin_tmp(chemin);
    let mut contenu = format!("{} {}{}", o.version, o.confort, FIN_LIGNE);
    if o.complet != 0 {
        contenu.push_str(&format!(
            "{} {} {} {} {} {} {} {} {} {} {} {} {}{FIN_LIGNE}",
            o.langue,
            o.difficulte,
            o.sensibilite,
            o.croisiere_rapide,
            o.auto_demo,
            o.pleine_definition,
            o.palette,
            o.grand_hud,
            o.son_actif,
            o.musique_active,
            o.effets,
            o.musique,
            o.plein_ecran
        ));
    }
    use std::io::Write;
    let Ok(mut f) = std::fs::File::create_new(&tmp) else {
        return false;
    };
    let ok = f.write_all(contenu.as_bytes()).is_ok();
    drop(f);
    if !ok {
        let _ = std::fs::remove_file(&tmp);
        return false;
    }
    match std::fs::rename(&tmp, chemin) {
        Ok(()) => true,
        Err(_) => {
            let _ = std::fs::remove_file(&tmp);
            false
        }
    }
}

fn lire_options(chemin: &Path, version_max: i32, o: &mut Options) {
    let Ok(texte) = std::fs::read_to_string(chemin) else {
        return;
    };
    let nombres = lire_entiers(&texte);
    let Some(&version) = nombres.first() else {
        return;
    };
    let Some(&confort) = nombres.get(1) else {
        return;
    };
    if !(1..=version_max).contains(&version) || !(0..=1).contains(&confort) {
        return;
    }
    o.version = version;
    o.confort = confort;
    if nombres.len() < 15 {
        return;
    }
    let p = &nombres[2..15];
    if !(0..=2).contains(&p[0])
        || !(0..=2).contains(&p[1])
        || !(50..=200).contains(&p[2])
        || !p[3..10]
            .iter()
            .chain(&p[12..13])
            .all(|x| (0..=1).contains(x))
        || !(0..=100).contains(&p[11])
        || !(0..=100).contains(&p[10])
    {
        return;
    }
    o.langue = p[0];
    o.difficulte = p[1];
    o.sensibilite = p[2];
    o.croisiere_rapide = p[3];
    o.auto_demo = p[4];
    o.pleine_definition = p[5];
    o.palette = p[6];
    o.grand_hud = p[7];
    o.son_actif = p[8];
    o.musique_active = p[9];
    o.effets = p[10];
    o.musique = p[11];
    o.plein_ecran = p[12];
    o.complet = 1;
}

/// `ui::Etat` restreint aux champs persistés par `Options`, dans l'ordre
/// d'écriture Windows : langue, difficulté, sensibilité, croisière rapide,
/// auto-démo, pleine définition, palette, grand HUD, son, musique,
/// effets, musique (volume), plein écran.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Options {
    pub version: i32,
    pub confort: i32,
    pub complet: i32,
    pub langue: i32,
    pub difficulte: i32,
    pub sensibilite: i32,
    pub croisiere_rapide: i32,
    pub auto_demo: i32,
    pub pleine_definition: i32,
    pub palette: i32,
    pub grand_hud: i32,
    pub son_actif: i32,
    pub musique_active: i32,
    pub effets: i32,
    pub musique: i32,
    pub plein_ecran: i32,
}

#[unsafe(no_mangle)]
unsafe extern "C" fn trip_options_lire(
    chemin: *const u8,
    taille: usize,
    version_max: i32,
    o: &mut Options,
) {
    // SAFETY : le chemin UTF-8 de lʼhôte reste valide pendant l’appel.
    let Some(p) = (unsafe { chemin_depuis(chemin, taille) }) else {
        return;
    };
    lire_options(&p, version_max, o);
}

#[unsafe(no_mangle)]
unsafe extern "C" fn trip_options_sauver(chemin: *const u8, taille: usize, o: &Options) -> bool {
    // SAFETY : le chemin UTF-8 de lʼhôte reste valide pendant l’appel.
    let Some(p) = (unsafe { chemin_depuis(chemin, taille) }) else {
        return false;
    };
    ecrire_options(&p, o)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn temporaire(nom: &str) -> PathBuf {
        let mut p = std::env::temp_dir();
        p.push(format!("fenetre_pc_{nom}_{}", std::process::id()));
        p
    }

    fn options_exemple() -> Options {
        Options {
            version: 3,
            confort: 1,
            complet: 1,
            langue: 2,
            difficulte: 1,
            sensibilite: 150,
            croisiere_rapide: 1,
            auto_demo: 1,
            pleine_definition: 0,
            palette: 1,
            grand_hud: 0,
            son_actif: 1,
            musique_active: 0,
            effets: 80,
            musique: 70,
            plein_ecran: 1,
        }
    }

    #[test]
    fn options_aller_retour_et_validation() {
        let chemin = temporaire("ok");
        assert!(ecrire_options(&chemin, &options_exemple()));
        let mut lu = Options::default();
        lire_options(&chemin, 3, &mut lu);
        assert_eq!(lu, options_exemple());

        std::fs::write(&chemin, "4 1\n0 0 100 0 0 0 0 0 1 1 100 100 0\n").unwrap();
        let mut rejete = Options::default();
        lire_options(&chemin, 3, &mut rejete);
        assert_eq!(rejete, Options::default());

        std::fs::write(&chemin, "1 0\n3 0 100 0 0 0 0 0 1 1 100 100 0\n").unwrap();
        let mut invalide = Options::default();
        lire_options(&chemin, 3, &mut invalide);
        assert_eq!(invalide.version, 1);
        assert_eq!(invalide.complet, 0);

        for texte in [
            "2 0 1 1 150 0 1 0 1 0 1 2 80 70 1",
            "2 0 1 1 150 0 1 0 1 0 1 0 80 101 1",
            "2 0 1 1 150 0 non 1 0 1 0 1 0 80 70 1",
        ] {
            std::fs::write(&chemin, texte).unwrap();
            let mut profil = Options::default();
            lire_options(&chemin, 3, &mut profil);
            assert_eq!((profil.version, profil.complet), (2, 0));
        }
        assert!(!ecrire_options(&chemin, &Options::default()));
        let _ = std::fs::remove_file(&chemin);
    }
}
