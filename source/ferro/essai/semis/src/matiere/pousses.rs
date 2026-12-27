//! À la première montée, garder une tranche libre pour la croissance des trois blocs.
use super::{Bloc, trip_pousse};
use crate::progression::{Etat, MONTEE};

/// Dimensions et état de la section courante.
#[repr(C)]
pub struct Section {
    pub plan: f32,
    pub longueur: f32,
    pub profondeur: f32,
    pub vitesse: f32,
    pub ruee: f32,
    pub murs: i32,
    pub obstacles: i32,
    pub abri: bool,
    pub occupe: bool,
    pub multiple: bool,
}

/// Intervalle d'un mur ou d'un obstacle, lu par rappel.
#[repr(C)]
pub struct Intervalle {
    pub z: f32,
    pub epaisseur: f32,
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_emplacement(
    e: &Etat,
    s: &Section,
    ctx: *const std::ffi::c_void,
    lire: extern "C" fn(*const std::ffi::c_void, bool, i32) -> Intervalle,
) -> f32 {
    let possible = e.voyages == 0
        && e.phase == MONTEE
        && !s.abri
        && !s.occupe
        && s.ruee <= 0.
        && !s.multiple
        && s.profondeur < 150.
        && s.vitesse < 1250.;
    if !possible {
        return -1.;
    }

    let mut z = s.plan + 980.;
    let fin = s.plan + 1750.;
    if z + 240. >= s.longueur {
        return -1.;
    }

    // Le premier bit désigne la place courante. Une fois bloquée, elle
    // n'est plus examinée. Les 18 emplacements au plus tiennent sur 32 bits.
    let mut masque = 0_u32;
    for (bloc, compte, avant, apres) in
        [(false, s.murs, 220., 120.), (true, s.obstacles, 170., 70.)]
    {
        for i in 0..compte {
            let objet = lire(ctx, bloc, i);
            let limite = objet.z + objet.epaisseur + apres;
            if fin + avant <= objet.z || z >= limite {
                continue;
            }

            // Reproduire les additions successives, y compris au contact.
            let mut place = z;
            for k in 0..18 {
                if place > fin || place >= limite {
                    break;
                }
                if place + avant > objet.z {
                    masque |= 1 << k;
                }
                place += 45.;
            }
            while masque & 1 != 0 {
                z += 45.;
                if z > fin || z + 240. >= s.longueur {
                    return -1.;
                }
                masque >>= 1;
            }
        }
    }
    z
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_grappe(age: f32, droite: bool, bas: bool, blocs: &mut [Bloc; 3]) {
    for (rang, bloc) in blocs.iter_mut().enumerate() {
        *bloc = trip_pousse(rang as u32, age, droite, bas);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::ffi::c_void;
    fn etat_valide() -> Etat {
        Etat {
            phase: MONTEE,
            voyages: 0,
            ..Default::default()
        }
    }

    fn section_valide() -> Section {
        Section {
            plan: 0.0,
            longueur: 10_000.0,
            profondeur: 0.0,
            vitesse: 0.0,
            ruee: 0.0,
            murs: 0,
            obstacles: 0,
            abri: false,
            occupe: false,
            multiple: false,
        }
    }

    // Deux blocs distincts permettent de couvrir les deux marges et
    // de tester ensemble un mur et un obstacle au même emplacement.
    extern "C" fn lire(_: *const c_void, obstacle: bool, i: i32) -> Intervalle {
        let z = if obstacle {
            [1150., 1149.][i as usize]
        } else {
            [1200., 1201.][i as usize]
        };
        Intervalle { z, epaisseur: 20. }
    }
    fn place(e: &Etat, s: &Section) -> f32 {
        trip_emplacement(e, s, std::ptr::null(), lire)
    }
    #[test]
    fn marges() {
        let e = etat_valide();
        let mut s = section_valide();
        s.murs = 1;
        s.obstacles = 1;
        assert_eq!(place(&e, &s), 980.);
        s.obstacles = 2;
        assert_eq!(place(&e, &s), 1340.);
        s.murs = 2;
        assert_eq!(place(&e, &s), 1385.);
        s.plan = 361.;
        assert_eq!(place(&e, &s), 1341.);
        s.plan = 360.99;
        assert_eq!(place(&e, &s), s.plan + 980. + 45.);
        s.murs = 0;
        s.plan = 260.;
        assert_eq!(place(&e, &s), 1240.);
        s.plan = 259.99;
        assert_eq!(place(&e, &s), s.plan + 980. + 45.);
    }
    #[test]
    fn fin_de_section_et_service() {
        let e = etat_valide();
        let mut s = section_valide();
        s.longueur = 1220.;
        assert_eq!(place(&e, &s), -1.);
        s.longueur = s.longueur.next_up();
        assert_eq!(place(&e, &s), 980.);
        s.profondeur = 150.;
        assert_eq!(place(&e, &s), -1.);
        s.profondeur = 150_f32.next_down();
        s.vitesse = 1250.;
        assert_eq!(place(&e, &s), -1.);
        s.vitesse = 1250_f32.next_down();
        assert_eq!(place(&e, &s), 980.);
        s.multiple = true;
        assert_eq!(place(&e, &s), -1.);
        s.multiple = false;
        s.ruee = 0.1;
        assert_eq!(place(&e, &s), -1.);
        s.ruee = 0.;
        let mut autre = etat_valide();
        autre.voyages = 1;
        assert_eq!(place(&autre, &s), -1.);
    }

    #[test]
    fn croissance() {
        let mut blocs = std::array::from_fn(|_| Bloc {
            x: 0.,
            y: 0.,
            cote: 0.,
        });
        for age in [0., 0.075, 0.26, 0.42] {
            for droite in [true, false] {
                for bas in [true, false] {
                    trip_grappe(age, droite, bas, &mut blocs);
                    for (i, b) in blocs.iter().enumerate() {
                        let c = trip_pousse(i as u32, age, droite, bas);
                        assert_eq!((b.x, b.y, b.cote), (c.x, c.y, c.cote));
                    }
                }
            }
        }
    }
}
