//! Le vrai GDI et le vrai GDI+ : chaque méthode du trait est l'appel Windows
//! du même nom, sans rien d'autre. Seul endroit du menu où l'on parle au
//! système.
use super::gdi::{self, EnteteImage, Gdi, Poignee, Point, PointF, Police, Rect, Taille};
use std::ffi::c_void;
use std::path::Path;
use std::ptr::null_mut;
use windows::Win32::Foundation::{COLORREF, FALSE, HANDLE, POINT, RECT, SIZE};
use windows::Win32::Graphics::Gdi as w;
use windows::Win32::Graphics::GdiPlus as plus;
use windows::core::HSTRING;

// Les nombres du trait sont ceux de Windows.
const _: () = {
    assert!(gdi::BI_RGB == w::BI_RGB.0 && gdi::DIB_RGB_COLORS == w::DIB_RGB_COLORS.0);
    assert!(gdi::PS_SOLID == w::PS_SOLID.0 && gdi::NULL_PEN == w::NULL_PEN.0);
    assert!(gdi::FW_NORMAL as u32 == w::FW_NORMAL.0 && gdi::FW_BOLD as u32 == w::FW_BOLD.0);
    assert!(gdi::DEFAULT_CHARSET == w::DEFAULT_CHARSET.0 as u32);
    assert!(gdi::OUT_DEFAULT_PRECIS == w::OUT_DEFAULT_PRECIS.0 as u32);
    assert!(gdi::CLIP_DEFAULT_PRECIS == w::CLIP_DEFAULT_PRECIS.0 as u32);
    assert!(gdi::ANTIALIASED_QUALITY == w::ANTIALIASED_QUALITY.0 as u32);
    assert!(
        gdi::DEFAULT_PITCH == w::DEFAULT_PITCH.0 as u32 && gdi::FF_SWISS == w::FF_SWISS.0 as u32
    );
    assert!(gdi::TRANSPARENT as u32 == w::TRANSPARENT.0 && gdi::WINDING == w::WINDING.0);
    assert!(gdi::DT_LEFT == w::DT_LEFT.0 && gdi::DT_CENTER == w::DT_CENTER.0);
    assert!(gdi::DT_VCENTER == w::DT_VCENTER.0 && gdi::DT_SINGLELINE == w::DT_SINGLELINE.0);
    assert!(gdi::DT_NOPREFIX == w::DT_NOPREFIX.0 && gdi::DT_END_ELLIPSIS == w::DT_END_ELLIPSIS.0);
    assert!(gdi::COMBINE_MODE_REPLACE == plus::CombineModeReplace.0);
    assert!(gdi::FILL_MODE_ALTERNATE == plus::FillModeAlternate.0);
    assert!(
        gdi::INTERPOLATION_MODE_HIGH_QUALITY_BICUBIC == plus::InterpolationModeHighQualityBicubic.0
    );
    assert!(gdi::PIXEL_OFFSET_MODE_HALF == plus::PixelOffsetModeHalf.0);
    assert!(gdi::WRAP_MODE_TILE == plus::WrapModeTile.0);
};

// DrawTextW avec la longueur -1 de l'original : la crate `windows` impose la
// longueur de la tranche.
#[link(name = "user32")]
unsafe extern "system" {
    fn DrawTextW(dc: isize, texte: *const u16, longueur: i32, r: *mut RECT, format: u32) -> i32;
}

fn dc(p: Poignee) -> w::HDC {
    w::HDC(p.0)
}
fn objet(p: Poignee) -> w::HGDIOBJ {
    w::HGDIOBJ(p.0)
}
fn points(p: &[Point]) -> Vec<POINT> {
    p.iter().map(|p| POINT { x: p.x, y: p.y }).collect()
}
fn rect(r: &Rect) -> RECT {
    RECT {
        left: r.gauche,
        top: r.haut,
        right: r.droite,
        bottom: r.bas,
    }
}
fn point_f(p: PointF) -> plus::PointF {
    plus::PointF { X: p.x, Y: p.y }
}
fn de<T>(p: *mut T) -> Poignee {
    Poignee(p as isize)
}
fn vers<T>(p: Poignee) -> *mut T {
    p.0 as *mut T
}

/// GDI et GDI+ de Windows.
#[derive(Clone, Copy, Debug, Default)]
pub struct GdiWindows;

// Chaque bloc `unsafe` est un appel de Windows avec des poignées que le système
// a lui-même rendues, ou nulles : il les refuse alors sans rien lire. Les
// pointeurs passés désignent des valeurs locales, vivantes pendant l'appel.
impl Gdi for GdiWindows {
    fn create_compatible_dc(&mut self, contexte: Poignee) -> Poignee {
        Poignee(unsafe { w::CreateCompatibleDC(dc(contexte)) }.0)
    }
    fn create_dib_section(
        &mut self,
        contexte: Poignee,
        entete: &EnteteImage,
        usage: u32,
    ) -> (Poignee, *mut c_void) {
        let mut b = w::BITMAPINFO::default();
        let i = &mut b.bmiHeader;
        i.biSize = size_of::<w::BITMAPINFOHEADER>() as u32;
        i.biWidth = entete.largeur;
        i.biHeight = entete.hauteur;
        i.biPlanes = entete.plans;
        i.biBitCount = entete.bits;
        i.biCompression = entete.compression;
        let mut pixels = null_mut();
        let image = unsafe {
            w::CreateDIBSection(
                dc(contexte),
                &b,
                w::DIB_USAGE(usage),
                &mut pixels,
                HANDLE(0),
                0,
            )
        };
        (image.map_or(Poignee::NULLE, |h| Poignee(h.0)), pixels)
    }
    fn select_object(&mut self, contexte: Poignee, o: Poignee) -> Poignee {
        Poignee(unsafe { w::SelectObject(dc(contexte), objet(o)) }.0)
    }
    fn delete_object(&mut self, o: Poignee) -> bool {
        unsafe { w::DeleteObject(objet(o)) }.as_bool()
    }
    fn delete_dc(&mut self, contexte: Poignee) -> bool {
        unsafe { w::DeleteDC(dc(contexte)) }.as_bool()
    }
    fn create_solid_brush(&mut self, couleur: u32) -> Poignee {
        Poignee(unsafe { w::CreateSolidBrush(COLORREF(couleur)) }.0)
    }
    fn fill_rect(&mut self, contexte: Poignee, r: &Rect, brosse: Poignee) {
        unsafe { w::FillRect(dc(contexte), &rect(r), w::HBRUSH(brosse.0)) };
    }
    fn get_stock_object(&mut self, i: i32) -> Poignee {
        Poignee(unsafe { w::GetStockObject(w::GET_STOCK_OBJECT_FLAGS(i)) }.0)
    }
    fn polygon(&mut self, contexte: Poignee, p: &[Point]) {
        let _ = unsafe { w::Polygon(dc(contexte), &points(p)) };
    }
    fn create_pen(&mut self, style: i32, largeur: i32, couleur: u32) -> Poignee {
        Poignee(unsafe { w::CreatePen(w::PEN_STYLE(style), largeur, COLORREF(couleur)) }.0)
    }
    fn polyline(&mut self, contexte: Poignee, p: &[Point]) {
        let _ = unsafe { w::Polyline(dc(contexte), &points(p)) };
    }
    fn create_font(&mut self, p: &Police) -> Poignee {
        let nom = HSTRING::from(p.nom);
        let police = unsafe {
            w::CreateFontW(
                p.hauteur,
                p.largeur,
                p.echappement,
                p.orientation,
                p.graisse,
                p.italique,
                p.souligne,
                p.barre,
                p.jeu,
                p.sortie,
                p.decoupe,
                p.qualite,
                p.famille,
                &nom,
            )
        };
        Poignee(police.0)
    }
    fn get_text_extent_point32(&mut self, contexte: Poignee, texte: &[u16]) -> Option<Taille> {
        let mut t = SIZE::default();
        let ok = unsafe { w::GetTextExtentPoint32W(dc(contexte), texte, &mut t) };
        ok.as_bool().then_some(Taille { cx: t.cx, cy: t.cy })
    }
    fn set_text_color(&mut self, contexte: Poignee, couleur: u32) {
        unsafe { w::SetTextColor(dc(contexte), COLORREF(couleur)) };
    }
    fn set_bk_mode(&mut self, contexte: Poignee, mode: i32) {
        unsafe { w::SetBkMode(dc(contexte), w::BACKGROUND_MODE(mode as u32)) };
    }
    fn draw_text(&mut self, contexte: Poignee, texte: &[u16], r: &Rect, format: u32) {
        let lu = gdi::jusqu_au_zero(texte);
        let termine: Vec<u16> = lu.iter().copied().chain([0]).collect();
        let mut r = rect(r);
        unsafe { DrawTextW(contexte.0, termine.as_ptr(), -1, &mut r, format) };
    }
    fn gdi_flush(&mut self) {
        let _ = unsafe { w::GdiFlush() };
    }
    fn move_to_ex(&mut self, contexte: Poignee, x: i32, y: i32) {
        let _ = unsafe { w::MoveToEx(dc(contexte), x, y, None) };
    }
    fn line_to(&mut self, contexte: Poignee, x: i32, y: i32) {
        let _ = unsafe { w::LineTo(dc(contexte), x, y) };
    }
    fn create_polygon_rgn(&mut self, p: &[Point], mode: i32) -> Poignee {
        let mode = w::CREATE_POLYGON_RGN_MODE(mode);
        Poignee(unsafe { w::CreatePolygonRgn(&points(p), mode) }.0)
    }
    fn save_dc(&mut self, contexte: Poignee) -> i32 {
        unsafe { w::SaveDC(dc(contexte)) }
    }
    fn select_clip_rgn(&mut self, contexte: Poignee, region: Poignee) {
        unsafe { w::SelectClipRgn(dc(contexte), w::HRGN(region.0)) };
    }
    fn restore_dc(&mut self, contexte: Poignee, niveau: i32) -> bool {
        unsafe { w::RestoreDC(dc(contexte), niveau) }.as_bool()
    }

    fn gdiplus_startup(&mut self) -> Option<usize> {
        let entree = plus::GdiplusStartupInput {
            GdiplusVersion: 1,
            DebugEventCallback: 0,
            SuppressBackgroundThread: FALSE,
            SuppressExternalCodecs: FALSE,
        };
        let mut jeton = 0;
        let statut = unsafe { plus::GdiplusStartup(&mut jeton, &entree, null_mut()) };
        (statut == plus::Ok).then_some(jeton)
    }
    fn gdiplus_shutdown(&mut self, jeton: usize) {
        unsafe { plus::GdiplusShutdown(jeton) };
    }
    fn gdip_load_image_from_file(&mut self, fichier: &Path) -> (bool, Poignee) {
        let nom = HSTRING::from(fichier.as_os_str());
        let mut image = null_mut();
        let statut = unsafe { plus::GdipLoadImageFromFile(&nom, &mut image) };
        (statut == plus::Ok, de(image))
    }
    fn gdip_get_image_width(&mut self, image: Poignee) -> u32 {
        let mut valeur = 0;
        unsafe { plus::GdipGetImageWidth(vers(image), &mut valeur) };
        valeur
    }
    fn gdip_get_image_height(&mut self, image: Poignee) -> u32 {
        let mut valeur = 0;
        unsafe { plus::GdipGetImageHeight(vers(image), &mut valeur) };
        valeur
    }
    fn gdip_dispose_image(&mut self, image: Poignee) {
        unsafe { plus::GdipDisposeImage(vers(image)) };
    }
    fn gdip_create_from_hdc(&mut self, contexte: Poignee) -> Poignee {
        let mut graphique = null_mut();
        unsafe { plus::GdipCreateFromHDC(dc(contexte), &mut graphique) };
        de(graphique)
    }
    fn gdip_delete_graphics(&mut self, graphique: Poignee) {
        unsafe { plus::GdipDeleteGraphics(vers(graphique)) };
    }
    fn gdip_create_line_brush(
        &mut self,
        a: PointF,
        b: PointF,
        couleurs: (u32, u32),
        mode: i32,
    ) -> Poignee {
        let (a, b) = (point_f(a), point_f(b));
        let mut brosse = null_mut();
        let mode = plus::WrapMode(mode);
        unsafe { plus::GdipCreateLineBrush(&a, &b, couleurs.0, couleurs.1, mode, &mut brosse) };
        de(brosse)
    }
    fn gdip_fill_rectangle_i(&mut self, graphique: Poignee, brosse: Poignee, r: [i32; 4]) {
        let [x, y, largeur, hauteur] = r;
        unsafe { plus::GdipFillRectangleI(vers(graphique), vers(brosse), x, y, largeur, hauteur) };
    }
    fn gdip_delete_brush(&mut self, brosse: Poignee) {
        unsafe { plus::GdipDeleteBrush(vers(brosse)) };
    }
    fn gdip_set_interpolation_mode(&mut self, graphique: Poignee, mode: i32) {
        unsafe { plus::GdipSetInterpolationMode(vers(graphique), plus::InterpolationMode(mode)) };
    }
    fn gdip_set_pixel_offset_mode(&mut self, graphique: Poignee, mode: i32) {
        unsafe { plus::GdipSetPixelOffsetMode(vers(graphique), plus::PixelOffsetMode(mode)) };
    }
    fn gdip_create_path(&mut self, mode: i32) -> Poignee {
        let mut chemin = null_mut();
        unsafe { plus::GdipCreatePath(plus::FillMode(mode), &mut chemin) };
        de(chemin)
    }
    fn gdip_add_path_polygon(&mut self, chemin: Poignee, p: &[PointF]) {
        let p: Vec<plus::PointF> = p.iter().copied().map(point_f).collect();
        unsafe { plus::GdipAddPathPolygon(vers(chemin), p.as_ptr(), p.len() as i32) };
    }
    fn gdip_set_clip_path(&mut self, graphique: Poignee, chemin: Poignee, mode: i32) {
        let mode = plus::CombineMode(mode);
        unsafe { plus::GdipSetClipPath(vers(graphique), vers(chemin), mode) };
    }
    fn gdip_draw_image_rect(&mut self, graphique: Poignee, image: Poignee, r: [f32; 4]) {
        let [x, y, largeur, hauteur] = r;
        unsafe { plus::GdipDrawImageRect(vers(graphique), vers(image), x, y, largeur, hauteur) };
    }
    fn gdip_delete_path(&mut self, chemin: Poignee) {
        unsafe { plus::GdipDeletePath(vers(chemin)) };
    }
}

/// Premiers essais du vrai GDI et du vrai GDI+ : ils ne tournent que sous
/// Windows, par `cargo test`. Seuls des aplats sont jugés, à la couleur près ;
/// les lettres et la photo relèvent d'une comparaison d'images avec l'original.
#[cfg(test)]
mod tests {
    use super::*;
    use crate::menu_win::accueil::{Accueil, ImagePont};
    use crate::menu_win::cockpit::{Cockpit, EtatCockpit};

    /// Bleu, vert et rouge d'un point d'une image de `largeur` points par ligne.
    ///
    /// # Safety
    /// `pixels` désigne une image BGRA vivante qui contient ce point.
    unsafe fn point(pixels: *const c_void, largeur: usize, x: usize, y: usize) -> [u8; 3] {
        let p = unsafe { pixels.cast::<u8>().add((y * largeur + x) * 4) };
        unsafe { [*p, *p.add(1), *p.add(2)] }
    }

    #[test]
    fn le_vrai_gdi_trace_le_tableau_de_bord() {
        let mut c = Cockpit::new(GdiWindows);
        let e = EtatCockpit {
            section: 1,
            total: 160,
            vies: 3,
            ..EtatCockpit::default()
        };
        assert_eq!(c.tracer(&e), Ok(true));
        assert_eq!((c.largeur(), c.hauteur()), (956, 440));
        assert!(!c.octets().is_null());
        // Le milieu garde le noir réservé au masque, le coin du bas est le
        // socle : RGB(7, 11, 18).
        // SAFETY: l'image de 956 × 440 points vient d'être tracée et vit autant que `c`.
        let (milieu, socle) = unsafe {
            (
                point(c.octets(), 956, 478, 200),
                point(c.octets(), 956, 0, 439),
            )
        };
        assert_eq!(milieu, [0, 0, 0]);
        assert_eq!(socle, [18, 11, 7]);
        assert_eq!(c.tracer(&e), Ok(false));
    }

    #[test]
    fn le_vrai_gdi_trace_l_accueil() {
        let mut gdi = GdiWindows;
        let dc = gdi.create_compatible_dc(Poignee::NULLE);
        assert!(!dc.nulle());
        let entete = EnteteImage {
            largeur: 1280,
            hauteur: -720,
            plans: 1,
            bits: 32,
            compression: gdi::BI_RGB,
        };
        let (image, pixels) = gdi.create_dib_section(dc, &entete, gdi::DIB_RGB_COLORS);
        assert!(!image.nulle() && !pixels.is_null());
        let ancienne = gdi.select_object(dc, image);
        // Ouvre la session GDI+ comme le fait la fenêtre ; le fichier manque,
        // l'accueil trace donc son couloir filaire.
        let mut pont = ImagePont::new(GdiWindows);
        pont.ouvrir(Path::new("fichier-absent-de-l-essai.png"));
        assert_eq!(pont.image(), None);
        let a = Accueil {
            w: 1280,
            h: 720,
            ..Accueil::default()
        };
        a.dessiner(&mut gdi, dc, 12, pont.image());
        gdi.gdi_flush();
        // Bandeau du haut, RGB(12, 21, 32), puis son repère cyan, RGB(83, 232, 218).
        // SAFETY: l'image de 1280 × 720 points est encore choisie dans `dc`.
        let (bandeau, repere) = unsafe { (point(pixels, 1280, 5, 5), point(pixels, 1280, 50, 23)) };
        assert_eq!(bandeau, [32, 21, 12]);
        assert_eq!(repere, [218, 232, 83]);
        gdi.select_object(dc, ancienne);
        assert!(gdi.delete_object(image));
        assert!(gdi.delete_dc(dc));
    }
}
