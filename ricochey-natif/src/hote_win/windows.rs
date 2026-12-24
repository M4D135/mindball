//! Le vrai Windows : chaque méthode de [`Systeme`] est l'appel du même nom,
//! sans rien d'autre. Seul endroit de l'application où l'on parle au système.
use super::systeme::{self as noms, *};
use crate::menu_win::gdi::{Poignee, Rect};
use crate::menu_win::gdi_win::GdiWindows;
use crate::rendu_dx::d3d_win::Direct3dWindows;
use ricochey::depot::win32::Systeme as _;
use ricochey::depot_win::Systeme as Disque;
use ricochey::partie::Partie;
use ricochey::sortie::Source;
use ricochey::son::{Lecteur, PhaseMusicale, Son, Variante};
use ricochey::types::GenreBonus;
use std::cell::{Cell, RefCell};
use std::ffi::{OsString, c_void};
use std::hash::{BuildHasher, RandomState};
use std::os::windows::ffi::OsStringExt;
use std::path::{Path, PathBuf};
use std::rc::{Rc, Weak};
use std::sync::OnceLock;
use std::time::{Duration, Instant};
use windows::Win32::Foundation::{
    FreeLibrary, HANDLE, HINSTANCE, HLOCAL, HMODULE, HWND, LPARAM, LRESULT, LocalFree, POINT, RECT,
    WPARAM,
};
use windows::Win32::Graphics::Gdi as g;
use windows::Win32::Storage::FileSystem::{
    CreateDirectoryW, GetFileVersionInfoSizeW, GetFileVersionInfoW, VS_FIXEDFILEINFO,
    VerQueryValueW,
};
use windows::Win32::System::Diagnostics::Debug::{
    FORMAT_MESSAGE_FROM_SYSTEM, FORMAT_MESSAGE_IGNORE_INSERTS, FormatMessageA,
};
use windows::Win32::System::Environment::GetCommandLineW;
use windows::Win32::System::LibraryLoader::{
    GetModuleFileNameW, GetModuleHandleW, GetProcAddress, LOAD_LIBRARY_SEARCH_SYSTEM32,
    LoadLibraryExW,
};
use windows::Win32::System::ProcessStatus::{
    GetProcessMemoryInfo, PROCESS_MEMORY_COUNTERS, PROCESS_MEMORY_COUNTERS_EX,
};
use windows::Win32::System::SystemServices::{MK_LBUTTON, MK_RBUTTON};
use windows::Win32::System::Threading::{
    GET_GUI_RESOURCES_FLAGS, GR_GDIOBJECTS, GR_USEROBJECTS, GetCurrentProcess, GetGuiResources,
    GetProcessHandleCount, GetStartupInfoW, STARTF_USESHOWWINDOW, STARTUPINFOW, Sleep,
};
use windows::Win32::UI::Input::KeyboardAndMouse as k;
use windows::Win32::UI::Shell::CommandLineToArgvW;
use windows::Win32::UI::WindowsAndMessaging as w;
use windows::core::{HSTRING, PCSTR, PCWSTR, s, w as large};

// Les nombres de `systeme` sont ceux de Windows.
const _: () = {
    assert!(noms::WM_DESTROY == w::WM_DESTROY && noms::WM_SIZE == w::WM_SIZE);
    assert!(noms::WM_KILLFOCUS == w::WM_KILLFOCUS && noms::WM_PAINT == w::WM_PAINT);
    assert!(noms::WM_CLOSE == w::WM_CLOSE && noms::WM_QUIT == w::WM_QUIT);
    assert!(noms::WM_ERASEBKGND == w::WM_ERASEBKGND);
    assert!(noms::WM_GETMINMAXINFO == w::WM_GETMINMAXINFO);
    assert!(noms::WM_KEYDOWN == w::WM_KEYDOWN && noms::WM_KEYUP == w::WM_KEYUP);
    assert!(noms::WM_COMMAND == w::WM_COMMAND && noms::WM_MOUSEMOVE == w::WM_MOUSEMOVE);
    assert!(noms::WM_MOUSEFIRST == w::WM_MOUSEFIRST && noms::WM_MOUSELAST == w::WM_MOUSELAST);
    assert!(noms::WM_LBUTTONDOWN == w::WM_LBUTTONDOWN && noms::WM_LBUTTONUP == w::WM_LBUTTONUP);
    assert!(noms::WM_RBUTTONDOWN == w::WM_RBUTTONDOWN && noms::WM_RBUTTONUP == w::WM_RBUTTONUP);
    assert!(noms::WM_CAPTURECHANGED == w::WM_CAPTURECHANGED);
    assert!(noms::WM_PRINTCLIENT == w::WM_PRINTCLIENT);
    assert!(noms::VK_TAB == k::VK_TAB.0 as usize && noms::VK_RETURN == k::VK_RETURN.0 as usize);
    assert!(noms::VK_SHIFT == k::VK_SHIFT.0 as i32 && noms::VK_ESCAPE == k::VK_ESCAPE.0 as usize);
    assert!(noms::VK_SPACE == k::VK_SPACE.0 as usize && noms::VK_LEFT == k::VK_LEFT.0 as usize);
    assert!(noms::VK_UP == k::VK_UP.0 as usize && noms::VK_RIGHT == k::VK_RIGHT.0 as usize);
    assert!(noms::VK_DOWN == k::VK_DOWN.0 as usize);
    assert!(noms::MK_LBUTTON == MK_LBUTTON.0 as usize && noms::MK_RBUTTON == MK_RBUTTON.0 as usize);
    assert!(noms::MF_STRING == w::MF_STRING.0 && noms::MF_ENABLED == w::MF_ENABLED.0);
    assert!(noms::MF_UNCHECKED == w::MF_UNCHECKED.0 && noms::MF_BYCOMMAND == w::MF_BYCOMMAND.0);
    assert!(noms::MF_GRAYED == w::MF_GRAYED.0 && noms::MF_CHECKED == w::MF_CHECKED.0);
    assert!(noms::MF_POPUP == w::MF_POPUP.0 && noms::MF_SEPARATOR == w::MF_SEPARATOR.0);
    assert!(noms::TPM_LEFTALIGN == w::TPM_LEFTALIGN.0);
    assert!(noms::TPM_RIGHTBUTTON == w::TPM_RIGHTBUTTON.0);
    assert!(noms::MB_OK == w::MB_OK.0 && noms::MB_YESNO == w::MB_YESNO.0);
    assert!(noms::MB_ICONERROR == w::MB_ICONERROR.0);
    assert!(noms::MB_ICONQUESTION == w::MB_ICONQUESTION.0);
    assert!(noms::MB_ICONWARNING == w::MB_ICONWARNING.0);
    assert!(noms::MB_ICONINFORMATION == w::MB_ICONINFORMATION.0);
    assert!(noms::MB_DEFBUTTON2 == w::MB_DEFBUTTON2.0 && noms::IDYES == w::IDYES.0);
    assert!(noms::CS_VREDRAW == w::CS_VREDRAW.0 && noms::CS_HREDRAW == w::CS_HREDRAW.0);
    assert!(noms::WS_OVERLAPPEDWINDOW == w::WS_OVERLAPPEDWINDOW.0);
    assert!(noms::CW_USEDEFAULT == w::CW_USEDEFAULT);
    assert!(noms::SM_CXICON == w::SM_CXICON.0 && noms::SM_CYICON == w::SM_CYICON.0);
    assert!(noms::SM_CXSMICON == w::SM_CXSMICON.0 && noms::SM_CYSMICON == w::SM_CYSMICON.0);
    assert!(noms::SWP_NOMOVE == w::SWP_NOMOVE.0 && noms::SWP_NOZORDER == w::SWP_NOZORDER.0);
    assert!(noms::SWP_NOACTIVATE == w::SWP_NOACTIVATE.0);
    assert!(noms::SIZE_RESTORED == w::SIZE_RESTORED as usize);
    assert!(noms::SIZE_MINIMIZED == w::SIZE_MINIMIZED as usize);
    assert!(noms::SRCCOPY == g::SRCCOPY.0 && noms::CLR_INVALID == g::CLR_INVALID);
    assert!(noms::PRF_CLIENT == w::PRF_CLIENT as isize);
    assert!(noms::GR_GDIOBJECTS == GR_GDIOBJECTS.0 && noms::GR_USEROBJECTS == GR_USEROBJECTS.0);
};

const NOM_FENETRE: PCWSTR = large!("RicocheyVoyageC1");
/// Lettres du plus long chemin de Windows.
const CHEMIN: usize = 32768;

thread_local! {
    /// La procédure de l'unique fenêtre, sur le fil qui la crée.
    static PROCEDURE: RefCell<Option<Weak<dyn Procedure>>> = const { RefCell::new(None) };
    /// La fenêtre une fois liée à l'application, zéro avant `WM_NCCREATE`.
    static LIEE: Cell<isize> = const { Cell::new(0) };
}

// SAFETY, pour tout le module : les chaînes larges se terminent par zéro et
// vivent pendant l'appel ; les poignées viennent du système, qui refuse sans
// rien lire celles qu'il ne connaît plus ; les pointeurs passés désignent des
// valeurs locales de la taille annoncée.
unsafe extern "system" fn rappel(h: HWND, m: u32, wp: WPARAM, lp: LPARAM) -> LRESULT {
    let procedure = PROCEDURE.with_borrow(|p| p.as_ref().and_then(Weak::upgrade));
    if m == w::WM_NCCREATE
        && let Some(p) = &procedure
    {
        LIEE.set(h.0);
        p.lier(Fenetre(h.0));
    }
    let defaut = || unsafe { w::DefWindowProcW(h, m, wp, lp) };
    let Some(p) = procedure.filter(|_| LIEE.get() == h.0) else {
        return defaut();
    };
    // Un autre programme peut envoyer une commande pendant que Direct3D
    // dessine et rappelle la fenêtre. L'original détruirait alors le moteur
    // en plein appel ; ici la commande attend son tour.
    let commande = matches!(
        m,
        w::WM_COMMAND
            | w::WM_CLOSE
            | w::WM_KEYDOWN
            | w::WM_KEYUP
            | w::WM_LBUTTONDOWN
            | w::WM_RBUTTONDOWN
    );
    if commande && p.en_dessin() {
        let _ = unsafe { w::PostMessageW(h, m, wp, lp) };
        return LRESULT(0);
    }
    let r = p.traiter(Fenetre(h.0), m, wp.0, lp.0);
    if m == w::WM_NCDESTROY {
        LIEE.set(0);
    }
    LRESULT(r)
}

/// Bibliothèque XInput et sa fonction.
pub struct Bibliotheque {
    module: HMODULE,
    lire: unsafe extern "system" fn(u32, *mut EtatXInput) -> u32,
}
/// `XINPUT_STATE`.
#[repr(C)]
#[derive(Default)]
struct EtatXInput {
    paquet: u32,
    manette: EtatManette,
}
struct Sono {
    son: Son,
    /// Sans périphérique, l'essai d'endurance lit lui-même le mélange.
    lecteur: Option<Lecteur>,
}

#[derive(Clone)]
pub struct Windows {
    sono: Rc<RefCell<Sono>>,
}
impl Default for Windows {
    fn default() -> Self {
        Self {
            sono: Rc::new(RefCell::new(Sono {
                son: Son::new(),
                lecteur: None,
            })),
        }
    }
}
impl Windows {
    /// `nCmdShow`, comme le calcule l'entrée de MinGW.
    pub fn montrer() -> i32 {
        let mut i = STARTUPINFOW::default();
        unsafe { GetStartupInfoW(&mut i) };
        if i.dwFlags.contains(STARTF_USESHOWWINDOW) {
            i.wShowWindow.into()
        } else {
            w::SW_SHOWDEFAULT.0
        }
    }
    fn son<R>(&self, f: impl FnOnce(&mut Son) -> R) -> R {
        f(&mut self.sono.borrow_mut().son)
    }
}
fn h(f: Fenetre) -> HWND {
    HWND(f.0)
}
fn hm(m: Menu) -> w::HMENU {
    w::HMENU(m.0)
}
fn chaine(texte: &str) -> HSTRING {
    HSTRING::from(texte)
}
fn chemin(c: &Path) -> HSTRING {
    HSTRING::from(c.as_os_str())
}
fn programme() -> HINSTANCE {
    unsafe { GetModuleHandleW(None) }.map_or(HINSTANCE(0), |m| HINSTANCE(m.0))
}
fn rect(r: RECT) -> Rect {
    Rect {
        gauche: r.left,
        haut: r.top,
        droite: r.right,
        bas: r.bottom,
    }
}
fn ressource(nom: usize) -> PCWSTR {
    PCWSTR(nom as *const u16)
}

impl Systeme for Windows {
    type Gdi = GdiWindows;
    type D3d = Direct3dWindows;
    type Disque = Disque;
    type XInput = Bibliotheque;

    fn gdi(&self) -> GdiWindows {
        GdiWindows
    }
    fn d3d(&self) -> Direct3dWindows {
        Direct3dWindows
    }
    fn disque(&self) -> Disque {
        Disque
    }

    fn arguments(&self) -> Vec<OsString> {
        let mut n = 0;
        let mots = unsafe { CommandLineToArgvW(GetCommandLineW(), &mut n) };
        if mots.is_null() {
            return Vec::new();
        }
        let lire = |i| OsString::from_wide(unsafe { (*mots.add(i)).as_wide() });
        let arguments = (0..usize::try_from(n).unwrap_or(0)).map(lire).collect();
        unsafe { LocalFree(HLOCAL(mots.cast())) };
        arguments
    }
    fn module(&self) -> Option<PathBuf> {
        let mut nom = vec![0; CHEMIN];
        let n = unsafe { GetModuleFileNameW(None, &mut nom) } as usize;
        (n != 0 && n < CHEMIN).then(|| OsString::from_wide(&nom[..n]).into())
    }
    fn taille_version(&self, exe: &Path) -> u32 {
        unsafe { GetFileVersionInfoSizeW(&chemin(exe), Some(&mut 0)) }
    }
    fn lire_version(&self, exe: &Path, donnees: &mut [u8]) -> bool {
        let (place, n) = (donnees.as_mut_ptr().cast(), donnees.len() as u32);
        unsafe { GetFileVersionInfoW(&chemin(exe), 0, n, place) }.is_ok()
    }
    fn version_fixe(&self, donnees: &[u8]) -> Option<VersionFixe> {
        let (mut brut, mut lu) = (std::ptr::null_mut::<c_void>(), 0);
        let trouvee =
            unsafe { VerQueryValueW(donnees.as_ptr().cast(), large!("\\"), &mut brut, &mut lu) };
        if !trouvee.as_bool() || (lu as usize) < size_of::<VS_FIXEDFILEINFO>() || brut.is_null() {
            return None;
        }
        // SAFETY : Windows rend l'adresse d'une structure entière dans `donnees`.
        let v = unsafe { brut.cast::<VS_FIXEDFILEINFO>().read_unaligned() };
        Some(VersionFixe {
            signature: v.dwSignature,
            haute: v.dwProductVersionMS,
            basse: v.dwProductVersionLS,
        })
    }
    fn maintenant(&self) -> i64 {
        static DEPART: OnceLock<Instant> = OnceLock::new();
        DEPART.get_or_init(Instant::now).elapsed().as_nanos() as i64
    }
    fn dormir(duree: Duration) {
        std::thread::sleep(duree);
    }
    fn sommeiller(&self, ms: u32) {
        unsafe { Sleep(ms) }
    }
    fn hasard(&self) -> u32 {
        // Les clés de RandomState viennent du système.
        RandomState::new().hash_one(0u64) as u32
    }
    fn creer_dossier(&self, c: &Path) -> bool {
        unsafe { CreateDirectoryW(&chemin(c), None) }.is_ok()
    }
    fn compteurs(&self) -> Option<Compteurs> {
        let taille = size_of::<PROCESS_MEMORY_COUNTERS_EX>() as u32;
        let mut m = PROCESS_MEMORY_COUNTERS_EX {
            cb: taille,
            ..Default::default()
        };
        let mut poignees = 0;
        unsafe {
            let p = GetCurrentProcess();
            let place = (&raw mut m).cast::<PROCESS_MEMORY_COUNTERS>();
            GetProcessMemoryInfo(p, place, taille).ok()?;
            GetProcessHandleCount(p, &mut poignees).ok()?;
        }
        Some(Compteurs {
            prive: m.PrivateUsage,
            residente: m.WorkingSetSize,
            poignees,
        })
    }
    fn objets_graphiques(&self, genre: u32) -> u32 {
        unsafe { GetGuiResources(GetCurrentProcess(), GET_GUI_RESOURCES_FLAGS(genre)) }
    }
    /// Texte de Windows dans la page de codes du système, fins de ligne ôtées,
    /// comme `std::system_category` de la libc++ de MinGW.
    fn message_systeme(&self, code: i32) -> Vec<u8> {
        let mut texte = vec![0; 4096];
        let options = FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
        let place = windows::core::PSTR(texte.as_mut_ptr());
        let taille = texte.len() as u32;
        let n = unsafe { FormatMessageA(options, None, code as u32, 0, place, taille, None) };
        texte.truncate(n as usize);
        while texte.last().is_some_and(|c| b"\r\n ".contains(c)) {
            texte.pop();
        }
        if texte.is_empty() {
            texte.extend(b"Unknown error");
        }
        texte
    }

    fn metrique(&self, i: i32) -> i32 {
        unsafe { w::GetSystemMetrics(w::SYSTEM_METRICS_INDEX(i)) }
    }
    fn charger_curseur(&self, nom: usize) -> isize {
        unsafe { w::LoadCursorW(None, ressource(nom)) }.map_or(0, |c| c.0)
    }
    fn charger_icone(&self, nom: usize, x: i32, y: i32) -> isize {
        let (genre, partagee) = (w::IMAGE_ICON, w::LR_SHARED);
        unsafe { w::LoadImageW(programme(), ressource(nom), genre, x, y, partagee) }
            .map_or(0, |i| i.0)
    }
    fn enregistrer_classe(&self, c: &Classe) -> bool {
        let classe = w::WNDCLASSEXW {
            cbSize: size_of::<w::WNDCLASSEXW>() as u32,
            style: w::WNDCLASS_STYLES(c.style),
            lpfnWndProc: Some(rappel),
            hInstance: programme(),
            hIcon: w::HICON(c.icone),
            hCursor: w::HCURSOR(c.curseur),
            lpszClassName: NOM_FENETRE,
            hIconSm: w::HICON(c.petite_icone),
            ..Default::default()
        };
        unsafe { w::RegisterClassExW(&classe) != 0 }
    }
    fn suivre_echelle_ecran(&self) {
        let _ = unsafe { w::SetProcessDPIAware() };
    }
    fn ajuster_cadre(&self, r: &mut Rect, style: u32) {
        let mut cadre = RECT {
            left: r.gauche,
            top: r.haut,
            right: r.droite,
            bottom: r.bas,
        };
        let _ = unsafe { w::AdjustWindowRect(&mut cadre, w::WINDOW_STYLE(style), true) };
        *r = rect(cadre);
    }
    fn creer_fenetre(
        &self,
        titre: &str,
        style: u32,
        [x, y]: [i32; 2],
        [largeur, hauteur]: [i32; 2],
        menu: Menu,
        procedure: Weak<dyn Procedure>,
    ) -> Option<Fenetre> {
        PROCEDURE.set(Some(procedure));
        LIEE.set(0);
        let f = unsafe {
            w::CreateWindowExW(
                w::WINDOW_EX_STYLE(0),
                NOM_FENETRE,
                &chaine(titre),
                w::WINDOW_STYLE(style),
                x,
                y,
                largeur,
                hauteur,
                None,
                hm(menu),
                programme(),
                None,
            )
        };
        (f.0 != 0).then_some(Fenetre(f.0))
    }
    fn detruire_fenetre(&self, f: Fenetre) {
        let _ = unsafe { w::DestroyWindow(h(f)) };
    }
    fn est_fenetre(&self, f: Fenetre) -> bool {
        unsafe { w::IsWindow(h(f)) }.as_bool()
    }
    fn montrer(&self, f: Fenetre, comment: i32) {
        let _ = unsafe { w::ShowWindow(h(f), w::SHOW_WINDOW_CMD(comment)) };
    }
    fn rafraichir(&self, f: Fenetre) {
        let _ = unsafe { g::UpdateWindow(h(f)) };
    }
    fn est_visible(&self, f: Fenetre) -> bool {
        unsafe { w::IsWindowVisible(h(f)) }.as_bool()
    }
    fn est_reduite(&self, f: Fenetre) -> bool {
        unsafe { w::IsIconic(h(f)) }.as_bool()
    }
    fn premier_plan(&self) -> Fenetre {
        Fenetre(unsafe { w::GetForegroundWindow() }.0)
    }
    fn placer(&self, f: Fenetre, [x, y]: [i32; 2], drapeaux: u32) -> bool {
        let drapeaux = w::SET_WINDOW_POS_FLAGS(drapeaux);
        unsafe { w::SetWindowPos(h(f), None, 0, 0, x, y, drapeaux) }.is_ok()
    }
    fn zone_cliente(&self, f: Fenetre) -> Option<Rect> {
        let mut r = RECT::default();
        unsafe { w::GetClientRect(h(f), &mut r) }.ok()?;
        Some(rect(r))
    }
    fn vers_ecran(&self, f: Fenetre, [x, y]: [i32; 2]) -> [i32; 2] {
        let mut p = POINT { x, y };
        let _ = unsafe { g::ClientToScreen(h(f), &mut p) };
        [p.x, p.y]
    }
    fn titrer(&self, f: Fenetre, titre: &str) {
        let _ = unsafe { w::SetWindowTextW(h(f), &chaine(titre)) };
    }
    fn lire_titre(&self, f: Fenetre) -> String {
        let mut texte = [0; 512];
        let n = unsafe { w::GetWindowTextW(h(f), &mut texte) };
        String::from_utf16_lossy(&texte[..usize::try_from(n).unwrap_or(0).min(512)])
    }
    fn invalider(&self, f: Fenetre) {
        let _ = unsafe { g::InvalidateRect(h(f), None, false) };
    }
    fn capturer(&self, f: Fenetre) {
        unsafe { k::SetCapture(h(f)) };
    }
    fn capture(&self) -> Fenetre {
        Fenetre(unsafe { k::GetCapture() }.0)
    }
    fn relacher_capture(&self) {
        let _ = unsafe { k::ReleaseCapture() };
    }
    fn touche(&self, code: i32) -> i16 {
        unsafe { k::GetKeyState(code) }
    }
    fn avertir(&self, f: Fenetre, texte: &str, titre: &str, genre: u32) -> i32 {
        let genre = w::MESSAGEBOX_STYLE(genre);
        unsafe { w::MessageBoxW(h(f), &chaine(texte), &chaine(titre), genre) }.0
    }
    fn avertir_octets(&self, texte: &[u8], titre: &str, genre: u32) {
        let finir = |t: &[u8]| [t, &[0]].concat();
        let (texte, titre) = (finir(texte), finir(titre.as_bytes()));
        let genre = w::MESSAGEBOX_STYLE(genre);
        unsafe { w::MessageBoxA(None, PCSTR(texte.as_ptr()), PCSTR(titre.as_ptr()), genre) };
    }

    fn traiter_par_defaut(&self, f: Fenetre, message: u32, wp: usize, lp: isize) -> isize {
        unsafe { w::DefWindowProcW(h(f), message, WPARAM(wp), LPARAM(lp)) }.0
    }
    fn etendre_suivi(&self, lp: isize, [x, y]: [i32; 2]) {
        // SAFETY : `lp` vient de WM_GETMINMAXINFO, en cours de traitement.
        if let Some(info) = unsafe { (lp as *mut w::MINMAXINFO).as_mut() } {
            info.ptMaxTrackSize = POINT { x, y };
        }
    }
    fn quitter(&self, code: i32) {
        unsafe { w::PostQuitMessage(code) }
    }
    fn prendre_message(&self, [a, b]: [u32; 2]) -> Option<Message> {
        let mut m = w::MSG::default();
        unsafe { w::PeekMessageW(&mut m, None, a, b, w::PM_REMOVE) }
            .as_bool()
            .then_some(Message {
                fenetre: m.hwnd.0,
                message: m.message,
                wp: m.wParam.0,
                lp: m.lParam.0,
                temps: m.time,
                x: m.pt.x,
                y: m.pt.y,
            })
    }
    fn distribuer(&self, m: &Message) {
        let m = w::MSG {
            hwnd: HWND(m.fenetre),
            message: m.message,
            wParam: WPARAM(m.wp),
            lParam: LPARAM(m.lp),
            time: m.temps,
            pt: POINT { x: m.x, y: m.y },
        };
        unsafe {
            let _ = w::TranslateMessage(&m);
            w::DispatchMessageW(&m);
        }
    }
    fn patienter(&self, ms: u32) {
        let disponible = w::MWMO_INPUTAVAILABLE;
        unsafe { w::MsgWaitForMultipleObjectsEx(None, ms, w::QS_ALLINPUT, disponible) };
    }
    fn attendre_message(&self) {
        let _ = unsafe { w::WaitMessage() };
    }
    fn envoyer(&self, f: Fenetre, message: u32, wp: usize, lp: isize) -> isize {
        unsafe { w::SendMessageW(h(f), message, WPARAM(wp), LPARAM(lp)) }.0
    }
    fn poster(&self, f: Fenetre, message: u32, wp: usize, lp: isize) -> bool {
        unsafe { w::PostMessageW(h(f), message, WPARAM(wp), LPARAM(lp)) }.is_ok()
    }

    fn creer_menu(&self) -> Menu {
        Menu(unsafe { w::CreateMenu() }.map_or(0, |m| m.0))
    }
    fn creer_sous_menu(&self) -> Menu {
        Menu(unsafe { w::CreatePopupMenu() }.map_or(0, |m| m.0))
    }
    fn ajouter_ligne(&self, m: Menu, drapeaux: u32, id: usize, texte: Option<&str>) {
        let texte = texte.map(chaine);
        let nom = texte
            .as_ref()
            .map_or(PCWSTR::null(), |t| PCWSTR(t.as_ptr()));
        let _ = unsafe { w::AppendMenuW(hm(m), w::MENU_ITEM_FLAGS(drapeaux), id, nom) };
    }
    fn modifier_ligne(&self, m: Menu, id: i32, drapeaux: u32, texte: &str) {
        let (drapeaux, texte) = (w::MENU_ITEM_FLAGS(drapeaux), chaine(texte));
        let _ = unsafe { w::ModifyMenuW(hm(m), id as u32, drapeaux, id as usize, &texte) };
    }
    fn cocher_parmi(&self, m: Menu, [a, b]: [i32; 2], choix: i32) {
        let (a, b, choix) = (a as u32, b as u32, choix as u32);
        let _ = unsafe { w::CheckMenuRadioItem(hm(m), a, b, choix, noms::MF_BYCOMMAND) };
    }
    fn cocher(&self, m: Menu, id: i32, drapeaux: u32) {
        unsafe { w::CheckMenuItem(hm(m), id as u32, drapeaux) };
    }
    fn activer(&self, m: Menu, id: i32, drapeaux: u32) {
        let _ = unsafe { w::EnableMenuItem(hm(m), id as u32, w::MENU_ITEM_FLAGS(drapeaux)) };
    }
    fn etat_ligne(&self, m: Menu, id: i32) -> u32 {
        unsafe { w::GetMenuState(hm(m), id as u32, w::MF_BYCOMMAND) }
    }
    fn menu_de(&self, f: Fenetre) -> Menu {
        Menu(unsafe { w::GetMenu(h(f)) }.0)
    }
    fn sous_menu(&self, m: Menu, rang: i32) -> Menu {
        Menu(unsafe { w::GetSubMenu(hm(m), rang) }.0)
    }
    fn retracer_menu(&self, f: Fenetre) {
        let _ = unsafe { w::DrawMenuBar(h(f)) };
    }
    fn ouvrir_menu(&self, m: Menu, drapeaux: u32, [x, y]: [i32; 2], f: Fenetre) {
        let drapeaux = w::TRACK_POPUP_MENU_FLAGS(drapeaux);
        let _ = unsafe { w::TrackPopupMenu(hm(m), drapeaux, x, y, 0, h(f), None) };
    }

    fn peindre(&self, f: Fenetre, tracer: &mut dyn FnMut(Poignee)) {
        let mut p = g::PAINTSTRUCT::default();
        let dc = unsafe { g::BeginPaint(h(f), &mut p) };
        tracer(Poignee(dc.0));
        let _ = unsafe { g::EndPaint(h(f), &p) };
    }
    fn image_compatible(&self, dc: Poignee, x: i32, y: i32) -> Poignee {
        Poignee(unsafe { g::CreateCompatibleBitmap(g::HDC(dc.0), x, y) }.0)
    }
    fn copier_image(&self, vers: Poignee, [x, y]: [i32; 2], de: Poignee) {
        let (vers, de) = (g::HDC(vers.0), g::HDC(de.0));
        let _ = unsafe { g::BitBlt(vers, 0, 0, x, y, de, 0, 0, g::SRCCOPY) };
    }
    fn lire_point(&self, dc: Poignee, x: i32, y: i32) -> u32 {
        unsafe { g::GetPixel(g::HDC(dc.0), x, y) }.0
    }

    fn charger_xinput(&self, dll: &str) -> Option<Bibliotheque> {
        unsafe {
            let options = LOAD_LIBRARY_SEARCH_SYSTEM32;
            let module = LoadLibraryExW(&chaine(dll), HANDLE::default(), options).ok()?;
            let Some(f) = GetProcAddress(module, s!("XInputGetState")) else {
                let _ = FreeLibrary(module);
                return None;
            };
            // SAFETY : la signature de XInputGetState.
            let lire = std::mem::transmute::<
                unsafe extern "system" fn() -> isize,
                unsafe extern "system" fn(u32, *mut EtatXInput) -> u32,
            >(f);
            Some(Bibliotheque { module, lire })
        }
    }
    fn liberer_xinput(&self, x: Bibliotheque) {
        let _ = unsafe { FreeLibrary(x.module) };
    }
    fn lire_xinput(&self, x: &Bibliotheque, rang: u32) -> Option<EtatManette> {
        let mut e = EtatXInput::default();
        // SAFETY : la bibliothèque reste chargée tant que `x` existe.
        (unsafe { (x.lire)(rang, &mut e) } == 0).then_some(e.manette)
    }
    fn tic(&self) -> u64 {
        Disque.tic()
    }

    fn son_ouvrir(&self) {
        self.son(Son::ouvrir);
    }
    fn son_fermer(&self) {
        self.son(Son::fermer);
    }
    fn son_demarrer(&self) {
        let (mut son, mut lecteur) = Son::hors_sortie();
        son.demarrer(&mut lecteur);
        *self.sono.borrow_mut() = Sono {
            son,
            lecteur: Some(lecteur),
        };
    }
    fn son_arreter(&self) {
        self.son(|s| s.arreter());
    }
    fn son_melanger(&self, sortie: &mut [f32]) {
        let sono = &mut *self.sono.borrow_mut();
        if let Some(lecteur) = &mut sono.lecteur {
            let mix = sono.son.mixeur();
            let marqueur = mix.melanger(lecteur, sortie);
            mix.publier_phase_jouee(marqueur);
        }
    }
    fn son_volumes(&self, effets: f32, musique: f32) {
        self.son(|s| s.volumes(effets, musique));
    }
    fn son_ambiance(&self, en_jeu: bool, turbo: bool, vies: i32, arcade: i32) {
        self.son(|s| s.ambiance(en_jeu, turbo, vies, arcade));
    }
    fn son_filtre(&self, dose: f32, capsule: GenreBonus, variante: Variante, confort: bool) {
        self.son(|s| s.filtre_bonus(dose, capsule, variante, confort));
    }
    fn son_voyage(&self, c: CapSonore) {
        self.son(|s| {
            s.voyage(
                c.actif, c.cibles, c.etape, c.arrivee, c.turbo, c.inverse, c.polarite,
            );
        });
    }
    fn son_infini(&self, atelier: i32) {
        self.son(|s| s.infini(atelier));
    }
    fn son_lancer(&self) {
        self.son(Son::lancer);
    }
    fn son_pas(&self, jeu: &Partie, turbo: bool) {
        self.son(|s| s.pas(jeu, turbo, true));
    }
    fn son_phase(&self) -> PhaseMusicale {
        self.son(|s| s.phase_musicale())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// À lancer sur un PC : les appels sans effet visible.
    #[test]
    fn le_vrai_windows_repond() {
        let s = Windows::default();
        let exe = s.module().expect("exécutable");
        assert!(exe.is_file());
        assert!(!s.arguments().is_empty());
        let avant = s.maintenant();
        s.sommeiller(2);
        assert!(s.maintenant() - avant >= 1_000_000);
        assert!(s.compteurs().is_some_and(|c| c.prive > 0 && c.poignees > 0));
        assert_ne!((s.hasard(), s.hasard()), (s.hasard(), s.hasard()));
        assert_eq!(s.taille_version(Path::new("absent.exe")), 0);
        let menu = s.creer_sous_menu();
        s.ajouter_ligne(menu, noms::MF_STRING, 105, Some("Mode confort\tC"));
        s.cocher(menu, 105, noms::MF_CHECKED);
        assert_eq!(s.etat_ligne(menu, 105), noms::MF_CHECKED);
        assert_eq!(s.etat_ligne(menu, 117), u32::MAX);
        // E_ACCESSDENIED : un texte sans fin de ligne.
        let texte = s.message_systeme(0x8007_0005_u32 as i32);
        assert!(!texte.is_empty() && !texte.ends_with(b"\n"));
    }
}
