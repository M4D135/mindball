//! Les trois rencontres du Voyage C1. Les chaînes ont une durée de vie statique.
//! La simulation et le dessin consomment la même ouverture de porte.
use crate::types::{self, Bonus, Obstacle, Porte, Section, Theme, Trou, V};
use std::f32::consts::{FRAC_PI_2, PI};
use std::ffi::{CStr, c_char};

type Texte = *const c_char;
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Cible {
    id: Texte,
    genre: Texte,
    forme: Texte,
    ton: Texte,
    mode: Texte,
    position: [f32; 3],
    taille: [f32; 3],
    mouvement: [f32; 3],
    coups: i32,
}
#[repr(C)]
pub struct Rencontre {
    nom: Texte,
    statut: Texte,
    lumiere: Texte,
    mur: Texte,
    sol: Texte,
    porte: Texte,
    couverture: Texte,
    couleur: Texte,
    item: Texte,
    bonus: Texte,
    longueur: f32,
    teinte: f32,
    saturation: f32,
    valeur: f32,
    z: f32,
    epaisseur: f32,
    ravitaillement: f32,
    nombre: i32,
    cibles: [Cible; 4],
}

/// Fiche d'une rencontre, commune à la partie et à l'hôte natif.
struct Fiche {
    nom: &'static CStr,
    mur: &'static CStr,
    sol: &'static CStr,
    couleur: &'static CStr,
    bonus: &'static CStr,
    teinte: f32,
    modules: &'static [Module],
}
struct Module {
    id: &'static CStr,
    forme: &'static CStr,
    ton: &'static CStr,
    mode: &'static CStr,
    position: [f32; 3],
    taille: [f32; 3],
    mouvement: [f32; 3],
    coups: i32,
}
impl Module {
    const fn genre(&self) -> &'static CStr {
        if self.coups == 3 { c"boss" } else { c"block" }
    }
}
const STATUT: &CStr = c"voyage";
const LUMIERE: &CStr = c"dark";
const PORTE: &CStr = c"verrou-boss-voyage";
const COUVERTURE: &CStr = c"plein";
const ITEM: &CStr = c"ravitaillement-boss";
const LONGUEUR: f32 = 4210.;
const SATURATION: f32 = 0.72;
const VALEUR: f32 = 0.51;
const Z_PORTE: f32 = 3500.;
const EPAISSEUR: f32 = 148.;
const RAVITAILLEMENT: f32 = 580.;

static FICHES: [Fiche; 3] = [
    Fiche {
        nom: c"SENTINELLE",
        mur: c"brushed_steel",
        sol: c"grid",
        couleur: c"ff935a",
        bonus: c"shield",
        teinte: 0.075,
        modules: &[
            Module {
                id: c"sentinelle-aile-g",
                forme: c"box",
                ton: c"ff9863",
                mode: c"move_y",
                position: [-172., 2., 2280.],
                taille: [126., 150., 82.],
                mouvement: [78., 0.94, 0.],
                coups: 1,
            },
            Module {
                id: c"sentinelle-aile-d",
                forme: c"box",
                ton: c"ffd571",
                mode: c"move_y",
                position: [172., 2., 2280.],
                taille: [126., 150., 82.],
                mouvement: [78., 0.94, PI],
                coups: 1,
            },
            Module {
                id: c"sentinelle-noyau",
                forme: c"sphere",
                ton: c"fff2c7",
                mode: c"move_x",
                position: [0., 0., 2520.],
                taille: [204., 204., 128.],
                mouvement: [78., 0.91, 0.],
                coups: 3,
            },
        ],
    },
    Fiche {
        nom: c"NAUTILE",
        mur: c"riveted_steel",
        sol: c"checker_grid",
        couleur: c"6cf5ed",
        bonus: c"bigger",
        teinte: 0.50,
        modules: &[
            Module {
                id: c"nautile-lobe-haut",
                forme: c"cylinder",
                ton: c"8cfff3",
                mode: c"move_x",
                position: [0., -116., 2200.],
                taille: [138., 121., 96.],
                mouvement: [70., 1.30, 0.],
                coups: 2,
            },
            Module {
                id: c"nautile-lobe-g",
                forme: c"sphere",
                ton: c"6bb4ff",
                mode: c"move_x",
                position: [-165., 98., 2320.],
                taille: [124., 124., 100.],
                mouvement: [44., 1.11, FRAC_PI_2],
                coups: 1,
            },
            Module {
                id: c"nautile-lobe-d",
                forme: c"sphere",
                ton: c"89ffcf",
                mode: c"move_x",
                position: [165., 98., 2320.],
                taille: [124., 124., 100.],
                mouvement: [44., 1.11, -FRAC_PI_2],
                coups: 1,
            },
            Module {
                id: c"nautile-noyau",
                forme: c"cylinder",
                ton: c"d9ffff",
                mode: c"move_y",
                position: [0., 18., 2510.],
                taille: [205., 158., 130.],
                mouvement: [72., 0.96, 0.],
                coups: 3,
            },
        ],
    },
    Fiche {
        nom: c"CŒUR SPECTRAL",
        mur: c"obsidian_mirror",
        sol: c"checker",
        couleur: c"e899ff",
        bonus: c"multi",
        teinte: 0.81,
        modules: &[
            Module {
                id: c"spectral-relais-g",
                forme: c"cone",
                ton: c"ae8fff",
                mode: c"move_y",
                position: [-235., 42., 2190.],
                taille: [112., 126., 90.],
                mouvement: [78., 1.35, FRAC_PI_2],
                coups: 1,
            },
            Module {
                id: c"spectral-relais-d",
                forme: c"cone",
                ton: c"ff9bcf",
                mode: c"move_y",
                position: [235., -42., 2190.],
                taille: [112., 126., 90.],
                mouvement: [78., 1.35, -FRAC_PI_2],
                coups: 1,
            },
            Module {
                id: c"spectral-noyau-froid",
                forme: c"sphere",
                ton: c"98dcff",
                mode: c"move_y",
                position: [-92., -54., 2400.],
                taille: [154., 154., 115.],
                mouvement: [61., 1.33, 0.],
                coups: 3,
            },
            Module {
                id: c"spectral-noyau-chaud",
                forme: c"sphere",
                ton: c"ffbce9",
                mode: c"move_y",
                position: [92., 54., 2580.],
                taille: [154., 154., 115.],
                mouvement: [61., 1.14, PI],
                coups: 3,
            },
        ],
    },
];
fn fiche(variante: i32) -> &'static Fiche {
    &FICHES[variante.clamp(0, 2) as usize]
}

#[unsafe(no_mangle)]
pub extern "C" fn ricochey_boss_nom(variante: i32) -> Texte {
    let variante = if variante > 2 { 0 } else { variante };
    fiche(variante).nom.as_ptr()
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_boss(variante: i32) -> Rencontre {
    let f = fiche(variante);
    let vide = c"".as_ptr();
    let mut cibles = [Cible {
        id: vide,
        genre: vide,
        forme: vide,
        ton: vide,
        mode: vide,
        position: [0.; 3],
        taille: [0.; 3],
        mouvement: [0.; 3],
        coups: 0,
    }; 4];
    for (c, m) in cibles.iter_mut().zip(f.modules) {
        *c = Cible {
            id: m.id.as_ptr(),
            genre: m.genre().as_ptr(),
            forme: m.forme.as_ptr(),
            ton: m.ton.as_ptr(),
            mode: m.mode.as_ptr(),
            position: m.position,
            taille: m.taille,
            mouvement: m.mouvement,
            coups: m.coups,
        };
    }
    Rencontre {
        nom: f.nom.as_ptr(),
        statut: STATUT.as_ptr(),
        lumiere: LUMIERE.as_ptr(),
        mur: f.mur.as_ptr(),
        sol: f.sol.as_ptr(),
        porte: PORTE.as_ptr(),
        couverture: COUVERTURE.as_ptr(),
        couleur: f.couleur.as_ptr(),
        item: ITEM.as_ptr(),
        bonus: f.bonus.as_ptr(),
        longueur: LONGUEUR,
        teinte: f.teinte,
        saturation: SATURATION,
        valeur: VALEUR,
        z: Z_PORTE,
        epaisseur: EPAISSEUR,
        ravitaillement: RAVITAILLEMENT,
        nombre: f.modules.len() as i32,
        cibles,
    }
}

fn mot(t: &'static CStr) -> types::Texte {
    t.to_str().unwrap_or_default().into()
}
/// `bossvoyage::fabriquer` : la section jouée. Sa porte n'a aucun trou caché,
/// la vue et les collisions voient la même cloison.
pub fn section(variante: i32) -> Section {
    let f = fiche(variante);
    Section {
        nom: mot(f.nom),
        statut: mot(STATUT),
        longueur: LONGUEUR,
        theme: Theme {
            teinte: f.teinte,
            saturation: SATURATION,
            valeur: VALEUR,
            lumiere: mot(LUMIERE),
            mur: mot(f.mur),
            sol: mot(f.sol),
            ..Theme::default()
        },
        portes: vec![Porte {
            id: mot(PORTE),
            habillage: mot(COUVERTURE),
            couleur: mot(f.couleur),
            z: Z_PORTE,
            epaisseur: EPAISSEUR,
            ..Porte::default()
        }],
        obstacles: f.modules.iter().map(obstacle).collect(),
        bonus: vec![Bonus {
            id: mot(ITEM),
            genre: mot(f.bonus),
            z: RAVITAILLEMENT,
            ..Bonus::default()
        }],
        ..Section::default()
    }
}
fn obstacle(m: &Module) -> Obstacle {
    let ([x, y, z], [largeur, hauteur, profondeur]) = (m.position, m.taille);
    let [amplitude, vitesse, phase] = m.mouvement;
    Obstacle {
        id: mot(m.id),
        genre: mot(m.genre()),
        forme: mot(m.forme),
        couleur: mot(m.ton),
        mode: mot(m.mode),
        x,
        y,
        z,
        largeur,
        hauteur,
        profondeur,
        amplitude,
        vitesse,
        phase,
        cassable: true,
        vies: m.coups,
        ..Obstacle::default()
    }
}
pub fn est_boss(s: &Section) -> bool {
    matches!(&s.portes[..], [p] if p.id == "verrou-boss-voyage")
}
/// Modules à détruire pour ouvrir le sas.
pub fn requis(s: &Section) -> i32 {
    if !est_boss(s) {
        return 0;
    }
    s.obstacles.iter().filter(|o| o.cassable).count() as i32
}
/// `bossvoyage::progression` : retaille la vraie ouverture du sas. Vrai une
/// fois les vantaux entièrement retirés derrière les parois.
pub fn progresser(s: &mut Section, detruits: i32, fraction: f32, monde: V) -> bool {
    let nombre = requis(s);
    let [porte] = &mut s.portes[..] else {
        return false;
    };
    if porte.id != "verrou-boss-voyage" {
        return false;
    }
    let o = ricochey_boss_porte(nombre, detruits, fraction, monde.x, monde.y);
    if o.etat == 0 {
        porte.trous.clear();
        return false;
    }
    if porte.trous.is_empty() {
        porte.trous.push(Trou::default());
    }
    porte.trous[0].largeur = o.largeur;
    porte.trous[0].hauteur = o.hauteur;
    o.etat == 2
}

const DUREE: i64 = 90; // 0,75 seconde à 120 Hz
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_boss_vol(tick: i64, debut: i64, position: f64, limite: f64) -> f64 {
    if debut == 0 || tick.saturating_sub(debut) < DUREE {
        let but = if position < 1480. { 1480. } else { position };
        if limite < 0. || but < limite {
            return but;
        }
    }
    limite
}
#[repr(C)]
pub struct Horloge {
    pub debut: i64,
    pub fraction: f32,
    pub active: i32,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_boss_temps(
    tick: i64,
    debut: i64,
    detruits: i32,
    requis: i32,
) -> Horloge {
    if detruits < requis {
        return Horloge {
            debut,
            fraction: 0.,
            active: 0,
        };
    }
    let debut = if debut == 0 { tick } else { debut };
    Horloge {
        debut,
        fraction: tick.saturating_sub(debut) as f32 / DUREE as f32,
        active: 1,
    }
}
#[repr(C)]
pub struct Ouverture {
    pub largeur: f32,
    pub hauteur: f32,
    pub etat: i32,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_boss_porte(
    nombre: i32,
    detruits: i32,
    fraction: f32,
    x: f64,
    y: f64,
) -> Ouverture {
    if nombre == 0 || detruits < nombre || !fraction.is_finite() || fraction <= 0. {
        return Ouverture {
            largeur: 0.,
            hauteur: 0.,
            etat: 0,
        };
    }
    fn dimension(monde: f64, max: f32) -> f32 {
        let d = if monde.is_finite() {
            (monde as f32).clamp(40., max)
        } else {
            max
        };
        2. * d + 52.
    }
    let t = fraction.min(1.);
    let ease = t * t * (3. - 2. * t);
    Ouverture {
        largeur: dimension(x, 624.) * ease,
        hauteur: dimension(y, 480.),
        etat: 1 + i32::from(t >= 1.),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn modules_et_noyaux() {
        for (i, (n, boss)) in [(3, 1), (4, 1), (4, 2)].into_iter().enumerate() {
            let s = ricochey_boss(i as i32);
            assert_eq!(s.nombre, n);
            assert_eq!(
                s.cibles[..n as usize]
                    .iter()
                    .filter(|b| b.coups == 3)
                    .count(),
                boss
            );
        }
    }
    #[test]
    fn dernier_module() {
        assert_eq!(ricochey_boss_temps(154, 0, 2, 3).active, 0);
        let premier = ricochey_boss_temps(155, 0, 3, 3);
        assert_eq!(premier.debut, 155);
        for i in 0..=90 {
            let t = ricochey_boss_temps(155 + i, premier.debut, 3, 3);
            let p = ricochey_boss_porte(3, 3, t.fraction, 360., 480.);
            assert_eq!(
                p.etat,
                if i == 0 {
                    0
                } else if i < 90 {
                    1
                } else {
                    2
                }
            );
            if i == 45 {
                assert_eq!(p.largeur, 386.);
            }
            assert_eq!(
                ricochey_boss_vol(155 + i, 155, 900., -1.),
                if i < 90 { 1480. } else { -1. }
            );
        }
        assert_eq!(ricochey_boss_porte(2, 2, f32::NAN, 0., 0.).etat, 0);
        assert_eq!(ricochey_boss_vol(1, 0, 1600., 1300.), 1300.);
    }
}
