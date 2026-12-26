//! Carnet commun à macOS et Windows. Les hôtes gardent les chemins natifs et
//! le remplacement atomique du fichier. Les quatre clés historiques suffisent.
use std::io::Write;

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Livre {
    record: i32,
    nuits: i32,
    parties: i32,
    lieux: u32,
    secrets: u32,
    gardiens: u32,
    salles: u32,
    loots: u32,
    charmes: u32,
}
const _: () = assert!(size_of::<Livre>() == 36 && align_of::<Livre>() == 4);

impl Livre {
    fn valide(&self) -> bool {
        (-1..=480).contains(&self.record)
            && self.nuits >= 0
            && self.parties >= 0
            && self.lieux < 1 << 11
            && self.secrets < 1 << 6
            && self.gardiens < 1 << 19
            && self.salles < 1 << 8
            && self.loots < 1 << 16
            && self.charmes < 1 << 12
    }

    fn lire(texte: &str) -> Option<Self> {
        const CLES: [&str; 9] = [
            "record",
            "nuits",
            "parties",
            "lieux",
            "secrets",
            "gardiens",
            "salles",
            "trouvailles",
            "charmes",
        ];
        const HISTORIQUE: u16 = (1 << 4) - 1;
        let mut valeurs = [0i32; CLES.len()];
        let mut vu = 0u16;
        for ligne in texte.lines() {
            let (cle, val) = ligne.split_once(' ')?;
            let i = CLES.iter().position(|&nom| nom == cle)?;
            let bit = 1u16 << i;
            if vu & bit != 0 || (i >= 4 && vu & HISTORIQUE != HISTORIQUE) {
                return None;
            }
            valeurs[i] = val.trim_start_matches([' ', '\t']).parse().ok()?;
            vu |= bit;
        }
        let [
            record,
            nuits,
            parties,
            lieux,
            secrets,
            gardiens,
            salles,
            loots,
            charmes,
        ] = valeurs;
        let livre = Self {
            record,
            nuits,
            parties,
            lieux: lieux as u32,
            secrets: secrets as u32,
            gardiens: gardiens as u32,
            salles: salles as u32,
            loots: loots as u32,
            charmes: charmes as u32,
        };
        (vu & HISTORIQUE == HISTORIQUE && livre.valide()).then_some(livre)
    }
}

/// # Safety
/// `octets` désigne `taille` octets lisibles, distincts de `sortie`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_lire_livre(
    octets: *const u8,
    taille: usize,
    sortie: &mut Livre,
) -> bool {
    if octets.is_null() || taille > isize::MAX as usize {
        return false;
    }
    let contenu = unsafe { std::slice::from_raw_parts(octets, taille) };
    let Some(livre) = std::str::from_utf8(contenu).ok().and_then(Livre::lire) else {
        return false;
    };
    *sortie = livre;
    true
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_texte_livre(l: &Livre, sortie: &mut [u8; 320]) -> usize {
    if !l.valide() {
        return 0;
    }
    let mut reste = &mut sortie[..];
    if write!(reste, "record {}\nnuits {}\nparties {}\nlieux {}\nsecrets {}\ngardiens {}\nsalles {}\ntrouvailles {}\ncharmes {}\n",
        l.record,l.nuits,l.parties,l.lieux,l.secrets,l.gardiens,l.salles,l.loots,l.charmes).is_err(){return 0;}
    320 - reste.len()
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bilan_nuit(l: &mut Livre, aube: bool, minutes: i32) {
    l.parties = l.parties.saturating_add(1);
    if aube {
        l.nuits = l.nuits.saturating_add(1);
    }
    l.record = l.record.max(minutes.clamp(0, 480));
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn historique_et_aller_retour() {
        let ancien = Livre::lire("lieux 3\r\nparties 15\r\nrecord 27\r\nnuits 1").unwrap();
        assert_eq!((ancien.record, ancien.parties, ancien.charmes), (27, 15, 0));
        let livre = Livre {
            gardiens: 524287,
            salles: 255,
            loots: 65535,
            charmes: 4095,
            secrets: 63,
            ..ancien
        };
        let mut b = [0; 320];
        let n = trip_texte_livre(&livre, &mut b);
        let s = std::str::from_utf8(&b[..n]).unwrap();
        assert_eq!(
            s,
            "record 27\nnuits 1\nparties 15\nlieux 3\nsecrets 63\ngardiens 524287\nsalles 255\ntrouvailles 65535\ncharmes 4095\n"
        );
        assert_eq!(Livre::lire(s), Some(livre));
    }
    #[test]
    fn rejette_les_cles_manquantes_ou_repetees_et_les_valeurs_tronquees() {
        for fin in [
            "parties 8",
            "lieux -1",
            "lieux 0\0xx",
            "lieux 2\nlieux 2",
            "lieux 4294967297",
            "lieux 1\nsecrets 64",
        ] {
            assert_eq!(
                Livre::lire(&format!("record 218\nnuits 2\nparties 3\n{fin}")),
                None
            );
        }
    }
    #[test]
    fn le_record_ne_baisse_pas_et_les_compteurs_ne_debordent_pas() {
        let mut l = Livre {
            parties: i32::MAX,
            nuits: i32::MAX - 1,
            record: 333,
            ..Livre::default()
        };
        trip_bilan_nuit(&mut l, false, 211);
        assert_eq!(
            (l.parties, l.nuits, l.record),
            (i32::MAX, i32::MAX - 1, 333)
        );
        trip_bilan_nuit(&mut l, true, 480);
        trip_bilan_nuit(&mut l, true, 480);
        assert_eq!((l.parties, l.nuits, l.record), (i32::MAX, i32::MAX, 480));
    }
}
