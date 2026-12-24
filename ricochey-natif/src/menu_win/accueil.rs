//! Pont de départ du client Windows (`windows/Accueil.hpp`) : mise en page
//! en 1280 × 720 ou en 440 × 956, zones cliquables et tracé GDI et GDI+.
//!
//! Chaque appel de l'original est repris à sa place, avec ses arguments.
use super::gdi::{self, Gdi, Poignee, Point, PointF, Police, argb, rgb};
use ricochey::nombres::{lerp_std, max_std, min_std};
use ricochey::route_voyage::Action;
use std::path::Path;

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum CibleAccueil {
    #[default]
    Aucune,
    Voyage,
    Infini,
    Nouveau,
    Aide,
    Options,
    Demo,
}

/// Photo du pont, chargée par GDI+. Sans elle, l'accueil trace un couloir
/// filaire à sa place.
pub struct ImagePont<G: Gdi> {
    gdi: G,
    session: usize,
    photo: Poignee,
}
impl<G: Gdi> ImagePont<G> {
    pub fn new(gdi: G) -> Self {
        Self {
            gdi,
            session: 0,
            photo: Poignee::NULLE,
        }
    }
    /// Garde la photo précédente si le fichier ne donne pas une image.
    pub fn ouvrir(&mut self, fichier: &Path) {
        if self.session == 0 {
            match self.gdi.gdiplus_startup() {
                Some(jeton) => self.session = jeton,
                None => return,
            }
        }
        let (lue, originale) = self.gdi.gdip_load_image_from_file(fichier);
        let utile = lue
            && self.gdi.gdip_get_image_width(originale) > 0
            && self.gdi.gdip_get_image_height(originale) > 0;
        let perdue = if utile {
            std::mem::replace(&mut self.photo, originale)
        } else {
            // Y compris une image nulle, comme le destructeur d'origine.
            self.gdi.gdip_dispose_image(originale);
            Poignee::NULLE
        };
        if !perdue.nulle() {
            self.gdi.gdip_dispose_image(perdue);
        }
    }
    pub fn image(&self) -> Option<Poignee> {
        Some(self.photo).filter(|p| !p.nulle())
    }
}
impl<G: Gdi> Drop for ImagePont<G> {
    fn drop(&mut self) {
        if !self.photo.nulle() {
            self.gdi.gdip_dispose_image(self.photo);
        }
        if self.session != 0 {
            self.gdi.gdiplus_shutdown(self.session);
        }
    }
}

/// Rectangle de la maquette, avant mise à l'échelle de la fenêtre.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Zone {
    pub x: f32,
    pub y: f32,
    pub w: f32,
    pub h: f32,
}
impl Zone {
    pub fn contient(&self, a: f32, b: f32) -> bool {
        a >= self.x && a < self.x + self.w && b >= self.y && b < self.y + self.h
    }
}
const fn zone(x: f32, y: f32, w: f32, h: f32) -> Zone {
    Zone { x, y, w, h }
}

const NUIT: u32 = rgb(8, 15, 23);
const ACIER: u32 = rgb(30, 46, 61);
const RAIL: u32 = rgb(63, 92, 111);
const ENCRE: u32 = rgb(232, 246, 254);
const CALME: u32 = rgb(168, 194, 207);
const CYAN: u32 = rgb(83, 232, 218);
const AMBRE: u32 = rgb(255, 168, 97);
const OMBRE: u32 = rgb(12, 21, 32);
/// Le signe d'Infini, autour du centre du pictogramme.
#[rustfmt::skip]
const BOUCLE: [[f32; 2]; 11] = [
    [-14., 0.], [-8., -6.], [-3., -5.], [4., 5.], [9., 6.], [14., 0.], [9., -6.], [4., -5.], [-3., 5.], [-8., 6.],
    [-14., 0.],
];

/// Un écran d'accueil : taille de la fenêtre et ce qu'elle propose.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Accueil<'a> {
    pub w: i32,
    pub h: i32,
    pub reprise: bool,
    pub infini_choisi: bool,
    pub avertissement: bool,
    pub focus: CibleAccueil,
    /// 1 pour l'anglais, 2 pour l'espagnol, le français sinon.
    pub langue: i32,
    pub version: String,
    pub route: Option<Action>,
    pub secondaire: bool,
    pub libelle_secondaire: Option<&'a str>,
}
impl Accueil<'_> {
    pub fn deux_routes(&self) -> bool {
        if self.route.is_none() {
            self.reprise
        } else {
            self.secondaire
        }
    }
    pub fn tr<'t>(&self, fr: &'t str, en: &'t str, es: &'t str) -> &'t str {
        match self.langue {
            1 => en,
            2 => es,
            _ => fr,
        }
    }
    pub fn vertical(&self) -> bool {
        self.h > self.w
    }
    pub fn sx(&self) -> f32 {
        self.w as f32 / if self.vertical() { 440. } else { 1280. }
    }
    pub fn sy(&self) -> f32 {
        self.h as f32 / if self.vertical() { 956. } else { 720. }
    }
    pub fn marge(&self) -> f32 {
        if self.vertical() { 24. } else { 42. }
    }
    pub fn panneau(&self) -> Zone {
        if self.vertical() {
            zone(24., 175., 392., 244.)
        } else {
            zone(543., 97., 695., 473.)
        }
    }
    pub fn photo(&self) -> Zone {
        let p = self.panneau();
        zone(p.x + 5., p.y + 7., p.w - 10., p.h - 14.)
    }
    pub fn coin(&self) -> f32 {
        if self.vertical() { 20. } else { 38. }
    }
    /// Même recadrage que le pupitre Metal : l'image couvre la photo, son
    /// centre vertical à 0,49.
    pub fn recadrage(&self, largeur: f32, hauteur: f32) -> Zone {
        let p = self.photo();
        let (iw, ih) = (p.w * self.sx(), p.h * self.sy());
        let k = max_std(iw / largeur, ih / hauteur);
        zone(
            p.x * self.sx() + (iw - largeur * k) * 0.5,
            p.y * self.sy() + ih * 0.5 - hauteur * k * 0.49,
            largeur * k,
            hauteur * k,
        )
    }
    pub fn carte(&self, infini: bool) -> Zone {
        if self.vertical() {
            zone(24., 476. + if infini { 149. } else { 0. }, 392., 134.)
        } else {
            zone(42., 273. + if infini { 144. } else { 0. }, 461., 130.)
        }
    }
    pub fn action(&self, infini: bool) -> Zone {
        let r = self.carte(infini);
        let large = !infini && self.deux_routes();
        zone(
            r.x + if self.vertical() { 71. } else { 82. },
            r.y + r.h - 38.,
            if large { 147. } else { 188. },
            28.,
        )
    }
    pub fn nouveau(&self) -> Zone {
        let (r, a) = (self.carte(false), self.action(false));
        let x = a.x + a.w + 10.;
        zone(x, a.y, r.x + r.w - 14. - x, 28.)
    }
    pub fn demo(&self) -> Zone {
        if self.vertical() {
            zone(33., 783., 177., 68.)
        } else {
            zone(51., 612., 269., 44.)
        }
    }
    pub fn aide(&self) -> Zone {
        if self.vertical() {
            zone(219., 783., 80., 68.)
        } else {
            zone(329., 612., 126., 44.)
        }
    }
    pub fn options(&self) -> Zone {
        if self.vertical() {
            zone(308., 783., 90., 68.)
        } else {
            zone(464., 612., 143., 44.)
        }
    }
    /// Ce que désigne un point de la fenêtre.
    pub fn cible(&self, x: i32, y: i32) -> CibleAccueil {
        let (sx, sy) = (self.sx(), self.sy());
        if sx <= 0. || sy <= 0. {
            return CibleAccueil::Aucune;
        }
        let (a, b) = (x as f32 / sx, y as f32 / sy);
        if self.deux_routes() && self.nouveau().contient(a, b) {
            CibleAccueil::Nouveau
        } else if self.carte(false).contient(a, b) {
            CibleAccueil::Voyage
        } else if self.carte(true).contient(a, b) {
            CibleAccueil::Infini
        } else if self.aide().contient(a, b) {
            CibleAccueil::Aide
        } else if self.options().contient(a, b) {
            CibleAccueil::Options
        } else if self.demo().contient(a, b) {
            CibleAccueil::Demo
        } else {
            CibleAccueil::Aucune
        }
    }

    /// Trace l'accueil dans `dc`. `sas` est la section de reprise annoncée,
    /// `image` la photo du pont si elle a été chargée.
    pub fn dessiner<G: Gdi>(&self, gdi: &mut G, dc: Poignee, sas: i32, image: Option<Poignee>) {
        let (sx, sy) = (self.sx(), self.sy());
        if sx <= 0. || sy <= 0. {
            return;
        }
        let v = self.vertical();
        let ou = |vertical: f32, horizontal: f32| if v { vertical } else { horizontal };
        let corps = |vertical: i32, horizontal: i32| if v { vertical } else { horizontal };
        let (largeur, m) = (ou(440., 1280.), self.marge());
        let tr = |fr, en, es| self.tr(fr, en, es);
        let mut t = Trace {
            gdi,
            dc,
            sx,
            sy,
            vertical: v,
            focus: self.focus,
        };
        {
            let g = t.gdi.gdip_create_from_hdc(dc);
            let fin = PointF {
                x: self.w as f32,
                y: self.h as f32,
            };
            let couleurs = (argb(255, 29, 44, 59), argb(255, 8, 15, 23));
            let fond =
                t.gdi
                    .gdip_create_line_brush(PointF::default(), fin, couleurs, gdi::WRAP_MODE_TILE);
            t.gdi.gdip_fill_rectangle_i(g, fond, [0, 0, self.w, self.h]);
            t.gdi.gdip_delete_brush(fond);
            t.gdi.gdip_delete_graphics(g);
        }
        let (p, k) = (self.panneau(), self.coin());
        let plate = [
            t.point(p.x + k, p.y),
            t.point(p.x + p.w, p.y),
            t.point(p.x + p.w - k, p.y + p.h),
            t.point(p.x, p.y + p.h),
        ];
        t.polygone(&plate, ACIER);
        let fenetre = [
            t.point(p.x + k + 6., p.y + 7.),
            t.point(p.x + p.w - 9., p.y + 7.),
            t.point(p.x + p.w - k - 6., p.y + p.h - 7.),
            t.point(p.x + 9., p.y + p.h - 7.),
        ];
        t.polygone(&fenetre, OMBRE);
        if let Some(image) = image {
            let g = t.gdi.gdip_create_from_hdc(dc);
            let mode = gdi::INTERPOLATION_MODE_HIGH_QUALITY_BICUBIC;
            t.gdi.gdip_set_interpolation_mode(g, mode);
            t.gdi
                .gdip_set_pixel_offset_mode(g, gdi::PIXEL_OFFSET_MODE_HALF);
            let masque = t.gdi.gdip_create_path(gdi::FILL_MODE_ALTERNATE);
            let contour = fenetre.map(|p| PointF {
                x: p.x as f32,
                y: p.y as f32,
            });
            t.gdi.gdip_add_path_polygon(masque, &contour);
            t.gdi
                .gdip_set_clip_path(g, masque, gdi::COMBINE_MODE_REPLACE);
            let iw = t.gdi.gdip_get_image_width(image) as f32;
            let ih = t.gdi.gdip_get_image_height(image) as f32;
            let r = self.recadrage(iw, ih);
            t.gdi.gdip_draw_image_rect(g, image, [r.x, r.y, r.w, r.h]);
            t.gdi.gdip_delete_path(masque);
            t.gdi.gdip_delete_graphics(g);
        } else {
            // Repli filaire dans le même masque, sans ressource de vitrine.
            let masque = t.gdi.create_polygon_rgn(&fenetre, gdi::WINDING);
            let sauvegarde = t.gdi.save_dc(dc);
            t.gdi.select_clip_rgn(dc, masque);
            let (cx, cy) = (p.x + p.w * 0.54, p.y + p.h * 0.53);
            for f in [0.05f32, 0.28, 0.49, 0.65, 0.78, 0.86, 0.92, 0.96, 0.99] {
                let (a, b) = (lerp_std(p.x, cx, f), lerp_std(p.x + p.w, cx, f));
                let (haut, sol) = (lerp_std(p.y, cy, f), lerp_std(p.y + p.h, cy, f));
                t.ligne(a, sol, a, haut, CYAN, 1);
                t.ligne(a, haut, b, haut, CYAN, 1);
                t.ligne(b, haut, b, sol, AMBRE, 1);
                t.ligne(a, sol, b, sol, AMBRE, 1);
            }
            t.gdi.restore_dc(dc, sauvegarde);
            t.gdi.delete_object(masque);
        }
        t.ligne(p.x + 9., p.y + p.h - 7., p.x + k + 6., p.y + 7., RAIL, 2);
        t.ligne(p.x + k + 6., p.y + 7., p.x + p.w - 9., p.y + 7., RAIL, 1);
        for i in 0..5 {
            let pas = (8 * i) as f32;
            t.boite(zone(p.x + k + 10. + pas, p.y - 5., 4., 2.), CYAN);
            t.boite(
                zone(p.x + p.w - k - 10. - pas, p.y + p.h + 3., 4., 2.),
                AMBRE,
            );
        }
        t.boite(zone(0., 0., largeur, 64.), OMBRE);
        t.ligne(m, 64., largeur - m, 64., RAIL, 1);
        t.boite(zone(m, 22., 25., 4.), CYAN);
        t.boite(zone(m + 29., 22., 6., 4.), AMBRE);
        t.texte(
            zone(m, 27., 105., 24.),
            "VOYAGE C1",
            corps(13, 14),
            AMBRE,
            GRAS,
        );
        let plaque = if self.version.is_empty() {
            String::new()
        } else {
            tr("VERSION ", "VERSION ", "VERSIÓN ").to_owned() + &self.version
        };
        let bandeau = zone(ou(151., 540.), 17., ou(198., 336.), 30.);
        t.texte(bandeau, &plaque, corps(13, 15), CALME, GRAS_CENTRE);
        let titre = zone(m - 2., ou(78., 105.), ou(398., 495.), ou(71., 93.));
        t.texte(titre, "RICOCHEY", corps(53, 69), ENCRE, GRAS);
        t.boite(zone(m, ou(151., 200.), 33., 3.), CYAN);
        t.boite(zone(m + 37., ou(151., 200.), 12., 3.), AMBRE);
        let destinations = tr("DESTINATIONS", "DESTINATIONS", "DESTINOS");
        let ligne = zone(m, ou(442., 239.), 250., 27.);
        t.texte(ligne, destinations, corps(15, 16), CALME, GRAS);
        let (premier, dernier) = (self.carte(false), self.carte(true));
        let hauteur = dernier.y + dernier.h - premier.y + 14.;
        let cartes = zone(premier.x - 8., premier.y - 7., premier.w + 16., hauteur);
        t.cadre(cartes, ACIER, RAIL, 1);
        for infini in [false, true] {
            let r = self.carte(infini);
            let choisie = infini == self.infini_choisi;
            let relire = !infini && self.reprise;
            let accent = if infini { CYAN } else { AMBRE };
            let fond = match (choisie, infini) {
                (true, true) => rgb(15, 35, 42),
                (true, false) => rgb(37, 27, 25),
                (false, _) => OMBRE,
            };
            let bord = if choisie { accent } else { RAIL };
            t.cadre(r, fond, bord, if choisie { 2 } else { 1 });
            t.boite(zone(r.x, r.y, 5., r.h), bord);
            let band = ou(57., 68.);
            let txt = r.x + band + 14.;
            t.ligne(r.x + band, r.y + 12., r.x + band, r.y + r.h - 12., RAIL, 1);
            let rang = if infini { "02" } else { "01" };
            let pastille = zone(r.x + 7., r.y + 13., band - 11., 19.);
            t.texte(pastille, rang, 14, accent, GRAS_CENTRE);
            let (px, py) = (r.x + band * 0.54, r.y + r.h * 0.60);
            if infini {
                for d in BOUCLE.windows(2) {
                    let (a, b) = (d[0], d[1]);
                    t.ligne(px + a[0], py + a[1], px + b[0], py + b[1], accent, 2);
                }
            } else {
                t.cadre(zone(px - 14., py - 12., 28., 24.), OMBRE, accent, 1);
                t.cadre(zone(px - 8., py - 7., 16., 14.), OMBRE, CALME, 1);
                t.boite(zone(px - 2., py - 1., 4., 2.), accent);
            }
            let nom = if infini {
                tr("Infini", "Endless", "Infinito")
            } else {
                tr("Voyage", "Journey", "Viaje")
            };
            let colonne = r.x + r.w - txt - 11.;
            t.texte(
                zone(txt, r.y + 5., colonne, 44.),
                nom,
                corps(31, 35),
                ENCRE,
                GRAS,
            );
            let relance = tr(
                "Reprise au sas ",
                "Resume at airlock ",
                "Continuar en esclusa ",
            )
            .to_owned()
                + &format!("{sas} / 160");
            let detail = if infini {
                tr(
                    "Parcours sans fin, généré à chaque vol",
                    "A new endless route on each flight",
                    "Ruta sin fin, distinta en cada vuelo",
                )
            } else if relire {
                &relance
            } else {
                tr(
                    "Campagne · 160 sections · 3 boss",
                    "Campaign · 160 stages · 3 bosses",
                    "Campaña · 160 tramos · 3 jefes",
                )
            };
            let sous_titre = zone(txt, r.y + 48., colonne, 27.);
            t.texte(sous_titre, detail, corps(14, 15), CALME, MAIGRE);
            let btn = self.action(infini);
            let (plein, lisere) = if choisie {
                (accent, accent)
            } else {
                (ACIER, RAIL)
            };
            t.cadre(btn, plein, lisere, 1);
            let ordre = if infini {
                tr("DÉCOLLER", "TAKE OFF", "DESPEGAR")
            } else if self.route == Some(Action::Aucune) {
                tr("INDISPONIBLE", "UNAVAILABLE", "NO DISPONIBLE")
            } else if self.route == Some(Action::RecommencerCapsules) {
                tr("RECOMMENCER", "RESTART", "REINICIAR")
            } else if relire {
                tr("REPRENDRE", "CONTINUE", "CONTINUAR")
            } else {
                tr("COMMENCER", "BEGIN", "EMPEZAR")
            };
            let couleur = if choisie { NUIT } else { ENCRE };
            t.texte(btn, ordre, corps(14, 15), couleur, GRAS_CENTRE);
            if !infini && self.deux_routes() {
                let autre = self.nouveau();
                t.cadre(autre, ACIER, RAIL, 1);
                let libelle = self
                    .libelle_secondaire
                    .unwrap_or_else(|| tr("NOUVEAU", "NEW RUN", "NUEVA"));
                t.texte(autre, libelle, corps(13, 14), ENCRE, GRAS_CENTRE);
                t.focus_actif(autre, CibleAccueil::Nouveau);
            }
            let cible = if infini {
                CibleAccueil::Infini
            } else {
                CibleAccueil::Voyage
            };
            t.focus_actif(r, cible);
        }
        let barre = zone(m, ou(774., 603.), largeur - 2. * m, ou(87., 62.));
        t.cadre(barre, ACIER, RAIL, 1);
        let d = self.demo();
        t.cadre(d, OMBRE, RAIL, 1);
        let picto = [
            t.point(d.x + 14., d.y + d.h * 0.5 - 6.),
            t.point(d.x + 24., d.y + d.h * 0.5),
            t.point(d.x + 14., d.y + d.h * 0.5 + 6.),
        ];
        t.polygone(&picto, AMBRE);
        let demo = zone(d.x + 35., d.y + ou(6., 2.), d.w - 40., ou(33., 23.));
        t.texte(demo, tr("Démo", "Demo", "Demo"), corps(19, 16), ENCRE, GRAS);
        let vol = tr("Vol automatique", "Autopilot", "Vuelo automático");
        let sous = zone(d.x + 35., d.y + ou(35., 24.), d.w - 40., 20.);
        t.texte(sous, vol, corps(13, 12), CALME, MAIGRE);
        t.focus_actif(d, CibleAccueil::Demo);
        let boutons = [
            (self.aide(), tr("Aide", "Help", "Ayuda"), CibleAccueil::Aide),
            (
                self.options(),
                tr("Options", "Options", "Opciones"),
                CibleAccueil::Options,
            ),
        ];
        for (r, mot, cible) in boutons {
            t.cadre(r, OMBRE, RAIL, 1);
            t.texte(r, mot, corps(15, 16), ENCRE, GRAS_CENTRE);
            t.focus_actif(r, cible);
        }
        let touches = tr(
            "TAB / CROIX : CHOISIR   ·   ENTRÉE / A : OUVRIR",
            "TAB / D-PAD: SELECT   ·   ENTER / A: OPEN",
            "TAB / CRUCETA: ELEGIR   ·   INTRO / A: ABRIR",
        );
        let pied = zone(m, ou(879., 678.), largeur - 2. * m, 24.);
        t.texte(pied, touches, corps(11, 12), CALME, GRAS);
        if self.avertissement {
            let avis = tr(
                "Sauvegarde Voyage indisponible",
                "Journey save unavailable",
                "Guardado de viaje no disponible",
            );
            let ligne = zone(m, ou(915., 699.), largeur - 2. * m, 21.);
            t.texte(ligne, avis, corps(13, 12), AMBRE, GRAS);
        }
    }
}

/// Graisse et alignement d'un texte.
#[derive(Clone, Copy)]
struct Style {
    fort: bool,
    centre: bool,
}
const GRAS: Style = Style {
    fort: true,
    centre: false,
};
const GRAS_CENTRE: Style = Style {
    fort: true,
    centre: true,
};
const MAIGRE: Style = Style {
    fort: false,
    centre: false,
};

/// Les gestes de dessin de l'original, de la maquette vers la fenêtre.
struct Trace<'a, G: Gdi> {
    gdi: &'a mut G,
    dc: Poignee,
    sx: f32,
    sy: f32,
    vertical: bool,
    focus: CibleAccueil,
}
/// `int(std::lround(x))`.
fn arrondi(x: f32) -> i32 {
    x.round() as i64 as i32
}
impl<G: Gdi> Trace<'_, G> {
    fn x(&self, x: f32) -> i32 {
        arrondi(x * self.sx)
    }
    fn y(&self, y: f32) -> i32 {
        arrondi(y * self.sy)
    }
    fn point(&self, x: f32, y: f32) -> Point {
        Point {
            x: self.x(x),
            y: self.y(y),
        }
    }
    fn rect(&self, r: Zone) -> gdi::Rect {
        gdi::Rect {
            gauche: self.x(r.x),
            haut: self.y(r.y),
            droite: self.x(r.x + r.w),
            bas: self.y(r.y + r.h),
        }
    }
    fn boite(&mut self, r: Zone, couleur: u32) {
        let rr = self.rect(r);
        let brosse = self.gdi.create_solid_brush(couleur);
        self.gdi.fill_rect(self.dc, &rr, brosse);
        self.gdi.delete_object(brosse);
    }
    fn cadre(&mut self, r: Zone, couleur: u32, bord: u32, ep: i32) {
        self.boite(r, bord);
        let (e, deux) = (ep as f32, (2 * ep) as f32);
        self.boite(zone(r.x + e, r.y + e, r.w - deux, r.h - deux), couleur);
    }
    fn ligne(&mut self, x: f32, y: f32, a: f32, b: f32, c: u32, ep: i32) {
        let epaisseur = ((self.sy * ep as f32) as i32).max(1);
        let stylo = self.gdi.create_pen(gdi::PS_SOLID, epaisseur, c);
        let avant = self.gdi.select_object(self.dc, stylo);
        self.gdi.move_to_ex(self.dc, self.x(x), self.y(y));
        self.gdi.line_to(self.dc, self.x(a), self.y(b));
        self.gdi.select_object(self.dc, avant);
        self.gdi.delete_object(stylo);
    }
    fn polygone(&mut self, points: &[Point], couleur: u32) {
        let brosse = self.gdi.create_solid_brush(couleur);
        let avant = self.gdi.select_object(self.dc, brosse);
        let sans_stylo = self.gdi.get_stock_object(gdi::NULL_PEN);
        let stylo = self.gdi.select_object(self.dc, sans_stylo);
        self.gdi.polygon(self.dc, points);
        self.gdi.select_object(self.dc, stylo);
        self.gdi.select_object(self.dc, avant);
        self.gdi.delete_object(brosse);
    }
    fn police(&mut self, taille: i32, fort: bool) -> Poignee {
        self.gdi.create_font(&Police {
            hauteur: taille.wrapping_neg(),
            largeur: 0,
            echappement: 0,
            orientation: 0,
            graisse: if fort { gdi::FW_BOLD } else { gdi::FW_NORMAL },
            italique: 0,
            souligne: 0,
            barre: 0,
            jeu: gdi::DEFAULT_CHARSET,
            sortie: gdi::OUT_DEFAULT_PRECIS,
            decoupe: gdi::CLIP_DEFAULT_PRECIS,
            qualite: gdi::ANTIALIASED_QUALITY,
            famille: gdi::DEFAULT_PITCH | gdi::FF_SWISS,
            nom: "Segoe UI",
        })
    }
    fn texte(&mut self, r: Zone, mot: &str, taille: i32, couleur: u32, style: Style) {
        let rr = self.rect(r);
        let mot = gdi::large(mot);
        let mot = gdi::jusqu_au_zero(&mot);
        // Un client portrait raccourci ne doit pas rapetisser les petites
        // lettres autant que ses panneaux. Ajuster à la boîte et au vrai
        // texte, surtout pour les traductions longues.
        let echelle = if self.vertical && taille <= 19 {
            min_std(self.sx, max_std(0.82, self.sy))
        } else {
            min_std(self.sx, self.sy)
        };
        let (large, haut) = (
            rr.droite.wrapping_sub(rr.gauche),
            rr.bas.wrapping_sub(rr.haut),
        );
        let pixel = arrondi(echelle * taille as f32)
            .min(haut.wrapping_sub(2))
            .max(1);
        let mut police = self.police(pixel, style.fort);
        let avant = self.gdi.select_object(self.dc, police);
        let mesure = self.gdi.get_text_extent_point32(self.dc, mot);
        let cx = mesure.map_or(0, |m| m.cx);
        if cx > large && cx > 0 {
            let ajustee = self.police((pixel.wrapping_mul(large) / cx).max(1), style.fort);
            self.gdi.select_object(self.dc, ajustee);
            self.gdi.delete_object(police);
            police = ajustee;
        }
        self.gdi.set_text_color(self.dc, couleur);
        self.gdi.set_bk_mode(self.dc, gdi::TRANSPARENT);
        let alignement = if style.centre {
            gdi::DT_CENTER
        } else {
            gdi::DT_LEFT
        };
        let format = gdi::DT_SINGLELINE
            | gdi::DT_NOPREFIX
            | gdi::DT_VCENTER
            | gdi::DT_END_ELLIPSIS
            | alignement;
        self.gdi.draw_text(self.dc, mot, &rr, format);
        self.gdi.select_object(self.dc, avant);
        self.gdi.delete_object(police);
    }
    fn focus_actif(&mut self, r: Zone, cible: CibleAccueil) {
        if self.focus != cible {
            return;
        }
        let (droite, bas) = (r.x + r.w, r.y + r.h);
        self.ligne(r.x, r.y, droite, r.y, ENCRE, 2);
        self.ligne(droite, r.y, droite, bas, ENCRE, 2);
        self.ligne(droite, bas, r.x, bas, ENCRE, 2);
        self.ligne(r.x, bas, r.x, r.y, ENCRE, 2);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn ecran(w: i32, h: i32) -> Accueil<'static> {
        Accueil {
            w,
            h,
            ..Accueil::default()
        }
    }

    #[test]
    fn zones_de_la_maquette() {
        let a = ecran(1280, 720);
        assert!(!a.vertical() && a.sx() == 1. && a.sy() == 1.);
        assert_eq!(a.action(false), zone(124., 365., 188., 28.));
        assert_eq!(a.cible(60, 300), CibleAccueil::Voyage);
        assert_eq!(a.cible(60, 420), CibleAccueil::Infini);
        assert_eq!(a.cible(330, 620), CibleAccueil::Aide);
        assert_eq!(a.cible(470, 620), CibleAccueil::Options);
        assert_eq!(a.cible(60, 620), CibleAccueil::Demo);
        assert_eq!(a.cible(0, 0), CibleAccueil::Aucune);
        // Le bord droit et le bas d'une zone n'en font pas partie.
        assert_eq!(a.cible(503, 300), CibleAccueil::Aucune);
        assert_eq!(a.cible(42, 403), CibleAccueil::Aucune);
        let b = Accueil {
            reprise: true,
            ..ecran(440, 956)
        };
        assert!(b.vertical() && b.deux_routes());
        assert_eq!(b.nouveau(), zone(252., 572., 150., 28.));
        assert_eq!(b.cible(260, 580), CibleAccueil::Nouveau);
        let c = Accueil {
            route: Some(Action::CreerCapsules),
            ..b.clone()
        };
        assert!(!c.deux_routes());
        assert_eq!(c.cible(260, 580), CibleAccueil::Voyage);
    }

    #[test]
    fn fenetre_sans_surface() {
        for (w, h) in [(0, 0), (-5, 100), (100, -5), (0, 700)] {
            assert_eq!(ecran(w, h).cible(10, 10), CibleAccueil::Aucune);
        }
    }

    #[test]
    fn photo_recadree() {
        let r = ecran(1280, 720).recadrage(1536., 1024.);
        // La hauteur de la photo commande : l'image déborde en largeur.
        assert_eq!((r.x, r.w, r.h), (546.25, 688.5, 459.));
        assert_eq!(arrondi(2.5), 3);
        assert_eq!(arrondi(-2.5), -3);
    }
}
