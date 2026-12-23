//! Appels du banc `controles/depots-windows-c1.cpp` : `depot::win32` branché
//! sur son système Win32 d'essai.
#![cfg(target_os = "macos")]
use ricochey::{
    depot::win32::{
        Croisiere, DepotVoyageV3, EtatReprise, Information, RepriseLocale, ReprisesVoyage, Systeme,
        destination_voyage,
    },
    reprise::{Point, Reprise},
};
use std::{
    ffi::{CStr, CString, OsStr, c_char},
    os::unix::ffi::OsStrExt,
    path::{Path, PathBuf},
};
unsafe extern "C" {
    fn em_ouvrir(c: *const c_char, a: u32, p: u32, n: u32, o: u32, h: &mut isize) -> u32;
    safe fn em_fermer(h: isize);
    safe fn em_information(h: isize, i: &mut Information) -> bool;
    fn em_lire(h: isize, t: *mut u8, n: u32, lus: &mut u32) -> bool;
    fn em_ecrire(h: isize, t: *const u8, n: u32, ecrits: &mut u32) -> bool;
    safe fn em_vider(h: isize) -> bool;
    fn em_deplacer(a: *const c_char, b: *const c_char, o: u32) -> bool;
    fn em_supprimer(c: *const c_char);
    fn em_lier(lien: *const c_char, existant: *const c_char) -> u32;
    fn em_creer_verrou(nom: *const c_char) -> isize;
    safe fn em_attendre(h: isize, ms: u32) -> u32;
    safe fn em_relacher(h: isize);
    safe fn em_processus() -> u32;
    safe fn em_tic() -> u64;
    fn em_donnees_locales(t: *mut c_char) -> i32;
    fn em_lire_registre(cle: *const c_char, nom: *const c_char, f: u32, v: &mut u32) -> u32;
    fn em_creer_cle(cle: *const c_char, acces: u32, h: &mut isize) -> u32;
    fn em_ecrire_registre(h: isize, nom: *const c_char, genre: u32, v: u32) -> u32;
    safe fn em_fermer_cle(h: isize);
}
fn c(p: &Path) -> CString {
    t(p.as_os_str().as_bytes())
}
fn t(s: impl AsRef<[u8]>) -> CString {
    CString::new(s.as_ref()).unwrap()
}
#[derive(Clone, Copy)]
struct Essai;
impl Systeme for Essai {
    type Poignee = isize;
    fn ouvrir(&self, chemin: &Path, a: u32, p: u32, n: u32, o: u32) -> Result<isize, u32> {
        let mut h = -1;
        match unsafe { em_ouvrir(c(chemin).as_ptr(), a, p, n, o, &mut h) } {
            0 => Ok(h),
            code => Err(code),
        }
    }
    fn fermer(&self, h: isize) {
        em_fermer(h);
    }
    fn information(&self, h: isize) -> Option<Information> {
        let mut i = Information::default();
        em_information(h, &mut i).then_some(i)
    }
    fn lire(&self, h: isize, octets: &mut [u8]) -> Option<u32> {
        let mut n = 0;
        unsafe { em_lire(h, octets.as_mut_ptr(), octets.len() as u32, &mut n) }.then_some(n)
    }
    fn ecrire(&self, h: isize, octets: &[u8]) -> Option<u32> {
        let mut n = 0;
        unsafe { em_ecrire(h, octets.as_ptr(), octets.len() as u32, &mut n) }.then_some(n)
    }
    fn vider(&self, h: isize) -> bool {
        em_vider(h)
    }
    fn deplacer(&self, de: &Path, vers: &Path, options: u32) -> bool {
        unsafe { em_deplacer(c(de).as_ptr(), c(vers).as_ptr(), options) }
    }
    fn supprimer(&self, chemin: &Path) {
        unsafe { em_supprimer(c(chemin).as_ptr()) }
    }
    fn lier(&self, lien: &Path, existant: &Path) -> Result<(), u32> {
        match unsafe { em_lier(c(lien).as_ptr(), c(existant).as_ptr()) } {
            0 => Ok(()),
            code => Err(code),
        }
    }
    fn creer_verrou(&self, nom: &str) -> Option<isize> {
        let h = unsafe { em_creer_verrou(t(nom).as_ptr()) };
        (h != 0 && h != -1).then_some(h)
    }
    fn attendre(&self, h: isize, delai_ms: u32) -> u32 {
        em_attendre(h, delai_ms)
    }
    fn relacher(&self, h: isize) {
        em_relacher(h);
    }
    fn processus(&self) -> u32 {
        em_processus()
    }
    fn tic(&self) -> u64 {
        em_tic()
    }
    fn donnees_locales(&self) -> Option<PathBuf> {
        let mut t = [0; 4096];
        (unsafe { em_donnees_locales(t.as_mut_ptr()) } == 2).then(|| chemin(t.as_ptr()))
    }
    fn lire_registre(&self, cle: &str, nom: &str, filtre: u32) -> Option<u32> {
        let mut v = 0;
        (unsafe { em_lire_registre(t(cle).as_ptr(), t(nom).as_ptr(), filtre, &mut v) } == 0)
            .then_some(v)
    }
    fn creer_cle(&self, cle: &str, acces: u32) -> Option<isize> {
        let mut h = 0;
        (unsafe { em_creer_cle(t(cle).as_ptr(), acces, &mut h) } == 0).then_some(h)
    }
    fn ecrire_registre(&self, h: isize, nom: &str, genre: u32, valeur: u32) -> bool {
        unsafe { em_ecrire_registre(h, t(nom).as_ptr(), genre, valeur) == 0 }
    }
    fn fermer_cle(&self, h: isize) {
        em_fermer_cle(h);
    }
}

fn chemin(p: *const c_char) -> PathBuf {
    OsStr::from_bytes(unsafe { CStr::from_ptr(p) }.to_bytes()).into()
}
fn copier(p: PathBuf, sortie: *mut u8) -> usize {
    let s = p.as_os_str().as_bytes();
    unsafe { sortie.copy_from(s.as_ptr(), s.len()) };
    s.len()
}
fn etat(e: &EtatReprise, r: &mut Reprise) -> i32 {
    if let Some(p) = e.point {
        *r = p;
    }
    e.statut as i32 + 8 * i32::from(e.point.is_some()) + 16 * i32::from(e.protege())
}
type R1 = RepriseLocale<Essai>;
type D3 = DepotVoyageV3<Essai>;
#[unsafe(no_mangle)]
extern "C" fn w_reprise(p: *const c_char, bareme: i32) -> Box<R1> {
    Box::new(RepriseLocale::new(Essai, chemin(p), bareme))
}
#[unsafe(no_mangle)]
extern "C" fn w_reprise_fin(_: Box<R1>) {}
#[unsafe(no_mangle)]
extern "C" fn w_reprise_lire(p: &R1, r: &mut Reprise) -> i32 {
    etat(&p.lire(), r)
}
#[unsafe(no_mangle)]
extern "C" fn w_reprise_sauver(p: &R1, r: &Reprise, attendu: Option<&Reprise>) -> bool {
    p.sauver(r, attendu)
}
#[unsafe(no_mangle)]
extern "C" fn w_files(p: *const c_char) -> Box<ReprisesVoyage> {
    Box::new(ReprisesVoyage::ouvrir(&Essai, &chemin(p)).unwrap())
}
#[unsafe(no_mangle)]
extern "C" fn w_files_fin(_: Box<ReprisesVoyage>) {}
#[unsafe(no_mangle)]
extern "C" fn w_files_initial(p: &ReprisesVoyage, r: &mut Reprise) -> i32 {
    etat(p.initial(), r)
}
#[unsafe(no_mangle)]
extern "C" fn w_files_avertissement(p: &ReprisesVoyage) -> bool {
    p.avertissement()
}
#[unsafe(no_mangle)]
extern "C" fn w_files_proposer(p: &ReprisesVoyage, r: &Reprise) -> bool {
    p.proposer(*r)
}
#[unsafe(no_mangle)]
extern "C" fn w_files_fermer(p: &mut ReprisesVoyage) {
    p.fermer();
}
#[unsafe(no_mangle)]
extern "C" fn w_v3(p: *const c_char) -> Box<D3> {
    Box::new(DepotVoyageV3::new(Essai, chemin(p)))
}
#[unsafe(no_mangle)]
extern "C" fn w_v3_fin(_: Box<D3>) {}
#[unsafe(no_mangle)]
extern "C" fn w_v3_lire(p: &D3, r: &mut Point) -> i32 {
    let lu = p.lire();
    if let Some(q) = lu.point {
        *r = q;
    }
    lu.etat as i32 + 8 * i32::from(lu.point.is_some())
}
#[unsafe(no_mangle)]
extern "C" fn w_v3_sauver(p: &D3, r: &Point, attendu: Option<&Point>) -> bool {
    p.sauver(r, attendu)
}
#[unsafe(no_mangle)]
extern "C" fn w_v3_renouveler(p: &D3, a: &Point, n: &Point, confirme: bool) -> bool {
    p.renouveler(a, n, confirme)
}
#[unsafe(no_mangle)]
extern "C" fn w_v3_archive(p: &D3, graine: u64, sortie: *mut u8) -> usize {
    copier(p.archive(graine), sortie)
}
#[unsafe(no_mangle)]
extern "C" fn w_destination(sortie: *mut u8) -> usize {
    copier(destination_voyage(&Essai), sortie)
}
#[unsafe(no_mangle)]
extern "C" fn w_croisiere() -> Box<Croisiere<Essai>> {
    Box::new(Croisiere::new(Essai))
}
#[unsafe(no_mangle)]
extern "C" fn w_croisiere_fin(_: Box<Croisiere<Essai>>) {}
#[unsafe(no_mangle)]
extern "C" fn w_croisiere_lire(p: &mut Croisiere<Essai>) -> bool {
    p.lire();
    p.rapide
}
#[unsafe(no_mangle)]
extern "C" fn w_croisiere_sauver(p: &Croisiere<Essai>, rapide: bool) -> bool {
    p.sauver(rapide)
}
