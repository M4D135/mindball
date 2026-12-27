//! Déroulement des rencontres. Chaque bit du masque désigne une fiche
//! disponible. Seules les salles effectivement ouvertes sortent du tirage.

use crate::bonus::hasard;

const PREMIERE_SALLE: i32 = 10;
const NOMBRE_SALLES: i32 = 8;
const AUCUN: i32 = -1;
const SANS_JETON: f32 = 1e9;
const SALLES: core::ops::Range<i32> = PREMIERE_SALLE..PREMIERE_SALLE + NOMBRE_SALLES;

fn fiche(fiches: u32, q: i32) -> bool {
    (0..20).contains(&q) && fiches & (1u32 << q) != 0
}

fn salle_de(fiches: u32, jouees: &mut u32, hasard: f32) -> i32 {
    let disponibles = (fiches >> PREMIERE_SALLE) & ((1 << NOMBRE_SALLES) - 1);
    if disponibles & !*jouees == 0 {
        *jouees = 0;
    }
    let mut libres = disponibles & !*jouees;
    let n = libres.count_ones();
    if n == 0 {
        return AUCUN;
    }
    // Le générateur peut rendre exactement 1. Conserver l'ordre des fiches
    // en enlevant le bit le plus bas à chaque rang sauté.
    let rang = ((hasard * n as f32) as u32).min(n - 1);
    for _ in 0..rang {
        libres &= libres - 1;
    }
    PREMIERE_SALLE + libres.trailing_zeros() as i32
}

#[repr(C)]
pub struct Programme {
    pub quoi: i32,
    pub dernier: [i32; 5],
    pub salle: i32,
    pub essais: i32,
    pub trips: i32,
    pub jouees: u32,
    pub jeton: f32,
}

#[repr(C)]
pub struct Debut {
    pub fiches: u32,
    pub produit: i32,
    pub variante: i32,
    pub gardien: i32,
    pub salle: i32,
    pub enfer: bool,
    pub forcer_gardien: bool,
    pub forcer_salle: bool,
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_gardien_de(
    fiches: u32,
    produit: i32,
    variante: i32,
    dernier: i32,
    hasard: f32,
) -> i32 {
    let [a, b] = match produit {
        0 => [2, 3],
        1 => [4, 5],
        2 => [6, 7],
        3 => [0, 1],
        4 => [
            match variante {
                1 => 18,
                2 => 9,
                _ => 8,
            },
            8,
        ],
        _ => return AUCUN,
    };
    // La variante Datura a priorité sur sa fiche de repli.
    match (fiche(fiches, a), fiche(fiches, b)) {
        (false, false) => AUCUN,
        (false, true) => b,
        (true, false) => a,
        (true, true) if produit == 4 || dernier == b => a,
        (true, true) if dernier == a || hasard >= 0.5 => b,
        _ => a,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_programmer(p: &mut Programme, graine: &mut u32, d: &Debut) {
    let dernier = p.dernier.get_mut(d.produit as usize);
    p.quoi = if d.forcer_gardien {
        d.gardien
    } else {
        trip_gardien_de(
            d.fiches,
            d.produit,
            d.variante,
            dernier.as_deref().copied().unwrap_or(AUCUN),
            hasard(graine),
        )
    };
    if let Some(q) = dernier.filter(|_| p.quoi >= 0) {
        *q = p.quoi;
    }
    p.trips = p.trips.saturating_add(1);
    p.essais = 0;
    // Le casse-briques revient une fois sur trois. En enfer, place au duel.
    p.salle = if d.enfer {
        AUCUN
    } else if d.forcer_salle {
        if SALLES.contains(&d.salle) {
            d.salle
        } else {
            AUCUN
        }
    } else if p.trips % 3 == 1 && !d.forcer_gardien && fiche(d.fiches, 10) {
        10
    } else if p.trips % 3 != 1 {
        salle_de(d.fiches, &mut p.jouees, hasard(graine))
    } else {
        AUCUN
    };
    p.jeton = if !fiche(d.fiches, p.salle) {
        SANS_JETON
    } else if d.forcer_salle {
        3.0
    } else if p.salle == 10 {
        6.5
    } else {
        13.0 + 9.0 * hasard(graine)
    };
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_jeton_secret(p: &mut Programme, graine: &mut u32, fiches: u32) {
    if p.salle < 0 || p.jeton > 1e8 {
        p.salle = salle_de(fiches, &mut p.jouees, hasard(graine));
    }
    p.jeton = 1.5;
    p.essais = 0;
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_jeton_passe(p: &mut Programme, niveau: f32, dt: f32) -> bool {
    if p.salle >= 0 && niveau > 1.2 && p.essais < 3 {
        p.jeton -= dt;
        if p.jeton <= 0.0 {
            p.jeton = 13.0;
            p.essais += 1;
            return true;
        }
    }
    false
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_salle_ouverte(p: &mut Programme) {
    if SALLES.contains(&p.salle) {
        p.jouees |= 1u32 << (p.salle - PREMIERE_SALLE) as u32;
    }
    p.jeton = SANS_JETON;
}

// Fixer l'ordre du tirage sur les deux hôtes. En C++, les arguments
// de creer() pouvaient être évalués dans un ordre différent.
#[repr(C)]
pub struct PositionJeton {
    pub x: f32,
    pub y: f32,
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_position_jeton(graine: &mut u32) -> PositionJeton {
    let cote = if hasard(graine) < 0.5 { -1. } else { 1. };
    let x = cote * (60. + 150. * hasard(graine));
    let y = -60. + 120. * hasard(graine);
    PositionJeton { x, y }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn ordre_du_tirage_et_limites() {
        let mut graine = 88172645;
        let mut temoin = graine;
        for _ in 0..1000 {
            let p = trip_position_jeton(&mut graine);
            let gauche = hasard(&mut temoin) < 0.5;
            let ecart = hasard(&mut temoin);
            let hauteur = hasard(&mut temoin);
            assert_eq!(p.x < 0., gauche);
            assert_eq!(p.x.abs(), 60. + 150. * ecart);
            assert_eq!(p.y, -60. + 120. * hauteur);
            assert_eq!(graine, temoin);
        }
    }

    fn programme() -> Programme {
        Programme {
            quoi: AUCUN,
            dernier: [AUCUN; 5],
            salle: AUCUN,
            essais: 0,
            trips: 0,
            jouees: 0,
            jeton: 1e9,
        }
    }

    fn debut(fiches: u32) -> Debut {
        Debut {
            fiches,
            produit: 3,
            variante: 0,
            gardien: AUCUN,
            salle: AUCUN,
            enfer: false,
            forcer_gardien: false,
            forcer_salle: false,
        }
    }

    fn toutes_les_fiches() -> u32 {
        (1u32 << 20) - 1
    }

    #[test]
    fn tailles_et_alignement() {
        assert_eq!(core::mem::size_of::<Programme>(), 44);
        assert_eq!(core::mem::size_of::<Debut>(), 24);
        assert_eq!(core::mem::offset_of!(Programme, salle), 24);
        assert_eq!(core::mem::offset_of!(Programme, jeton), 40);
        assert_eq!(core::mem::offset_of!(Debut, enfer), 20);
        assert_eq!(core::mem::size_of::<PositionJeton>(), 8);
    }

    #[test]
    fn gardien_par_produit_et_seuil() {
        let f = toutes_les_fiches();
        assert_eq!(trip_gardien_de(f, 0, 0, -1, 0.49), 2);
        assert_eq!(trip_gardien_de(f, 0, 0, -1, 0.5), 3);
        assert_eq!(trip_gardien_de(f, 1, 0, 4, 0.0), 5);
        assert_eq!(trip_gardien_de(f, 2, 0, 7, 0.0), 6);
        assert_eq!(trip_gardien_de(f, 3, 0, -1, 0.9), 1);
        assert_eq!(trip_gardien_de(f, 99, 0, -1, 0.0), -1);
    }

    #[test]
    fn gardien_fiche_manquante_et_datura() {
        let sans_deux = toutes_les_fiches() & !(1u32 << 2);
        assert_eq!(trip_gardien_de(sans_deux, 0, 0, -1, 0.0), 3);
        let f = toutes_les_fiches();
        assert_eq!(trip_gardien_de(f, 4, 1, 8, 0.9), 18);
        assert_eq!(trip_gardien_de(1 << 8, 4, 1, 8, 0.9), 8);
        assert_eq!(trip_gardien_de(f, 4, 2, 8, 0.9), 9);
        assert_eq!(trip_gardien_de(f, 4, 0, -1, 0.9), 8);
    }

    #[test]
    fn salles_sans_repetition_et_hasard_maximal() {
        let f = toutes_les_fiches();
        let mut jouees = 0;
        assert_eq!(salle_de(f, &mut jouees, 1.0), 17);
        jouees = 0xFF;
        assert_eq!(salle_de(f, &mut jouees, 0.0), 10);
        assert_eq!(jouees, 0);
        jouees = 1;
        assert_eq!(salle_de(1 << 10 | 1 << 13, &mut jouees, 0.0), 13);
        assert_eq!(salle_de(0, &mut jouees, 1.), AUCUN);
        assert_eq!(jouees, 0);
    }

    #[test]
    fn programmer_forces_sans_hasard_et_salle_invalide() {
        let mut p = programme();
        let mut graine = 42u32;
        let mut d = debut(toutes_les_fiches());
        d.forcer_gardien = true;
        d.gardien = 1;
        d.forcer_salle = true;
        d.salle = 99;
        trip_programmer(&mut p, &mut graine, &d);
        assert_eq!(graine, 42);
        assert_eq!(p.quoi, 1);
        assert_eq!(p.dernier[3], 1);
        assert_eq!(p.salle, -1);
        assert_eq!(p.jeton, 1e9);
        d.salle = 12;
        trip_programmer(&mut p, &mut graine, &d);
        assert_eq!(p.salle, 12);
        assert_eq!(p.jeton, 3.0);
    }

    #[test]
    fn briques_au_premier_et_au_quatrieme_trip_sauf_en_enfer() {
        let mut p = programme();
        let mut graine = 7u32;
        let mut d = debut(toutes_les_fiches());
        trip_programmer(&mut p, &mut graine, &d);
        assert_eq!((p.salle, p.jeton), (10, 6.5));
        p.trips = 0;
        d.enfer = true;
        trip_programmer(&mut p, &mut graine, &d);
        assert_eq!(p.salle, -1);
        assert_eq!(p.jeton, 1e9);
        d.enfer = false;
        p.trips = 2;
        trip_programmer(&mut p, &mut graine, &d);
        assert!(SALLES.contains(&p.salle));
        assert_eq!(p.trips, 3);
        trip_programmer(&mut p, &mut graine, &d);
        assert_eq!((p.salle, p.jeton), (10, 6.5));
    }

    #[test]
    fn jeton_secret_et_delais() {
        let mut p = programme();
        let mut graine = 3u32;
        p.jeton = SANS_JETON;
        trip_jeton_secret(&mut p, &mut graine, toutes_les_fiches());
        assert_eq!(p.jeton, 1.5);
        assert!(p.salle >= 10 && p.salle <= 17);
        p.salle = 10;
        p.jeton = 0.5;
        p.essais = 2;
        assert!(!trip_jeton_passe(&mut p, 1.2, 1.0));
        assert_eq!(p.jeton, 0.5);
        assert!(trip_jeton_passe(&mut p, 1.3, 0.5));
        assert_eq!(p.jeton, 13.0);
        assert_eq!(p.essais, 3);
        assert!(!trip_jeton_passe(&mut p, 2.0, 20.0));
    }

    #[test]
    fn salle_ouverte_marque_et_desactive() {
        let mut p = programme();
        p.salle = 11;
        trip_salle_ouverte(&mut p);
        assert_eq!(p.jouees, 1u32 << 1);
        assert_eq!(p.jeton, 1e9);
    }
}
