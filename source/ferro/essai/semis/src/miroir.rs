//! Les vitres de Prisme renvoient toutes les boules. La vitre principale et la
//! jumelle historique ont déjà eu la priorité. Les coordonnées sont en cm.

/// Rend le centre de la première vitre miroir touchée, dans l'ordre de dessin.
#[unsafe(no_mangle)]
pub extern "C" fn trip_miroir(
    nombre: i32,
    bx: f64,
    by: f64,
    portee: f32,
    x: &mut f64,
    y: &mut f64,
) -> bool {
    for i in 1..nombre.min(4) {
        let cx = if i == 2 { *x } else { -*x };
        let cy = if i == 1 { *y } else { -*y };
        if (cx - bx).abs() <= f64::from(portee) && (cy - by).abs() <= f64::from(portee) {
            *x = cx;
            *y = cy;
            return true;
        }
    }
    false
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn seuls_les_miroirs_presents_renvoient() {
        for n in [1, 2, 4] {
            for (indice, (bx, by)) in [(310., 119.), (-310., 119.), (310., -119.), (-310., -119.)]
                .into_iter()
                .enumerate()
            {
                let (mut x, mut y) = (310., 119.);
                let touche = trip_miroir(n, bx, by, 165., &mut x, &mut y);
                assert_eq!(touche, indice > 0 && indice < n as usize);
                assert_eq!((x, y), if touche { (bx, by) } else { (310., 119.) });
            }
        }
    }
    #[test]
    fn bord_inclus_sans_arrondir_la_position() {
        let (mut x, mut y) = (310., 119.);
        assert!(!trip_miroir(
            2,
            (-145_f64).next_up(),
            119.,
            165.,
            &mut x,
            &mut y
        ));
        assert!(trip_miroir(2, -145., 119., 165., &mut x, &mut y));
        assert_eq!((x, y), (-310., 119.));
    }
    #[test]
    fn deux_miroirs_superposes_ne_renvoient_qu_une_fois() {
        let (mut x, mut y) = (310., 15.);
        assert!(trip_miroir(4, -310., 0., 165., &mut x, &mut y));
        assert_eq!((x, y), (-310., 15.));
    }
}
