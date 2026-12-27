//! Recalage des passages des portes et obstacles.
//! Les bornes sont préparées une fois par section, sans recalcul ici.

use super::{ALLER, APRES, FRANCHIE, RETOUR};

/// # Safety
/// Pour n positif, les deux tableaux sont valides, disjoints et initialisés
/// sur n éléments. L'appelant réserve l'accès exclusif aux états.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_recaler_passages(
    etats: *mut u8,
    bornes: *const [f64; 2],
    n: i32,
    z: f64,
    releve: bool,
    vers_avant: bool,
) {
    if n <= 0 {
        return;
    }
    let n = n as usize;
    let etats = unsafe { std::slice::from_raw_parts_mut(etats, n) };
    let bornes = unsafe { std::slice::from_raw_parts(bornes, n) };
    for (etat, borne) in etats.iter_mut().zip(bornes) {
        if z < borne[0] {
            *etat &= FRANCHIE;
        } else if z > borne[1] {
            *etat = (*etat & FRANCHIE) | APRES;
        } else if releve {
            *etat = (*etat & FRANCHIE) | if vers_avant { ALLER } else { RETOUR };
        }
    }
}

#[cfg(test)]
mod tests {
    use super::super::AVANT;
    use super::*;

    fn appeler(etats: &mut [u8], bornes: &[[f64; 2]], z: f64, releve: bool, vers_avant: bool) {
        assert_eq!(etats.len(), bornes.len());
        unsafe {
            trip_recaler_passages(
                etats.as_mut_ptr(),
                bornes.as_ptr(),
                i32::try_from(etats.len()).expect("longueur"),
                z,
                releve,
                vers_avant,
            );
        }
    }

    #[test]
    fn limites_incluses_sans_releve() {
        let mut etats = [0xff; 5];
        let petit = 1.0_f64.next_down();
        let grand = 1.0_f64.next_up();
        appeler(
            &mut etats,
            &[[1., 3.], [0., 1.], [grand, 3.], [-1., petit], [0., 2.]],
            1.,
            false,
            true,
        );
        assert_eq!(
            etats,
            [0xff, 0xff, FRANCHIE | AVANT, FRANCHIE | APRES, 0xff]
        );
    }

    #[test]
    fn releve_change_uniquement_le_sens_dans_la_tranche() {
        for sens in [true, false] {
            for avant in 0..=u8::MAX {
                let mut etats = [avant; 4];
                appeler(
                    &mut etats,
                    &[[0., 1.], [1., 2.], [2., 3.], [-1., 0.]],
                    1.,
                    true,
                    sens,
                );
                let masque = avant & FRANCHIE;
                let interieur = masque | if sens { ALLER } else { RETOUR };
                assert_eq!(
                    etats,
                    [interieur, interieur, masque | AVANT, masque | APRES]
                );
            }
        }
    }

    #[test]
    fn vide() {
        for n in [0, -1] {
            unsafe {
                trip_recaler_passages(std::ptr::null_mut(), std::ptr::null(), n, 0., false, false)
            };
        }
    }
}
