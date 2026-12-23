//! Graines des parties d'Infini lancées par le joueur.
use crate::infini::Tirage;
use std::hash::{BuildHasher, RandomState};
use std::sync::OnceLock;
use std::sync::atomic::{AtomicU64, Ordering};

static ORIGINE: OnceLock<u64> = OnceLock::new();
static NUMERO: AtomicU64 = AtomicU64::new(0);

/// Une source du système au premier départ, puis une permutation du compteur :
/// deux départs du même processus sont toujours distincts.
pub(super) fn nouvelle() -> u64 {
    // Les clés de RandomState viennent du système.
    let origine = ORIGINE.get_or_init(|| RandomState::new().hash_one(0u64));
    Tirage(origine.wrapping_add(NUMERO.fetch_add(1, Ordering::Relaxed))).lire()
}
/// Origine choisie par un banc, avant le premier départ.
#[cfg(any(test, feature = "essais"))]
pub(super) fn fixer(origine: u64) -> bool {
    ORIGINE.set(origine).is_ok()
}

#[cfg(test)]
mod tests {
    #[test]
    fn departs_distincts() {
        let graines: std::collections::HashSet<_> = (0..64).map(|_| super::nouvelle()).collect();
        assert_eq!(graines.len(), 64);
    }
}
