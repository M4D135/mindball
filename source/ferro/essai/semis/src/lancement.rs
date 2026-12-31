//! Sélection du mode avant d'ouvrir une fenêtre, le profil ou le périphérique audio.
use std::ffi::{CStr, c_char};

#[repr(i32)]
#[derive(Clone, Copy, PartialEq, Debug)]
enum Mode {
    Erreur = -1,
    Jeu,
    Verification,
    Photos,
    Poses,
    Bande,
    Bilan,
}
#[repr(C)]
#[derive(Debug)]
struct Lancement {
    mode: Mode,
    pilote: i32,
    argc: i32,
}

fn pilote(nom: &[u8]) -> Result<i32, &'static str> {
    match nom {
        b"parfait" => Ok(0),
        b"debutant-souris" => Ok(1),
        b"habitue-souris" => Ok(2),
        _ => Err("Pilote inconnu : parfait, debutant-souris ou habitue-souris."),
    }
}

fn choisir(
    args: &mut Vec<&[u8]>,
    env: Option<&[u8]>,
) -> Result<(Mode, i32, Option<usize>), &'static str> {
    let mut choix = env.map(pilote).transpose()?.unwrap_or(0);
    let pos = args.iter().position(|&a| a == b"--pilote");
    if let Some(i) = pos {
        choix = pilote(args.get(i + 1).copied().unwrap_or_default())?;
        args.drain(i..i + 2);
    }
    let mode = match args.first().copied().unwrap_or_default() {
        b"--essai" => return Err("Le mode d’essai exige le candidat isolé."),
        b"--verifier-demarrage" if args.len() == 1 => Mode::Verification,
        b"--verifier-demarrage" => return Err(""),
        b"--bande" if args.len() > 1 => Mode::Bande,
        b"--bilan" if args.len() > 1 => Mode::Bilan,
        b"--photos" if args.len() > 1 => Mode::Photos,
        b"--poses" if args.len() > 2 => Mode::Poses,
        _ => Mode::Jeu,
    };
    Ok((mode, choix, pos))
}

// argv est le tableau modifiable de main, avec son pointeur nul terminal.
// Les chemins restent des octets natifs, sans conversion UTF-8.
#[unsafe(no_mangle)]
unsafe extern "C" fn trip_lancement_mac(
    argc: i32,
    argv: *mut *mut c_char,
    env: *const c_char,
) -> Lancement {
    let erreur = Lancement {
        mode: Mode::Erreur,
        pilote: 0,
        argc,
    };
    if argc < 1 || argv.is_null() {
        return erreur;
    }
    let v = unsafe { std::slice::from_raw_parts_mut(argv, argc as usize + 1) };
    if v[..argc as usize].iter().any(|a| a.is_null()) {
        return erreur;
    }
    let mut args = v[1..argc as usize]
        .iter()
        .map(|&a| unsafe { CStr::from_ptr(a) }.to_bytes())
        .collect();
    let env = (!env.is_null()).then(|| unsafe { CStr::from_ptr(env) }.to_bytes());
    match choisir(&mut args, env) {
        Ok((mode, pilote, pos)) => {
            if let Some(i) = pos {
                v.copy_within(i + 3.., i + 1);
            }
            Lancement {
                mode,
                pilote,
                argc: 1 + args.len() as i32,
            }
        }
        Err(msg) => {
            if !msg.is_empty() {
                use std::io::Write;
                let _ = writeln!(std::io::stderr(), "{msg}");
            }
            erreur
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn choix_pilote_et_arguments() {
        let mut v = [
            c"Mindball",
            c"--poses",
            c"dossier",
            c"--pilote",
            c"habitue-souris",
            c"sobre",
        ]
        .map(|s| s.as_ptr().cast_mut())
        .to_vec();
        v.push(std::ptr::null_mut());
        let l = unsafe { trip_lancement_mac(6, v.as_mut_ptr(), c"parfait".as_ptr()) };
        assert_eq!((l.mode, l.pilote, l.argc), (Mode::Poses, 2, 4));
        assert_eq!(unsafe { CStr::from_ptr(v[3]) }, c"sobre");
        assert!(v[4].is_null());
    }
    #[test]
    fn options_et_erreurs() {
        for (nom, m) in [
            (b"--photos".as_slice(), Mode::Photos),
            (b"--bande", Mode::Bande),
            (b"--bilan", Mode::Bilan),
        ] {
            assert_eq!(
                choisir(&mut vec![nom, b"\xff"], Some(b"debutant-souris")).unwrap(),
                (m, 1, None)
            );
        }
        assert_eq!(choisir(&mut vec![], None).unwrap().0, Mode::Jeu);
        assert_eq!(
            choisir(&mut vec![b"--verifier-demarrage"], None).unwrap().0,
            Mode::Verification
        );
        assert!(choisir(&mut vec![b"--verifier-demarrage", b"autre"], None).is_err());
        assert!(choisir(&mut vec![b"--essai"], None).is_err());
        assert!(choisir(&mut vec![b"--pilote"], None).is_err());
        assert!(choisir(&mut vec![], Some(b"inconnu")).is_err());
    }
}
