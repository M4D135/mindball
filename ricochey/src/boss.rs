//! Les trois rencontres du Voyage C1. Les chaînes ont une durée de vie statique.
//! La simulation et le dessin consomment la même ouverture de porte.
use std::f32::consts::{FRAC_PI_2, PI};
use std::ffi::c_char;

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
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_boss_nom(variante: i32) -> Texte {
    match variante {
        1 => c"NAUTILE",
        2 => c"CŒUR SPECTRAL",
        _ => c"SENTINELLE",
    }
    .as_ptr()
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_boss(variante: i32) -> Rencontre {
    let v = variante.clamp(0, 2);
    let mut scene = Rencontre {
        nom: ricochey_boss_nom(v),
        statut: c"voyage".as_ptr(),
        lumiere: c"dark".as_ptr(),
        porte: c"verrou-boss-voyage".as_ptr(),
        couverture: c"plein".as_ptr(),
        item: c"ravitaillement-boss".as_ptr(),
        longueur: 4210.,
        saturation: 0.72,
        valeur: 0.51,
        z: 3500.,
        epaisseur: 148.,
        ravitaillement: 580.,
        teinte: 0.075,
        mur: c"brushed_steel".as_ptr(),
        sol: c"grid".as_ptr(),
        couleur: c"ff935a".as_ptr(),
        bonus: c"shield".as_ptr(),
        nombre: 0,
        cibles: [Cible {
            id: c"".as_ptr(),
            genre: c"".as_ptr(),
            forme: c"".as_ptr(),
            ton: c"".as_ptr(),
            mode: c"".as_ptr(),
            position: [0.; 3],
            taille: [0.; 3],
            mouvement: [0.; 3],
            coups: 0,
        }; 4],
    };
    let mut ajouter = |id: &'static std::ffi::CStr,
                       genre: &'static std::ffi::CStr,
                       forme: &'static std::ffi::CStr,
                       ton: &'static std::ffi::CStr,
                       position,
                       taille,
                       coups,
                       mode: &'static std::ffi::CStr,
                       mouvement| {
        scene.cibles[scene.nombre as usize] = Cible {
            id: id.as_ptr(),
            genre: genre.as_ptr(),
            forme: forme.as_ptr(),
            ton: ton.as_ptr(),
            mode: mode.as_ptr(),
            position,
            taille,
            mouvement,
            coups,
        };
        scene.nombre += 1;
    };
    match v {
        0 => {
            ajouter(
                c"sentinelle-aile-g",
                c"block",
                c"box",
                c"ff9863",
                [-172., 2., 2280.],
                [126., 150., 82.],
                1,
                c"move_y",
                [78., 0.94, 0.],
            );
            ajouter(
                c"sentinelle-aile-d",
                c"block",
                c"box",
                c"ffd571",
                [172., 2., 2280.],
                [126., 150., 82.],
                1,
                c"move_y",
                [78., 0.94, PI],
            );
            ajouter(
                c"sentinelle-noyau",
                c"boss",
                c"sphere",
                c"fff2c7",
                [0., 0., 2520.],
                [204., 204., 128.],
                3,
                c"move_x",
                [78., 0.91, 0.],
            );
        }
        1 => {
            scene.teinte = 0.50;
            scene.mur = c"riveted_steel".as_ptr();
            scene.sol = c"checker_grid".as_ptr();
            scene.couleur = c"6cf5ed".as_ptr();
            scene.bonus = c"bigger".as_ptr();
            ajouter(
                c"nautile-lobe-haut",
                c"block",
                c"cylinder",
                c"8cfff3",
                [0., -116., 2200.],
                [138., 121., 96.],
                2,
                c"move_x",
                [70., 1.30, 0.],
            );
            ajouter(
                c"nautile-lobe-g",
                c"block",
                c"sphere",
                c"6bb4ff",
                [-165., 98., 2320.],
                [124., 124., 100.],
                1,
                c"move_x",
                [44., 1.11, FRAC_PI_2],
            );
            ajouter(
                c"nautile-lobe-d",
                c"block",
                c"sphere",
                c"89ffcf",
                [165., 98., 2320.],
                [124., 124., 100.],
                1,
                c"move_x",
                [44., 1.11, -FRAC_PI_2],
            );
            ajouter(
                c"nautile-noyau",
                c"boss",
                c"cylinder",
                c"d9ffff",
                [0., 18., 2510.],
                [205., 158., 130.],
                3,
                c"move_y",
                [72., 0.96, 0.],
            );
        }
        _ => {
            scene.teinte = 0.81;
            scene.mur = c"obsidian_mirror".as_ptr();
            scene.sol = c"checker".as_ptr();
            scene.couleur = c"e899ff".as_ptr();
            scene.bonus = c"multi".as_ptr();
            ajouter(
                c"spectral-relais-g",
                c"block",
                c"cone",
                c"ae8fff",
                [-235., 42., 2190.],
                [112., 126., 90.],
                1,
                c"move_y",
                [78., 1.35, FRAC_PI_2],
            );
            ajouter(
                c"spectral-relais-d",
                c"block",
                c"cone",
                c"ff9bcf",
                [235., -42., 2190.],
                [112., 126., 90.],
                1,
                c"move_y",
                [78., 1.35, -FRAC_PI_2],
            );
            ajouter(
                c"spectral-noyau-froid",
                c"boss",
                c"sphere",
                c"98dcff",
                [-92., -54., 2400.],
                [154., 154., 115.],
                3,
                c"move_y",
                [61., 1.33, 0.],
            );
            ajouter(
                c"spectral-noyau-chaud",
                c"boss",
                c"sphere",
                c"ffbce9",
                [92., 54., 2580.],
                [154., 154., 115.],
                3,
                c"move_y",
                [61., 1.14, PI],
            );
        }
    }
    scene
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
