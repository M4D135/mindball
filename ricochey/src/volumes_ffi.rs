//! Interface commune aux deux hôtes C1. Les angles et dimensions de
//! l'obstacle ont déjà la précision d'origine au franchissement de l'ABI.
use crate::{
    surfaces::{BRIQUE, FACES},
    volumes::{self, Compte, P},
};

#[unsafe(no_mangle)]
pub extern "C" fn ricochey_volume_local(centre: P, taille: P, rotation: P, p: P) -> P {
    volumes::local(centre, taille, rotation, p)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_volume_coupe(forme: u32, a: P, b: P) -> bool {
    volumes::coupe(forme, a, b)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_brique_dedans(p: P) -> bool {
    volumes::brique_dedans(p)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_brique_coupe(a: P, b: P) -> bool {
    volumes::brique_coupe(a, b)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_brique_possible(a: P, b: P, d: f64) -> bool {
    volumes::brique_possible(a, b, d)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_bumper_possible(a: P, b: P, d: f64) -> bool {
    volumes::bumper_possible(a, b, d)
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_bumper_dedans(p: P, c: &mut Compte) -> bool {
    volumes::bumper_dedans(p, c)
}

#[repr(C)]
#[derive(Default)]
pub struct Face {
    a: P,
    u: P,
    v: P,
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_brique_faces() -> u32 {
    FACES.len() as u32
}
#[unsafe(no_mangle)]
pub extern "C" fn ricochey_brique_face(i: u32) -> Face {
    let Some(indices) = FACES.get(i as usize) else {
        return Face::default();
    };
    let [a, b, c] = indices.map(|k| {
        let [x, y, z] = BRIQUE[usize::from(k)].map(|q| f64::from(q) * 1e-6);
        P { x, y, z }
    });
    let axe = |p: P| P {
        x: p.x - a.x,
        y: p.y - a.y,
        z: p.z - a.z,
    };
    Face {
        a,
        u: axe(b),
        v: axe(c),
    }
}
