//! Anneaux du couloir à 120 Hz.
use super::{
    AUCUN, ENVOL, Etat, FIN_DE_NUIT, MONTEE, RETOUR_AU_COULOIR, trip_dureeVoulue, trip_elancer,
    trip_renvoisVoulus,
};

const DUREE_RUEE: f32 = 1.12;
const RAYON_ANNEAU: f32 = 162.0;
const PRISE_ANNEAU: f32 = 128.0;
const LOIN_ANNEAU: f32 = 2600.0;
const SUITE_ANNEAU: f32 = 2650.0;
const ELAN_ANNEAU: f32 = 0.10;
const GUIRLANDE_MAX: i32 = 4;
const PAUSE_ANNEAU: f32 = 8.4;
const PAUSE_ANNEAU_PLUS: f32 = 3.5;
const ANNEAU_PART: f32 = 0.35;
const DELAI_REPORT: f32 = 0.25;
const GRAINE_TIRAGE: u32 = 2463534242;

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Anneau {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub age: f32,
    pub pris: f32,
    pub la: bool,
    pub passe: bool,
}

impl Default for Anneau {
    fn default() -> Self {
        Self {
            x: 0.0,
            y: 0.0,
            z: 0.0,
            age: 0.0,
            pris: -1.0,
            la: false,
            passe: false,
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq, Default)]
pub struct Prise {
    pub x: f32,
    pub y: f32,
    pub rang: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Guirlande {
    pub dt: f32,
    pub plan: f32,
    pub distance: f32,
    pub vx: f32,
    pub vy: f32,
    pub mx: f32,
    pub my: f32,
    pub photo: bool,
    pub disponible: bool,
    pub tirage: u32,
    pub rang: i32,
    pub prochain: f32,
    pub ruee: f32,
    pub elan: f32,
    pub manques: i32,
    pub nombre: i32,
    pub reports: i32,
    pub prises: [Prise; 4],
}

impl Default for Guirlande {
    fn default() -> Self {
        Self {
            dt: 0.0,
            plan: 0.0,
            distance: 0.0,
            vx: 0.0,
            vy: 0.0,
            mx: 0.0,
            my: 0.0,
            photo: false,
            disponible: false,
            tirage: GRAINE_TIRAGE,
            rang: 0,
            prochain: 1.5,
            ruee: 0.0,
            elan: 0.0,
            manques: 0,
            nombre: 0,
            reports: 0,
            prises: [Prise::default(); 4],
        }
    }
}

struct Cible {
    z_vise: f32,
    suite: bool,
    prec_x: f32,
    prec_y: f32,
}

fn tirer(g: &mut Guirlande) -> f32 {
    if g.tirage == 0 {
        g.tirage = GRAINE_TIRAGE;
    }
    crate::bonus::hasard(&mut g.tirage)
}

fn pause_suivante(g: &mut Guirlande) {
    g.prochain = PAUSE_ANNEAU + tirer(g) * PAUSE_ANNEAU_PLUS;
}

fn hors_jeu(e: &Etat) -> bool {
    e.sortie < 1.0 || e.phase == FIN_DE_NUIT
}

// Recherche bornée : aléatoire, puis centre, z croissant.
fn placer(
    g: &mut Guirlande,
    a: &mut [Anneau; 4],
    contexte: *const std::ffi::c_void,
    libre: extern "C" fn(*const std::ffi::c_void, f32, f32, f32) -> bool,
    cible: Cible,
) -> bool {
    let Some(slot) = a.iter_mut().find(|r| !r.la) else {
        return false;
    };
    let marge = RAYON_ANNEAU + 14.0;
    let limites = |demi: f32, precedent: f32| {
        let bord = (demi - marge).max(0.0);
        if cible.suite {
            // Si la fenêtre a rétréci, rabattre uniquement les bornes qui en sortent.
            (
                (precedent - 230.).clamp(-bord, bord),
                (precedent + 230.).clamp(-bord, bord),
            )
        } else {
            (-bord, bord)
        }
    };
    let (lo_x, hi_x) = limites(g.mx, cible.prec_x);
    let (lo_y, hi_y) = limites(g.my, cible.prec_y);
    let rx = lo_x + tirer(g) * (hi_x - lo_x);
    let ry = lo_y + tirer(g) * (hi_y - lo_y);
    for (x, y) in [
        (rx, ry),
        (0.0f32.clamp(lo_x, hi_x), 0.0f32.clamp(lo_y, hi_y)),
    ] {
        for i in 0..=40 {
            let z = cible.z_vise + (i * 40) as f32;
            if libre(contexte, z, x, y) {
                *slot = Anneau {
                    x,
                    y,
                    z,
                    la: true,
                    ..Anneau::default()
                };
                return true;
            }
        }
    }
    false
}

#[unsafe(no_mangle)]
pub extern "C" fn trip_anneaux(
    original: &Etat,
    g: &mut Guirlande,
    a: &mut [Anneau; 4],
    contexte: *const std::ffi::c_void,
    libre: extern "C" fn(*const std::ffi::c_void, f32, f32, f32) -> bool,
) {
    let mut e = *original;
    g.manques = 0;
    g.nombre = 0;
    g.reports = 0;
    g.prises = [Prise::default(); 4];

    if g.photo {
        *a = [
            (90., -20., 900.),
            (50., 8., 1550.),
            (5., -12., 2200.),
            (-40., 12., 2850.),
        ]
        .map(|(x, y, z)| Anneau {
            x,
            y,
            z: g.plan + z,
            age: 1.,
            la: true,
            ..Anneau::default()
        });
        g.elan = e.elan;
        return;
    }
    if hors_jeu(&e) || e.phase == ENVOL || e.phase == RETOUR_AU_COULOIR {
        for slot in a.iter_mut() {
            *slot = Anneau::default();
        }
        g.rang = 0;
        g.elan = e.elan;
        return;
    }

    let mut en_attente = false;
    // Un nouvel anneau situé après son prédécesseur dans le tableau vieillit dès ce pas.
    for idx in 0..4 {
        if !a[idx].la {
            continue;
        }
        a[idx].age += g.dt;
        if a[idx].pris >= 0.0 {
            a[idx].pris += g.dt;
            if a[idx].pris >= ANNEAU_PART {
                a[idx] = Anneau::default();
            }
            continue;
        }
        if !a[idx].passe && a[idx].z <= g.plan {
            if (g.vx - a[idx].x).abs() <= PRISE_ANNEAU && (g.vy - a[idx].y).abs() <= PRISE_ANNEAU {
                let x = a[idx].x;
                let y = a[idx].y;
                a[idx].pris = 0.0;
                a[idx].passe = true;
                g.ruee = DUREE_RUEE;
                trip_elancer(&mut e, ELAN_ANNEAU);
                g.rang += 1;
                let fin = g.rang >= GUIRLANDE_MAX;
                if g.nombre < 4 {
                    g.prises[g.nombre as usize] = Prise { x, y, rang: g.rang };
                }
                g.nombre += 1;
                if fin {
                    g.rang = 0;
                    pause_suivante(g);
                } else {
                    let cible = Cible {
                        z_vise: g.plan + SUITE_ANNEAU,
                        suite: true,
                        prec_x: x,
                        prec_y: y,
                    };
                    if placer(g, a, contexte, libre, cible) {
                        en_attente = true;
                    } else {
                        // Correction : rang conservé, report sans tirage.
                        g.reports += 1;
                        g.prochain = DELAI_REPORT;
                        en_attente = true;
                    }
                }
                continue;
            }
            a[idx].passe = true;
            g.manques += 1;
            g.rang = 0;
            pause_suivante(g);
        }
        if a[idx].passe && a[idx].z < g.distance - 900.0 {
            a[idx] = Anneau::default();
            continue;
        }
        if !a[idx].passe {
            en_attente = true;
        }
    }

    let apres_onde = e.phase == MONTEE && e.palierDepuis < 3.0;
    let avant_onde = e.phase == MONTEE
        && e.palierDepuis >= trip_dureeVoulue(&e) - 3.0
        && e.elan >= 1.0 - 2.0 / trip_renvoisVoulus(&e) - ELAN_ANNEAU;
    let jeu = g.disponible && e.avant == AUCUN && !apres_onde && !avant_onde;
    if jeu && !en_attente {
        g.prochain -= g.dt;
        if g.prochain <= 0.0 {
            let cible = Cible {
                z_vise: g.plan + LOIN_ANNEAU,
                suite: false,
                prec_x: 0.0,
                prec_y: 0.0,
            };
            if placer(g, a, contexte, libre, cible) {
                pause_suivante(g);
            } else {
                // Correction : aucun anneau en collision, réessai à 0,25 s.
                g.reports += 1;
                g.prochain = DELAI_REPORT;
            }
        }
    }
    g.elan = e.elan;
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::ffi::c_void;

    extern "C" fn libre_toujours(_: *const c_void, _: f32, _: f32, _: f32) -> bool {
        true
    }
    extern "C" fn libre_jamais(_: *const c_void, _: f32, _: f32, _: f32) -> bool {
        false
    }

    fn etat(phase: i32) -> Etat {
        Etat {
            phase,
            palierDepuis: 10.0,
            ..Etat::default()
        }
    }
    fn guirlande() -> Guirlande {
        Guirlande {
            dt: 0.1,
            plan: 0.0,
            distance: 500.0,
            vx: 0.0,
            vy: 0.0,
            mx: 1000.0,
            my: 1000.0,
            disponible: true,
            prochain: 10.0,
            ..Guirlande::default()
        }
    }
    fn anneau(x: f32, y: f32, z: f32) -> Anneau {
        Anneau {
            x,
            y,
            z,
            age: 0.0,
            pris: -1.0,
            la: true,
            passe: false,
        }
    }
    fn pause_valide(p: f32) -> bool {
        (8.4..=11.9).contains(&p)
    }

    #[test]
    fn prise_suite_et_vieillissement_meme_pas() {
        let e = etat(MONTEE);
        let mut g = guirlande();
        let mut a = [
            anneau(0.0, 0.0, 0.0),
            Anneau::default(),
            Anneau::default(),
            Anneau::default(),
        ];
        trip_anneaux(&e, &mut g, &mut a, std::ptr::null(), libre_toujours);
        assert_eq!(g.nombre, 1);
        assert_eq!(
            g.prises[0],
            Prise {
                x: 0.0,
                y: 0.0,
                rang: 1
            }
        );
        assert_eq!(g.rang, 1);
        assert_eq!(g.ruee, 1.12);
        assert!((g.elan - 0.1).abs() < 1e-6);
        assert!(a[0].passe && a[0].pris == 0.0);
        assert!(a[1].la && !a[1].passe && a[1].pris == -1.0 && a[1].z == 2650.0);
        assert!((a[1].age - 0.1).abs() < 1e-6);
        assert!(a[1].x.abs() <= 230.0 && a[1].y.abs() <= 230.0);
        assert_eq!(g.reports, 0);

        // Limites resserrées : le centre précédent est rabattu, pas de clamp invalide.
        let mut g2 = guirlande();
        g2.vx = 5000.0;
        let mut a2 = [
            anneau(5000.0, 0.0, 0.0),
            Anneau::default(),
            Anneau::default(),
            Anneau::default(),
        ];
        trip_anneaux(&e, &mut g2, &mut a2, std::ptr::null(), libre_toujours);
        assert!(a2[1].la && a2[1].x >= 594.0 && a2[1].x <= 824.0);
    }

    #[test]
    fn report_suite_si_aucun_candidat() {
        let e = etat(MONTEE);
        let mut g = guirlande();
        let mut a = [
            anneau(0.0, 0.0, 0.0),
            Anneau::default(),
            Anneau::default(),
            Anneau::default(),
        ];
        trip_anneaux(&e, &mut g, &mut a, std::ptr::null(), libre_jamais);
        assert_eq!(g.nombre, 1);
        assert_eq!(g.prises[0].rang, 1);
        assert_eq!(g.rang, 1);
        assert_eq!(g.reports, 1);
        assert_eq!(g.prochain, 0.25);
        assert!(!a[1].la && !a[2].la && !a[3].la);
    }

    #[test]
    fn quatrieme_prise_reinitialise() {
        let e = etat(MONTEE);
        let mut g = guirlande();
        g.rang = 3;
        let mut a = [
            anneau(10.0, -5.0, 0.0),
            Anneau::default(),
            Anneau::default(),
            Anneau::default(),
        ];
        trip_anneaux(&e, &mut g, &mut a, std::ptr::null(), libre_toujours);
        assert_eq!(g.nombre, 1);
        assert_eq!(
            g.prises[0],
            Prise {
                x: 10.0,
                y: -5.0,
                rang: 4
            }
        );
        assert_eq!(g.rang, 0);
        assert_eq!(g.reports, 0);
        assert!(pause_valide(g.prochain));
        assert!(!a[1].la);
    }

    #[test]
    fn plusieurs_prises_dans_le_pas() {
        let e = etat(MONTEE);
        let mut g = guirlande();
        let mut a = [
            anneau(0.0, 0.0, 0.0),
            anneau(20.0, 10.0, -10.0),
            Anneau::default(),
            Anneau::default(),
        ];
        trip_anneaux(&e, &mut g, &mut a, std::ptr::null(), libre_toujours);
        assert_eq!(g.nombre, 2);
        assert_eq!(g.prises[0].rang, 1);
        assert_eq!(g.prises[1].rang, 2);
        assert_eq!(g.rang, 2);
        assert!(a[2].la && a[2].z == 2650.0 && (a[2].age - 0.1).abs() < 1e-6);
        assert!(a[3].la && a[3].z == 2650.0 && (a[3].age - 0.1).abs() < 1e-6);
    }

    #[test]
    fn manquee_et_expirations() {
        let e = etat(0);
        let mut g = guirlande();
        let mut pris = anneau(0.0, 0.0, 1000.0);
        pris.pris = 0.34;
        let mut vieux = anneau(0.0, 0.0, -500.0);
        vieux.passe = true;
        let mut a = [anneau(500.0, 0.0, 0.0), pris, vieux, Anneau::default()];
        trip_anneaux(&e, &mut g, &mut a, std::ptr::null(), libre_toujours);
        assert_eq!(g.manques, 1);
        assert_eq!(g.rang, 0);
        assert!(pause_valide(g.prochain));
        assert!(a[0].la && a[0].passe && (a[0].age - 0.1).abs() < 1e-6);
        assert!(!a[1].la && a[1].pris == -1.0);
        assert!(!a[2].la);
    }

    #[test]
    fn apparition_initiale() {
        let e = etat(0);
        let mut g = guirlande();
        g.prochain = 0.0;
        let mut a = [Anneau::default(); 4];
        trip_anneaux(&e, &mut g, &mut a, std::ptr::null(), libre_toujours);
        assert!(a[0].la && a[0].z == 2600.0 && a[0].age == 0.0 && a[0].pris == -1.0);
        assert!(a[0].x.abs() <= 824.0 && a[0].y.abs() <= 824.0);
        assert_eq!(g.nombre, 0);
        assert_eq!(g.reports, 0);
        assert!(pause_valide(g.prochain));
    }

    #[test]
    fn report_initial_puis_reessai() {
        let e = etat(0);
        let mut g = guirlande();
        g.prochain = 0.0;
        let mut a = [Anneau::default(); 4];
        trip_anneaux(&e, &mut g, &mut a, std::ptr::null(), libre_jamais);
        assert_eq!(g.reports, 1);
        assert_eq!(g.prochain, 0.25);
        assert!(!a[0].la);
        trip_anneaux(&e, &mut g, &mut a, std::ptr::null(), libre_toujours);
        assert_eq!(g.reports, 0);
        assert!((g.prochain - 0.15).abs() < 1e-5 && !a[0].la);
        trip_anneaux(&e, &mut g, &mut a, std::ptr::null(), libre_toujours);
        assert!((g.prochain - 0.05).abs() < 1e-5 && !a[0].la);
        trip_anneaux(&e, &mut g, &mut a, std::ptr::null(), libre_toujours);
        assert!(a[0].la && a[0].z == 2600.0);
        assert!(pause_valide(g.prochain));
    }

    #[test]
    fn ouverture_et_penombre() {
        assert_eq!(size_of::<Anneau>(), 24);
        assert_eq!(size_of::<Guirlande>(), 112);
        assert_eq!(std::mem::offset_of!(Guirlande, prises), 64);
        let mut e = etat(super::super::PENOMBRE);
        let mut g = guirlande();
        let mut a = [Anneau::default(); 4];
        a[0] = anneau(0., 0., 0.);
        trip_anneaux(&e, &mut g, &mut a, std::ptr::null(), libre_toujours);
        assert_eq!(g.nombre, 1);
        e.sortie = 0.99;
        trip_anneaux(&e, &mut g, &mut a, std::ptr::null(), libre_toujours);
        assert_eq!(a, [Anneau::default(); 4]);
        assert_eq!(g.rang, 0);
    }

    #[test]
    fn photo_et_hors_jeu() {
        let e = etat(0);
        let mut g = guirlande();
        g.photo = true;
        g.plan = 1000.0;
        let mut a = [Anneau::default(); 4];
        trip_anneaux(&e, &mut g, &mut a, std::ptr::null(), libre_toujours);
        assert_eq!((a[0].x, a[0].y, a[0].z), (90.0, -20.0, 1900.0));
        assert_eq!((a[1].x, a[1].y, a[1].z), (50.0, 8.0, 2550.0));
        assert_eq!((a[2].x, a[2].y, a[2].z), (5.0, -12.0, 3200.0));
        assert_eq!((a[3].x, a[3].y, a[3].z), (-40.0, 12.0, 3850.0));
        assert!(a.iter().all(|r| r.la && r.age == 1.0 && r.pris == -1.0));
        assert_eq!(g.nombre, 0);
        assert_eq!(g.manques, 0);
        assert_eq!(g.reports, 0);

        let mut g2 = guirlande();
        g2.rang = 2;
        let mut a2 = [anneau(0.0, 0.0, 0.0); 4];
        trip_anneaux(
            &etat(ENVOL),
            &mut g2,
            &mut a2,
            std::ptr::null(),
            libre_toujours,
        );
        assert_eq!(a2, [Anneau::default(); 4]);
        assert_eq!(g2.rang, 0);
    }
}
