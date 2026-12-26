//! Les deux côtés du couloir proposent des familles distinctes.
//! Le centre reste libre, même avec la grande vitre.
const PRISME: u32 = 1;
const DUB: u32 = 2;
const ENFER: u32 = 3;

#[repr(C)]
#[derive(Clone, Copy, Default, PartialEq, Debug)]
pub struct Paire {
    pub(crate) gauche: u32,
    pub(crate) droite: u32,
}

/// Le masque utilise les bits des genres de Trip. Zéro désigne un côté libre.
/// Les décors indisponibles ne sont jamais présentés comme une autre destination.
#[unsafe(no_mangle)]
pub extern "C" fn trip_propositions(tour: u32, actif: u32, disponibles: u32) -> Paire {
    let ordre = match tour % 3 {
        0 => [DUB, PRISME, ENFER],
        1 => [PRISME, ENFER, DUB],
        _ => [ENFER, DUB, PRISME],
    };
    let mut choix = ordre
        .into_iter()
        .filter(|&g| g != actif && disponibles & (1 << g) != 0);
    let mut paire = Paire {
        gauche: choix.next().unwrap_or_default(),
        droite: choix.next().unwrap_or_default(),
    };
    if (tour / 3) & 1 != 0 {
        std::mem::swap(&mut paire.gauche, &mut paire.droite);
    }
    paire
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn premiere_paire_sans_bad_trip() {
        assert_eq!(
            trip_propositions(0, 0, 14),
            Paire {
                gauche: DUB,
                droite: PRISME
            }
        );
        assert_eq!(trip_propositions(0, 0, 0), Paire::default());
    }
    #[test]
    fn deux_produits_distincts_ou_un_emplacement_vide() {
        for tour in 0..60 {
            for actif in 0..4 {
                for masque in 0..16_u32 {
                    let p = trip_propositions(tour, actif, masque);
                    let offre = [p.gauche, p.droite];
                    let restants = masque & 14 & !(1 << actif);
                    assert_eq!(
                        offre.iter().filter(|&&g| g != 0).count(),
                        restants.count_ones().min(2) as usize
                    );
                    assert!(p.gauche == 0 || p.gauche != p.droite);
                    for g in offre {
                        assert!(g == 0 || restants & (1 << g) != 0);
                    }
                }
            }
        }
    }

    #[test]
    fn toutes_les_familles_des_deux_cotes() {
        for actif in 0..4 {
            let mut gauche = 0;
            let mut droite = 0;
            for tour in 0..6 {
                let p = trip_propositions(tour, actif, 14);
                gauche |= 1 << p.gauche;
                droite |= 1 << p.droite;
            }
            assert_eq!(gauche, 14 & !(1 << actif));
            assert_eq!(droite, gauche);
        }
    }
}
