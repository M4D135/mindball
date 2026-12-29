//! Adaptation des structures de Mindball aux sauvegardes communes de Ferro.
use ferro_arcade::{
    modes::Mode,
    progression::Progression,
    reglages::Reglages,
    reprise::{Format, Point, Reprise},
};

const MINDBALL: Format = Format {
    v1: "MINDBALL-PRISME/1\n",
    v2: "MINDBALL-PRISME/2\n",
    v3: "MINDBALL-PRISME-LOOT/3\n",
};
const _: () = {
    assert!(size_of::<Progression>() == 632);
    assert!(size_of::<Reglages>() == 16);
    assert!(size_of::<Reprise>() == 32);
    assert!(size_of::<Point>() == 48);
};

#[unsafe(no_mangle)]
extern "C" fn trip_records_effacer(p: &mut Progression) {
    p.effacer()
}
#[unsafe(no_mangle)]
extern "C" fn trip_records_niveaux(p: &Progression, m: u8) -> i32 {
    p.stages_termines(Mode(m))
}
#[unsafe(no_mangle)]
extern "C" fn trip_records_meilleur(p: &Progression, m: u8) -> i32 {
    p.meilleur(Mode(m))
}
#[unsafe(no_mangle)]
extern "C" fn trip_records_stage(p: &Progression, m: u8, n: i32) -> i32 {
    p.meilleur_stage(Mode(m), n)
}
#[unsafe(no_mangle)]
extern "C" fn trip_records_total(p: &Progression) -> i32 {
    p.total_termines()
}
#[unsafe(no_mangle)]
extern "C" fn trip_records_valider(p: &mut Progression, m: u8, n: i32, score: i32) -> bool {
    p.terminer_stage(Mode(m), n, score)
}
#[unsafe(no_mangle)]
extern "C" fn trip_records_fin(p: &mut Progression, m: u8, score: i32) -> bool {
    p.terminer_partie(Mode(m), score)
}
fn ecrire<const N: usize>(s: &str, tampon: &mut [u8; N]) -> usize {
    let Some(t) = tampon.get_mut(..s.len()) else {
        return 0;
    };
    t.copy_from_slice(s.as_bytes());
    s.len()
}
#[unsafe(no_mangle)]
extern "C" fn trip_records_texte(p: &Progression, r: &Reglages, t: &mut [u8; 2048]) -> usize {
    ecrire(&p.encoder(r), t)
}
#[unsafe(no_mangle)]
unsafe extern "C" fn trip_records_charger(
    p: &mut Progression,
    r: &mut Reglages,
    s: *const u8,
    n: usize,
) -> bool {
    if s.is_null() || n > 2048 {
        return false;
    }
    // SAFETY : la chaîne de l'hôte reste lisible pour la durée de l'appel.
    p.decoder(unsafe { std::slice::from_raw_parts(s, n) }, r)
}
#[unsafe(no_mangle)]
extern "C" fn trip_reprise_valide(r: &Reprise) -> bool {
    r.valide()
}

macro_rules! codec {
    ($ty:ty,$encoder:ident,$decoder:ident) => {
        #[unsafe(no_mangle)]
        extern "C" fn $encoder(p: &$ty, t: &mut [u8; 180]) -> usize {
            p.encoder_avec(MINDBALL).map_or(0, |s| ecrire(&s, t))
        }
        #[unsafe(no_mangle)]
        unsafe extern "C" fn $decoder(s: *const u8, n: usize, p: &mut $ty) -> bool {
            if s.is_null() || n > 180 {
                return false;
            }
            // SAFETY : la vue de l'hôte couvre les n octets pendant l'appel.
            let octets = unsafe { std::slice::from_raw_parts(s, n) };
            let Some(lu) = std::str::from_utf8(octets)
                .ok()
                .and_then(|s| <$ty>::decoder_avec(s, MINDBALL))
            else {
                return false;
            };
            *p = lu;
            true
        }
    };
}
codec!(Reprise, trip_reprise_encoder, trip_reprise_decoder);
codec!(Point, trip_point_encoder, trip_point_decoder);

#[cfg(target_os = "macos")]
mod mac {
    use super::*;
    use ferro_arcade::{
        depot_mac::{Affichage, Options, Profil},
        route_voyage::EtatV3,
    };
    use std::ffi::{CStr, c_char};

    #[repr(C)]
    struct Preferences {
        options: Options,
        affichage: Affichage,
    }
    const _: () = assert!(size_of::<Preferences>() == 24);

    fn ouvrir(nom: *const c_char) -> Option<Profil> {
        if nom.is_null() {
            return None;
        }
        // SAFETY : les seuls appels proviennent de ProfilMac.cpp, avec chemin.c_str().
        let nom = unsafe { CStr::from_ptr(nom) }.to_str().ok()?;
        Some(Profil::avec_affichage(
            nom.to_owned(),
            MINDBALL,
            Affichage {
                definition: false,
                demo_auto: true,
                avertissement: 0,
            },
        ))
    }
    #[unsafe(no_mangle)]
    extern "C" fn trip_profil_lire(
        nom: *const c_char,
        p: &mut Progression,
        r: &mut Reglages,
        o: &mut Preferences,
    ) -> bool {
        let Some(mut f) = ouvrir(nom) else {
            return false;
        };
        f.progression = p.clone();
        f.options = o.options;
        f.affichage = Some(o.affichage);
        if !f.lire(r) {
            return false;
        }
        *p = f.progression;
        o.options = f.options;
        if let Some(extra) = f.affichage {
            o.affichage = extra;
        }
        true
    }
    #[unsafe(no_mangle)]
    extern "C" fn trip_profil_sauver(
        nom: *const c_char,
        p: &Progression,
        r: &Reglages,
        o: &Preferences,
    ) -> bool {
        let Some(mut f) = ouvrir(nom) else {
            return false;
        };
        f.progression = p.clone();
        f.options = o.options;
        f.affichage = Some(o.affichage);
        f.sauver(r)
    }
    #[unsafe(no_mangle)]
    extern "C" fn trip_scores_lire(nom: *const c_char, p: &mut Progression) -> bool {
        let Some(mut f) = ouvrir(nom) else {
            return false;
        };
        f.records_ferro = p.clone();
        if !f.lire_records() {
            return false;
        }
        *p = f.records_ferro;
        true
    }
    #[unsafe(no_mangle)]
    extern "C" fn trip_scores_sauver(nom: *const c_char, p: &Progression) -> bool {
        let Some(mut f) = ouvrir(nom) else {
            return false;
        };
        f.records_ferro = p.clone();
        f.sauver_records()
    }
    // -1 indique une erreur, 0 l'absence de fichier et 1 une reprise valide.
    #[unsafe(no_mangle)]
    extern "C" fn trip_voyage_lire(nom: *const c_char, p: &mut Reprise) -> i32 {
        let Some(f) = ouvrir(nom) else { return -1 };
        match f.lire_voyage() {
            Err(_) => -1,
            Ok(None) => 0,
            Ok(Some(r)) => {
                *p = r;
                1
            }
        }
    }
    #[unsafe(no_mangle)]
    extern "C" fn trip_voyage_sauver(nom: *const c_char, p: &Reprise) -> bool {
        ouvrir(nom).is_some_and(|f| f.sauver_voyage(p))
    }
    #[unsafe(no_mangle)]
    extern "C" fn trip_loot_lire(nom: *const c_char, p: &mut Point) -> i32 {
        let Some(f) = ouvrir(nom) else { return -1 };
        let lu = f.lire_v3();
        match (lu.etat, lu.point) {
            (EtatV3::Absent, _) => 0,
            (_, Some(v)) => {
                *p = v;
                1
            }
            _ => -1,
        }
    }
    #[unsafe(no_mangle)]
    extern "C" fn trip_loot_sauver(nom: *const c_char, p: &Point) -> bool {
        ouvrir(nom).is_some_and(|f| f.sauver_v3(p))
    }
    #[unsafe(no_mangle)]
    extern "C" fn trip_loot_renouveler(nom: *const c_char, a: &Point, b: &Point) -> bool {
        ouvrir(nom).is_some_and(|f| f.renouveler_v3(a, b))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn signatures_des_voyages() {
        for bareme in [1, 2] {
            let r = Reprise {
                bareme,
                ..Default::default()
            };
            let s = r.encoder_avec(MINDBALL).unwrap();
            assert_eq!(s, format!("MINDBALL-PRISME/{bareme}\n0,0,0,5,0,0\n"));
            assert_eq!(Reprise::decoder_avec(&s, MINDBALL), Some(r));
            assert!(Reprise::decoder(&s).is_none());
            assert!(Reprise::decoder_avec(&r.encoder().unwrap(), MINDBALL).is_none());
        }
    }
    #[test]
    fn lecture_des_capsules() {
        let p = Point::nouvelle(true, false, u64::MAX).unwrap();
        let s = p.encoder_avec(MINDBALL).unwrap();
        assert_eq!(
            s,
            "MINDBALL-PRISME-LOOT/3\n2,18446744073709551615\nMINDBALL-PRISME/2\n0,0,0,5,0,0\n"
        );
        assert_eq!(Point::decoder_avec(&s, MINDBALL), Some(p));
        assert!(Point::decoder(&s).is_none());
        for v in [
            s.replace("MINDBALL-PRISME/2", "RICOCHEY-PRISME/2"),
            s.replace("2,1", "+2,1"),
            s.replace("2,1", "3,1"),
            s + "\n",
        ] {
            assert!(Point::decoder_avec(&v, MINDBALL).is_none());
        }
    }
}

#[cfg(all(test, target_os = "macos"))]
#[test]
fn conserver_options_et_refuser_autre_jeu() {
    use ferro_arcade::depot_mac::{Affichage, Profil};
    use std::fs;
    let dossier = std::env::temp_dir().join(format!("mindball-profil-{}", std::process::id()));
    fs::create_dir(&dossier).unwrap();
    let nom = dossier.join("Profil.plist").to_str().unwrap().to_owned();
    let options = Affichage {
        definition: true,
        demo_auto: false,
        avertissement: 57,
    };
    let mut p = Profil::avec_affichage(nom.clone(), MINDBALL, options);
    let mut reglages = Reglages::default();
    p.progression.terminer_stage(Mode::EPISODE_3, 19, 5678);
    assert!(p.sauver(&reglages));
    let depart = Point::nouvelle(true, false, 17).unwrap();
    assert!(p.sauver_v3(&depart));
    let mut q = Profil::avec_affichage(
        nom.clone(),
        MINDBALL,
        Affichage {
            definition: false,
            demo_auto: true,
            avertissement: 0,
        },
    );
    assert!(q.lire(&mut reglages));
    assert_eq!(q.affichage, Some(options));
    assert_eq!(q.progression, p.progression);
    assert!(!Profil::new(nom).sauver_v3(&depart));
    assert_eq!(q.lire_v3().point, Some(depart));
    fs::remove_dir_all(dossier).unwrap();
}
