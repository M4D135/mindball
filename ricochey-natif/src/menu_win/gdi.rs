//! Les appels GDI et GDI+ de l'accueil et du tableau de bord, un par fonction
//! de Windows et avec ses arguments d'origine.
//!
//! L'accueil et le tableau de bord ne connaissent que ce trait : sous Windows
//! il mène à GDI (`gdi_win`), sur Mac à un faux qui note chaque appel, comparé
//! à l'original par `controles/comparer-cockpit-win.sh`. Les nombres sont ceux
//! des en-têtes de Windows ; `gdi_win` les confronte à la crate `windows`.
use std::ffi::c_void;
use std::path::Path;

/// HDC, HGDIOBJ ou objet GDI+ : zéro quand la création a échoué.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Poignee(pub isize);
impl Poignee {
    pub const NULLE: Self = Self(0);
    pub fn nulle(self) -> bool {
        self.0 == 0
    }
}
/// `POINT`.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Point {
    pub x: i32,
    pub y: i32,
}
/// `RECT`.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Rect {
    pub gauche: i32,
    pub haut: i32,
    pub droite: i32,
    pub bas: i32,
}
/// `SIZE`.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Taille {
    pub cx: i32,
    pub cy: i32,
}
/// `Gdiplus::PointF`.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct PointF {
    pub x: f32,
    pub y: f32,
}
/// Les champs de `BITMAPINFOHEADER` que remplit le tableau de bord ; les
/// autres restent à zéro.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct EnteteImage {
    pub largeur: i32,
    pub hauteur: i32,
    pub plans: u16,
    pub bits: u16,
    pub compression: u32,
}
/// Les arguments de `CreateFontW`, dans l'ordre.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Police<'a> {
    pub hauteur: i32,
    pub largeur: i32,
    pub echappement: i32,
    pub orientation: i32,
    pub graisse: i32,
    pub italique: u32,
    pub souligne: u32,
    pub barre: u32,
    pub jeu: u32,
    pub sortie: u32,
    pub decoupe: u32,
    pub qualite: u32,
    pub famille: u32,
    pub nom: &'a str,
}

pub const BI_RGB: u32 = 0;
pub const DIB_RGB_COLORS: u32 = 0;
pub const PS_SOLID: i32 = 0;
pub const NULL_PEN: i32 = 8;
pub const FW_NORMAL: i32 = 400;
pub const FW_BOLD: i32 = 700;
pub const DEFAULT_CHARSET: u32 = 1;
pub const OUT_DEFAULT_PRECIS: u32 = 0;
pub const CLIP_DEFAULT_PRECIS: u32 = 0;
pub const ANTIALIASED_QUALITY: u32 = 4;
pub const DEFAULT_PITCH: u32 = 0;
pub const FF_SWISS: u32 = 2 << 4;
pub const TRANSPARENT: i32 = 1;
pub const WINDING: i32 = 2;
pub const DT_LEFT: u32 = 0;
pub const DT_CENTER: u32 = 1;
pub const DT_VCENTER: u32 = 4;
pub const DT_SINGLELINE: u32 = 0x20;
pub const DT_NOPREFIX: u32 = 0x800;
pub const DT_END_ELLIPSIS: u32 = 0x8000;
pub const COMBINE_MODE_REPLACE: i32 = 0;
pub const FILL_MODE_ALTERNATE: i32 = 0;
pub const INTERPOLATION_MODE_HIGH_QUALITY_BICUBIC: i32 = 7;
pub const PIXEL_OFFSET_MODE_HALF: i32 = 4;
pub const WRAP_MODE_TILE: i32 = 0;

/// `RGB` de wingdi.h : un `COLORREF`, rouge dans l'octet faible.
pub const fn rgb(r: u8, g: u8, b: u8) -> u32 {
    r as u32 | (g as u32) << 8 | (b as u32) << 16
}
/// `Gdiplus::Color(a, r, g, b)` : bleu dans l'octet faible.
pub const fn argb(a: u8, r: u8, g: u8, b: u8) -> u32 {
    b as u32 | (g as u32) << 8 | (r as u32) << 16 | (a as u32) << 24
}
/// Texte tel que le reçoit GDI : des unités UTF-16.
pub fn large(texte: &str) -> Vec<u16> {
    texte.encode_utf16().collect()
}
/// Ce qu'un appel lit d'une chaîne terminée par zéro (`c_str()`, `lstrlenW`).
pub fn jusqu_au_zero(texte: &[u16]) -> &[u16] {
    let fin = texte.iter().position(|c| *c == 0).unwrap_or(texte.len());
    &texte[..fin]
}

pub trait Gdi {
    fn create_compatible_dc(&mut self, dc: Poignee) -> Poignee;
    /// Sans section ni décalage. Rend l'image et l'adresse de ses pixels,
    /// nulles toutes les deux après un échec.
    fn create_dib_section(
        &mut self,
        dc: Poignee,
        entete: &EnteteImage,
        usage: u32,
    ) -> (Poignee, *mut c_void);
    /// Rend l'objet du même genre choisi jusque-là.
    fn select_object(&mut self, dc: Poignee, objet: Poignee) -> Poignee;
    fn delete_object(&mut self, objet: Poignee) -> bool;
    fn delete_dc(&mut self, dc: Poignee) -> bool;
    fn create_solid_brush(&mut self, couleur: u32) -> Poignee;
    fn fill_rect(&mut self, dc: Poignee, r: &Rect, brosse: Poignee);
    fn get_stock_object(&mut self, i: i32) -> Poignee;
    fn polygon(&mut self, dc: Poignee, points: &[Point]);
    fn create_pen(&mut self, style: i32, largeur: i32, couleur: u32) -> Poignee;
    fn polyline(&mut self, dc: Poignee, points: &[Point]);
    fn create_font(&mut self, police: &Police) -> Poignee;
    /// `None` quand l'appel échoue.
    fn get_text_extent_point32(&mut self, dc: Poignee, texte: &[u16]) -> Option<Taille>;
    fn set_text_color(&mut self, dc: Poignee, couleur: u32);
    fn set_bk_mode(&mut self, dc: Poignee, mode: i32);
    /// Avec la longueur -1 de l'original : `texte` ne contient aucun zéro, la
    /// mise en œuvre l'ajoute à la fin.
    fn draw_text(&mut self, dc: Poignee, texte: &[u16], r: &Rect, format: u32);
    fn gdi_flush(&mut self);
    /// Sans demander la position précédente.
    fn move_to_ex(&mut self, dc: Poignee, x: i32, y: i32);
    fn line_to(&mut self, dc: Poignee, x: i32, y: i32);
    fn create_polygon_rgn(&mut self, points: &[Point], mode: i32) -> Poignee;
    fn save_dc(&mut self, dc: Poignee) -> i32;
    fn select_clip_rgn(&mut self, dc: Poignee, region: Poignee);
    fn restore_dc(&mut self, dc: Poignee, niveau: i32) -> bool;

    /// Entrée par défaut de `GdiplusStartupInput`, sans sortie. Rend le jeton
    /// de la session, `None` si le statut n'est pas `Ok`.
    fn gdiplus_startup(&mut self) -> Option<usize>;
    fn gdiplus_shutdown(&mut self, jeton: usize);
    /// Vrai si le statut est `Ok`, puis l'image, nulle après un échec.
    fn gdip_load_image_from_file(&mut self, fichier: &Path) -> (bool, Poignee);
    /// Zéro quand l'appel échoue, comme `Image::GetWidth`.
    fn gdip_get_image_width(&mut self, image: Poignee) -> u32;
    fn gdip_get_image_height(&mut self, image: Poignee) -> u32;
    fn gdip_dispose_image(&mut self, image: Poignee);
    fn gdip_create_from_hdc(&mut self, dc: Poignee) -> Poignee;
    fn gdip_delete_graphics(&mut self, graphique: Poignee);
    fn gdip_create_line_brush(
        &mut self,
        a: PointF,
        b: PointF,
        couleurs: (u32, u32),
        mode: i32,
    ) -> Poignee;
    fn gdip_fill_rectangle_i(&mut self, graphique: Poignee, brosse: Poignee, r: [i32; 4]);
    fn gdip_delete_brush(&mut self, brosse: Poignee);
    fn gdip_set_interpolation_mode(&mut self, graphique: Poignee, mode: i32);
    fn gdip_set_pixel_offset_mode(&mut self, graphique: Poignee, mode: i32);
    fn gdip_create_path(&mut self, mode: i32) -> Poignee;
    fn gdip_add_path_polygon(&mut self, chemin: Poignee, points: &[PointF]);
    fn gdip_set_clip_path(&mut self, graphique: Poignee, chemin: Poignee, mode: i32);
    fn gdip_draw_image_rect(&mut self, graphique: Poignee, image: Poignee, r: [f32; 4]);
    fn gdip_delete_path(&mut self, chemin: Poignee);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn couleurs_et_textes() {
        assert_eq!(rgb(7, 11, 18), 0x120b07);
        assert_eq!(argb(255, 29, 44, 59), 0xff1d2c3b);
        assert_eq!(large("É·…"), [0xc9, 0xb7, 0x2026]);
        assert_eq!(jusqu_au_zero(&[65, 66, 0, 67]), [65, 66]);
        assert_eq!(jusqu_au_zero(&[65]), [65]);
    }
}
