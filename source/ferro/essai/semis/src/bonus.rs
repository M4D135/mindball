//! Tirages des trouvailles et des charmes de Trip. Seul l'état de la suite
//! de tirages passe d'un appel à l'autre, y compris pour les salles secrètes.

#[repr(C)]
pub struct Hasard {
    graine: u32,
    valeur: f32,
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_hasard_bonus(mut graine: u32) -> Hasard {
    graine ^= graine << 13;
    graine ^= graine >> 17;
    graine ^= graine << 5;
    Hasard {
        graine,
        valeur: (graine & 0xffff) as f32 / 65535.,
    }
}

struct Tirage(u32);

impl Tirage {
    fn suivant(&mut self) -> f32 {
        let h = trip_hasard_bonus(self.0);
        self.0 = h.graine;
        h.valeur
    }

    fn indice(&mut self, n: usize) -> usize {
        // La valeur 1 est possible. Le dernier candidat en bénéficie.
        ((self.suivant() * n as f32) as usize).min(n - 1)
    }

    /// Masque non vide, parcouru dans l'ordre des numéros du carnet.
    fn parmi(&mut self, mut choix: u32) -> u32 {
        for _ in 0..self.indice(choix.count_ones() as usize) {
            choix &= choix - 1;
        }
        choix.trailing_zeros()
    }
}

// Numéros historiques des trouvailles. Bonus.hpp contrôle la correspondance
// avec les objets dessinés et les bits du carnet.
#[derive(Clone, Copy)]
#[repr(u8)]
enum Loot {
    Geante,
    Minuscule,
    Triple,
    Feu,
    Filet,
    Ralenti,
    Turbo,
    Envers,
    Colle,
    Attire,
    GrosseBoule,
    Gravite,
    Fumee,
    Disco,
    ArcEnCiel,
    Pluie,
}
use Loot::*;

// Dans l'ordre Buvard, Champignons, Néon, Herbe et Datura.
const GOUTS: [[Loot; 6]; 5] = [
    [ArcEnCiel, Disco, Triple, Feu, Attire, Pluie],
    [Geante, Minuscule, GrosseBoule, Gravite, Filet, Pluie],
    [Triple, Turbo, Disco, Feu, Attire, ArcEnCiel],
    [Ralenti, Fumee, Colle, Filet, GrosseBoule, Pluie],
    [Envers, Minuscule, Gravite, Filet, Feu, Fumee],
];

#[repr(C)]
pub struct Trouvaille {
    graine: u32,
    objet: i32,
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_butin(
    graine: u32,
    produit: i32,
    dernier: i32,
    actifs: u32,
    malus: u32,
    connus: u32,
    recompense: bool,
    appui: bool,
) -> Trouvaille {
    let mut libres = 0xffff & !actifs;
    if (0..16).contains(&dernier) {
        libres &= !(1 << dernier);
    }
    // Une percée, un anneau ou un gardien offre toujours un pouvoir.
    // Les débris ordinaires ne cumulent pas deux malus.
    if recompense || appui || actifs & malus != 0 {
        libres &= !malus;
    }
    if actifs & (1 << Geante as u8) != 0 {
        libres &= !(1 << Minuscule as u8);
    }
    if actifs & (1 << Ralenti as u8) != 0 {
        libres &= !(1 << Turbo as u8);
    }
    if recompense && libres & !connus != 0 {
        libres &= !connus;
    }
    let mut h = Tirage(graine);
    let objet = if libres == 0 {
        // Deux trouvailles instantanées. Ce repli ne consomme aucun tirage.
        if dernier == Pluie as i32 {
            Triple as i32
        } else {
            Pluie as i32
        }
    } else if h.suivant() < 0.75 {
        // La sélection locale suit l'ordre du décor, et non celui du carnet.
        let mut locaux = GOUTS[produit.clamp(0, 4) as usize];
        let mut n = 0;
        for g in locaux {
            if libres & (1 << g as u8) != 0 {
                locaux[n] = g;
                n += 1;
            }
        }
        if n == 0 {
            h.parmi(libres) as i32
        } else {
            locaux[h.indice(n)] as i32
        }
    } else {
        h.parmi(libres) as i32
    };
    Trouvaille { graine: h.0, objet }
}

#[repr(C)]
pub struct Offre {
    graine: u32,
    choix: [i32; 2],
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_charmes(graine: u32, possedes: u32, doubles: u32, connus: u32) -> Offre {
    const N: u32 = 12;
    const GRANDE_VITRE: i32 = 0;
    const VENT_DOS: i32 = 5;
    const SOUFFLE: i32 = 6;
    const CUMULABLES: u32 = (1 << GRANDE_VITRE) | (1 << VENT_DOS) | (1 << SOUFFLE);
    let mut h = Tirage(graine);
    let mut choix = [-1; 2];
    for k in 0..2 {
        // On garde exactement le nombre d'essais du jeu pour que les tirages
        // suivants (gardiens, jetons, etc.) restent synchronisés.
        for i in 0..60 {
            let c = (h.suivant() * (N as f32 - 0.001)) as i32;
            let bit = 1 << c;
            if c == choix[0] || doubles & bit != 0 {
                continue;
            }
            if possedes & bit != 0 && (i < 30 || CUMULABLES & bit == 0) {
                continue;
            }
            choix[k] = c;
            break;
        }
    }
    if choix[0] < 0 {
        choix[0] = SOUFFLE;
    }
    if choix[1] < 0 {
        choix[1] = if choix[0] == SOUFFLE {
            GRANDE_VITRE
        } else {
            SOUFFLE
        };
    }
    let inedits = ((1 << N) - 1) & !(connus | possedes);
    if inedits != 0 && choix.iter().all(|c| connus & (1 << c) != 0) {
        choix[0] = h.parmi(inedits) as i32;
    }
    Offre { graine: h.0, choix }
}

#[cfg(test)]
mod tests {
    use super::*;

    const MALUS: u32 =
        (1 << Minuscule as u8) | (1 << Envers as u8) | (1 << Gravite as u8) | (1 << Fumee as u8);

    #[test]
    fn meme_suite_de_trouvailles_que_le_jeu_cpp() {
        // Trace de Bonus.hpp avant le portage. La sortie de chaque appel
        // devient l'entrée du suivant, y compris si tout est déjà actif.
        let mut h = 88_172_645;
        let mut dernier = -1;
        for (produit, actifs, connus, cadeau, appui, objet, suite) in [
            (0, 0x0000, 0x0000, true, true, Triple, 2_235_200_218),
            (1, 0x007f, 0x0043, false, false, Pluie, 3_520_911_245),
            (2, 0x00fe, 0x0086, false, false, ArcEnCiel, 1_504_375_503),
            (3, 0x7fbf, 0x00c9, true, false, Pluie, 849_121_377),
            (4, 0xffff, 0x010c, false, true, Triple, 849_121_377),
            (0, 0x0000, 0x014f, false, false, Attire, 3_952_579_071),
            (1, 0x02fa, 0xf6ff, true, false, Colle, 578_068_508),
        ] {
            let r = trip_butin(h, produit, dernier, actifs, MALUS, connus, cadeau, appui);
            assert_eq!((r.objet, r.graine), (objet as i32, suite));
            (dernier, h) = (r.objet, r.graine);
        }
    }

    #[test]
    fn pas_de_malus_apres_une_percee_ou_deux_rates() {
        for h in 0..1024 {
            for (cadeau, appui, actifs) in [
                (true, false, 0),
                (false, true, 0),
                (false, false, 1 << Gravite as u8),
            ] {
                let r = trip_butin(h, 4, -1, actifs, MALUS, 0, cadeau, appui);
                assert_eq!(MALUS & (1 << r.objet), 0);
            }
            let r = trip_butin(h, 4, -1, 0, MALUS, !(1 << Filet as u8), true, false);
            assert_eq!(r.objet, Filet as i32);
        }
    }

    #[test]
    fn choix_des_gardiens_et_etat_du_tirage_cpp() {
        for (h, possedes, doubles, choix, suite) in [
            (88_172_645, 0, 0, [3, 5], 2_235_200_218),
            (2_235_200_218, 8, 0, [8, 10], 3_520_911_245),
            (78_054_650, 0x0fdf, 1, [5, 6], 2_770_830_524),
            (2_770_830_524, 0x0fff, 1, [6, 5], 1_209_953_152),
            (1_933_282_229, 0x0fff, 0x61, [6, 0], 3_176_559_255),
        ] {
            let r = trip_charmes(h, possedes, doubles, possedes);
            assert_eq!((r.choix, r.graine), (choix, suite));
        }
        for inconnu in 0..12 {
            let r = trip_charmes(88_172_645, 0, 0, !(1 << inconnu));
            assert_ne!(r.choix[0], r.choix[1]);
            assert!(r.choix.contains(&inconnu));
        }
    }
}
