//! Détermine le passage de la boule devant un obstacle de Trip.
//! L’hôte sélectionne les obstacles et borne le trajet en profondeur.
use super::super::{bille_tenue_interne, coupe_brique_interne};
use super::{
    P, Point, Requete, Rotation, Tables, dedans, lerp, trip_balayer, trip_centre_obstacle,
    trip_volume_interne,
};
use crate::passages::trip_touche_obstacle;

const EPS: f64 = 1e-8;

#[repr(C)]
pub struct Trajet {
    pub r: Requete,
    pub tick0: f64,
    pub debut: f64,
    pub fin: f64,
    pub rayon: f64,
    pub mode_centre: i32,
    pub collee: bool,
    pub stricte: bool,
}

#[repr(C)]
#[derive(Default, Copy, Clone)]
pub struct Verdict {
    pub x: f64,
    pub y: f64,
    pub bloque: bool,
    pub pousse: bool,
}

const _: () = {
    use std::mem::{offset_of, size_of};
    assert!(size_of::<Trajet>() == 232 && offset_of!(Trajet, tick0) == 192);
    assert!(offset_of!(Trajet, mode_centre) == 224 && offset_of!(Trajet, collee) == 228);
    assert!(size_of::<Verdict>() == 24 && offset_of!(Verdict, bloque) == 16);
    assert!(offset_of!(Verdict, pousse) == 17);
};

// Les sondes interpolent dans le pas de simulation avant la conversion en
// secondes. Le balayage quant à lui interpole deux temps déjà convertis.
fn instant(t: &Trajet, f: f64) -> f32 {
    ((t.tick0 + lerp(t.debut, t.fin, f)) * (1.0 / 120.0)) as f32
}

fn centre_au(t: &Trajet, f: f64) -> Point {
    let mut obstacle = t.r.o;
    obstacle.mode = t.mode_centre;
    trip_centre_obstacle(
        &obstacle,
        t.r.monde_x as f32,
        t.r.monde_y as f32,
        instant(t, f),
    )
}

fn taille(t: &Trajet) -> P {
    P {
        x: f64::from(t.r.o.largeur),
        y: f64::from(t.r.o.hauteur),
        z: t.r.profondeur,
    }
}

fn point_absolu(t: &Trajet, f: f64) -> P {
    P {
        x: t.r.a.x + (t.r.b.x - t.r.a.x) * f,
        y: t.r.a.y + (t.r.b.y - t.r.a.y) * f,
        z: lerp(t.r.a.z, t.r.b.z, f),
    }
}

fn local_au(t: &Trajet, rotation: &Rotation, f: f64) -> P {
    let centre = centre_au(t, f);
    rotation.local(
        point_absolu(t, f),
        P {
            x: centre.x,
            y: centre.y,
            z: t.r.centre_z,
        },
        taille(t),
    )
}

fn bloque(t: &Trajet, tables: &Tables<'_>) -> bool {
    let resultat = trip_balayer(&t.r, tables);
    resultat.contact || (t.stricte && resultat.incertain)
}

fn verdict(bloque: bool) -> Verdict {
    Verdict {
        bloque,
        ..Verdict::default()
    }
}

fn fractions(lo: f64, hi: f64) -> [f64; 5] {
    [
        lo,
        lerp(lo, hi, 0.25),
        (lo + hi) * 0.5,
        lerp(lo, hi, 0.75),
        hi,
    ]
}

fn champ_2d(t: &Trajet) -> Verdict {
    let rond = t.r.forme == -2;
    for f in fractions(t.r.debut, t.r.fin) {
        let p = point_absolu(t, f);
        let centre = centre_au(t, f);
        if trip_touche_obstacle(
            rond,
            t.r.o.largeur,
            t.r.o.hauteur,
            t.r.angles.z as f32,
            (p.x - centre.x) as f32,
            (p.y - centre.y) as f32,
            0.0,
        ) {
            return verdict(true);
        }
    }
    Verdict::default()
}

fn tenir(t: &Trajet, rotation: &Rotation, tables: &Tables<'_>, mobile: bool) -> Verdict {
    let (lo, hi) = (t.r.debut, t.r.fin);
    let nombre = if mobile { 8 } else { 1 };
    let mut courant = local_au(t, rotation, lo);
    for i in 1..=nombre {
        let suivant = local_au(t, rotation, lerp(lo, hi, f64::from(i) / f64::from(nombre)));
        if bille_tenue_interne(courant, suivant, taille(t), t.rayon, tables.brique) {
            if mobile {
                let debut = centre_au(t, 0.0);
                let fin = centre_au(t, 1.0);
                return Verdict {
                    x: fin.x - debut.x,
                    y: fin.y - debut.y,
                    bloque: true,
                    pousse: true,
                };
            }
            return verdict(true);
        }
        courant = suivant;
    }
    Verdict::default()
}

fn champ_3d(t: &Trajet, tables: &Tables<'_>) -> Verdict {
    if t.r.o.largeur <= 0.0 || t.r.o.hauteur <= 0.0 || t.r.profondeur <= 0.0 {
        return Verdict::default();
    }
    let forme = t.r.forme;
    let mode = t.r.o.mode;
    match forme {
        // Les butoirs n’acceptent pas le mouvement entre deux points.
        6 if matches!(mode, 0 | 2 | 3) => return verdict(bloque(t, tables)),
        4 | 5 if matches!(mode, 0..=3) => (),
        // Les convexes gardent leurs sondes même si le mode du pack
        // n’est pas reconnu par la recherche continue.
        1..=3 => (),
        _ => return verdict(t.stricte),
    }
    let rotation = Rotation::nouvelle(t.r.angles);
    let brique = forme == 5;
    let fixe = mode == 0;
    if t.collee && !t.stricte && brique {
        let v = tenir(t, &rotation, tables, !fixe);
        if v.bloque {
            return v;
        }
    }
    let (lo, hi) = (t.r.debut, t.r.fin);
    let local = |f| local_au(t, &rotation, f);
    if fixe {
        let (a, b) = (local(lo), local(hi));
        return verdict(if brique {
            coupe_brique_interne(a, b, tables.brique)
        } else {
            trip_volume_interne(forme, a, b)
        });
    }
    let contient = |f| {
        let p = local(f);
        if brique {
            dedans(p, tables.brique)
        } else {
            trip_volume_interne(forme, p, p)
        }
    };
    if t.collee {
        // Une fin de trajet bloquée reste certaine, même si le balayage
        // épuise son budget de recherche près du départ.
        if contient(hi) {
            return verdict(true);
        }
        for h in [0.5, 0.25, 0.75, 0.125, 0.375, 0.625, 0.875] {
            if contient(lerp(lo, hi, h)) {
                return verdict(true);
            }
        }
    }
    if t.collee || forme >= 4 {
        verdict(bloque(t, tables))
    } else {
        verdict(fractions(lo, hi).into_iter().any(contient))
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_champ_obstacle(t: &Trajet, tables: &Tables<'_>) -> Verdict {
    if t.r.fin - t.r.debut < EPS {
        return Verdict::default();
    }
    // L’hôte distingue déjà le disque (-2), le rectangle (-3) et les
    // solides (1 à 6) lors de la coupe en profondeur.
    match t.r.forme {
        -3 | -2 => champ_2d(t),
        _ => champ_3d(t, tables),
    }
}

#[cfg(test)]
mod tests {
    use super::super::tests::TablesTest;
    use super::{Requete, Trajet, trip_champ_obstacle};
    use crate::passages::Obstacle;
    use crate::volumes::P;

    fn base(forme: i32, mode: i32) -> Trajet {
        Trajet {
            r: Requete {
                a: P::default(),
                b: P::default(),
                angles: P::default(),
                monde_x: 360.0,
                monde_y: 640.0,
                centre_z: 0.0,
                profondeur: 10.0,
                t0: 0.0,
                t1: 1.0,
                debut: 0.0,
                fin: 1.0,
                o: Obstacle {
                    mode,
                    largeur: 10.0,
                    hauteur: 10.0,
                    trajet: 1.0,
                    ..Obstacle::default()
                },
                forme,
            },
            tick0: 0.0,
            debut: 0.0,
            fin: 1.0,
            rayon: 0.0,
            mode_centre: 0,
            collee: false,
            stricte: false,
        }
    }

    #[test]
    fn terminus_collee_seul_point_final() {
        let test = TablesTest::nouvelles();
        let mut t = base(1, 2);
        t.collee = true;
        t.mode_centre = 2;
        t.r.a = P {
            x: 100.0,
            y: 0.0,
            z: 0.0,
        };
        let verdict = trip_champ_obstacle(&t, &test.tables());
        assert!(verdict.bloque && !verdict.pousse);
    }

    #[test]
    fn terminus_collee_sans_point_interieur_libre() {
        let test = TablesTest::nouvelles();
        let mut t = base(1, 2);
        t.collee = true;
        t.mode_centre = 2;
        t.r.a = P {
            x: 100.0,
            y: 0.0,
            z: 0.0,
        };
        t.r.b = P {
            x: 20.0,
            y: 0.0,
            z: 0.0,
        };
        assert!(!trip_champ_obstacle(&t, &test.tables()).bloque);
    }

    #[test]
    fn poussee_brique_mobile_nulle_reste_signalee() {
        let test = TablesTest::nouvelles();
        let mut t = base(5, 2);
        t.collee = true;
        t.mode_centre = 2;
        t.rayon = 10.0;
        let verdict = trip_champ_obstacle(&t, &test.tables());
        assert!(verdict.bloque && verdict.pousse);
        assert_eq!(verdict.x, 0.0);
        assert_eq!(verdict.y, 0.0);
    }

    #[test]
    fn poussee_brique_fixe_non_signalee() {
        let test = TablesTest::nouvelles();
        let mut t = base(5, 0);
        t.collee = true;
        t.rayon = 10.0;
        let verdict = trip_champ_obstacle(&t, &test.tables());
        assert!(verdict.bloque && !verdict.pousse);
    }

    #[test]
    fn poussee_brique_mobile_deplacement() {
        let test = TablesTest::nouvelles();
        let mut t = base(5, 2);
        t.collee = true;
        t.mode_centre = 2;
        t.rayon = 10.0;
        t.fin = 120.0;
        t.r.o.amplitude = 5.0;
        t.r.o.vitesse = std::f64::consts::FRAC_PI_2 as f32;
        let verdict = trip_champ_obstacle(&t, &test.tables());
        assert!(verdict.bloque && verdict.pousse);
        assert!((verdict.x - 5.0).abs() < 1e-5);
        assert_eq!(verdict.y, 0.0);
    }

    #[test]
    fn mode_invalide_brique_et_sphere_stricte() {
        let test = TablesTest::nouvelles();
        for forme in [5, 4] {
            let mut t = base(forme, -1);
            t.r.angles.x = 1.0;
            t.stricte = true;
            assert!(trip_champ_obstacle(&t, &test.tables()).bloque);
            t.stricte = false;
            assert!(!trip_champ_obstacle(&t, &test.tables()).bloque);
        }
    }

    #[test]
    fn butoir_move_ab_invalide() {
        let test = TablesTest::nouvelles();
        let mut t = base(6, 1);
        t.r.angles.x = 1.0;
        t.stricte = true;
        assert!(trip_champ_obstacle(&t, &test.tables()).bloque);
        t.stricte = false;
        assert!(!trip_champ_obstacle(&t, &test.tables()).bloque);
    }

    #[test]
    fn butoir_move_x_valide_libre_avec_tables_factices() {
        let test = TablesTest::nouvelles();
        let mut t = base(6, 2);
        t.r.angles.x = 1.0;
        assert!(!trip_champ_obstacle(&t, &test.tables()).bloque);
    }

    #[test]
    fn balayage_strict_distinct_de_non_strict() {
        let test = TablesTest::nouvelles();
        let mut t = base(5, 2);
        t.r.angles.x = 1.0;
        t.r.o.largeur = 1.0;
        t.r.o.hauteur = 1.0;
        t.r.profondeur = 1.0;
        t.r.a = P {
            x: -1.0,
            y: 0.5,
            z: 0.0,
        };
        t.r.b = P {
            x: 1.0,
            y: 0.5,
            z: 0.0,
        };
        assert!(!trip_champ_obstacle(&t, &test.tables()).bloque);
        t.stricte = true;
        assert!(trip_champ_obstacle(&t, &test.tables()).bloque);
    }

    #[test]
    fn mouvement_2d_utilise_mode_centre() {
        let test = TablesTest::nouvelles();
        let mut t = base(-3, -1);
        t.r.o.amplitude = 10.0;
        t.r.o.vitesse = (std::f64::consts::PI * 120.0) as f32;
        t.r.a = P {
            x: 10.0,
            y: 0.0,
            z: 0.0,
        };
        t.r.b = t.r.a;
        t.mode_centre = 2;
        assert!(trip_champ_obstacle(&t, &test.tables()).bloque);
        t.mode_centre = 0;
        assert!(!trip_champ_obstacle(&t, &test.tables()).bloque);
    }

    #[test]
    fn deux_dimensions_statique_et_rond() {
        let test = TablesTest::nouvelles();
        let mut t = base(-3, 0);
        t.r.a = P {
            x: -10.0,
            y: 0.0,
            z: 0.0,
        };
        t.r.b = P {
            x: 10.0,
            y: 0.0,
            z: 0.0,
        };
        assert!(trip_champ_obstacle(&t, &test.tables()).bloque);
        t.r.a = P {
            x: 4.0,
            y: 4.0,
            z: 0.0,
        };
        t.r.b = t.r.a;
        assert!(trip_champ_obstacle(&t, &test.tables()).bloque);
        t.r.forme = -2;
        assert!(!trip_champ_obstacle(&t, &test.tables()).bloque);
    }

    #[test]
    fn convexe_fixe_coupe() {
        let test = TablesTest::nouvelles();
        let mut t = base(1, 0);
        t.collee = true;
        t.r.a = P {
            x: -10.0,
            y: 0.0,
            z: 0.0,
        };
        t.r.b = P {
            x: 10.0,
            y: 0.0,
            z: 0.0,
        };
        assert!(trip_champ_obstacle(&t, &test.tables()).bloque);
        t.r.a = P {
            x: 20.0,
            y: 0.0,
            z: 0.0,
        };
        t.r.b = P {
            x: 30.0,
            y: 0.0,
            z: 0.0,
        };
        assert!(!trip_champ_obstacle(&t, &test.tables()).bloque);
    }

    #[test]
    fn convexe_incline_mode_inconnu_echantillonne() {
        let test = TablesTest::nouvelles();
        let mut t = base(1, -1);
        t.r.angles.x = 1.0;
        assert!(trip_champ_obstacle(&t, &test.tables()).bloque);
        t.r.a = P {
            x: 20.0,
            y: 0.0,
            z: 0.0,
        };
        t.r.b = t.r.a;
        assert!(!trip_champ_obstacle(&t, &test.tables()).bloque);
    }
}
