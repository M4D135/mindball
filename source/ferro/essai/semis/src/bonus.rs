//! Règles des charmes, des trouvailles et des éclats. Les hôtes conservent
//! les textes traduits et fournissent les durées des fiches de chaque objet.

pub mod alliages;
pub mod coeurs;
pub mod effets;
pub mod parure;

#[repr(C)]
pub struct Hasard {
    graine: u32,
    valeur: f32,
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_hasard_bonus(mut graine: u32) -> Hasard {
    let valeur = hasard(&mut graine);
    Hasard { graine, valeur }
}

// Même suite de tirages pour le carnet et les rencontres.
pub(crate) fn hasard(graine: &mut u32) -> f32 {
    *graine ^= *graine << 13;
    *graine ^= *graine >> 17;
    *graine ^= *graine << 5;
    (*graine & 0xffff) as f32 / 65535.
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
    // Datura (Enfer) exclut ces couleurs avant le tirage local, la pioche
    // générale et la priorité aux objets encore absents du carnet.
    if produit == 4 {
        libres &= !((1 << DISCO) | (1 << ARC_EN_CIEL));
    }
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
    pub(crate) choix: [i32; 2],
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
    fn enfer_ecarte_les_deux_lumieres_meme_en_recompense() {
        let vifs = (1 << Disco as i32) | (1 << ArcEnCiel as i32);
        for graine in 0..2048 {
            for recompense in [false, true] {
                for actifs in [0, !vifs, !(vifs | (1 << Filet as i32))] {
                    let r = trip_butin(graine, 4, -1, actifs, MALUS, !vifs, recompense, false);
                    assert_eq!(vifs & (1 << r.objet), 0);
                }
            }
        }
        for objet in [Disco, ArcEnCiel] {
            let r = trip_butin(73, 2, -1, 0, MALUS, !(1 << objet as i32), true, false);
            assert_eq!(r.objet, objet as i32);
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

pub const GRANDE_VITRE: i32 = 0;
pub const MAIN_SURE: i32 = 1;
pub const AIMANT: i32 = 2;
pub const BRAISE: i32 = 3;
pub const JUMELLE: i32 = 4;
pub const VENT_DOS: i32 = 5;
pub const SOUFFLE: i32 = 6;
pub const OEIL_LENT: i32 = 7;
pub const ECHO: i32 = 8;
pub const GOURMAND: i32 = 9;
pub const JACKPOT: i32 = 10;
pub const ANGE: i32 = 11;
pub const K_CHARMES: usize = 12;

pub const GEANTE: i32 = 0;
pub const MINUSCULE: i32 = 1;
pub const TRIPLE: i32 = 2;
pub const FEU: i32 = 3;
pub const FILET: i32 = 4;
pub const RALENTI: i32 = 5;
pub const TURBO: i32 = 6;
pub const ENVERS: i32 = 7;
pub const COLLE: i32 = 8;
pub const ATTIRE: i32 = 9;
pub const GROSSE_BOULE: i32 = 10;
pub const GRAVITE: i32 = 11;
pub const FUMEE: i32 = 12;
pub const DISCO: i32 = 13;
pub const ARC_EN_CIEL: i32 = 14;
pub const PLUIE: i32 = 15;
pub const K_LOOTS: usize = 16;

pub const PRIX_SOUFFLE: i32 = 100;
pub const PRIX_MONTE: i32 = 50;

#[derive(Debug, Clone, Copy, PartialEq)]
#[repr(C)]
pub struct Etat {
    pub charmes: [i32; K_CHARMES],
    pub loots: [f32; K_LOOTS],
    pub eclats: i32,
    pub gagnes: i32,
    pub souffles: i32,
    pub achetes: i32,
    pub rates_vus: i32,
    pub renvois: i32,
    pub ange: bool,
    pub dernier_loot: i32,
    pub depuis_loot: f32,
    pub rates_de_suite: i32,
    pub appui: i32,
    pub cherte: f32,
    pub tirage: u32,
}

impl Default for Etat {
    fn default() -> Self {
        Self {
            charmes: [0; K_CHARMES],
            loots: [0.0; K_LOOTS],
            eclats: 0,
            gagnes: 0,
            souffles: 0,
            achetes: 0,
            rates_vus: 0,
            renvois: 0,
            ange: false,
            dernier_loot: -1,
            depuis_loot: 0.0,
            rates_de_suite: 0,
            appui: 0,
            cherte: 1.0,
            tirage: 88_172_645,
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq)]
#[repr(C)]
pub struct Reglages {
    pub vitre: f32,
    pub rythme: f32,
    pub avance: f32,
    pub attraction: f32,
    pub gravite: f32,
    pub boule: f32,
    pub envers: bool,
    pub colle: bool,
    pub feu: bool,
    pub attire: bool,
    pub oeil_lent: bool,
    pub force: i32,
}

const _: () = {
    assert!(size_of::<Etat>() == 164 && align_of::<Etat>() == 4);
    assert!(
        std::mem::offset_of!(Etat, ange) == 136 && std::mem::offset_of!(Etat, dernier_loot) == 140
    );
    assert!(size_of::<Reglages>() == 36 && std::mem::offset_of!(Reglages, force) == 32);
};

fn actif(b: &Etat, l: i32) -> bool {
    b.loots[l as usize] > 0.0
}

// Les effets s'effacent progressivement pendant la dernière demi-seconde.
fn fondu(b: &Etat, l: i32) -> f32 {
    parure::poids(b.loots[l as usize])
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_actif(b: &Etat, l: i32) -> bool {
    b.loots.get(l as usize).is_some_and(|&reste| reste > 0.0)
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_total(b: &Etat) -> i32 {
    b.charmes.iter().sum()
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_prix(b: &Etat) -> i32 {
    (b.cherte * ((PRIX_SOUFFLE + PRIX_MONTE * b.achetes) as f32) + 0.5) as i32
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_payer(b: &mut Etat, n: i32) {
    let n =
        n * (if b.charmes[JACKPOT as usize] != 0 {
            2
        } else {
            1
        }) * (if actif(b, ENVERS) {
            3
        } else if actif(b, MINUSCULE) || actif(b, DISCO) {
            2
        } else {
            1
        });
    b.gagnes += n;
    b.eclats += n;
    loop {
        let prix = trip_bonus_prix(b);
        if prix <= 0 || b.eclats < prix {
            break;
        }
        b.eclats -= prix;
        b.achetes += 1;
        b.souffles += 1;
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_rate(b: &mut Etat) {
    b.renvois = 0;
    // Après deux chutes réelles, un peu plus de portée pour deux renvois.
    b.rates_de_suite = (b.rates_de_suite + 1).min(2);
    if b.rates_de_suite == 2 {
        b.appui = 2;
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_renvoi(b: &mut Etat) {
    b.renvois += 1;
    b.rates_de_suite = 0;
    if b.appui > 0 {
        b.appui -= 1;
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_guirlande(b: &mut Etat) {
    b.loots[ATTIRE as usize] = b.loots[ATTIRE as usize].max(4.5);
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_tirer_loot(
    b: &mut Etat,
    produit: i32,
    recompense: bool,
    connus: u32,
    malus: u32,
) -> i32 {
    let mut actifs = 0u32;
    for l in 0..K_LOOTS {
        if b.loots[l] > 0.0 {
            actifs |= 1 << l;
        }
    }
    let r = trip_butin(
        b.tirage,
        produit,
        b.dernier_loot,
        actifs,
        malus,
        connus,
        recompense,
        b.appui > 0,
    );
    b.tirage = r.graine;
    b.dernier_loot = r.objet;
    b.depuis_loot = 0.0;
    r.objet
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_ramasser(b: &mut Etat, l: i32, duree: f32, malus: bool) {
    if l < 0 || l >= K_LOOTS as i32 {
        return;
    }
    let d = duree
        * if b.charmes[GOURMAND as usize] != 0 && !malus {
            2.0
        } else {
            1.0
        };
    match l {
        GEANTE => b.loots[MINUSCULE as usize] = 0.,
        MINUSCULE => b.loots[GEANTE as usize] = 0.,
        TURBO => b.loots[RALENTI as usize] = 0.,
        RALENTI => b.loots[TURBO as usize] = 0.,
        _ => {}
    }
    let idx = l as usize;
    b.loots[idx] = b.loots[idx].max(d);
    trip_bonus_payer(b, if l == PLUIE { 12 } else { 1 });
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_proposer(b: &mut Etat, connus: u32) -> Offre {
    let mut possedes = 0u32;
    let mut doubles = 0u32;
    for c in 0..K_CHARMES {
        if b.charmes[c] != 0 {
            possedes |= 1 << c;
        }
        if b.charmes[c] >= 2 {
            doubles |= 1 << c;
        }
    }
    let r = trip_charmes(b.tirage, possedes, doubles, connus);
    b.tirage = r.graine;
    r
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_choisir(b: &mut Etat, c: i32) {
    if c < 0 || c >= K_CHARMES as i32 {
        return;
    }
    b.charmes[c as usize] += 1;
    if c == SOUFFLE {
        b.souffles += 1;
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_nouveau_trip(b: &mut Etat) {
    b.ange = false;
    b.rates_de_suite = 0;
    b.appui = 0;
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_sauver(b: &mut Etat) -> i32 {
    // -2 pour le filet, -1 en cas de chute, sinon le numéro du charme.
    if actif(b, FILET) {
        return -2;
    }
    if b.charmes[ANGE as usize] != 0 && !b.ange {
        b.ange = true;
        return ANGE;
    }
    if b.charmes[MAIN_SURE as usize] != 0 {
        b.rates_vus += 1;
        if b.rates_vus % 3 == 0 {
            return MAIN_SURE;
        }
    }
    -1
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_pas(b: &mut Etat, dt: f32) {
    b.depuis_loot += dt;
    for l in b.loots.iter_mut() {
        *l = (*l - dt).max(0.0);
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_bonus_reglages(b: &Etat, sortie: &mut Reglages) {
    *sortie = reglages(b);
}

fn reglages(b: &Etat) -> Reglages {
    let vitre = (1.0 + 0.13 * (b.charmes[GRANDE_VITRE as usize] as f32))
        * (1.0 + 0.45 * fondu(b, GEANTE))
        * (1.0 - 0.30 * fondu(b, MINUSCULE));
    Reglages {
        vitre: if b.appui != 0 {
            vitre.max(1.0 + 0.07 * (b.appui as f32))
        } else {
            vitre
        },
        rythme: (1.0 - 0.34 * fondu(b, RALENTI)) * (1.0 + 0.12 * fondu(b, TURBO)),
        avance: (1.0 + 0.16 * (b.charmes[VENT_DOS as usize] as f32))
            * (1.0 + 1.4 * fondu(b, TURBO)),
        attraction: if b.charmes[AIMANT as usize] != 0 {
            1.0
        } else {
            0.0
        },
        gravite: fondu(b, GRAVITE),
        boule: parure::diametre(fondu(b, GROSSE_BOULE), fondu(b, MINUSCULE)),
        envers: actif(b, ENVERS),
        colle: actif(b, COLLE),
        feu: actif(b, FEU)
            || (b.charmes[BRAISE as usize] != 0 && b.renvois > 0 && b.renvois % 5 == 0),
        attire: actif(b, ATTIRE),
        oeil_lent: b.charmes[OEIL_LENT as usize] > 0,
        force: if b.charmes[ECHO as usize] != 0 { 2 } else { 1 },
    }
}

#[cfg(test)]
mod tests_etat {
    use super::*;

    #[test]
    fn reglages_sans_rien_renvoie_les_valeurs_de_base() {
        let b = Etat::default();
        let r = reglages(&b);
        assert_eq!(r.vitre, 1.0);
        assert_eq!(r.rythme, 1.0);
        assert_eq!(r.avance, 1.0);
        assert_eq!(r.boule, 1.0);
        assert_eq!(r.attraction, 0.0);
        assert_eq!(r.gravite, 0.0);
        assert!(!r.envers);
        assert!(!r.colle);
        assert!(!r.feu);
        assert!(!r.attire);
        assert!(!r.oeil_lent);
        assert_eq!(r.force, 1);
        assert_eq!(trip_bonus_total(&b), 0);
        assert!(!trip_bonus_actif(&b, GEANTE));
    }

    #[test]
    fn prix_ajoute_cinquante_par_souffle_achete() {
        let mut b = Etat::default();
        assert_eq!(trip_bonus_prix(&b), 100);
        b.achetes = 1;
        assert_eq!(trip_bonus_prix(&b), 150);
        b.cherte = 1.8;
        assert_eq!(trip_bonus_prix(&b), 270);
    }

    #[test]
    fn payer_achete_un_souffle_a_cent_et_cherte_renchertit() {
        let mut b = Etat::default();
        trip_bonus_payer(&mut b, 99);
        assert_eq!(b.souffles, 0);
        trip_bonus_payer(&mut b, 1);
        assert_eq!((b.souffles, b.eclats, b.gagnes), (1, 0, 100));
        let mut c = Etat {
            cherte: 1.8,
            ..Etat::default()
        };
        trip_bonus_payer(&mut c, 179);
        assert_eq!(c.souffles, 0);
        trip_bonus_payer(&mut c, 1);
        assert_eq!(c.souffles, 1);
        assert_eq!(trip_bonus_prix(&c), 270);
    }

    #[test]
    fn jackpot_et_envers_multiplient_les_eclats() {
        let mut b = Etat::default();
        trip_bonus_choisir(&mut b, JACKPOT);
        trip_bonus_payer(&mut b, 5);
        assert_eq!(b.eclats, 10);
        trip_bonus_ramasser(&mut b, ENVERS, 7.0, true);
        let avant = b.eclats;
        trip_bonus_payer(&mut b, 1);
        assert_eq!(b.eclats, avant + 6);
    }

    #[test]
    fn ramasser_geante_annule_minuscule_et_suse_avec_le_temps() {
        let mut b = Etat::default();
        trip_bonus_ramasser(&mut b, GEANTE, 12.0, false);
        assert!(reglages(&b).vitre > 1.4);
        for _ in 0..120 * 12 {
            trip_bonus_pas(&mut b, 1.0 / 120.0);
        }
        assert!(reglages(&b).vitre < 1.01);
        trip_bonus_ramasser(&mut b, GEANTE, 12.0, false);
        trip_bonus_ramasser(&mut b, MINUSCULE, 8.0, true);
        assert!(!trip_bonus_actif(&b, GEANTE));
        assert!(reglages(&b).vitre < 1.0);
    }

    #[test]
    fn ramasser_exclut_turbo_et_ralenti_et_gourmand_double_sauf_malus() {
        let mut b = Etat::default();
        trip_bonus_ramasser(&mut b, TURBO, 4.0, false);
        trip_bonus_ramasser(&mut b, RALENTI, 9.0, false);
        assert_eq!(b.loots[TURBO as usize], 0.0);
        assert_eq!(b.loots[RALENTI as usize], 9.0);
        trip_bonus_choisir(&mut b, GOURMAND);
        trip_bonus_ramasser(&mut b, GEANTE, 12.0, false);
        assert_eq!(b.loots[GEANTE as usize], 24.0);
        trip_bonus_ramasser(&mut b, GRAVITE, 10.0, true);
        assert_eq!(b.loots[GRAVITE as usize], 10.0);
        let avant = b.eclats;
        trip_bonus_ramasser(&mut b, PLUIE, 0.0, false);
        assert_eq!(b.eclats, avant + 12);
    }

    #[test]
    fn ramasser_invalide_ne_change_rien() {
        let mut b = Etat::default();
        trip_bonus_ramasser(&mut b, -1, 12.0, false);
        trip_bonus_ramasser(&mut b, K_LOOTS as i32, 12.0, false);
        assert_eq!(b.eclats, 0);
        assert!(b.loots.iter().all(|&l| l == 0.0));
    }

    #[test]
    fn sauver_utilise_filet_puis_ange_puis_main_sure() {
        let mut b = Etat::default();
        assert_eq!(trip_bonus_sauver(&mut b), -1);
        assert_eq!(b.rates_vus, 0);
        trip_bonus_choisir(&mut b, ANGE);
        assert_eq!(trip_bonus_sauver(&mut b), ANGE);
        assert_eq!(trip_bonus_sauver(&mut b), -1);
        trip_bonus_nouveau_trip(&mut b);
        assert_eq!(trip_bonus_sauver(&mut b), ANGE);
        trip_bonus_choisir(&mut b, MAIN_SURE);
        let mut n = 0;
        for _ in 0..9 {
            if trip_bonus_sauver(&mut b) != -1 {
                n += 1;
            }
        }
        assert_eq!(n, 3);
        trip_bonus_ramasser(&mut b, FILET, 14.0, false);
        assert_eq!(trip_bonus_sauver(&mut b), -2);
    }

    #[test]
    fn rate_et_renvoi_gerent_l_appui() {
        let mut b = Etat::default();
        trip_bonus_rate(&mut b);
        assert_eq!(reglages(&b).vitre, 1.0);
        trip_bonus_renvoi(&mut b);
        trip_bonus_rate(&mut b);
        assert_eq!(b.appui, 0);
        trip_bonus_rate(&mut b);
        assert_eq!((b.appui, b.renvois), (2, 0));
        assert!(reglages(&b).vitre > 1.1);
        trip_bonus_renvoi(&mut b);
        assert_eq!(b.appui, 1);
        assert!(reglages(&b).vitre > 1.0 && reglages(&b).vitre < 1.1);
        trip_bonus_renvoi(&mut b);
        assert_eq!((b.appui, b.renvois), (0, 2));
        assert_eq!(reglages(&b).vitre, 1.0);
        trip_bonus_rate(&mut b);
        trip_bonus_rate(&mut b);
        trip_bonus_ramasser(&mut b, GEANTE, 12.0, false);
        assert!(reglages(&b).vitre > 1.4);
        trip_bonus_nouveau_trip(&mut b);
        assert_eq!((b.appui, b.rates_de_suite), (0, 0));
    }

    #[test]
    fn guirlande_donne_quatre_secondes_et_demie_d_attire() {
        let mut b = Etat::default();
        trip_bonus_guirlande(&mut b);
        assert!(reglages(&b).attire);
        trip_bonus_pas(&mut b, 4.6);
        assert!(!reglages(&b).attire);
        trip_bonus_ramasser(&mut b, ATTIRE, 14.0, false);
        trip_bonus_guirlande(&mut b);
        assert_eq!(b.loots[ATTIRE as usize], 14.0);
    }

    #[test]
    fn pas_diminue_les_loots_jusqu_a_zero_et_cumule_le_delai() {
        let mut b = Etat::default();
        b.loots[GEANTE as usize] = 1.0;
        trip_bonus_pas(&mut b, 0.5);
        assert_eq!(b.loots[GEANTE as usize], 0.5);
        assert_eq!(b.depuis_loot, 0.5);
        trip_bonus_pas(&mut b, 1.0);
        assert_eq!(b.loots[GEANTE as usize], 0.0);
        assert_eq!(b.depuis_loot, 1.5);
    }

    #[test]
    fn choisir_ignore_les_invalides_et_souffle_donne_un_souffle() {
        let mut b = Etat::default();
        trip_bonus_choisir(&mut b, -1);
        trip_bonus_choisir(&mut b, K_CHARMES as i32);
        assert_eq!(trip_bonus_total(&b), 0);
        trip_bonus_choisir(&mut b, SOUFFLE);
        assert_eq!(b.souffles, 1);
        trip_bonus_choisir(&mut b, GRANDE_VITRE);
        assert_eq!(b.souffles, 1);
        assert_eq!(trip_bonus_total(&b), 2);
    }

    #[test]
    fn proposer_renvoie_deux_charmes_distincts_et_met_a_jour_le_tirage() {
        let mut b = Etat::default();
        let offre = trip_bonus_proposer(&mut b, 0);
        assert_ne!(offre.choix[0], offre.choix[1]);
        assert!(
            offre
                .choix
                .iter()
                .all(|&c| (0..(K_CHARMES as i32)).contains(&c))
        );
        assert_eq!(b.tirage, offre.graine);
        for neuf in 0..12i32 {
            let mut b = Etat::default();
            let offre = trip_bonus_proposer(&mut b, !(1u32 << (neuf as u32)));
            assert_ne!(offre.choix[0], offre.choix[1]);
            assert!(offre.choix.contains(&neuf));
        }
    }

    #[test]
    fn tirer_loot_met_a_jour_l_etat_et_evite_les_malus_en_recompense() {
        const MALUS: u32 = (1u32 << (MINUSCULE as u32))
            | (1u32 << (ENVERS as u32))
            | (1u32 << (GRAVITE as u32))
            | (1u32 << (FUMEE as u32));
        let mut b = Etat {
            depuis_loot: 3.0,
            ..Etat::default()
        };
        let tirage_avant = b.tirage;
        let l = trip_bonus_tirer_loot(&mut b, 0, true, 0, MALUS);
        assert!((0..(K_LOOTS as i32)).contains(&l));
        assert_eq!(MALUS & (1u32 << (l as u32)), 0);
        assert_eq!(b.dernier_loot, l);
        assert_ne!(b.tirage, tirage_avant);
        assert_eq!(b.depuis_loot, 0.0);
    }

    #[test]
    fn tirer_loot_apres_deux_rates_evite_les_malus() {
        const MALUS: u32 = (1u32 << (MINUSCULE as u32))
            | (1u32 << (ENVERS as u32))
            | (1u32 << (GRAVITE as u32))
            | (1u32 << (FUMEE as u32));
        let mut b = Etat::default();
        trip_bonus_rate(&mut b);
        trip_bonus_rate(&mut b);
        let l = trip_bonus_tirer_loot(&mut b, 4, false, 0, MALUS);
        assert_eq!(MALUS & (1u32 << (l as u32)), 0);
    }

    #[test]
    fn tirer_loot_replie_sur_triple_puis_pluie_quand_tout_est_actif() {
        let mut b = Etat::default();
        b.loots.fill(2.0);
        b.dernier_loot = PLUIE;
        assert_eq!(trip_bonus_tirer_loot(&mut b, 4, true, 0, 0), TRIPLE);
        assert_eq!(trip_bonus_tirer_loot(&mut b, 4, true, 0, 0), PLUIE);
    }

    #[test]
    fn reglages_refletent_charmes_braise_et_echo() {
        let mut b = Etat::default();
        trip_bonus_choisir(&mut b, GRANDE_VITRE);
        trip_bonus_choisir(&mut b, VENT_DOS);
        trip_bonus_choisir(&mut b, AIMANT);
        trip_bonus_choisir(&mut b, OEIL_LENT);
        trip_bonus_choisir(&mut b, ECHO);
        trip_bonus_choisir(&mut b, BRAISE);
        for _ in 0..5 {
            trip_bonus_renvoi(&mut b);
        }
        let r = reglages(&b);
        assert!(r.vitre > 1.12);
        assert!(r.avance > 1.15);
        assert_eq!(r.attraction, 1.0);
        assert!(r.oeil_lent);
        assert_eq!(r.force, 2);
        assert!(r.feu);
        trip_bonus_renvoi(&mut b);
        assert!(!reglages(&b).feu);
    }

    #[test]
    fn nouveau_trip_ne_reinitialise_que_l_ange_et_les_rates() {
        let mut b = Etat {
            ange: true,
            rates_de_suite: 2,
            appui: 2,
            renvois: 3,
            souffles: 1,
            ..Etat::default()
        };
        trip_bonus_nouveau_trip(&mut b);
        assert!(!b.ange);
        assert_eq!((b.rates_de_suite, b.appui), (0, 0));
        assert_eq!((b.renvois, b.souffles), (3, 1));
    }
}
