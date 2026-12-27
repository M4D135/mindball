use crate::physique::Vecteur;

/// Même disposition que FRicocheySimPowerUp.
#[repr(C)]
#[derive(Copy, Clone, Debug, Default, PartialEq)]
pub struct Objet {
    pub genre: u8,
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub masque: bool,
}

/// Paramètres d'une recherche de prise.
#[repr(C)]
#[derive(Copy, Clone, Debug, Default, PartialEq)]
pub struct Selection {
    pub vitre: Vecteur,
    pub distance: f64,
    pub demi: f32,
    pub contact: i32,
    pub differe: bool,
}

const MULTI: u8 = 10;
const REALITE_ROUGE: u8 = 14;
const REALITE_BLEUE: u8 = 15;
const MARGE_RAQUETTE: f32 = 30.0;

// Une paire rouge/bleue au même plan donne une seule récompense,
// y compris si l’autre couleur est encore cachée par la cloison.
fn realite(genre: u8) -> bool {
    matches!(genre, REALITE_ROUGE | REALITE_BLEUE)
}

fn prochaine_prise(selection: &Selection, objets: &[Objet], pris: &mut [u8], debut: i32) -> i32 {
    if objets.len() != pris.len() || debut < 0 {
        return -1;
    }
    // Une boule désigne un seul objet. La vitre vérifie chaque position
    // en coordonnées monde, avec Y inversé et une marge calculée en f32.
    let contact = selection.contact;
    let indices = if contact >= 0 {
        if contact < debut || contact as usize >= objets.len() {
            return -1;
        }
        contact as usize..contact as usize + 1
    } else {
        debut as usize..objets.len()
    };
    let couverture = f64::from(selection.demi + MARGE_RAQUETTE);
    for i in indices {
        let o = &objets[i];
        if pris[i] != 0 || o.masque || (selection.differe && o.genre == MULTI) {
            continue;
        }
        if contact < 0
            && (selection.distance < f64::from(o.z)
                || (selection.vitre.x - f64::from(o.x)).abs() > couverture
                || (selection.vitre.y + f64::from(o.y)).abs() > couverture)
        {
            continue;
        }
        pris[i] = 1;
        if realite(o.genre) {
            for (autre, marque) in objets.iter().zip(pris) {
                if autre.z == o.z && realite(autre.genre) {
                    *marque = 1;
                }
            }
        }
        return i as i32;
    }
    -1
}

/// Rend l’indice de la prochaine prise ou -1. L’hôte applique les effets
/// et émet l’événement avant de reprendre au prochain indice.
///
/// # Safety
///
/// Les tableaux peuvent être nuls. Sinon, ils doivent désigner chacun
/// `n` éléments valides et alignés, sans recouvrement entre eux ni avec
/// `selection`. L’accès à `pris` est exclusif pendant l’appel.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_prochaine_prise(
    selection: &Selection,
    objets: *const Objet,
    pris: *mut u8,
    n: i32,
    debut: i32,
) -> i32 {
    if objets.is_null() || pris.is_null() || n <= 0 {
        return -1;
    }
    // Les pointeurs non nuls ont la longueur garantie par l’hôte.
    let objets = unsafe { std::slice::from_raw_parts(objets, n as usize) };
    let pris = unsafe { std::slice::from_raw_parts_mut(pris, n as usize) };
    prochaine_prise(selection, objets, pris, debut)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::physique::Vecteur;

    #[test]
    fn disposition_native() {
        use std::mem::{offset_of, size_of};
        assert_eq!(size_of::<Objet>(), 20);
        assert_eq!(offset_of!(Objet, x), 4);
        assert_eq!(offset_of!(Objet, masque), 16);
        assert_eq!(size_of::<Selection>(), 40);
        assert_eq!(offset_of!(Selection, distance), 16);
        assert_eq!(offset_of!(Selection, contact), 28);
        assert_eq!(offset_of!(Selection, differe), 32);
    }

    #[test]
    fn precision_des_limites() {
        let mut s = selection(-1);
        // La somme arrondie en simple précision inclut la vitre à la limite.
        s.demi = 10.0_f32.next_down();
        s.distance = 100.0_f64.next_down();
        let objets = [objet(0, 40., 0., 100., false)];
        let mut pris = [0];
        assert_eq!(prochaine_prise(&s, &objets, &mut pris, 0), -1);
        s.distance = 100.;
        assert_eq!(prochaine_prise(&s, &objets, &mut pris, 0), 0);
    }

    fn objet(genre: u8, x: f32, y: f32, z: f32, masque: bool) -> Objet {
        Objet {
            genre,
            x,
            y,
            z,
            masque,
        }
    }

    fn selection(contact: i32) -> Selection {
        Selection {
            vitre: Vecteur { x: 0.0, y: 0.0 },
            distance: 100.0,
            demi: 10.0,
            contact,
            differe: false,
        }
    }

    #[test]
    fn premier_disponible_depuis_debut_inclus() {
        let objets = [
            objet(0, 0.0, 0.0, 10.0, false),
            objet(1, 0.0, 0.0, 10.0, false),
            objet(2, 0.0, 0.0, 10.0, false),
        ];
        let mut pris = [1_u8, 0, 0];
        let resultat = prochaine_prise(&selection(-1), &objets, &mut pris, 1);
        assert_eq!(resultat, 1);
        assert_eq!(pris, [1_u8, 1, 0]);
    }

    #[test]
    fn boucle_hote_jusqua_echec() {
        let objets = [
            objet(0, 0.0, 0.0, 10.0, false),
            objet(1, 0.0, 0.0, 10.0, false),
            objet(2, 0.0, 0.0, 10.0, false),
        ];
        let mut pris = [0_u8; 3];
        assert_eq!(prochaine_prise(&selection(-1), &objets, &mut pris, 0), 0);
        assert_eq!(prochaine_prise(&selection(-1), &objets, &mut pris, 1), 1);
        assert_eq!(prochaine_prise(&selection(-1), &objets, &mut pris, 2), 2);
        assert_eq!(prochaine_prise(&selection(-1), &objets, &mut pris, 3), -1);
        assert_eq!(pris, [1_u8; 3]);
    }

    #[test]
    fn debut_invalide_ou_tableau_vide() {
        let objets = [
            objet(0, 0.0, 0.0, 10.0, false),
            objet(1, 0.0, 0.0, 10.0, false),
        ];
        let mut pris = [0_u8, 0];
        assert_eq!(prochaine_prise(&selection(-1), &objets, &mut pris, -1), -1);
        assert_eq!(prochaine_prise(&selection(-1), &objets, &mut pris, 2), -1);
        assert_eq!(prochaine_prise(&selection(-1), &objets, &mut pris, 99), -1);
        assert_eq!(prochaine_prise(&selection(-1), &[], &mut [], 0), -1);
        assert_eq!(pris, [0_u8, 0]);
    }

    #[test]
    fn masque_et_deja_pris_sont_ignores() {
        let objets = [
            objet(0, 0.0, 0.0, 10.0, true),
            objet(1, 0.0, 0.0, 10.0, false),
            objet(2, 0.0, 0.0, 10.0, false),
        ];
        let mut pris = [0_u8, 1, 0];
        assert_eq!(prochaine_prise(&selection(-1), &objets, &mut pris, 0), 2);
        assert_eq!(pris, [0_u8, 1, 1]);
    }

    #[test]
    fn profondeur_incluse_a_egalite() {
        let mut selection_profondeur = selection(-1);
        let objets = [
            objet(0, 0.0, 0.0, 101.0, false),
            objet(0, 0.0, 0.0, 100.0, false),
        ];
        let mut pris = [0_u8, 0];
        assert_eq!(
            prochaine_prise(&selection_profondeur, &objets, &mut pris, 0),
            1
        );
        assert_eq!(pris, [0_u8, 1]);

        selection_profondeur.distance = 99.0;
        let objets = [objet(0, 0.0, 0.0, 100.0, false)];
        let mut pris = [0_u8];
        assert_eq!(
            prochaine_prise(&selection_profondeur, &objets, &mut pris, 0),
            -1
        );
        assert_eq!(pris, [0_u8]);
    }

    #[test]
    fn couverture_marge_incluse_et_y_inverse() {
        let objets = [
            objet(0, 41.0, 0.0, 10.0, false),
            objet(0, 40.0, 0.0, 10.0, false),
        ];
        let mut pris = [0_u8, 0];
        assert_eq!(prochaine_prise(&selection(-1), &objets, &mut pris, 0), 1);
        assert_eq!(pris, [0_u8, 1]);

        let mut selection_y = selection(-1);
        selection_y.vitre = Vecteur { x: 0.0, y: 50.0 };
        let objets_y = [
            objet(0, 0.0, -9.0, 10.0, false),
            objet(0, 0.0, -10.0, 10.0, false),
        ];
        let mut pris_y = [0_u8, 0];
        assert_eq!(prochaine_prise(&selection_y, &objets_y, &mut pris_y, 0), 1);
        assert_eq!(pris_y, [0_u8, 1]);
    }

    #[test]
    fn multi_differe() {
        let mut selection_differe = selection(-1);
        selection_differe.differe = true;
        let objets = [
            objet(10, 0.0, 0.0, 10.0, false),
            objet(1, 0.0, 0.0, 10.0, false),
        ];
        let mut pris = [0_u8, 0];
        assert_eq!(
            prochaine_prise(&selection_differe, &objets, &mut pris, 0),
            1
        );
        assert_eq!(pris, [0_u8, 1]);

        let objets = [objet(10, 0.0, 0.0, 10.0, false)];
        let mut pris = [0_u8];
        assert_eq!(prochaine_prise(&selection(-1), &objets, &mut pris, 0), 0);
        assert_eq!(pris, [1_u8]);

        let mut pris = [0_u8];
        assert_eq!(
            prochaine_prise(&selection_differe, &objets, &mut pris, 0),
            -1
        );
        assert_eq!(pris, [0_u8]);
    }

    #[test]
    fn contact_limite_a_son_index_sans_controle_spatial_ou_profondeur() {
        let mut selection_contact = selection(2);
        selection_contact.distance = 0.0;
        let objets = [
            objet(0, 0.0, 0.0, 0.0, false),
            objet(0, 0.0, 0.0, 0.0, false),
            objet(0, 1000.0, 1000.0, 9999.0, false),
        ];
        let mut pris = [0_u8, 0, 0];
        assert_eq!(
            prochaine_prise(&selection_contact, &objets, &mut pris, 0),
            2
        );
        assert_eq!(pris, [0_u8, 0, 1]);

        let mut selection_zero = selection(0);
        selection_zero.distance = 0.0;
        let objets = [
            objet(0, 1000.0, 1000.0, 9999.0, false),
            objet(0, 0.0, 0.0, 0.0, false),
        ];
        let mut pris = [0_u8, 0];
        assert_eq!(prochaine_prise(&selection_zero, &objets, &mut pris, 0), 0);
        assert_eq!(pris, [1_u8, 0]);
    }

    #[test]
    fn contact_indisponible_ne_passe_pas_au_suivant() {
        let objets = [
            objet(0, 0.0, 0.0, 10.0, false),
            objet(0, 0.0, 0.0, 10.0, false),
            objet(0, 0.0, 0.0, 10.0, false),
        ];
        let mut pris = [0_u8, 1, 0];
        assert_eq!(prochaine_prise(&selection(1), &objets, &mut pris, 0), -1);
        assert_eq!(pris, [0_u8, 1, 0]);

        let objets = [
            objet(0, 0.0, 0.0, 10.0, false),
            objet(0, 0.0, 0.0, 10.0, true),
            objet(0, 0.0, 0.0, 10.0, false),
        ];
        let mut pris = [0_u8, 0, 0];
        assert_eq!(prochaine_prise(&selection(1), &objets, &mut pris, 0), -1);
        assert_eq!(pris, [0_u8, 0, 0]);

        let mut selection_differe = selection(1);
        selection_differe.differe = true;
        let objets = [
            objet(1, 0.0, 0.0, 10.0, false),
            objet(10, 0.0, 0.0, 10.0, false),
            objet(1, 0.0, 0.0, 10.0, false),
        ];
        let mut pris = [0_u8, 0, 0];
        assert_eq!(
            prochaine_prise(&selection_differe, &objets, &mut pris, 0),
            -1
        );
        assert_eq!(pris, [0_u8, 0, 0]);
    }

    #[test]
    fn contact_avant_debut_ou_hors_tableau() {
        let objets = [
            objet(0, 0.0, 0.0, 10.0, false),
            objet(0, 0.0, 0.0, 10.0, false),
        ];
        let mut pris = [0_u8, 0];
        assert_eq!(prochaine_prise(&selection(1), &objets, &mut pris, 2), -1);
        assert_eq!(prochaine_prise(&selection(5), &objets, &mut pris, 0), -1);
        assert_eq!(pris, [0_u8, 0]);
    }

    #[test]
    fn rouge_marque_les_bleus_et_rouges_de_meme_profondeur() {
        let objets = [
            objet(15, 0.0, 0.0, 50.0, true),
            objet(14, 0.0, 0.0, 50.0, false),
            objet(15, 0.0, 0.0, 60.0, false),
            objet(14, 0.0, 0.0, 50.0, false),
        ];
        let mut pris = [0_u8; 4];
        assert_eq!(prochaine_prise(&selection(-1), &objets, &mut pris, 1), 1);
        assert_eq!(pris, [1_u8, 1, 0, 1]);

        let objets = [
            objet(15, 0.0, 0.0, 50.0, false),
            objet(14, 0.0, 0.0, 50.0, false),
        ];
        let mut pris = [0_u8, 0];
        assert_eq!(prochaine_prise(&selection(-1), &objets, &mut pris, 0), 0);
        assert_eq!(pris, [1_u8, 1]);
    }

    #[test]
    fn prise_ordinaire_ne_marque_pas_la_paire() {
        let objets = [
            objet(0, 0.0, 0.0, 50.0, false),
            objet(14, 0.0, 0.0, 50.0, false),
            objet(15, 0.0, 0.0, 50.0, false),
        ];
        let mut pris = [0_u8; 3];
        assert_eq!(prochaine_prise(&selection(-1), &objets, &mut pris, 0), 0);
        assert_eq!(pris, [1_u8, 0, 0]);
    }

    #[test]
    fn paire_aussi_en_mode_contact() {
        let objets = [
            objet(15, 0.0, 0.0, 50.0, true),
            objet(14, 0.0, 0.0, 50.0, false),
            objet(15, 0.0, 0.0, 51.0, false),
        ];
        let mut pris = [0_u8; 3];
        assert_eq!(prochaine_prise(&selection(1), &objets, &mut pris, 0), 1);
        assert_eq!(pris, [1_u8, 1, 0]);
    }

    #[test]
    fn longueurs_differentes() {
        let objets = [
            objet(0, 0.0, 0.0, 10.0, false),
            objet(1, 0.0, 0.0, 10.0, false),
        ];
        let mut pris = [0_u8];
        assert_eq!(prochaine_prise(&selection(-1), &objets, &mut pris, 0), -1);
        assert_eq!(pris, [0_u8]);
    }

    #[test]
    fn enveloppe_tableaux_nuls_et_debut_invalides() {
        let selection = selection(-1);
        let resultat = unsafe {
            trip_prochaine_prise(&selection, std::ptr::null(), std::ptr::null_mut(), 1, 0)
        };
        assert_eq!(resultat, -1);

        let objets = [objet(0, 0.0, 0.0, 10.0, false)];
        let mut pris = [0_u8];
        assert_eq!(
            unsafe { trip_prochaine_prise(&selection, objets.as_ptr(), pris.as_mut_ptr(), 0, 0) },
            -1
        );
        assert_eq!(
            unsafe { trip_prochaine_prise(&selection, objets.as_ptr(), pris.as_mut_ptr(), -1, 0) },
            -1
        );
        assert_eq!(
            unsafe { trip_prochaine_prise(&selection, objets.as_ptr(), pris.as_mut_ptr(), 1, -1) },
            -1
        );
        assert_eq!(
            unsafe { trip_prochaine_prise(&selection, objets.as_ptr(), pris.as_mut_ptr(), 1, 1) },
            -1
        );
        assert_eq!(pris, [0_u8]);
    }

    #[test]
    fn enveloppe_succes() {
        let objets = [objet(0, 0.0, 0.0, 10.0, false)];
        let mut pris = [0_u8];
        let resultat = unsafe {
            trip_prochaine_prise(&selection(-1), objets.as_ptr(), pris.as_mut_ptr(), 1, 0)
        };
        assert_eq!(resultat, 0);
        assert_eq!(pris, [1_u8]);
    }
}
