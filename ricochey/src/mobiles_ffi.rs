//! Interface de C1. Les prédicats d'enveloppe et de parité empruntent
//! uniquement la pile de l'appelant, pendant un seul balayage synchrone.
use crate::mobiles::{Entree, Resultat, chercher, sphere};
use crate::volumes::{P, brique_dedans, brique_possible};
use std::ffi::c_void;

#[unsafe(no_mangle)]
pub extern "C" fn ricochey_mobile_sphere(e: Entree) -> Resultat {
    sphere(e)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_mobile_brique(e: Entree) -> Resultat {
    chercher(e, brique_possible, brique_dedans)
}

/// # Safety
/// Les deux paires contexte/fonction doivent être valides pendant l'appel.
/// Les fonctions ne doivent ni lever d'exception ni conserver d'emprunt.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ricochey_mobile_chercher(
    e: Entree,
    env: *mut c_void,
    enveloppe: unsafe extern "C" fn(*mut c_void, P, P, f64) -> bool,
    obj: *mut c_void,
    contient: unsafe extern "C" fn(*mut c_void, P) -> bool,
) -> Resultat {
    chercher(
        e,
        |a, b, d| unsafe { enveloppe(env, a, b, d) },
        |p| unsafe { contient(obj, p) },
    )
}
