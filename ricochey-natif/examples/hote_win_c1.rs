//! Côté Rust du banc de l'application Windows
//! (`controles/comparer-hote-win.sh`) : `hote_win` branché sur le faux Windows
//! de `controles/hote-win-monde.cpp`, celui de l'original.
#![cfg(target_os = "macos")]
use ricochey::depot::win32::{self, Information};
use ricochey::partie::{Partie, essais::fixer_graines};
use ricochey::son::{PhaseMusicale, Variante};
use ricochey::types::GenreBonus;
use ricochey_natif::hote_win::application::Application;
use ricochey_natif::hote_win::procedure::creer_fenetre;
use ricochey_natif::hote_win::systeme::*;
use ricochey_natif::hote_win::{Echec, principal};
use ricochey_natif::menu_win::faux::Faux as FauxGdi;
use ricochey_natif::menu_win::gdi::{Poignee, Rect};
use ricochey_natif::rendu_dx::faux::Faux as FauxD3d;
use std::cell::RefCell;
use std::ffi::{CStr, CString, OsStr, OsString, c_char, c_void};
use std::io::Write;
use std::os::unix::ffi::{OsStrExt, OsStringExt};
use std::path::{Path, PathBuf};
use std::rc::{Rc, Weak};
use std::time::Duration;

type C = *const c_char;
#[allow(clippy::duplicated_attributes)]
unsafe extern "C" {
    fn w_octets(p: *const c_void, n: usize);
    safe fn w_maintenant() -> i64;
    safe fn w_dormir(ns: i64);
    safe fn w_sommeiller(ms: u32);
    safe fn w_hasard() -> u32;
    safe fn w_arguments() -> i32;
    safe fn w_argument(i: i32) -> C;
    safe fn w_module() -> C;
    fn w_creer_dossier(c: C) -> bool;
    fn w_taille_version(c: C) -> u32;
    fn w_lire_version(c: C, p: *mut u8, n: u32) -> bool;
    safe fn w_version_fixe(v: &mut [u32; 3]) -> bool;
    safe fn w_compteurs(v: &mut [u64; 3]) -> bool;
    safe fn w_objets(genre: u32) -> u32;
    safe fn w_metrique(i: i32) -> i32;
    safe fn w_curseur(nom: usize) -> isize;
    safe fn w_icone(nom: usize, x: i32, y: i32) -> isize;
    safe fn w_classe(style: u32, a: isize, b: isize, c: isize) -> bool;
    safe fn w_echelle();
    safe fn w_cadre(r: &mut Rect, style: u32);
    fn w_creer_fenetre(t: C, style: u32, x: i32, y: i32, w: i32, h: i32, menu: isize) -> isize;
    safe fn w_detruire(f: isize);
    safe fn w_existe(f: isize) -> bool;
    safe fn w_montrer(f: isize, c: i32);
    safe fn w_rafraichir(f: isize);
    safe fn w_visible(f: isize) -> bool;
    safe fn w_reduite(f: isize) -> bool;
    safe fn w_premier_plan() -> isize;
    safe fn w_placer(f: isize, w: i32, h: i32, o: u32) -> bool;
    safe fn w_client(f: isize, r: &mut Rect) -> bool;
    safe fn w_vers_ecran(f: isize, p: &mut [i32; 2]);
    fn w_titrer(f: isize, t: C);
    safe fn w_titre(f: isize) -> C;
    safe fn w_invalider(f: isize);
    safe fn w_capturer(f: isize);
    safe fn w_capture() -> isize;
    safe fn w_relacher();
    safe fn w_touche(c: i32) -> i16;
    fn w_avertir(f: isize, t: C, titre: C, genre: u32) -> i32;
    safe fn w_defaut(f: isize, m: u32, w: usize, l: isize) -> isize;
    safe fn w_quitter(c: i32);
    safe fn w_prendre(a: u32, b: u32, m: &mut [isize; 4]) -> bool;
    safe fn w_distribuer(f: isize, m: u32, w: usize, l: isize);
    safe fn w_patienter(ms: u32);
    safe fn w_attendre();
    safe fn w_envoyer(f: isize, m: u32, w: usize, l: isize) -> isize;
    safe fn w_poster(f: isize, m: u32, w: usize, l: isize) -> bool;
    safe fn w_menu(barre: bool) -> isize;
    fn w_ajouter(m: isize, o: u32, id: usize, t: C);
    fn w_modifier(m: isize, id: u32, o: u32, t: C);
    safe fn w_radio(m: isize, a: u32, b: u32, c: u32, o: u32);
    safe fn w_cocher(m: isize, id: u32, o: u32);
    safe fn w_activer(m: isize, id: u32, o: u32);
    safe fn w_etat_menu(m: isize, id: u32, o: u32) -> u32;
    safe fn w_menu_de(f: isize) -> isize;
    safe fn w_sous_menu(m: isize, i: i32) -> isize;
    safe fn w_barre(f: isize);
    safe fn w_ouvrir_menu(m: isize, o: u32, x: i32, y: i32, f: isize);
    safe fn w_peindre(f: isize) -> bool;
    safe fn w_point() -> u32;
    fn w_xinput(nom: C, o: u32) -> isize;
    fn w_xinput_fonction(m: isize, nom: C) -> bool;
    safe fn w_xinput_fin(m: isize);
    safe fn w_xinput_lire(rang: u32, m: &mut EtatManette) -> bool;
    safe fn w_tic() -> u64;
    fn w_son(c: u8, a: *const i64, n: i32);
    safe fn w_son_phase(p: &mut [f32; 3]) -> bool;
    fn w_son_bloc(p: *mut f32, trames: i32);
    safe fn w_origine() -> u64;

    fn em_ouvrir(c: C, a: u32, p: u32, n: u32, o: u32, h: &mut isize) -> u32;
    safe fn em_fermer(h: isize);
    safe fn em_information(h: isize, i: &mut Information) -> bool;
    fn em_lire(h: isize, t: *mut u8, n: u32, lus: &mut u32) -> bool;
    fn em_ecrire(h: isize, t: *const u8, n: u32, ecrits: &mut u32) -> bool;
    safe fn em_vider(h: isize) -> bool;
    fn em_deplacer(a: C, b: C, o: u32) -> bool;
    fn em_supprimer(c: C);
    fn em_lier(lien: C, existant: C) -> u32;
    fn em_creer_verrou(nom: C) -> isize;
    safe fn em_attendre(h: isize, ms: u32) -> u32;
    safe fn em_relacher(h: isize);
    safe fn em_processus() -> u32;
    safe fn em_tic() -> u64;
    fn em_lire_registre(cle: C, nom: C, f: u32, v: &mut u32) -> u32;
    fn em_creer_cle(cle: C, acces: u32, h: &mut isize) -> u32;
    fn em_ecrire_registre(h: isize, nom: C, genre: u32, v: u32) -> u32;
    safe fn em_fermer_cle(h: isize);
}
fn t(s: impl AsRef<OsStr>) -> CString {
    CString::new(s.as_ref().as_bytes()).unwrap()
}
fn lu(c: C) -> &'static CStr {
    // SAFETY : le monde rend des chaînes qui vivent jusqu'à l'appel suivant.
    unsafe { CStr::from_ptr(c) }
}
fn ecrire(v: &[u64]) {
    // SAFETY : une tranche vivante.
    unsafe { w_octets(v.as_ptr().cast(), v.len() * 8) }
}

struct Flux;
impl Write for Flux {
    fn write(&mut self, o: &[u8]) -> std::io::Result<usize> {
        // SAFETY : une tranche vivante.
        unsafe { w_octets(o.as_ptr().cast(), o.len()) };
        Ok(o.len())
    }
    fn flush(&mut self) -> std::io::Result<()> {
        Ok(())
    }
}

// SAFETY, pour les deux systèmes : les chaînes et les tranches vivent pendant
// l'appel, et le monde ne les garde pas.
#[derive(Clone, Copy)]
struct Disque;
impl win32::Systeme for Disque {
    type Poignee = isize;
    fn ouvrir(&self, c: &Path, a: u32, p: u32, n: u32, o: u32) -> Result<isize, u32> {
        let mut h = -1;
        match unsafe { em_ouvrir(t(c).as_ptr(), a, p, n, o, &mut h) } {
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
    fn lire(&self, h: isize, o: &mut [u8]) -> Option<u32> {
        let mut n = 0;
        unsafe { em_lire(h, o.as_mut_ptr(), o.len() as u32, &mut n) }.then_some(n)
    }
    fn ecrire(&self, h: isize, o: &[u8]) -> Option<u32> {
        let mut n = 0;
        unsafe { em_ecrire(h, o.as_ptr(), o.len() as u32, &mut n) }.then_some(n)
    }
    fn vider(&self, h: isize) -> bool {
        em_vider(h)
    }
    fn deplacer(&self, de: &Path, vers: &Path, o: u32) -> bool {
        unsafe { em_deplacer(t(de).as_ptr(), t(vers).as_ptr(), o) }
    }
    fn supprimer(&self, c: &Path) {
        unsafe { em_supprimer(t(c).as_ptr()) }
    }
    fn lier(&self, lien: &Path, existant: &Path) -> Result<(), u32> {
        match unsafe { em_lier(t(lien).as_ptr(), t(existant).as_ptr()) } {
            0 => Ok(()),
            code => Err(code),
        }
    }
    fn creer_verrou(&self, nom: &str) -> Option<isize> {
        let h = unsafe { em_creer_verrou(t(nom).as_ptr()) };
        (h > 0).then_some(h)
    }
    fn attendre(&self, h: isize, ms: u32) -> u32 {
        em_attendre(h, ms)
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
        None
    }
    fn lire_registre(&self, cle: &str, nom: &str, f: u32) -> Option<u32> {
        let mut v = 0;
        let code = unsafe { em_lire_registre(t(cle).as_ptr(), t(nom).as_ptr(), f, &mut v) };
        (code == 0).then_some(v)
    }
    fn creer_cle(&self, cle: &str, acces: u32) -> Option<isize> {
        let mut h = 0;
        (unsafe { em_creer_cle(t(cle).as_ptr(), acces, &mut h) } == 0).then_some(h)
    }
    fn ecrire_registre(&self, h: isize, nom: &str, genre: u32, v: u32) -> bool {
        unsafe { em_ecrire_registre(h, t(nom).as_ptr(), genre, v) == 0 }
    }
    fn fermer_cle(&self, h: isize) {
        em_fermer_cle(h);
    }
}

type Procedures = Rc<RefCell<Option<Weak<dyn Procedure>>>>;
#[derive(Clone)]
struct Banc {
    gdi: FauxGdi,
    d3d: FauxD3d,
    /// Celle de la fenêtre, connue avant `WM_NCCREATE`.
    procedure: Procedures,
}
impl Banc {
    fn son(&self, c: u8, a: &[i64]) {
        unsafe { w_son(c, a.as_ptr(), a.len() as i32) }
    }
}
fn bits(x: f32) -> i64 {
    x.to_bits().into()
}
impl Systeme for Banc {
    type Gdi = FauxGdi;
    type D3d = FauxD3d;
    type Disque = Disque;
    type XInput = isize;
    fn gdi(&self) -> FauxGdi {
        self.gdi.clone()
    }
    fn d3d(&self) -> FauxD3d {
        self.d3d.clone()
    }
    fn disque(&self) -> Disque {
        Disque
    }
    fn arguments(&self) -> Vec<OsString> {
        let un = |i| OsString::from_vec(lu(w_argument(i)).to_bytes().to_vec());
        (0..w_arguments()).map(un).collect()
    }
    fn module(&self) -> Option<PathBuf> {
        let c = lu(w_module());
        (c.count_bytes() < 32768).then(|| OsStr::from_bytes(c.to_bytes()).into())
    }
    fn taille_version(&self, exe: &Path) -> u32 {
        unsafe { w_taille_version(t(exe).as_ptr()) }
    }
    fn lire_version(&self, exe: &Path, d: &mut [u8]) -> bool {
        unsafe { w_lire_version(t(exe).as_ptr(), d.as_mut_ptr(), d.len() as u32) }
    }
    fn version_fixe(&self, _: &[u8]) -> Option<VersionFixe> {
        let mut v = [0; 3];
        w_version_fixe(&mut v).then_some(VersionFixe {
            signature: v[0],
            haute: v[1],
            basse: v[2],
        })
    }
    fn maintenant(&self) -> i64 {
        w_maintenant()
    }
    fn dormir(d: Duration) {
        w_dormir(d.as_nanos() as i64);
    }
    fn sommeiller(&self, ms: u32) {
        w_sommeiller(ms);
    }
    fn hasard(&self) -> u32 {
        w_hasard()
    }
    fn creer_dossier(&self, c: &Path) -> bool {
        unsafe { w_creer_dossier(t(c).as_ptr()) }
    }
    fn compteurs(&self) -> Option<Compteurs> {
        let mut v = [0; 3];
        w_compteurs(&mut v).then_some(Compteurs {
            prive: v[0] as usize,
            residente: v[1] as usize,
            poignees: v[2] as u32,
        })
    }
    fn objets_graphiques(&self, genre: u32) -> u32 {
        w_objets(genre)
    }
    fn metrique(&self, i: i32) -> i32 {
        w_metrique(i)
    }
    fn charger_curseur(&self, nom: usize) -> isize {
        w_curseur(nom)
    }
    fn charger_icone(&self, nom: usize, x: i32, y: i32) -> isize {
        w_icone(nom, x, y)
    }
    fn enregistrer_classe(&self, c: &Classe) -> bool {
        w_classe(c.style, c.curseur, c.icone, c.petite_icone)
    }
    fn suivre_echelle_ecran(&self) {
        w_echelle();
    }
    fn ajuster_cadre(&self, r: &mut Rect, style: u32) {
        w_cadre(r, style);
    }
    fn creer_fenetre(
        &self,
        titre: &str,
        style: u32,
        [x, y]: [i32; 2],
        [w, h]: [i32; 2],
        menu: Menu,
        procedure: Weak<dyn Procedure>,
    ) -> Option<Fenetre> {
        self.procedure.replace(Some(procedure));
        LIEE.set(false);
        let f = unsafe { w_creer_fenetre(t(titre).as_ptr(), style, x, y, w, h, menu.0) };
        (f != 0).then_some(Fenetre(f))
    }
    fn detruire_fenetre(&self, f: Fenetre) {
        w_detruire(f.0);
    }
    fn est_fenetre(&self, f: Fenetre) -> bool {
        w_existe(f.0)
    }
    fn montrer(&self, f: Fenetre, comment: i32) {
        w_montrer(f.0, comment);
    }
    fn rafraichir(&self, f: Fenetre) {
        w_rafraichir(f.0);
    }
    fn est_visible(&self, f: Fenetre) -> bool {
        w_visible(f.0)
    }
    fn est_reduite(&self, f: Fenetre) -> bool {
        w_reduite(f.0)
    }
    fn premier_plan(&self) -> Fenetre {
        Fenetre(w_premier_plan())
    }
    fn placer(&self, f: Fenetre, [w, h]: [i32; 2], o: u32) -> bool {
        w_placer(f.0, w, h, o)
    }
    fn zone_cliente(&self, f: Fenetre) -> Option<Rect> {
        let mut r = Rect::default();
        w_client(f.0, &mut r).then_some(r)
    }
    fn vers_ecran(&self, f: Fenetre, mut p: [i32; 2]) -> [i32; 2] {
        w_vers_ecran(f.0, &mut p);
        p
    }
    fn titrer(&self, f: Fenetre, titre: &str) {
        unsafe { w_titrer(f.0, t(titre).as_ptr()) }
    }
    fn lire_titre(&self, f: Fenetre) -> String {
        lu(w_titre(f.0))
            .to_string_lossy()
            .chars()
            .take(511)
            .collect()
    }
    fn invalider(&self, f: Fenetre) {
        w_invalider(f.0);
    }
    fn capturer(&self, f: Fenetre) {
        w_capturer(f.0);
    }
    fn capture(&self) -> Fenetre {
        Fenetre(w_capture())
    }
    fn relacher_capture(&self) {
        w_relacher();
    }
    fn touche(&self, c: i32) -> i16 {
        w_touche(c)
    }
    fn avertir(&self, f: Fenetre, texte: &str, titre: &str, genre: u32) -> i32 {
        unsafe { w_avertir(f.0, t(texte).as_ptr(), t(titre).as_ptr(), genre) }
    }
    /// Ce qu'écrit la bibliothèque C++ du Mac.
    fn message_systeme(&self, code: i32) -> Vec<u8> {
        format!("Unknown error {code}").into_bytes()
    }
    fn avertir_octets(&self, texte: &[u8], titre: &str, genre: u32) {
        unsafe {
            w_avertir(
                0,
                t(OsStr::from_bytes(texte)).as_ptr(),
                t(titre).as_ptr(),
                genre,
            )
        };
    }
    fn traiter_par_defaut(&self, f: Fenetre, m: u32, w: usize, l: isize) -> isize {
        w_defaut(f.0, m, w, l)
    }
    fn etendre_suivi(&self, lp: isize, taille: [i32; 2]) {
        // SAFETY : le monde passe l'adresse de deux entiers.
        unsafe { *(lp as *mut [i32; 2]) = taille }
    }
    fn quitter(&self, code: i32) {
        w_quitter(code);
    }
    fn prendre_message(&self, [a, b]: [u32; 2]) -> Option<Message> {
        let mut m = [0; 4];
        w_prendre(a, b, &mut m).then_some(Message {
            fenetre: m[0],
            message: m[1] as u32,
            wp: m[2] as usize,
            lp: m[3],
            ..Message::default()
        })
    }
    fn distribuer(&self, m: &Message) {
        w_distribuer(m.fenetre, m.message, m.wp, m.lp);
    }
    fn patienter(&self, ms: u32) {
        w_patienter(ms);
    }
    fn attendre_message(&self) {
        w_attendre();
    }
    fn envoyer(&self, f: Fenetre, m: u32, w: usize, l: isize) -> isize {
        w_envoyer(f.0, m, w, l)
    }
    fn poster(&self, f: Fenetre, m: u32, w: usize, l: isize) -> bool {
        w_poster(f.0, m, w, l)
    }
    fn creer_menu(&self) -> Menu {
        Menu(w_menu(true))
    }
    fn creer_sous_menu(&self) -> Menu {
        Menu(w_menu(false))
    }
    fn ajouter_ligne(&self, m: Menu, o: u32, id: usize, texte: Option<&str>) {
        let texte = texte.map(t);
        let p = texte.as_ref().map_or(std::ptr::null(), |t| t.as_ptr());
        unsafe { w_ajouter(m.0, o, id, p) }
    }
    fn modifier_ligne(&self, m: Menu, id: i32, o: u32, texte: &str) {
        unsafe { w_modifier(m.0, id as u32, o, t(texte).as_ptr()) }
    }
    fn cocher_parmi(&self, m: Menu, [a, b]: [i32; 2], choix: i32) {
        w_radio(m.0, a as u32, b as u32, choix as u32, MF_BYCOMMAND);
    }
    fn cocher(&self, m: Menu, id: i32, o: u32) {
        w_cocher(m.0, id as u32, o);
    }
    fn activer(&self, m: Menu, id: i32, o: u32) {
        w_activer(m.0, id as u32, o);
    }
    fn etat_ligne(&self, m: Menu, id: i32) -> u32 {
        w_etat_menu(m.0, id as u32, MF_BYCOMMAND)
    }
    fn menu_de(&self, f: Fenetre) -> Menu {
        Menu(w_menu_de(f.0))
    }
    fn sous_menu(&self, m: Menu, rang: i32) -> Menu {
        Menu(w_sous_menu(m.0, rang))
    }
    fn retracer_menu(&self, f: Fenetre) {
        w_barre(f.0);
    }
    fn ouvrir_menu(&self, m: Menu, o: u32, [x, y]: [i32; 2], f: Fenetre) {
        w_ouvrir_menu(m.0, o, x, y, f.0);
    }
    fn peindre(&self, f: Fenetre, tracer: &mut dyn FnMut(Poignee)) {
        self.gdi.peindre(w_peindre(f.0), tracer);
    }
    fn image_compatible(&self, dc: Poignee, w: i32, h: i32) -> Poignee {
        self.gdi.image_compatible(dc, w, h)
    }
    fn copier_image(&self, vers: Poignee, taille: [i32; 2], de: Poignee) {
        self.gdi.copier_image(vers, taille, de);
    }
    fn lire_point(&self, dc: Poignee, x: i32, y: i32) -> u32 {
        self.gdi.lire_point(dc, x, y);
        w_point()
    }
    fn charger_xinput(&self, dll: &str) -> Option<isize> {
        let m = unsafe { w_xinput(t(dll).as_ptr(), 0x800) };
        if m == 0 {
            return None;
        }
        if unsafe { w_xinput_fonction(m, t("XInputGetState").as_ptr()) } {
            return Some(m);
        }
        w_xinput_fin(m);
        None
    }
    fn liberer_xinput(&self, x: isize) {
        w_xinput_fin(x);
    }
    fn lire_xinput(&self, _: &isize, rang: u32) -> Option<EtatManette> {
        let mut e = EtatManette::default();
        w_xinput_lire(rang, &mut e).then_some(e)
    }
    fn tic(&self) -> u64 {
        w_tic()
    }
    fn son_ouvrir(&self) {
        self.son(0, &[]);
    }
    fn son_fermer(&self) {
        self.son(1, &[]);
    }
    fn son_demarrer(&self) {
        self.son(9, &[]);
    }
    fn son_arreter(&self) {
        self.son(10, &[]);
    }
    fn son_melanger(&self, sortie: &mut [f32]) {
        unsafe { w_son_bloc(sortie.as_mut_ptr(), sortie.len() as i32 / 2) }
    }
    fn son_volumes(&self, effets: f32, musique: f32) {
        self.son(2, &[bits(effets), bits(musique)]);
    }
    fn son_ambiance(&self, en_jeu: bool, turbo: bool, vies: i32, arcade: i32) {
        self.son(
            3,
            &[en_jeu.into(), turbo.into(), vies.into(), arcade.into()],
        );
    }
    fn son_filtre(&self, dose: f32, capsule: GenreBonus, variante: Variante, confort: bool) {
        self.son(
            4,
            &[bits(dose), capsule as i64, variante as i64, confort.into()],
        );
    }
    fn son_voyage(&self, c: CapSonore) {
        self.son(
            5,
            &[
                c.actif.into(),
                c.cibles.into(),
                c.etape.into(),
                c.arrivee.into(),
                c.turbo.into(),
                c.inverse.into(),
                c.polarite.into(),
            ],
        );
    }
    fn son_infini(&self, atelier: i32) {
        self.son(6, &[atelier.into()]);
    }
    fn son_lancer(&self) {
        self.son(7, &[]);
    }
    fn son_pas(&self, jeu: &Partie, turbo: bool) {
        self.son(8, &[jeu.etat().tick, turbo.into()]);
    }
    fn son_phase(&self) -> PhaseMusicale {
        let mut p = [0.; 3];
        let audible = w_son_phase(&mut p);
        PhaseMusicale {
            temps: p[0],
            mesure: p[1],
            basses: p[2],
            audible,
        }
    }
}

// --- Ce que le monde demande ------------------------------------------------
#[repr(C)]
struct ReglagesFaux {
    photo: i32,
    panne_photo: i32,
    panne_image: i32,
    panne_contexte: i32,
    sans_materiel: i32,
    sans_warp: i32,
    distant: i32,
}
type App = Application<Banc>;
thread_local! {
    static BANC: Banc = {
        fixer_graines(w_origine());
        Banc {
            gdi: FauxGdi::new(Box::new(Flux)),
            d3d: FauxD3d::nouveau(Box::new(Flux)),
            procedure: Rc::default(),
        }
    };
    static LIEE: std::cell::Cell<bool> = const { std::cell::Cell::new(false) };
    static SEULE: RefCell<Option<Rc<App>>> = const { RefCell::new(None) };
}
fn banc() -> Banc {
    BANC.with(Clone::clone)
}
fn procedure() -> Option<Rc<dyn Procedure>> {
    banc().procedure.borrow().as_ref().and_then(Weak::upgrade)
}
/// L'application de la fenêtre. Le banc n'en crée que de ce type.
fn app() -> Option<Rc<App>> {
    let p = procedure().filter(|_| LIEE.get())?;
    // SAFETY : seul `Application<Banc>` met en œuvre `Procedure` ici.
    Some(unsafe { Rc::from_raw(Rc::into_raw(p).cast::<App>()) })
}
#[unsafe(no_mangle)]
extern "C" fn c_regler(r: &ReglagesFaux) {
    let b = banc();
    b.gdi.monde(|m| {
        m.reglages.largeur_photo = if r.photo != 0 { 1100 } else { 0 };
        m.reglages.hauteur_photo = match r.photo {
            0 => 0,
            2 => 691,
            _ => 690,
        };
        m.reglages.statut_photo = r.panne_photo;
        m.reglages.panne_image = r.panne_image != 0;
        m.reglages.panne_contexte = r.panne_contexte != 0;
    });
    b.d3d.regler(|d| {
        d.sans_materiel = r.sans_materiel != 0;
        d.sans_warp = r.sans_warp != 0;
        d.adaptateur.flags = u32::from(r.distant != 0);
    });
}
#[unsafe(no_mangle)]
extern "C" fn c_principal(montrer: i32) -> i32 {
    principal(&banc(), montrer)
}
#[unsafe(no_mangle)]
extern "C" fn c_procedure(f: isize, m: u32, w: usize, l: isize) -> isize {
    let b = banc();
    let Some(p) = procedure() else {
        return b.traiter_par_defaut(Fenetre(f), m, w, l);
    };
    if m == 0x81 {
        LIEE.set(true);
        p.lier(Fenetre(f));
    }
    if !LIEE.get() {
        return b.traiter_par_defaut(Fenetre(f), m, w, l);
    }
    p.traiter(Fenetre(f), m, w, l)
}
#[unsafe(no_mangle)]
extern "C" fn c_releve() {
    if let Some(a) = app() {
        ecrire(&a.releve());
    }
}
#[unsafe(no_mangle)]
extern "C" fn c_file_occupee() -> bool {
    app().is_some_and(|a| a.file_occupee())
}
#[unsafe(no_mangle)]
extern "C" fn c_ancien_voyage() -> u64 {
    let Some(a) = app() else { return 0 };
    let jeu = a.jeu.borrow();
    let ancien = jeu.voyage_long() && jeu.point_voyage_loot().is_none() && a.actif.get();
    let point = a.point.get().filter(|_| ancien);
    point.map_or(0, |p| 1 + p.tick as u64 * 1000 + p.section as u64)
}
#[unsafe(no_mangle)]
extern "C" fn c_coller() {
    if let Some(a) = app() {
        a.jeu.borrow_mut().etat_mut().glue_arm_time = 9.;
    }
}
#[unsafe(no_mangle)]
extern "C" fn c_truquer(quoi: i32, valeur: f64) {
    let Some(a) = app() else { return };
    let mut jeu = a.jeu.borrow_mut();
    let e = jeu.etat_mut();
    match quoi {
        0 => e.travel = valeur,
        1 => {
            e.lives = 1;
            e.ball = [-e.paddle[0], -e.paddle[1]];
            e.ball_depth = 1.;
            e.ball_depth_velocity = valeur as f32;
        }
        2 => {
            let tick = e.tick;
            jeu.dater_choc(tick);
        }
        3 => {
            let mut section = jeu.section().clone();
            section.portes.iter_mut().for_each(|p| p.trous.clear());
            for o in &mut section.obstacles {
                (o.x, o.y, o.largeur, o.hauteur) = (0., 0., 900., 900.);
            }
            jeu.remplacer_section(section);
        }
        _ => {}
    }
}
#[unsafe(no_mangle)]
extern "C" fn c_piloter(xy: &mut [f64; 2], etat: &mut [i32; 5]) {
    let Some(a) = app() else { return };
    let j = a.jeu.borrow();
    let c = j.pilote();
    *xy = [(1. + f64::from(c.x)) * 0.5, (1. - f64::from(c.y)) * 0.5];
    let suite = a.suite_v3.get() != 0;
    *etat = [
        j.etat().ball_stuck,
        j.perdu(),
        j.victoire(),
        a.actif.get(),
        suite,
    ]
    .map(i32::from);
}
fn tenter(f: impl FnOnce() -> Result<(), Echec>) -> bool {
    match f() {
        Ok(()) => true,
        Err(e) => {
            banc().avertir_octets(e.to_string().as_bytes(), "seule", 0);
            false
        }
    }
}
fn seule<R>(f: impl FnOnce(&App) -> R) -> R {
    let a = SEULE.with_borrow(Clone::clone).expect("application seule");
    f(&a)
}
/// # Safety
/// `sauve` est une chaîne C.
#[unsafe(no_mangle)]
unsafe extern "C" fn c_creer(
    sauve: C,
    produit: bool,
    essai: bool,
    graine: u64,
    lent: bool,
) -> bool {
    let sauve = PathBuf::from(OsStr::from_bytes(
        unsafe { CStr::from_ptr(sauve) }.to_bytes(),
    ));
    tenter(|| {
        let a = Rc::new(Application::new(banc(), &sauve, produit)?);
        a.taille_capture.set(essai);
        a.graine_recette.set(graine);
        a.controle_reprise.set(lent);
        SEULE.set(Some(a.clone()));
        creer_fenetre(&a).map(|_| ())
    })
}
#[unsafe(no_mangle)]
extern "C" fn c_pad(m: &EtatManette, source: u32, active: bool) {
    seule(|a| a.router_pad(m, source, active));
}
#[unsafe(no_mangle)]
extern "C" fn c_pas() -> bool {
    seule(Application::pas)
}
#[unsafe(no_mangle)]
extern "C" fn c_dessiner(
    ecoule: f32,
    cockpit: bool,
    presenter: bool,
    ferrures: bool,
    warp: bool,
) -> bool {
    tenter(|| {
        seule(|a| {
            if a.sans_rendu() {
                a.creer_rendu(a.fenetre.get(), warp)?;
            }
            a.dessiner(ecoule, cockpit, presenter, ferrures)
        })
    })
}
#[unsafe(no_mangle)]
extern "C" fn c_avancer() {
    seule(Application::avancer_attente_v3);
}
#[unsafe(no_mangle)]
extern "C" fn c_point() {
    seule(Application::afficher_titre_vol);
}
#[unsafe(no_mangle)]
extern "C" fn c_capsule(genre: i32) {
    if let Some((genre, _)) = GenreBonus::TOUS.get(genre as usize) {
        seule(|a| a.effets.borrow_mut().bonus(*genre));
    }
}
#[unsafe(no_mangle)]
extern "C" fn c_fin() {
    if let Some(a) = SEULE.take() {
        let f = a.fenetre.get();
        if w_existe(f.0) {
            w_detruire(f.0);
        }
    }
    banc().procedure.take();
    LIEE.set(false);
}
