//! Grammaire des captures figées, commune aux hôtes Metal et Direct3D.
#![forbid(unsafe_op_in_unsafe_fn)]

use crate::bonus::{K_CHARMES, K_LOOTS};

/// Paramètres d'une pose, à l'interface C.
///
/// Tous les champs sont des `i32` ou des `f32` afin de rester utilisables
/// directement depuis l'hôte.
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct ParametresPose {
    /// 0 sobre, 1 astral, 2 pénombre, 3 sortie, 4 matin, 5 fin,
    /// 6 niveau fixe, 7 onde de niveau, 8 pose, 9 rate, 10 envol, 11 retour.
    pub mode: i32,
    /// 0 aucun, 1 prisme, 2 dub, 3 enfer.
    pub genre: i32,
    /// Genre de départ, même codage que `genre`.
    pub avant: i32,
    /// Variante du genre courant.
    pub variante: i32,
    /// Variante du genre de départ.
    pub variante_avant: i32,
    /// Délire.
    pub delire: i32,
    /// Scène.
    pub scene: i32,
    /// Confort : 0 ou 1.
    pub confort: i32,
    /// Astral : 1 sauf `+nu` ou mode sobre.
    pub astral: i32,
    /// Panneau : 0 aucun, 1 pause, 2 opaque, 3 plat.
    pub panneau: i32,
    /// Niveau de départ ou niveau fixe.
    pub de: f32,
    /// Niveau d'arrivée.
    pub vers: f32,
    /// Progression, secondes écoulées ou intensité selon le mode.
    pub position: f32,
    /// Temps, par défaut 20.
    pub temps: f32,
    /// Horloge, par défaut 20.
    pub horloge: f32,
    /// Chemin, par défaut 0.
    pub chemin: f32,
    /// Présence, par défaut -1.
    pub chose: f32,
    /// Pulsation, par défaut -1.
    pub pulsation: f32,
    /// Mesure, par défaut -1.
    pub mesure: f32,
    /// 0 rien, 1 gardien/salle, 2 charmes, 3 butin, 4 loot, 5 coeur, 6 secret, 7 nuit.
    pub option: i32,
    /// Indice de l'option, -1 sinon.
    pub indice: i32,
    /// Autre indice, -1 sinon.
    pub autre: i32,
    /// Secondes du gardien ou heure de nuit.
    pub instant: f32,
}

const _: () = {
    assert!(size_of::<ParametresPose>() == 92);
    assert!(core::mem::offset_of!(ParametresPose, de) == 40);
    assert!(core::mem::offset_of!(ParametresPose, option) == 76);
    assert!(core::mem::offset_of!(ParametresPose, instant) == 88);
};

fn defaut() -> ParametresPose {
    ParametresPose {
        mode: 0,
        genre: 0,
        avant: 0,
        variante: 0,
        variante_avant: 0,
        delire: 0,
        scene: 0,
        confort: 0,
        astral: 1,
        panneau: 0,
        de: 0.0,
        vers: 0.0,
        position: 0.0,
        temps: 20.0,
        horloge: 20.0,
        chemin: 0.0,
        chose: -1.0,
        pulsation: -1.0,
        mesure: -1.0,
        option: 0,
        indice: -1,
        autre: -1,
        instant: 0.0,
    }
}

fn entier(s: &str, min: i32, max: i32) -> Option<i32> {
    if !s.bytes().all(|b| b.is_ascii_digit()) {
        return None;
    }
    let n = s.parse().ok()?;
    (min..=max).contains(&n).then_some(n)
}

// Comparer la partie entière et les décimales avant l'arrondi en f32 :
// 1.00000001 dépasse 1, et 1000000001 dépasse un milliard.
fn reel(s: &str, max: i32) -> Option<f32> {
    let (unites, fraction) = s.split_once('.').unwrap_or((s, ""));
    if (unites.is_empty() && fraction.is_empty()) || !fraction.bytes().all(|b| b.is_ascii_digit()) {
        return None;
    }
    let n = if unites.is_empty() {
        0
    } else {
        entier(unites, 0, max)?
    };
    if n == max && fraction.bytes().any(|b| b != b'0') {
        return None;
    }
    s.parse().ok()
}

fn genre_de(s: &str) -> Option<i32> {
    match s {
        "prisme" => Some(1),
        "dub" => Some(2),
        "enfer" => Some(3),
        _ => None,
    }
}

fn borne_variante(genre: i32) -> Option<i32> {
    match genre {
        1 | 2 => Some(3),
        3 => Some(2),
        _ => None,
    }
}

fn analyser_base(p: &mut ParametresPose, base: &str) -> Option<()> {
    match base {
        "sobre" => {
            p.mode = 0;
            p.astral = 0;
            return Some(());
        }
        "astral" => {
            p.mode = 1;
            return Some(());
        }
        "penombre" => {
            p.mode = 2;
            p.position = 1.;
            return Some(());
        }
        _ => {}
    }
    if let Some(rest) = base.strip_prefix("penombre:") {
        p.mode = 2;
        p.position = reel(rest, 1)?;
        return Some(());
    }
    if let Some(rest) = base.strip_prefix("sortie:") {
        p.mode = 3;
        p.position = reel(rest, 1)?;
        return Some(());
    }
    if let Some(rest) = base.strip_prefix("matin:") {
        p.mode = 4;
        p.position = reel(rest, 1)?;
        return Some(());
    }
    if let Some(rest) = base.strip_prefix("fin:") {
        p.mode = 5;
        p.position = reel(rest, 1)?;
        return Some(());
    }
    if let Some(rest) = base.strip_prefix("enfer:rate:") {
        p.mode = 9;
        p.genre = 3;
        p.position = reel(rest, 120)?;
        return Some(());
    }
    // G:...
    let (g, rest) = base.split_once(':')?;
    let genre = genre_de(g)?;
    p.genre = genre;
    if let Some((mode, t)) = rest.split_once(':') {
        p.mode = match mode {
            "pose" => 8,
            "envol" => 10,
            "retour" => 11,
            _ => return None,
        };
        p.position = reel(t, 1)?;
    } else if let Some((de, vers)) = rest.split_once('>') {
        let (vers, temps) = vers.split_once('@').unwrap_or((vers, ".5"));
        p.mode = 7;
        p.de = reel(de, 5)?;
        p.vers = reel(vers, 5)?;
        p.position = reel(temps, 3600)?;
    } else {
        p.mode = 6;
        p.de = reel(rest, 5)?;
    }
    Some(())
}

fn option(p: &mut ParametresPose, cle: &str, valeur: &str) -> Option<()> {
    if p.option != 0 {
        return None;
    }
    p.option = match cle {
        "g" => {
            let mut args = valeur.split('@');
            p.indice = entier(args.next()?, 0, 18)?;
            p.instant = reel(args.next().unwrap_or("4"), 180)?;
            p.autre = entier(args.next().unwrap_or("1"), 1, 100)?;
            if args.next().is_some() {
                return None;
            }
            1
        }
        "charmes" => {
            let (a, b) = valeur.split_once('.')?;
            p.indice = entier(a, 0, K_CHARMES as i32 - 1)?;
            p.autre = entier(b, 0, K_CHARMES as i32 - 1)?;
            2
        }
        "b" if valeur.is_empty() => 3,
        "l" => {
            let mut args = valeur.split('@');
            p.indice = entier(args.next()?, 0, K_LOOTS as i32 - 1)?;
            if let Some(alliage) = args.next() {
                p.autre = entier(alliage, 0, 15)?;
            }
            if args.next().is_some() {
                return None;
            }
            4
        }
        "k" => {
            p.indice = entier(valeur, 1, 9999)?;
            5
        }
        "x" => {
            p.indice = entier(valeur, 0, 5)?;
            6
        }
        "n" => {
            let (heure, souffles) = valeur.split_once('_').unwrap_or((valeur, "3"));
            p.instant = reel(heure, 8)?;
            p.autre = entier(souffles, 0, 6)?;
            7
        }
        _ => return None,
    };
    Some(())
}

pub(crate) fn analyser(texte: &str) -> Option<ParametresPose> {
    if !texte.is_ascii() {
        return None;
    }
    let mut morceaux = texte.split('+');
    let mut p = defaut();
    analyser_base(&mut p, morceaux.next()?)?;
    let mut vus = [false; 26];
    for s in morceaux {
        // Mots entiers d'abord : +nu ne donne pas d'heure, +confort ne
        // choisit pas de charmes et +b seul ne fixe pas le battement.
        match s {
            "nu" if !std::mem::replace(&mut vus[usize::from(b'u' - b'a')], true) => {
                p.astral = 0;
                continue;
            }
            "confort" if p.confort == 0 => {
                p.confort = 1;
                continue;
            }
            "pause" | "opaque" | "plat" if p.panneau == 0 => {
                p.panneau = match s {
                    "pause" => 1,
                    "opaque" => 2,
                    _ => 3,
                };
                continue;
            }
            "b" => {
                option(&mut p, "b", "")?;
                continue;
            }
            _ => {}
        }
        if let Some(v) = s.strip_prefix("charmes") {
            option(&mut p, "charmes", v)?;
            continue;
        }
        let (cle, valeur) = s.split_at_checked(1)?;
        // +c1.2 désigne l'offre historique. Toute valeur de [0,1] (dont
        // +c0.5, +c1.0 et +c.5) reste une intensité de la créature.
        if cle == "c" && !s.starts_with("chose") && reel(valeur, 1).is_none() {
            option(&mut p, "charmes", valeur)?;
            continue;
        }
        let index = usize::from(cle.as_bytes()[0].checked_sub(b'a')?);
        if std::mem::replace(vus.get_mut(index)?, true) {
            return None;
        }
        match cle {
            "d" => p.avant = genre_de(valeur)?,
            "v" => p.variante = entier(valeur, 0, borne_variante(p.genre)?)?,
            "w" => p.variante_avant = entier(valeur, 0, 3)?,
            "q" => p.delire = entier(valeur, 0, 2)?,
            "s" => p.scene = entier(valeur, 0, 4)?,
            "h" => p.horloge = reel(valeur, 10_000_000)?,
            "t" => p.temps = reel(valeur, 10_000_000)?,
            "z" => p.chemin = reel(valeur, 1_000_000_000)?,
            "b" => p.pulsation = reel(valeur, 1)?,
            "m" => p.mesure = reel(valeur, 1)?,
            "c" => p.chose = reel(s.strip_prefix("chose").unwrap_or(valeur), 1)?,
            _ => option(&mut p, cle, valeur)?,
        }
    }
    // Le genre de départ peut être indiqué après sa variante.
    if p.mode == 8 && p.avant == 0 {
        return None;
    }
    if vus[usize::from(b'w' - b'a')] && p.variante_avant > borne_variante(p.avant)? {
        return None;
    }
    Some(p)
}

/// Lit une pose depuis des octets.
///
/// # Safety
///
/// Hors pointeurs nuls et tailles supérieures à 1 024, `octets` doit
/// désigner `taille` octets lisibles d'une seule allocation. `sortie`
/// doit être alignée et inscriptible pour un [`ParametresPose`]. Elle n'est écrite
/// qu'après une validation complète ; en cas d'échec, elle est inchangée.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_lire_pose(
    octets: *const u8,
    taille: usize,
    sortie: *mut ParametresPose,
) -> bool {
    if octets.is_null() || sortie.is_null() || taille > 1024 {
        return false;
    }
    // SAFETY : allocation garantie par l'appelant, taille bornée et pointeur non nul.
    let tranche = unsafe { core::slice::from_raw_parts(octets, taille) };
    if tranche.contains(&0) {
        return false;
    }
    let texte = match core::str::from_utf8(tranche) {
        Ok(t) => t,
        Err(_) => return false,
    };
    match analyser(texte) {
        Some(p) => {
            // SAFETY : stockage fourni par l'appelant, validation terminée.
            unsafe { sortie.write(p) };
            true
        }
        None => false,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn lire(s: &str) -> ParametresPose {
        analyser(s).expect("pose valide")
    }

    #[test]
    fn modes_bases() {
        assert_eq!(lire("sobre").mode, 0);
        assert_eq!(lire("sobre").astral, 0);
        assert_eq!(lire("astral").mode, 1);
        assert_eq!(lire("penombre").mode, 2);
        assert_eq!(lire("penombre:0.42").position, 0.42);
        assert_eq!(lire("sortie:1.").mode, 3);
        assert_eq!(lire("matin:.42").mode, 4);
        assert_eq!(lire("fin:0").mode, 5);
        assert_eq!(lire("dub:5").de, 5.0);
        let o = lire("prisme:1>3");
        assert_eq!((o.mode, o.de, o.vers, o.position), (7, 1.0, 3.0, 0.5));
        assert_eq!(lire("prisme:1>3@3600").position, 3600.0);
        assert_eq!(lire("enfer:rate:120").position, 120.0);
        assert_eq!(lire("dub:envol:0.2").mode, 10);
        assert_eq!(lire("dub:retour:.2").mode, 11);
        assert_eq!(lire("penombre").position, 1.);
        assert_eq!(lire("prisme:3.35").de, 3.35);
        let onde = lire("enfer:4.5>5@.6");
        assert_eq!((onde.de, onde.vers, onde.position), (4.5, 5., 0.6));
    }

    #[test]
    fn pose_exige_depart() {
        assert!(analyser("prisme:pose:.2").is_none());
        let p = lire("prisme:pose:.2+dprisme");
        assert_eq!((p.mode, p.genre, p.avant), (8, 1, 1));
        assert_eq!(
            lire("enfer:pose:0.7+w3+ddub+v2"),
            lire("enfer:pose:0.7+v2+ddub+w3")
        );
        assert!(analyser("dub:pose:0.7+w3+denfer").is_none());
    }

    #[test]
    fn suffixes_et_extremes() {
        assert_eq!(lire("prisme:1+v3").variante, 3);
        assert!(analyser("enfer:1+v3").is_none());
        assert_eq!(lire("enfer:1+v2").variante, 2);
        assert_eq!(
            lire("astral+q2+s4+h10000000+t10000000+z1000000000").temps,
            1e7
        );
        assert_eq!(lire("astral+b0.5+m.42").pulsation, 0.5);
        assert_eq!(lire("astral+g18@180@100").indice, 18);
        assert_eq!(lire("astral+g0").instant, 4.0);
        assert_eq!(lire("astral+l15").indice, 15);
        assert_eq!(lire("astral+l15").autre, -1);
        for l in 0..16 {
            for a in 0..16 {
                let p = lire(&format!("prisme:3+l{l}@{a}"));
                assert_eq!((p.indice, p.autre), (l, a));
            }
        }
        assert_eq!(lire("astral+k9999").indice, 9999);
        assert_eq!(lire("astral+x5").indice, 5);
        assert_eq!(lire("astral+n8_6").autre, 6);
        assert_eq!(lire("astral+n0").autre, 3);
        let p = lire("dub:3+h12.5+t.9+z22.8+g12@2.39@7");
        assert_eq!(
            (p.horloge, p.temps, p.chemin, p.indice, p.instant, p.autre),
            (12.5, 0.9, 22.8, 12, 2.39, 7)
        );
        assert_eq!(lire("matin:.8+n3.5_2").instant, 3.5);
        assert_eq!(lire("prisme:1+pause").panneau, 1);
        assert_eq!(lire("prisme:1+opaque").panneau, 2);
        assert_eq!(lire("prisme:1+plat").panneau, 3);
    }

    #[test]
    fn collisions_chose_charmes() {
        let p = lire("astral+c1.2");
        assert_eq!((p.option, p.indice, p.autre), (2, 1, 2));
        assert_eq!(lire("astral+c0.5").chose, 0.5);
        assert!(analyser("astral+chose1.2").is_none());
        let p = lire("astral+charmes0.5+chose0.25");
        assert_eq!(p.option, 2);
        assert_eq!(p.chose, 0.25);
        assert_eq!(lire("astral+b+b0.5").option, 3);
        assert_eq!(lire("astral+nu+n3_2").instant, 3.);
        assert_eq!(lire("astral+n3_2+nu").indice, -1);
        assert_eq!(lire("astral+c.5+c1.2"), lire("astral+charmes1.2+chose.5"));
        assert_eq!(lire("astral+c1.0").chose, 1.);
        assert_eq!(lire("astral+nu").astral, 0);
        assert_eq!(lire("astral+confort").confort, 1);
    }

    #[test]
    fn rejets() {
        for s in [
            "",
            "astral ",
            "astral++nu",
            "astral+nu+nu",
            "astral+pause+plat",
            "astral+g1+l1",
            "dub:6",
            "dub:1>6",
            "penombre:1.1",
            "enfer:rate:121",
            "astral+h-1",
            "astral+h1e3",
            "astral+h999999999999999999999",
            "astral+c12",
            "astral+c1.12",
            "astral+v4",
            "enfer:1+w3",
            "astral+g1@181",
            "astral+g1@1@0",
            "astral+k0",
            "astral+n9",
            "astral+n8.0000000000000001",
            "astral+z1000000001",
            "astral+chose1.00000001",
            "astral+chose.2+c.3",
            "astral+charmes1.2+b",
            "astral+g1@1@1@1",
            "astral+g12@",
            "astral+confort+confort",
            "astral+l16",
            "astral+l2@16",
            "astral+l13@",
            "astral+l13@-1",
            "astral+l13@5@2",
            "astral+g19",
            "astral+x6",
            "dub:1+q3",
            "dub:1+s5",
            "dub:1+v2+v2",
            "dub:1>1@3600.01",
            "dub:1.1.1",
            "dub:1+",
            "dub:retour:2",
            "prisme:0+☃",
            "prisme:0+{",
            "prisme:0+.",
            "enfer:rate:nan",
            "enfer:rate:inf",
            "inconnu",
        ] {
            assert!(analyser(s).is_none(), "{s}");
        }
    }

    #[test]
    fn ffi_protection() {
        let mut sortie = defaut();
        let avant = sortie;
        assert!(!unsafe { trip_lire_pose(core::ptr::null(), 0, &mut sortie) });
        assert!(!unsafe { trip_lire_pose(b"astral".as_ptr(), 6, core::ptr::null_mut()) });
        assert_eq!(sortie, avant);
        let b = b"astral+nu";
        assert!(unsafe { trip_lire_pose(b.as_ptr(), b.len(), &mut sortie) });
        assert_eq!(sortie.astral, 0);
        let mauvais = b"astral+nu+nu";
        let avant = sortie;
        assert!(!unsafe { trip_lire_pose(mauvais.as_ptr(), mauvais.len(), &mut sortie) });
        assert_eq!(sortie, avant);
        let nul = [b'a', 0, b'b'];
        assert!(!unsafe { trip_lire_pose(nul.as_ptr(), nul.len(), &mut sortie) });
        assert!(!unsafe { trip_lire_pose([0xff].as_ptr(), 1, &mut sortie) });
        let mut long = [b'0'; 1025];
        long[..8].copy_from_slice(b"astral+h");
        assert!(!unsafe { trip_lire_pose(long.as_ptr(), long.len(), &mut sortie) });
        assert_eq!(sortie, avant);
        assert!(unsafe { trip_lire_pose(long.as_ptr(), 1024, &mut sortie) });
        assert_eq!(sortie.horloge, 0.);
    }
}
