//! Les secteurs d'Infini apportent les formations initiales. Trip choisit
//! leurs passages et ajoute les flancs, la chicane, les briques et les noyaux.
//! Repère Ferro en cm, y vers le bas. Aucun tirage supplémentaire.
mod ouvertures;
mod patience;

use std::ffi::{CStr, c_char, c_void};

#[repr(C)]
struct Mur {
    z: f32,
    epaisseur: f32,
    ouvertures: u32,
    ascenseur: bool,
}

#[repr(C)]
#[derive(Default)]
struct Trou {
    x: f32,
    y: f32,
    largeur: f32,
    hauteur: f32,
    amplitude: f32,
    periode: f32,
    triangle: bool,
    losange: bool,
    coulisse: bool,
    guillotine: bool,
    vertical: bool,
    // Une sortie nulle conserve le nom d'origine, même inconnu.
    forme: *const c_char,
    mode: *const c_char,
}

#[repr(C)]
#[derive(Default)]
struct Cargo {
    z: f32,
    profondeur: f32,
    debut: bool,
    second_rang: bool,
    retire: bool,
    fixe: bool,
}

/// Les noms sont statiques. Seuls les nouveaux objets passent par ce format.
#[repr(C)]
#[derive(Default)]
pub struct Ajout {
    id: *const c_char,
    forme: *const c_char,
    mode: *const c_char,
    z: f32,
    centre: [f32; 2],
    taille: [f32; 3],
    amplitude: f32,
    periode: f32,
    vitesse: f32,
    phase: f32,
    mur: bool,
}

fn solide(
    id: &'static CStr,
    z: f32,
    forme: &'static CStr,
    centre: [f32; 2],
    taille: [f32; 3],
) -> Ajout {
    Ajout {
        id: id.as_ptr(),
        forme: forme.as_ptr(),
        z,
        centre,
        taille,
        ..Ajout::default()
    }
}

fn mur(
    id: &'static CStr,
    z: f32,
    forme: &'static CStr,
    centre: [f32; 2],
    taille: [f32; 3],
) -> Ajout {
    Ajout {
        mur: true,
        ..solide(id, z, forme, centre, taille)
    }
}

fn flancs(z: f32, cote: f32, sorte: usize) -> [Ajout; 2] {
    let [haut, bas] = [
        [c"box", c"sphere"],
        [c"pyramid", c"cylinder"],
        [c"sphere", c"cone"],
        [c"cylinder", c"box"],
    ][sorte & 3];
    [
        solide(
            c"trip-flanc-haut",
            z,
            haut,
            [cote * 252., -112.],
            [122., 126., 92.],
        ),
        solide(
            c"trip-flanc-bas",
            z + 70.,
            bas,
            [cote * 250., 108.],
            [124., 124., 96.],
        ),
    ]
}

// La boule part vers la droite. L'ouverture à gauche fait voir le premier
// renvoi sur un vrai mur. L'ordre des obstacles compte pour les collisions.
#[rustfmt::skip]
fn premiere(devant: f32) -> [Ajout; 16] {
    let [haut, bas] = flancs(900. - devant, 1., 0);
    [
        mur(c"trip-mur-1", 900., c"rect", [-176., 14.], [400., 400., 110.]),
        haut, bas,
        solide(c"trip-solide-1a", 1620., c"sphere", [-245., 40.], [124., 124., 100.]),
        solide(c"trip-solide-1b", 1690., c"box", [215., -60.], [116., 130., 92.]),
        mur(c"trip-mur-2", 2300., c"round", [115., -32.], [445., 392., 110.]),
        solide(c"trip-verrou-haut", 2820., c"box", [80., -118.], [212., 200., 104.]),
        solide(c"trip-verrou-bas", 2920., c"box", [-78., 124.], [208., 192., 106.]),
        solide(c"trip-solide-2a", 3230., c"cylinder", [-235., -85.], [122., 122., 90.]),
        solide(c"trip-solide-2b", 3250., c"pyramid", [235., -80.], [122., 128., 96.]),
        solide(c"trip-solide-2c", 3390., c"box", [-240., 95.], [112., 118., 88.]),
        solide(c"trip-solide-2d", 3370., c"sphere", [240., 95.], [120., 120., 98.]),
        mur(c"trip-mur-3", 4020., c"losange", [-132., 0.], [524., 455., 110.]),
        solide(c"trip-solide-3a", 4960., c"cone", [-225., -40.], [124., 132., 100.]),
        solide(c"trip-solide-3b", 5010., c"cylinder", [225., 50.], [124., 124., 92.]),
        mur(c"trip-mur-4", 5470., c"rect", [140., 27.], [375., 370., 110.]),
    ]
}

// Le parcours à rebours fait qu'un cargo déjà retiré ne masque pas un
// autre rang. Les survivants ne se décalent qu'après ce premier passage.
fn espacer(cargos: &mut [Cargo], rang: usize) {
    for i in (0..cargos.len()).rev() {
        let z = cargos[i].z;
        if cargos[i].second_rang {
            cargos[i].retire = cargos
                .iter()
                .any(|o| !o.retire && o.z < z - 400. && o.z > z - 1300.);
        }
    }
    for o in cargos {
        if o.second_rang {
            o.z += 170.;
        }
        o.fixe = rang < 2;
    }
}

fn obstacles<'a>(
    cargos: &'a [Cargo],
    ajouts: &'a [Ajout],
) -> impl Iterator<Item = (f32, f32)> + 'a {
    cargos
        .iter()
        .filter(|o| !o.retire)
        .map(|o| (o.z, o.profondeur))
        .chain(ajouts.iter().filter(|a| !a.mur).map(|o| (o.z, o.taille[2])))
}

fn cadence(h: &mut Trou, i: usize, rang: usize, sens: f32) {
    let cote = if i.is_multiple_of(2) { sens } else { -sens };
    if i == 0 {
        h.forme = if rang.is_multiple_of(3) {
            c"round"
        } else {
            c"rect"
        }
        .as_ptr();
        h.x = 165. * cote;
        h.y = if rang % 4 < 2 { -28. } else { 28. };
        h.largeur = if rang < 3 { 404. } else { 338. };
        h.hauteur = 365.;
        h.vertical = true;
        h.amplitude = if rang < 3 { 0. } else { 32. };
        h.mode = if rang < 3 { c"fixed" } else { c"slider" }.as_ptr();
        h.periode = 3.8;
    } else if !h.triangle {
        let haut = (rang + i).is_multiple_of(3);
        h.x = cote * if haut { 65. } else { 126. };
        h.y = if i.is_multiple_of(2) { -1. } else { 1. } * if haut { 77. } else { 28. };
        h.largeur = if h.losange {
            535.
        } else if haut {
            455.
        } else {
            394.
        };
        h.hauteur = if haut { 307. } else { 376. };
        if h.coulisse {
            h.amplitude = h.amplitude.min(36.);
        }
    }
}

fn passages(
    murs: &[Mur],
    mut trous: &mut [Trou],
    cargos: &[Cargo],
    ajouts: &mut Vec<Ajout>,
    rang: usize,
    sens: f32,
    devant: f32,
) {
    for (i, m) in murs.iter().enumerate() {
        let (ici, suite) = trous.split_at_mut(m.ouvertures as usize);
        trous = suite;
        for t in ici.iter_mut() {
            if rang < 2 {
                t.mode = c"hole".as_ptr();
                t.coulisse = false;
                t.guillotine = false;
                t.amplitude = 0.;
                t.largeur = t.largeur.max(600.);
                t.hauteur = t.hauteur.max(410.);
            }
            if t.coulisse || t.guillotine || t.triangle {
                continue;
            }
            t.largeur = t.largeur.clamp(600., 640.);
            t.hauteur = t.hauteur.max(420.);
            let cote = if i.is_multiple_of(2) { 1. } else { -1. };
            t.x = cote * (42. + 0.6 * t.x.abs());
            if i > 0
                && m.z - devant > murs[i - 1].z + 300.
                && obstacles(cargos, ajouts).all(|(z, _)| (z - m.z + devant).abs() > 450.)
            {
                ajouts.extend(flancs(m.z - devant, -cote, i + rang));
            }
        }
        // La cadence porte sur la première ouverture uniquement.
        let Some(h) = ici.first_mut() else { continue };
        if rang < 2 || !(h.guillotine || m.ascenseur) {
            cadence(h, i, rang, sens);
        }
    }
}

fn sortie(
    murs: &[Mur],
    cargos: &[Cargo],
    ajouts: &mut Vec<Ajout>,
    rang: usize,
    sens: f32,
    fin: f32,
) {
    let dos = obstacles(cargos, ajouts)
        .map(|(z, d)| z + d)
        .chain(murs.iter().map(|m| m.z + m.epaisseur))
        .fold(0_f32, f32::max);
    if rang >= 2 && fin - 535. > dos + 260. {
        let mut sas = mur(
            c"trip-sas",
            fin - 535.,
            c"rect",
            [-sens * 169., -27.],
            [321., 355., 84.],
        );
        if rang.is_multiple_of(3) {
            sas.mode = c"slider".as_ptr();
            sas.amplitude = 44.;
            sas.periode = 3.2;
        }
        ajouts.push(sas);
    }
    let forme = if rang.is_multiple_of(3) {
        c"round"
    } else {
        c"rect"
    };
    let largeur = if rang < 2 { 384. } else { 317. };
    ajouts.push(mur(
        c"trip-sortie",
        fin,
        forme,
        [sens * 172., 32.],
        [largeur, 360., 88.],
    ));
    if rang >= 2 {
        for i in 0..3 {
            for j in 0..3 {
                if j != (rang + i) % 3 {
                    ajouts.push(solide(
                        c"trip-brique",
                        480. + 30. * i as f32,
                        c"box",
                        [(j as f32 - 1.) * 181., (i as f32 - 1.) * 134.],
                        [162., 115., 76.],
                    ));
                }
            }
        }
    }
}

fn noyaux(murs: &[Mur], cargos: &[Cargo], ajouts: &mut Vec<Ajout>, rang: usize, longueur: f32) {
    // Une rangée encombrée consomme son motif, même si la cible est omise.
    for (rangee, o) in cargos.iter().filter(|c| c.debut && !c.retire).enumerate() {
        let motif = (rang + rangee) % 4;
        let z = o.z + 435.;
        if z + 215. > longueur
            || murs
                .iter()
                .any(|m| z > m.z - 280. && z < m.z + m.epaisseur + 215.)
            || ajouts
                .iter()
                .any(|m| m.mur && z > m.z - 280. && z < m.z + m.taille[2] + 215.)
            || obstacles(cargos, ajouts).any(|(b, d)| z > b - 190. && z < b + d + 95.)
        {
            continue;
        }
        let forme = [c"box", c"cylinder", c"sphere", c"pyramid"][motif];
        let x = if motif & 1 != 0 { 58. } else { -58. };
        let y = if motif < 2 { 48. } else { -48. };
        let mut bloc = solide(c"trip-noyau", z, forme, [x, y], [172., 169., 100.]);
        if rang > 2 {
            bloc.mode = c"move_y".as_ptr();
            bloc.amplitude = 71.;
            bloc.vitesse = 1.35 + 0.16 * motif as f32;
            bloc.phase = 0.75 * rang as f32;
        }
        ajouts.push(bloc);
    }
}

fn adoucir(
    murs: &[Mur],
    trous: &mut [Trou],
    cargos: &mut [Cargo],
    rang: usize,
    longueur: f32,
    devant: f32,
) -> Vec<Ajout> {
    let sens = if rang % 2 == 1 { 1. } else { -1. };
    let mut ajouts = Vec::with_capacity(2 * murs.len() + 8 + cargos.len() / 2);
    espacer(cargos, rang);
    passages(murs, trous, cargos, &mut ajouts, rang, sens, devant);
    sortie(murs, cargos, &mut ajouts, rang, sens, longueur - 415.);
    noyaux(murs, cargos, &mut ajouts, rang, longueur);
    ajouts
}

#[repr(C)]
pub struct Section {
    murs: *const Mur,
    nb_murs: usize,
    trous: *mut Trou,
    nb_trous: usize,
    cargos: *mut Cargo,
    nb_cargos: usize,
}

type Ajouter = extern "C" fn(*mut c_void, &Ajout);

/// # Safety
/// Les trois tableaux de MursTrip.hpp sont disjoints et valides pendant
/// l'appel, avec les ouvertures aplaties dans l'ordre des murs. Les pointeurs
/// des tableaux vides peuvent être nuls. Le rappel copie chaque ajout dans
/// la section du moteur, sans conserver de référence aux tableaux.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn trip_murs(
    s: Section,
    rang: u32,
    longueur: f32,
    devant: f32,
    destination: *mut c_void,
    ajouter: Ajouter,
) -> f32 {
    if rang == 0 {
        for a in &premiere(devant) {
            ajouter(destination, a);
        }
        return 6140.;
    }
    let murs = if s.nb_murs == 0 {
        &[]
    } else {
        unsafe { std::slice::from_raw_parts(s.murs, s.nb_murs) }
    };
    let trous = if s.nb_trous == 0 {
        &mut []
    } else {
        unsafe { std::slice::from_raw_parts_mut(s.trous, s.nb_trous) }
    };
    let cargos = if s.nb_cargos == 0 {
        &mut []
    } else {
        unsafe { std::slice::from_raw_parts_mut(s.cargos, s.nb_cargos) }
    };
    for a in &adoucir(murs, trous, cargos, rang as usize, longueur, devant) {
        ajouter(destination, a);
    }
    longueur
}

// Mur de retour après un voyage. Les deux flancs sont les mêmes qu'en jeu.
#[unsafe(no_mangle)]
pub extern "C" fn trip_flancs(
    z: f32,
    cote: f32,
    sorte: u32,
    destination: *mut c_void,
    ajouter: Ajouter,
) {
    for a in &flancs(z, cote, sorte as usize) {
        ajouter(destination, a);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    #[cfg(target_pointer_width = "64")]
    fn disposition_commune_avec_ferro() {
        use std::mem::{offset_of, size_of};
        assert_eq!(size_of::<Mur>(), 16);
        assert_eq!(size_of::<Trou>(), 48);
        assert_eq!(size_of::<Cargo>(), 12);
        assert_eq!(size_of::<Ajout>(), 72);
        assert_eq!(size_of::<Section>(), 48);
        assert_eq!(offset_of!(Trou, forme), 32);
        assert_eq!(offset_of!(Ajout, mur), 64);
    }

    #[test]
    fn ouverture_a_gauche_et_premier_verrou() {
        let p = premiere(215.);
        let murs: Vec<_> = p.iter().filter(|o| o.mur).map(|o| o.z).collect();
        assert_eq!(murs, [900., 2300., 4020., 5470.]);
        assert_eq!(p[0].centre, [-176., 14.]);
        assert_eq!((p[1].z, p[2].z), (685., 755.));
        assert_eq!(p[6].centre, [80., -118.]);
        assert_eq!(p[7].centre, [-78., 124.]);
        assert!(p.iter().all(|o| o.mode.is_null()));
    }

    #[test]
    fn second_rang_et_marges_strictes() {
        for (z, retire) in [(400., false), (401., true), (1299., true), (1300., false)] {
            let mut formation = [
                Cargo::default(),
                Cargo {
                    z,
                    second_rang: true,
                    ..Cargo::default()
                },
            ];
            espacer(&mut formation, 1);
            assert_eq!(formation[1].retire, retire);
            assert!(formation.iter().all(|o| o.fixe));
            if !retire {
                assert_eq!(formation[1].z, z + 170.);
            }
        }
    }

    #[test]
    fn chicane_et_passage_dans_chaque_rangee() {
        let cargos = [Cargo {
            z: 1000.,
            profondeur: 100.,
            ..Cargo::default()
        }];
        for rang in 1..=6 {
            for marge in [260., 261.] {
                let mut ajouts = Vec::new();
                sortie(&[], &cargos, &mut ajouts, rang, 1., 1100. + marge + 535.);
                let sas = rang >= 2 && marge > 260.;
                let n = 1 + usize::from(sas);
                assert_eq!(ajouts.len(), if rang == 1 { n } else { n + 6 });
                if sas {
                    assert_eq!(ajouts[0].amplitude, if rang % 3 == 0 { 44. } else { 0. });
                }
                for (i, ligne) in ajouts[n..].chunks_exact(2).enumerate() {
                    let libre = (((rang + i) % 3) as f32 - 1.) * 181.;
                    assert!(ligne[0].centre[0] < ligne[1].centre[0]);
                    assert!(ligne.iter().all(|o| !o.mur && o.centre[0] != libre));
                }
            }
        }
    }

    #[test]
    fn ascenseur_et_guillotine_preserves_apres_initiation() {
        for rang in [1, 2, 3] {
            for ascenseur in [true, false] {
                let murs = [Mur {
                    z: 1000.,
                    epaisseur: 100.,
                    ouvertures: 1,
                    ascenseur,
                }];
                let mut trous = [Trou {
                    x: 4.,
                    amplitude: 54.,
                    coulisse: ascenseur,
                    guillotine: !ascenseur,
                    ..Trou::default()
                }];
                adoucir(&murs, &mut trous, &mut [], rang, 6000., 215.);
                let h = &trous[0];
                if rang == 1 {
                    assert_eq!((h.x, h.amplitude), (165., 0.));
                } else {
                    assert_eq!((h.x, h.amplitude), (4., 54.));
                    assert!(h.mode.is_null());
                }
            }
        }
        let mut h = Trou {
            amplitude: 49.,
            coulisse: true,
            ..Trou::default()
        };
        cadence(&mut h, 1, 2, -1.);
        assert_eq!(h.amplitude, 36.);
    }

    #[test]
    fn noyau_omis_conserve_la_cadence_des_suivants() {
        let cargos = [1000., 2000.].map(|z| Cargo {
            z,
            profondeur: 75.,
            debut: true,
            ..Cargo::default()
        });
        let murs = [Mur {
            z: 1400.,
            epaisseur: 100.,
            ouvertures: 0,
            ascenseur: false,
        }];
        for rang in [2, 3] {
            let mut ajouts = Vec::new();
            noyaux(&murs, &cargos, &mut ajouts, rang, 6000.);
            assert_eq!(ajouts.len(), 1);
            let bloc = &ajouts[0];
            assert_eq!(bloc.z, 2435.);
            if rang == 2 {
                assert_eq!(bloc.centre, [58., -48.]);
                assert!(bloc.mode.is_null());
            } else {
                assert_eq!(bloc.centre, [-58., 48.]);
                assert_eq!(
                    (bloc.amplitude, bloc.vitesse, bloc.phase),
                    (71., 1.35, 2.25)
                );
            }
        }
    }
}
