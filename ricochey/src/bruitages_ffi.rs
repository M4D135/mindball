//! Interface de C1 avec `bruitages`. L'hôte réserve la mémoire du son.
use crate::bruitages::{Espace, espace, onde, taille};

const _: () = assert!(size_of::<Espace>() == 16);

#[unsafe(no_mangle)]
pub extern "C" fn ricochey_espace(
    reflet: f32,
    x: f64,
    y: f64,
    profondeur: f32,
    ouverture: f32,
    haute: bool,
) -> Espace {
    espace(reflet, [x, y], profondeur, ouverture, haute)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_onde_taille(e: Espace, son: u8) -> usize {
    taille(e, son)
}
/// # Safety
/// `sortie` doit pouvoir recevoir `nombre` échantillons. Rien n'est écrit si
/// ce nombre diffère de `ricochey_onde_taille`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ricochey_onde(
    e: Espace,
    son: u8,
    graine: u32,
    force: f32,
    accord: i32,
    volume: f32,
    sortie: *mut i16,
    nombre: usize,
) {
    let son = onde(e, son, graine, force, accord, volume);
    if !sortie.is_null() && son.len() == nombre {
        // SAFETY: l'hôte garantit `nombre` places à cette adresse.
        unsafe { std::ptr::copy_nonoverlapping(son.as_ptr(), sortie, nombre) };
    }
}
