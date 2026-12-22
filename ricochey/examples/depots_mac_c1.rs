//! Appels du banc `controles/depots-c1.mm`. Les noms suivent les fonctions
//! C++ du banc ; rien de ceci ne va dans les clients.
#![cfg(target_os = "macos")]
use ricochey::{
    depot_mac::{Options, Profil},
    modes::Mode,
    progression::{Progression, stage_reprise},
    reglages::Reglages,
    reprise::{Point, Reprise},
    route_voyage::{Action, EtatV3, orienter},
};
use std::{
    ffi::{CStr, c_char},
    sync::{Mutex, MutexGuard},
};

static REGLAGES: Mutex<Reglages> = Mutex::new(Reglages {
    musique: 1.,
    effets: 1.,
    sensibilite: 1.,
    langue: 0,
});
fn reglages() -> MutexGuard<'static, Reglages> {
    REGLAGES.lock().unwrap()
}
fn scores(p: &mut Profil, lequel: i32) -> &mut Progression {
    if lequel == 0 {
        &mut p.progression
    } else {
        &mut p.records_ferro
    }
}
#[unsafe(no_mangle)]
unsafe extern "C" fn p_ouvrir(chemin: *const c_char) -> Box<Profil> {
    let chemin = unsafe { CStr::from_ptr(chemin) };
    Box::new(Profil::new(chemin.to_str().unwrap().into()))
}
#[unsafe(no_mangle)]
extern "C" fn p_fermer(_: Box<Profil>) {}
#[unsafe(no_mangle)]
extern "C" fn p_lire(p: &mut Profil) -> bool {
    p.lire(&mut reglages())
}
#[unsafe(no_mangle)]
extern "C" fn p_sauver(p: &Profil) -> bool {
    p.sauver(&reglages())
}
#[unsafe(no_mangle)]
extern "C" fn p_corrompu(p: &Profil) -> bool {
    p.corrompu()
}
#[unsafe(no_mangle)]
extern "C" fn p_options(p: &mut Profil, o: &mut [i32; 9], poser: bool) {
    if poser {
        let b = o.map(|x| x != 0);
        p.options = Options {
            son: b[0],
            musique: b[1],
            confort: b[2],
            palette: b[3],
            grand_hud: b[4],
            portrait: b[5],
            plein_ecran: b[6],
            croisiere_rapide: b[7],
            difficulte: o[8],
        };
    }
    let x = &p.options;
    let b = [
        x.son,
        x.musique,
        x.confort,
        x.palette,
        x.grand_hud,
        x.portrait,
        x.plein_ecran,
        x.croisiere_rapide,
    ];
    o[..8].copy_from_slice(&b.map(i32::from));
    o[8] = x.difficulte;
}
#[unsafe(no_mangle)]
extern "C" fn p_lire_records(p: &mut Profil) -> bool {
    p.lire_records()
}
#[unsafe(no_mangle)]
extern "C" fn p_sauver_records(p: &Profil) -> bool {
    p.sauver_records()
}
#[unsafe(no_mangle)]
extern "C" fn p_lire_voyage(p: &Profil, r: &mut Reprise) -> i32 {
    match p.lire_voyage() {
        Ok(Some(lu)) => {
            *r = lu;
            1
        }
        Ok(None) => 0,
        Err(_) => 2,
    }
}
#[unsafe(no_mangle)]
extern "C" fn p_sauver_voyage(p: &Profil, r: &Reprise) -> bool {
    p.sauver_voyage(r)
}
#[unsafe(no_mangle)]
extern "C" fn p_lire_v3(p: &Profil, r: &mut Point) -> i32 {
    let lu = p.lire_v3();
    if let Some(q) = lu.point {
        *r = q;
    }
    i32::from(lu.point.is_some()) + 2 * i32::from(lu.etat == EtatV3::Invalide)
}
#[unsafe(no_mangle)]
extern "C" fn p_etat_v3(p: &Profil, section: &mut i32) -> i32 {
    let lu = p.lire_v3();
    *section = lu.section();
    lu.etat as i32
}
#[unsafe(no_mangle)]
extern "C" fn p_choix_v3(p: &Profil) -> i32 {
    p.lire_v3().choix()
}
#[unsafe(no_mangle)]
extern "C" fn p_sauver_v3(p: &Profil, r: &Point) -> bool {
    p.sauver_v3(r)
}
#[unsafe(no_mangle)]
extern "C" fn p_renouveler_v3(p: &Profil, a: &Point, b: &Point) -> bool {
    p.renouveler_v3(a, b)
}
#[unsafe(no_mangle)]
extern "C" fn p_scores(p: &mut Profil, l: i32, op: i32, mode: i32, stage: i32, n: i32) -> i32 {
    let s = scores(p, l);
    let m = Mode(mode as u8);
    match op {
        0 => s.terminer_stage(m, stage, n).into(),
        1 => s.terminer_partie(m, n).into(),
        2 => s.stages_termines(m),
        3 => s.meilleur(m),
        4 => s.meilleur_stage(m, stage),
        5 => s.total_termines(),
        6 => stage_reprise(s, m),
        _ => {
            s.effacer();
            0
        }
    }
}
#[unsafe(no_mangle)]
unsafe extern "C" fn p_encoder(p: &mut Profil, l: i32, sortie: *mut u8) -> usize {
    let s = scores(p, l).encoder(&reglages());
    unsafe { sortie.copy_from(s.as_ptr(), s.len()) };
    s.len()
}
#[unsafe(no_mangle)]
unsafe extern "C" fn p_decoder(p: &mut Profil, l: i32, texte: *const u8, n: usize) -> bool {
    let texte = unsafe { std::slice::from_raw_parts(texte, n) };
    scores(p, l).decoder(texte, &mut reglages())
}
#[unsafe(no_mangle)]
extern "C" fn p_reglages(f: &mut [f32; 3], langue: &mut i32, poser: bool) {
    let mut r = reglages();
    if poser {
        [r.musique, r.effets, r.sensibilite] = *f;
        r.langue = *langue;
    }
    *f = [r.musique, r.effets, r.sensibilite];
    *langue = r.langue;
}
#[unsafe(no_mangle)]
extern "C" fn p_route(ancien: bool, etat: i32, action: i32) -> i32 {
    use {Action::*, EtatV3::*};
    let p = orienter(ancien, [Absent, Actif, Termine, Invalide][etat as usize]);
    let actions = [
        Aucune,
        ReprendreAncien,
        CreerCapsules,
        ReprendreCapsules,
        RecommencerCapsules,
    ];
    p.principale as i32
        + 8 * p.secondaire as i32
        + 64 * p.capsules as i32
        + 512 * i32::from(p.autorise(actions[action as usize]))
}
