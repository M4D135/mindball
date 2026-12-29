//! L’hôte conserve le pointeur opaque et libère chaque copie après écriture.
use super::*;
use std::ffi::{CStr, CString, c_char};
use std::path::Path;

#[repr(C)]
struct Bilan {
    champs: [*const c_char; 14],
    periode: f64,
    avant: f64,
    nuanceurs: f64,
    pret: f64,
    premiere: f64,
    montrees: u32,
    erreurs: u32,
    suite_erreurs: u32,
    erreurs_textures: u32,
    sans_heure: u32,
    sautees: u32,
    ligne_montree: bool,
}
const _: () = {
    assert!(size_of::<Chemin>() == 64 && std::mem::offset_of!(Chemin, prise) == 56);
    assert!(size_of::<Bilan>() == 184 && std::mem::offset_of!(Bilan, ligne_montree) == 176);
};
#[unsafe(no_mangle)]
extern "C" fn trip_journal_creer(t: f64) -> *mut Seance {
    Box::into_raw(Box::new(Seance::new(t)))
}
#[unsafe(no_mangle)]
extern "C" fn trip_journal_copier(s: &Seance) -> *mut Seance {
    Box::into_raw(Box::new(s.clone()))
}
#[unsafe(no_mangle)]
unsafe extern "C" fn trip_journal_liberer(s: *mut Seance) {
    // SAFETY : pointeur unique issu de creer ou copier, détruit par Proprietaire.
    if !s.is_null() {
        unsafe { drop(Box::from_raw(s)) }
    }
}
#[unsafe(no_mangle)]
unsafe extern "C" fn trip_journal_texte(s: &Seance, c: &Chemin, b: &Bilan) -> *mut c_char {
    // SAFETY : ces quatorze chaînes C restent détenues par l'hôte pendant l'appel.
    let [
        version,
        commit,
        date,
        systeme,
        modele,
        ecran,
        vue,
        plein_ecran,
        image,
        horloge,
        souple,
        confort,
        fermee,
        date_fin,
    ] = b
        .champs
        .map(|p| unsafe { CStr::from_ptr(p) }.to_string_lossy().into_owned());
    let mut copie = s.clone();
    copie.tete = EnTete {
        version,
        commit,
        date,
        systeme,
        modele,
        ecran,
        vue,
        plein_ecran,
        image,
        horloge,
        souple,
        confort,
        periode: b.periode,
        avant: b.avant,
        nuanceurs: b.nuanceurs,
        pret: b.pret,
        premiere: b.premiere,
        ligne_montree: b.ligne_montree,
    };
    copie.chemin = c.clone();
    copie.fermee = fermee;
    copie.date_fin = date_fin;
    copie.montrees = b.montrees;
    copie.erreurs = b.erreurs;
    copie.suite_erreurs = b.suite_erreurs;
    copie.erreurs_textures = b.erreurs_textures;
    copie.sans_heure = b.sans_heure;
    copie.sautees = b.sautees;
    CString::new(copie.texte()).map_or(std::ptr::null_mut(), CString::into_raw)
}
#[unsafe(no_mangle)]
unsafe extern "C" fn trip_journal_fin_texte(p: *mut c_char) {
    // SAFETY : la chaîne provient de trip_journal_texte et n'a pas été modifiée.
    if !p.is_null() {
        unsafe { drop(CString::from_raw(p)) }
    }
}
#[unsafe(no_mangle)]
unsafe extern "C" fn trip_journal_nom(n: *const c_char) -> bool {
    // SAFETY : std::string::c_str() reste valide durant l'appel.
    unsafe { CStr::from_ptr(n) }.to_str().is_ok_and(est_seance)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn trip_journal_ecrire(
    d: *const c_char,
    n: *const c_char,
    t: *const c_char,
) -> bool {
    // SAFETY : toutes les chaînes proviennent de c_str() et sont empruntées.
    let [Ok(d), Ok(n), Ok(t)] = [d, n, t].map(|p| unsafe { CStr::from_ptr(p) }.to_str()) else {
        return false;
    };
    ecrire(Path::new(d), n, t)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn trip_journal_ranger(d: *const c_char, n: *const c_char, garder: i32) {
    // SAFETY : mêmes emprunts que pour trip_journal_ecrire.
    if let [Ok(d), Ok(n)] = [d, n].map(|p| unsafe { CStr::from_ptr(p) }.to_str())
        && est_seance(n)
    {
        ranger(Path::new(d), n, garder);
    }
}
