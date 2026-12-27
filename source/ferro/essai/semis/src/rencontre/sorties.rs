//! Sorties simultanées par le fond de l’arène. L’hôte garde les données de rotation.
use super::Boule;

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Suite {
    pub garder: [u8; 5],
    pub nombre: u8,
    pub relais: i8,
    pub service: bool,
}

// `avant[0]` est la principale et `avant[i + 1]` l'historique de
// `ExtraBalls[i]`.
// `garder` et `relais` gardent les indices de `ExtraBalls`.
#[unsafe(no_mangle)]
pub extern "C" fn trip_arene_sorties(avant: &mut [Boule; 6], nombre: i32, sorties: u32) -> Suite {
    let nombre = nombre.clamp(0, 5) as usize;

    let mut suite = Suite {
        garder: [0; 5],
        nombre: 0,
        relais: -1,
        service: false,
    };
    let mut reste = 0;
    for i in 0..nombre {
        if sorties & (1 << (i + 1)) == 0 {
            suite.garder[reste] = i as u8;
            reste += 1;
            if reste != i + 1 {
                avant[reste] = avant[i + 1];
            }
        }
    }

    // Les retraits historiques se faisaient de droite à gauche. Les cases
    // libérées avant la dernière survivante conservent sa dernière position.
    // Les sorties en fin de tableau ne modifient aucune case.
    if reste > 0 {
        let derniere = suite.garder[reste - 1] as usize + 1;
        let position = avant[reste];
        avant[reste + 1..derniere + 1].fill(position);
    }
    if sorties & 1 != 0 {
        if reste == 0 {
            suite.service = true;
        } else {
            avant[0] = avant[reste];
            reste -= 1;
            suite.relais = suite.garder[reste] as i8;
            suite.garder[reste] = 0;
        }
    }
    suite.nombre = reste as u8;
    suite
}
#[cfg(test)]
mod tests {
    use super::*;

    fn historique(i: usize) -> Boule {
        Boule {
            x: i as f32,
            y: 100.0 + i as f32,
            z: 200.0 + i as f32,
            vx: 300.0 + i as f32,
            vy: 400.0 + i as f32,
            vz: 500.0 + i as f32,
            la: i.is_multiple_of(2),
            feu: i.is_multiple_of(3),
        }
    }

    fn tableau() -> [Boule; 6] {
        std::array::from_fn(historique)
    }

    #[test]
    fn structure() {
        assert_eq!(std::mem::size_of::<Suite>(), 8);
        assert_eq!(std::mem::offset_of!(Suite, garder), 0);
        assert_eq!(std::mem::offset_of!(Suite, nombre), 5);
        assert_eq!(std::mem::offset_of!(Suite, relais), 6);
        assert_eq!(std::mem::offset_of!(Suite, service), 7);
    }

    #[test]
    fn derniere_survivante_avant_relais() {
        let mut avant = tableau();
        let suite = trip_arene_sorties(&mut avant, 5, 0b10_1011);
        assert_eq!(suite.garder, [1, 0, 0, 0, 0]);
        assert_eq!(suite.nombre, 1);
        assert_eq!(suite.relais, 3);
        assert!(!suite.service);
        assert_eq!(avant, [4, 2, 4, 4, 4, 5].map(historique));
    }

    #[test]
    fn pertes_totales_sans_decalage() {
        let mut avant = tableau();
        let suite = trip_arene_sorties(&mut avant, 2, 7);
        assert!(suite.service);
        assert_eq!(suite.relais, -1);
        assert_eq!(suite.nombre, 0);
        assert_eq!(avant, tableau());
    }

    #[test]
    fn tous_les_masques_et_retraits_en_ordre_inverse() {
        for nombre in [-1, 0, 1, 2, 3, 4, 5, 6, i32::MAX] {
            for masque in 0..128 {
                let mut attendu = tableau();
                let mut indices: Vec<_> = (0..nombre.clamp(0, 5) as u8).collect();
                for i in (0..indices.len()).rev() {
                    if masque & (2 << i) != 0 {
                        indices.remove(i);
                        for j in i..indices.len() {
                            attendu[j + 1] = attendu[j + 2];
                        }
                    }
                }
                let mut relais = None;
                if masque & 1 != 0 && !indices.is_empty() {
                    attendu[0] = attendu[indices.len()];
                    relais = indices.pop();
                }
                let mut avant = tableau();
                let suite = trip_arene_sorties(&mut avant, nombre, masque);
                assert_eq!(suite.relais, relais.map_or(-1, |i| i as i8));
                assert_eq!(suite.service, masque & 1 != 0 && relais.is_none());
                assert_eq!(suite.nombre as usize, indices.len());
                assert_eq!(&suite.garder[..indices.len()], indices.as_slice());
                assert!(suite.garder[indices.len()..].iter().all(|i| *i == 0));
                assert_eq!(avant, attendu, "nombre={nombre} masque={masque:#08b}");
            }
        }
    }
}
