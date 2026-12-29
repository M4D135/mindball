pub use ferro_arcade::reprise::*;

// Contrat de transition pour les hôtes Voyage. Les données de sauvegarde
// restent dans un tampon de taille fixe et ne traversent jamais un allocateur.
mod liaison {
    use super::*;
    fn ecrire(contenu: Option<String>, sortie: &mut [u8; 180]) -> usize {
        let Some(s) = contenu else {
            return 0;
        };
        sortie[..s.len()].copy_from_slice(s.as_bytes());
        s.len()
    }
    fn lire(entree: &[u8; 180], taille: usize) -> Option<&str> {
        std::str::from_utf8(entree.get(..taille)?).ok()
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_reprise_encoder(p: &Reprise, s: &mut [u8; 180]) -> usize {
        ecrire(p.encoder(), s)
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_reprise_decoder(s: &[u8; 180], n: usize, p: &mut Reprise) -> bool {
        let Some(r) = lire(s, n).and_then(Reprise::decoder) else {
            return false;
        };
        *p = r;
        true
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_point_encoder(p: &Point, s: &mut [u8; 180]) -> usize {
        ecrire(p.encoder(), s)
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_point_decoder(s: &[u8; 180], n: usize, p: &mut Point) -> bool {
        let Some(r) = lire(s, n).and_then(Point::decoder) else {
            return false;
        };
        *p = r;
        true
    }
    type Sauver = extern "C" fn(usize, &Point, Option<&Point>) -> bool;
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_file_ouvrir(contexte: usize, appel: Sauver) -> *mut File {
        match File::ouvrir(move |point, attendu| appel(contexte, &point, attendu.as_ref())) {
            Ok(f) => Box::into_raw(Box::new(f)),
            Err(_) => std::ptr::null_mut(),
        }
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_file_proposer(file: &File, p: &Point, a: Option<&Point>) -> bool {
        file.proposer(*p, a.copied())
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_file_proposer_en_vol(file: &File, p: &Point, a: Option<&Point>) -> bool {
        file.proposer_en_vol(*p, a.copied())
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_file_retenter(file: &File) -> bool {
        file.retenter()
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_file_occupee(file: &File) -> bool {
        file.occupee()
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_file_vider(file: &File) -> bool {
        file.vider()
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_file_erreur(file: &File) -> bool {
        file.erreur()
    }
    #[unsafe(no_mangle)]
    unsafe extern "C" fn ricochey_file_fermer(file: *mut File) {
        // L'unique propriétaire C++ ferme la file avant de libérer le dépôt.
        if !file.is_null() {
            unsafe { drop(Box::from_raw(file)) };
        }
    }
}
