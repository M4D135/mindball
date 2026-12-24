//! Ce que l'application demande à Windows : une fonction par appel, avec ses
//! arguments d'origine.
//!
//! Sous Windows, ce trait mène au système (`windows.rs`). Sur Mac, le banc
//! `controles/comparer-hote-win.sh` branche le même faux Windows sur
//! l'original et sur ce code. Les nombres sont ceux des en-têtes de Windows ;
//! `windows.rs` les confronte à la crate `windows`.
//!
//! Un appel qui touche à la fenêtre peut rappeler sa procédure avant de
//! rendre la main : aucun `RefCell` de l'application ne doit alors être pris.
use crate::menu_win::gdi::{Gdi, Poignee, Rect};
use crate::rendu_dx::d3d::Direct3d;
use ricochey::depot::win32;
use ricochey::partie::Partie;
use ricochey::son::{PhaseMusicale, Variante};
use ricochey::types::GenreBonus;
use std::ffi::OsString;
use std::path::{Path, PathBuf};
use std::rc::Weak;
use std::time::Duration;

/// `HWND`.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Fenetre(pub isize);
/// `HMENU`.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Menu(pub isize);
impl Menu {
    pub fn nul(self) -> bool {
        self.0 == 0
    }
}
/// Les champs de `MSG`.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Message {
    pub fenetre: isize,
    pub message: u32,
    pub wp: usize,
    pub lp: isize,
    pub temps: u32,
    pub x: i32,
    pub y: i32,
}
/// `XINPUT_GAMEPAD`.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct EtatManette {
    pub boutons: u16,
    pub gachette_gauche: u8,
    pub gachette_droite: u8,
    pub gauche: [i16; 2],
    pub droite: [i16; 2],
}
/// Les champs de `WNDCLASSEXW` que l'application choisit.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Classe {
    pub style: u32,
    pub curseur: isize,
    pub icone: isize,
    pub petite_icone: isize,
}
/// Les champs lus de `VS_FIXEDFILEINFO`.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct VersionFixe {
    pub signature: u32,
    pub haute: u32,
    pub basse: u32,
}
/// Mesures du processus pour l'essai d'endurance.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Compteurs {
    pub prive: usize,
    pub residente: usize,
    pub poignees: u32,
}

/// La procédure de la fenêtre, tenue par l'application.
pub trait Procedure {
    /// `WM_NCCREATE` : la fenêtre existe.
    fn lier(&self, f: Fenetre);
    fn traiter(&self, f: Fenetre, message: u32, wp: usize, lp: isize) -> isize;
    /// Une image est en cours : le système remet les commandes à plus tard.
    fn en_dessin(&self) -> bool;
}

pub const WM_DESTROY: u32 = 0x0002;
pub const WM_SIZE: u32 = 0x0005;
pub const WM_KILLFOCUS: u32 = 0x0008;
pub const WM_PAINT: u32 = 0x000f;
pub const WM_CLOSE: u32 = 0x0010;
pub const WM_QUIT: u32 = 0x0012;
pub const WM_ERASEBKGND: u32 = 0x0014;
pub const WM_GETMINMAXINFO: u32 = 0x0024;
pub const WM_KEYDOWN: u32 = 0x0100;
pub const WM_KEYUP: u32 = 0x0101;
pub const WM_COMMAND: u32 = 0x0111;
pub const WM_MOUSEFIRST: u32 = 0x0200;
pub const WM_MOUSEMOVE: u32 = 0x0200;
pub const WM_LBUTTONDOWN: u32 = 0x0201;
pub const WM_LBUTTONUP: u32 = 0x0202;
pub const WM_RBUTTONDOWN: u32 = 0x0204;
pub const WM_RBUTTONUP: u32 = 0x0205;
pub const WM_MOUSELAST: u32 = 0x020e;
pub const WM_CAPTURECHANGED: u32 = 0x0215;
pub const WM_PRINTCLIENT: u32 = 0x0318;

pub const VK_TAB: usize = 0x09;
pub const VK_RETURN: usize = 0x0d;
pub const VK_SHIFT: i32 = 0x10;
pub const VK_ESCAPE: usize = 0x1b;
pub const VK_SPACE: usize = 0x20;
pub const VK_LEFT: usize = 0x25;
pub const VK_UP: usize = 0x26;
pub const VK_RIGHT: usize = 0x27;
pub const VK_DOWN: usize = 0x28;
pub const MK_LBUTTON: usize = 1;
pub const MK_RBUTTON: usize = 2;

pub const MF_STRING: u32 = 0;
pub const MF_ENABLED: u32 = 0;
pub const MF_UNCHECKED: u32 = 0;
pub const MF_BYCOMMAND: u32 = 0;
pub const MF_GRAYED: u32 = 1;
pub const MF_CHECKED: u32 = 8;
pub const MF_POPUP: u32 = 0x10;
pub const MF_SEPARATOR: u32 = 0x800;
pub const TPM_LEFTALIGN: u32 = 0;
pub const TPM_RIGHTBUTTON: u32 = 2;

pub const MB_OK: u32 = 0;
pub const MB_YESNO: u32 = 4;
pub const MB_ICONERROR: u32 = 0x10;
pub const MB_ICONQUESTION: u32 = 0x20;
pub const MB_ICONWARNING: u32 = 0x30;
pub const MB_ICONINFORMATION: u32 = 0x40;
pub const MB_DEFBUTTON2: u32 = 0x100;
pub const IDYES: i32 = 6;

pub const CS_VREDRAW: u32 = 1;
pub const CS_HREDRAW: u32 = 2;
pub const WS_OVERLAPPEDWINDOW: u32 = 0x00cf_0000;
pub const CW_USEDEFAULT: i32 = i32::MIN;
pub const IDC_ARROW: usize = 32512;
pub const SM_CXICON: i32 = 11;
pub const SM_CYICON: i32 = 12;
pub const SM_CXSMICON: i32 = 49;
pub const SM_CYSMICON: i32 = 50;
pub const SWP_NOMOVE: u32 = 2;
pub const SWP_NOZORDER: u32 = 4;
pub const SWP_NOACTIVATE: u32 = 0x10;
pub const SIZE_RESTORED: usize = 0;
pub const SIZE_MINIMIZED: usize = 1;
pub const SRCCOPY: u32 = 0x00cc_0020;
pub const PRF_CLIENT: isize = 4;
pub const CLR_INVALID: u32 = 0xffff_ffff;
pub const GR_GDIOBJECTS: u32 = 0;
pub const GR_USEROBJECTS: u32 = 1;

/// Icône de l'exécutable (`Identite.h`).
pub const ICONE: usize = 101;

/// `MAKELPARAM`, sans signe comme sous Windows.
pub const fn assembler(x: i32, y: i32) -> isize {
    (x as u16 as u32 | (y as u16 as u32) << 16) as isize
}
/// `LOWORD`.
pub const fn mot_bas(x: usize) -> u16 {
    x as u16
}
/// `HIWORD`.
pub const fn mot_haut(x: usize) -> u16 {
    (x >> 16) as u16
}

pub trait Systeme: Clone + 'static {
    type Gdi: Gdi + Clone;
    type D3d: Direct3d + Clone;
    type Disque: win32::Systeme;
    /// Bibliothèque chargée, avec l'adresse de `XInputGetState`.
    type XInput;

    fn gdi(&self) -> Self::Gdi;
    fn d3d(&self) -> Self::D3d;
    fn disque(&self) -> Self::Disque;

    // --- Processus, temps et fichiers --------------------------------------
    /// `CommandLineToArgvW(GetCommandLineW())`, programme compris.
    fn arguments(&self) -> Vec<OsString>;
    /// `GetModuleFileNameW` avec 32 768 lettres.
    fn module(&self) -> Option<PathBuf>;
    fn taille_version(&self, exe: &Path) -> u32;
    fn lire_version(&self, exe: &Path, donnees: &mut [u8]) -> bool;
    /// `VerQueryValueW` sur la racine, si la structure est entière.
    fn version_fixe(&self, donnees: &[u8]) -> Option<VersionFixe>;
    /// Horloge monotone, en nanosecondes.
    fn maintenant(&self) -> i64;
    /// `std::this_thread::sleep_for`, aussi depuis le fil de sauvegarde.
    fn dormir(duree: Duration);
    /// `Sleep`.
    fn sommeiller(&self, ms: u32);
    /// Tirage du système.
    fn hasard(&self) -> u32;
    fn creer_dossier(&self, chemin: &Path) -> bool;
    /// `GetProcessMemoryInfo` puis `GetProcessHandleCount`.
    fn compteurs(&self) -> Option<Compteurs>;
    fn objets_graphiques(&self, genre: u32) -> u32;
    /// `std::system_category().message(code)`, tel que Windows l'écrit.
    fn message_systeme(&self, code: i32) -> Vec<u8>;

    // --- Fenêtre ------------------------------------------------------------
    fn metrique(&self, indice: i32) -> i32;
    fn charger_curseur(&self, nom: usize) -> isize;
    /// Icône partagée de l'exécutable.
    fn charger_icone(&self, nom: usize, largeur: i32, hauteur: i32) -> isize;
    fn enregistrer_classe(&self, classe: &Classe) -> bool;
    fn suivre_echelle_ecran(&self);
    /// Avec un menu.
    fn ajuster_cadre(&self, r: &mut Rect, style: u32);
    fn creer_fenetre(
        &self,
        titre: &str,
        style: u32,
        position: [i32; 2],
        taille: [i32; 2],
        menu: Menu,
        procedure: Weak<dyn Procedure>,
    ) -> Option<Fenetre>;
    fn detruire_fenetre(&self, f: Fenetre);
    fn est_fenetre(&self, f: Fenetre) -> bool;
    fn montrer(&self, f: Fenetre, comment: i32);
    fn rafraichir(&self, f: Fenetre);
    fn est_visible(&self, f: Fenetre) -> bool;
    fn est_reduite(&self, f: Fenetre) -> bool;
    fn premier_plan(&self) -> Fenetre;
    fn placer(&self, f: Fenetre, taille: [i32; 2], drapeaux: u32) -> bool;
    fn zone_cliente(&self, f: Fenetre) -> Option<Rect>;
    /// Du client vers l'écran.
    fn vers_ecran(&self, f: Fenetre, p: [i32; 2]) -> [i32; 2];
    fn titrer(&self, f: Fenetre, titre: &str);
    /// Au plus 511 lettres.
    fn lire_titre(&self, f: Fenetre) -> String;
    /// `InvalidateRect` sur toute la zone, sans effacer.
    fn invalider(&self, f: Fenetre);
    fn capturer(&self, f: Fenetre);
    fn capture(&self) -> Fenetre;
    fn relacher_capture(&self);
    fn touche(&self, code: i32) -> i16;
    fn avertir(&self, f: Fenetre, texte: &str, titre: &str, genre: u32) -> i32;
    /// `MessageBoxA` : l'original lui passe de l'UTF-8.
    fn avertir_octets(&self, texte: &[u8], titre: &str, genre: u32);

    // --- Messages -----------------------------------------------------------
    fn traiter_par_defaut(&self, f: Fenetre, message: u32, wp: usize, lp: isize) -> isize;
    /// `ptMaxTrackSize` du `MINMAXINFO` que désigne `lp`.
    fn etendre_suivi(&self, lp: isize, taille: [i32; 2]);
    fn quitter(&self, code: i32);
    /// `PeekMessageW` avec `PM_REMOVE`.
    fn prendre_message(&self, filtre: [u32; 2]) -> Option<Message>;
    /// `TranslateMessage` puis `DispatchMessageW`.
    fn distribuer(&self, m: &Message);
    /// Jusqu'au prochain message, ou `ms`.
    fn patienter(&self, ms: u32);
    fn attendre_message(&self);
    fn envoyer(&self, f: Fenetre, message: u32, wp: usize, lp: isize) -> isize;
    fn poster(&self, f: Fenetre, message: u32, wp: usize, lp: isize) -> bool;

    // --- Menus --------------------------------------------------------------
    fn creer_menu(&self) -> Menu;
    fn creer_sous_menu(&self) -> Menu;
    fn ajouter_ligne(&self, m: Menu, drapeaux: u32, id: usize, texte: Option<&str>);
    fn modifier_ligne(&self, m: Menu, id: i32, drapeaux: u32, texte: &str);
    fn cocher_parmi(&self, m: Menu, bornes: [i32; 2], choix: i32);
    fn cocher(&self, m: Menu, id: i32, drapeaux: u32);
    fn activer(&self, m: Menu, id: i32, drapeaux: u32);
    fn etat_ligne(&self, m: Menu, id: i32) -> u32;
    fn menu_de(&self, f: Fenetre) -> Menu;
    fn sous_menu(&self, m: Menu, rang: i32) -> Menu;
    fn retracer_menu(&self, f: Fenetre);
    fn ouvrir_menu(&self, m: Menu, drapeaux: u32, p: [i32; 2], f: Fenetre);

    // --- Dessin de l'accueil ------------------------------------------------
    /// `BeginPaint`, `tracer`, `EndPaint`.
    fn peindre(&self, f: Fenetre, tracer: &mut dyn FnMut(Poignee));
    fn image_compatible(&self, dc: Poignee, largeur: i32, hauteur: i32) -> Poignee;
    /// `BitBlt` de tout le rectangle, en `SRCCOPY`.
    fn copier_image(&self, vers: Poignee, taille: [i32; 2], de: Poignee);
    fn lire_point(&self, dc: Poignee, x: i32, y: i32) -> u32;

    // --- Manette ------------------------------------------------------------
    /// Charge une DLL du dossier système. `None` sans elle ou sans la fonction.
    fn charger_xinput(&self, dll: &str) -> Option<Self::XInput>;
    fn liberer_xinput(&self, x: Self::XInput);
    fn lire_xinput(&self, x: &Self::XInput, rang: u32) -> Option<EtatManette>;
    /// `GetTickCount64`.
    fn tic(&self) -> u64;

    // --- Son ----------------------------------------------------------------
    fn son_ouvrir(&self);
    fn son_fermer(&self);
    /// Fil de synthèse sans périphérique, pour l'endurance.
    fn son_demarrer(&self);
    fn son_arreter(&self);
    /// Mélange un bloc stéréo et publie sa phase.
    fn son_melanger(&self, sortie: &mut [f32]);
    fn son_volumes(&self, effets: f32, musique: f32);
    fn son_ambiance(&self, en_jeu: bool, turbo: bool, vies: i32, arcade: i32);
    fn son_filtre(&self, dose: f32, capsule: GenreBonus, variante: Variante, confort: bool);
    fn son_voyage(&self, cap: CapSonore);
    fn son_infini(&self, atelier: i32);
    fn son_lancer(&self);
    fn son_pas(&self, jeu: &Partie, turbo: bool);
    fn son_phase(&self) -> PhaseMusicale;
}

/// Arguments de `son::voyage`.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct CapSonore {
    pub actif: bool,
    pub cibles: i32,
    pub etape: i32,
    pub arrivee: bool,
    pub turbo: bool,
    pub inverse: bool,
    pub polarite: i32,
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn mots_des_messages() {
        let lp = assembler(-3, 40_000);
        assert_eq!(mot_bas(lp as usize) as i16, -3);
        assert_eq!(mot_haut(lp as usize), 40_000);
        assert_eq!(assembler(1280, 828), 828 << 16 | 1280);
        assert_eq!(std::mem::size_of::<EtatManette>(), 12);
    }
}
