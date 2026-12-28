//! Validation d'un maillage de triangles au format `.sommets`.
//!
//! Le format est little-endian, sans en-tête : huit `f32` par sommet
//! non indexé, dans l'ordre position, coordonnée `u`, normale et
//! coordonnée `v`. L'origine de l'image est en haut à gauche ;
//! la validation ne transforme pas les coordonnées de texture.
//!
//! L'hôte C++ appelle une seule fois [`trip_chambre_verifier`] après
//! lecture des données, puis crée son propre tampon `Metal` ou `Direct3D`.

const COMPOSANTES_PAR_SOMMET: usize = 8;
const OCTETS_PAR_COMPOSANTE: usize = 4;
const OCTETS_PAR_SOMMET: usize = COMPOSANTES_PAR_SOMMET * OCTETS_PAR_COMPOSANTE;
const SOMMETS_PAR_TRIANGLE: usize = 3;
const SOMMETS_MAX: usize = 2_000_000;
const POSITION_MIN: f32 = -200.0;
const POSITION_MAX: f32 = 200.0;
const NORMALE_CARREE_MIN: f32 = 0.8;
const NORMALE_CARREE_MAX: f32 = 1.2;

fn verifier_maillage(donnees: &[u8]) -> u32 {
    let n = donnees.len() / OCTETS_PAR_SOMMET;
    if n == 0
        || n > SOMMETS_MAX
        || !donnees
            .len()
            .is_multiple_of(OCTETS_PAR_SOMMET * SOMMETS_PAR_TRIANGLE)
    {
        return 0;
    }
    for v in donnees.chunks_exact(OCTETS_PAR_SOMMET) {
        let [x, y, z, u, a, b, c, w]: [f32; 8] = std::array::from_fn(|i| {
            let k = i * 4;
            f32::from_le_bytes([v[k], v[k + 1], v[k + 2], v[k + 3]])
        });
        // Les comparaisons par intervalle rejettent aussi NaN et les infinis.
        if ![x, y, z]
            .iter()
            .all(|q| (POSITION_MIN..=POSITION_MAX).contains(q))
            || ![u, w].iter().all(|q| (0.0..=1.0).contains(q))
            || !(NORMALE_CARREE_MIN..=NORMALE_CARREE_MAX).contains(&(a * a + b * b + c * c))
        {
            return 0;
        }
    }
    n as u32
}

/// Vérifie un maillage `.sommets` en mémoire.
///
/// Retourne le nombre de sommets si le tampon est valide, ou `0` en
/// cas d'erreur. Aucune allocation ni copie n'est effectuée.
///
/// # Safety
///
/// Si `octets` est nul, la fonction retourne `0` sans rien lire.
/// Sinon, l'appelant doit garantir que `octets` désigne un tampon
/// lisible de `taille` octets, stable pendant l'appel, et qu'aucune
/// mutation concurrente n'a lieu. L'alignement n'est pas requis.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_chambre_verifier(octets: *const u8, taille: usize) -> u32 {
    if octets.is_null() || taille == 0 || taille > SOMMETS_MAX * OCTETS_PAR_SOMMET {
        return 0;
    }
    // Safety : l'appelant garantit, comme documenté ci-dessus, un tampon
    // lisible de `taille` octets pendant l'appel. Aucun alignement n'est
    // requis pour un `u8`, et la lecture se fait ensuite par octets.
    let donnees = unsafe { std::slice::from_raw_parts(octets, taille) };
    verifier_maillage(donnees)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn octets_des_sommets(sommets: &[[f32; COMPOSANTES_PAR_SOMMET]]) -> Vec<u8> {
        let mut octets = Vec::with_capacity(sommets.len() * OCTETS_PAR_SOMMET);
        for sommet in sommets {
            for composante in *sommet {
                octets.extend_from_slice(&composante.to_le_bytes());
            }
        }
        octets
    }

    fn sommet_valide() -> [f32; COMPOSANTES_PAR_SOMMET] {
        [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0]
    }

    fn triangle_valide() -> Vec<u8> {
        octets_des_sommets(&[
            sommet_valide(),
            [1.0, 0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 0.0],
            [0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0],
        ])
    }

    fn triangle_avec_sommet(sommet: [f32; COMPOSANTES_PAR_SOMMET]) -> Vec<u8> {
        octets_des_sommets(&[sommet, sommet, sommet])
    }

    #[test]
    fn accepte_un_triangle_valide() {
        assert_eq!(verifier_maillage(&triangle_valide()), 3);
    }

    #[test]
    fn accepte_plusieurs_triangles_et_un_triangle_degenere() {
        let mut donnees = triangle_valide();
        donnees.extend_from_slice(&triangle_avec_sommet(sommet_valide()));
        assert_eq!(verifier_maillage(&donnees), 6);
    }

    #[test]
    fn accepte_les_bornes_incluses() {
        let donnees = octets_des_sommets(&[
            [-200.0, 200.0, -200.0, 0.0, 0.9, 0.0, 0.0, 1.0],
            [200.0, -200.0, 200.0, 1.0, 1.0, 0.4, 0.0, 0.0],
            [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0],
        ]);
        assert_eq!(verifier_maillage(&donnees), 3);
    }

    #[test]
    fn refuse_les_tailles_vides_ou_incompletes() {
        assert_eq!(verifier_maillage(&[]), 0);
        assert_eq!(verifier_maillage(&[0_u8; OCTETS_PAR_SOMMET - 1]), 0);
        assert_eq!(verifier_maillage(&[0_u8; OCTETS_PAR_SOMMET + 1]), 0);
    }

    #[test]
    fn refuse_un_nombre_de_sommets_non_multiple_de_trois() {
        assert_eq!(
            verifier_maillage(&octets_des_sommets(&[sommet_valide()])),
            0
        );
        assert_eq!(
            verifier_maillage(&octets_des_sommets(&[
                sommet_valide(),
                sommet_valide(),
                sommet_valide(),
                sommet_valide(),
            ])),
            0
        );
    }

    #[test]
    fn refuse_les_valeurs_non_finies() {
        for sommet in [
            [f32::NAN, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0],
            [0.0, 0.0, 0.0, f32::INFINITY, 0.0, 0.0, 1.0, 0.0],
            [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, f32::NEG_INFINITY, 0.0],
            [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, f32::NAN],
        ] {
            assert_eq!(verifier_maillage(&triangle_avec_sommet(sommet)), 0);
        }
    }

    #[test]
    fn refuse_les_positions_hors_bornes() {
        for sommet in [
            [200.1, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0],
            [-200.1, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0],
            [0.0, 201.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0],
            [0.0, 0.0, -201.0, 0.0, 0.0, 0.0, 1.0, 0.0],
        ] {
            assert_eq!(verifier_maillage(&triangle_avec_sommet(sommet)), 0);
        }
    }

    #[test]
    fn refuse_les_uv_hors_bornes() {
        for sommet in [
            [0.0, 0.0, 0.0, -0.1, 0.0, 0.0, 1.0, 0.0],
            [0.0, 0.0, 0.0, 1.1, 0.0, 0.0, 1.0, 0.0],
            [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, -0.1],
            [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.1],
        ] {
            assert_eq!(verifier_maillage(&triangle_avec_sommet(sommet)), 0);
        }
    }

    #[test]
    fn refuse_les_normales_hors_plage() {
        for normale in [
            [0.0, 0.0, 0.0],
            [0.89, 0.0, 0.0],
            [1.1, 0.0, 0.0],
            [0.0, 0.0, 2.0],
        ] {
            let sommet = [0.0, 0.0, 0.0, 0.0, normale[0], normale[1], normale[2], 0.0];
            assert_eq!(verifier_maillage(&triangle_avec_sommet(sommet)), 0);
        }
    }

    #[test]
    fn accepte_un_triangle_non_aligne() {
        let mut b = vec![0];
        b.extend(triangle_valide());
        // SAFETY: b possède les 96 octets à partir du décalage 1.
        assert_eq!(
            unsafe { trip_chambre_verifier(b[1..].as_ptr(), b.len() - 1) },
            3
        );
    }

    #[test]
    fn refuse_plus_de_deux_millions_de_sommets() {
        // La taille est contrôlée avant toute lecture : le contenu nul
        // n'a pas besoin d'être valide pour ce test.
        let donnees = vec![0_u8; (SOMMETS_MAX + 1) * OCTETS_PAR_SOMMET];
        assert_eq!(verifier_maillage(&donnees), 0);
    }

    #[test]
    fn interface_c_accepte_un_triangle_et_refuse_un_pointeur_nul() {
        let donnees = triangle_valide();
        // Safety : `donnees` reste valide pendant l'appel.
        let nombre = unsafe { trip_chambre_verifier(donnees.as_ptr(), donnees.len()) };
        assert_eq!(nombre, 3);
        assert_eq!(unsafe { trip_chambre_verifier(std::ptr::null(), 32) }, 0);
        assert_eq!(unsafe { trip_chambre_verifier(std::ptr::null(), 0) }, 0);
    }
}
