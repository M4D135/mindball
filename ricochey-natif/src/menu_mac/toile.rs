//! Toile du menu : l'image en mémoire que l'hôte envoie au GPU
//! (`moteur/Toile.hpp`) et les tracés de `FDrawCanvas`, en coordonnées
//! virtuelles. Seule la toile applique l'échelle de l'écran.
use super::quartz::{Chemin, Contexte, Degrade, Ligne, Point, Police, Rect};
use objc2::rc::Retained;
use objc2::runtime::ProtocolObject;
use objc2_metal::{
    MTLDevice, MTLPixelFormat, MTLStorageMode, MTLTexture, MTLTextureDescriptor, MTLTextureUsage,
};
use ricochey::nombres::{lerp_std, min_std};
use ricochey::types::{Couleur, V};
use std::cell::RefCell;

pub type Texture = ProtocolObject<dyn MTLTexture>;

/// Image du menu et ses textures, réutilisées à tour de rôle : au plus deux
/// envois sont en vol sur la file. Une texture peut rester affichée
/// plusieurs images, la rotation ne compte que les écritures.
#[derive(Default)]
pub struct Toile {
    textures: [Option<Retained<Texture>>; 3],
    ctx: Option<Contexte>,
    tour: u32,
    allocations: u32,
    w: i32,
    h: i32,
    echelle: f32,
}
impl Toile {
    /// Prépare l'image de `largeur` × `hauteur` pixels et rend la texture qui
    /// la recevra. L'image est effacée, sauf si l'appelant dit la remplacer
    /// en entier.
    pub fn ouvrir(
        &mut self,
        gpu: &ProtocolObject<dyn MTLDevice>,
        largeur: i32,
        hauteur: i32,
        e: f32,
        remplace_tout: bool,
    ) -> Result<&Texture, &'static str> {
        if self.ctx.is_none() || self.w != largeur || self.h != hauteur || e != self.echelle {
            self.textures = Default::default();
            (self.w, self.h, self.echelle, self.tour) = (largeur, hauteur, e, 0);
            self.ctx = None;
            let (Ok(w), Ok(h)) = (usize::try_from(largeur), usize::try_from(hauteur)) else {
                return Err("Initialisation du tableau impossible");
            };
            let ctx =
                Contexte::image_memoire(w, h).ok_or("Initialisation du tableau impossible")?;
            ctx.translater(0., f64::from(hauteur));
            ctx.echelle(f64::from(e), f64::from(-e));
            ctx.jointures_rondes();
            ctx.bouts_ronds();
            self.ctx = Some(ctx);
        } else if !remplace_tout && let Some(ctx) = &mut self.ctx {
            // Nettoyer aussi les fractions de pixel aux dimensions non entières.
            ctx.octets().fill(0);
        }
        let rang = self.tour as usize % self.textures.len();
        self.tour = self.tour.wrapping_add(1);
        let place = &mut self.textures[rang];
        if place.is_none() {
            // SAFETY: dimensions positives, vérifiées à la création de l'image.
            let d = unsafe {
                MTLTextureDescriptor::texture2DDescriptorWithPixelFormat_width_height_mipmapped(
                    MTLPixelFormat::BGRA8Unorm,
                    self.w as usize,
                    self.h as usize,
                    false,
                )
            };
            d.setUsage(MTLTextureUsage::ShaderRead);
            d.setStorageMode(MTLStorageMode::Shared);
            *place = gpu.newTextureWithDescriptor(&d);
            self.allocations = self.allocations.wrapping_add(1);
        }
        place.as_deref().ok_or("Texture du tableau indisponible")
    }
    pub fn contexte(&self) -> Option<&Contexte> {
        self.ctx.as_ref()
    }
    /// Pixels BGRA à envoyer, `largeur × 4` octets par ligne.
    pub fn octets(&mut self) -> &mut [u8] {
        self.ctx.as_mut().map_or(&mut [], Contexte::octets)
    }
    /// Largeur, hauteur et échelle de la dernière image demandée.
    pub fn dimensions(&self) -> (i32, i32, f32) {
        (self.w, self.h, self.echelle)
    }
    /// Nombre d'ouvertures depuis le dernier changement de taille.
    pub fn tour(&self) -> u32 {
        self.tour
    }
    pub fn allocations(&self) -> u32 {
        self.allocations
    }
}

pub(super) const fn rvba(r: f32, v: f32, b: f32, a: f32) -> Couleur {
    Couleur::new(r, v, b, a)
}
pub(super) const fn rvb(r: f32, v: f32, b: f32) -> Couleur {
    Couleur::new(r, v, b, 1.)
}
pub(super) fn pt(x: impl Into<f64>, y: impl Into<f64>) -> V {
    V::new(x.into(), y.into())
}
/// Mélange de deux couleurs, composante par composante (`std::lerp`).
pub fn melange(a: Couleur, b: Couleur, t: f32) -> Couleur {
    Couleur::new(
        lerp_std(a.r, b.r, t),
        lerp_std(a.v, b.v, t),
        lerp_std(a.b, b.b, t),
        lerp_std(a.a, b.a, t),
    )
}
/// `std::clamp` : un NaN traverse.
pub(super) fn borner<T: PartialOrd>(x: T, a: T, b: T) -> T {
    if x < a {
        a
    } else if b < x {
        b
    } else {
        x
    }
}
/// `std::min` d'une liste : le premier des plus petits.
pub(super) fn plus_petit<const N: usize>(liste: [f64; N]) -> f64 {
    liste.into_iter().reduce(min_std).unwrap_or(f64::NAN)
}

pub(super) const ENCRE: Couleur = rvba(0.88, 0.96, 1.00, 1.00);
pub(super) const SOURDINE: Couleur = rvba(0.42, 0.57, 0.72, 1.00);
pub(super) const CYAN: Couleur = rvba(0.00, 0.88, 1.00, 1.00);
pub(super) const VERT: Couleur = rvba(0.05, 0.96, 0.28, 1.00);
pub(super) const ORANGE: Couleur = rvba(1.00, 0.50, 0.00, 1.00);
pub(super) const MAGENTA: Couleur = rvba(1.00, 0.00, 0.56, 1.00);

/// Les couleurs du jeu sont linéaires, l'image est en sRGB.
pub fn srgb(c: f32) -> f64 {
    let c = borner(c, 0., 1.);
    f64::from(if c <= 0.003_130_8 {
        c * 12.92
    } else {
        1.055 * c.powf(1. / 2.4) - 0.055
    })
}

/// Corps entier de la police d'un texte, de 5 à 256 points. L'original
/// arrondit en entier long puis le tronque à 32 bits avant de le borner
/// (`int(std::lround(taille))`) : au-delà de 2^31, le corps retombe à 5 ou
/// repart d'une valeur quelconque.
pub fn corps_police(taille: f64) -> i32 {
    borner(taille.round() as i64 as i32, 5, 256)
}

const TAILLES: usize = 257;
thread_local! {
    /// Helvetica Neue normal puis gras, par taille entière.
    static POLICES: RefCell<Vec<Option<Police>>> =
        RefCell::new(std::iter::repeat_with(|| None).take(2 * TAILLES).collect());
}
fn avec_police<R>(taille: f64, gras: bool, suite: impl FnOnce(&Police) -> R) -> Option<R> {
    let indice = corps_police(taille) as usize;
    POLICES.with_borrow_mut(|cache| {
        let place = cache.get_mut(usize::from(gras) * TAILLES + indice)?;
        if place.is_none() {
            let nom = if gras {
                "HelveticaNeue-Bold"
            } else {
                "HelveticaNeue"
            };
            *place = Police::nommee(nom, indice as f64);
        }
        place.as_ref().map(suite)
    })
}

/// `FDrawCanvas` : tracés en coordonnées virtuelles sur une image de taille
/// quelconque.
pub struct Canevas<'a> {
    pub ctx: &'a Contexte,
    pub sx: f64,
    pub sy: f64,
    pub k: f64,
    /// Verre opaque : Confort ou transparence réduite.
    pub solide: bool,
    pub langue: i32,
}
impl<'a> Canevas<'a> {
    /// `w` × `h` : l'image ; `l` × `t` : la page virtuelle.
    pub fn new(ctx: &'a Contexte, w: f64, h: f64, l: f64, t: f64, langue: i32) -> Self {
        let (sx, sy) = (w / l, h / t);
        Self {
            ctx,
            sx,
            sy,
            k: min_std(sx, sy),
            solide: false,
            langue,
        }
    }
    /// Texte dans la langue du joueur : français, anglais, espagnol.
    pub fn tr<'t>(&self, fr: &'t str, en: &'t str, es: &'t str) -> &'t str {
        match self.langue {
            1 => en,
            2 => es,
            _ => fr,
        }
    }
    pub fn rect(
        &self,
        x: impl Into<f64>,
        y: impl Into<f64>,
        w: impl Into<f64>,
        h: impl Into<f64>,
    ) -> Rect {
        Rect::new(
            x.into() * self.sx,
            y.into() * self.sy,
            w.into() * self.sx,
            h.into() * self.sy,
        )
    }
    pub fn encre(&self, c: Couleur) {
        self.ctx
            .couleur_fond(srgb(c.r), srgb(c.v), srgb(c.b), c.a.into());
    }
    pub fn trait_(&self, c: Couleur, epaisseur: f64) {
        self.ctx
            .couleur_trait(srgb(c.r), srgb(c.v), srgb(c.b), c.a.into());
        self.ctx.epaisseur(epaisseur * self.k);
    }
    pub fn boite(
        &self,
        x: impl Into<f64>,
        y: impl Into<f64>,
        w: impl Into<f64>,
        h: impl Into<f64>,
        c: Couleur,
    ) {
        let (w, h) = (w.into(), h.into());
        if w <= 0. || h <= 0. {
            return;
        }
        self.encre(c);
        self.ctx.remplir_rect(self.rect(x, y, w, h));
    }
    pub fn bordure(
        &self,
        x: impl Into<f64>,
        y: impl Into<f64>,
        w: impl Into<f64>,
        h: impl Into<f64>,
        c: Couleur,
        e: impl Into<f64>,
    ) {
        let e = e.into();
        self.trait_(c, e);
        let retrait = e * self.k / 2.;
        self.ctx
            .tracer_rect(self.rect(x, y, w, h).retrait(retrait, retrait));
    }
    /// Plaque de verre arrondie, présence et luminosité par défaut.
    #[allow(clippy::too_many_arguments)]
    pub fn verre(
        &self,
        x: impl Into<f64>,
        y: impl Into<f64>,
        w: impl Into<f64>,
        h: impl Into<f64>,
        rayon: impl Into<f64>,
        accent: Couleur,
        actif: bool,
        alpha: f32,
    ) {
        self.verre_presence(x, y, w, h, rayon, accent, actif, alpha, 1., false);
    }
    /// Tous les tracés partagent le même relief : surface teintée, reflet
    /// diffus et une seule tranche spéculaire continue.
    #[allow(clippy::too_many_arguments)]
    pub fn verre_presence(
        &self,
        x: impl Into<f64>,
        y: impl Into<f64>,
        w: impl Into<f64>,
        h: impl Into<f64>,
        rayon: impl Into<f64>,
        accent: Couleur,
        actif: bool,
        alpha: f32,
        presence: f32,
        lumineux: bool,
    ) {
        let (w, h) = (w.into(), h.into());
        if w <= 2. || h <= 2. || presence <= 0. {
            return;
        }
        let place = self.rect(x, y, w, h);
        let trait_fin = borner(self.k * 0.92, 0.8, 1.65);
        let r = place.retrait(trait_fin * 0.6, trait_fin * 0.6);
        if r.taille.largeur < 1. || r.taille.hauteur < 1. {
            return;
        }
        let rayon = plus_petit([
            rayon.into() * self.k,
            r.taille.largeur * 0.5,
            r.taille.hauteur * 0.5,
        ]);
        let Some(p) = Chemin::arrondi(r, rayon, rayon) else {
            return;
        };
        let lumiere = |couleurs: &[f64], points: &[f64], de: Point, a: Point| {
            if let Some(degrade) = Degrade::avec_positions(couleurs, Some(points)) {
                self.ctx.degrade(&degrade, de, a, 3);
            }
        };
        let clair = if lumineux {
            melange(accent, ENCRE, 0.47)
        } else {
            melange(
                rvb(0.026, 0.066, 0.115),
                accent,
                if actif { 0.18 } else { 0.037 },
            )
        };
        let sombre = if lumineux {
            melange(accent, rvb(0.18, 0.32, 0.40), 0.14)
        } else {
            melange(
                rvb(0.003, 0.012, 0.032),
                accent,
                if actif { 0.032 } else { 0.004 },
            )
        };
        let pied = if lumineux {
            accent
        } else {
            melange(sombre, accent, if actif { 0.07 } else { 0.016 })
        };
        let a = f64::from(if self.solide {
            1.
        } else if lumineux {
            0.94
        } else {
            alpha
        });
        let surface = [
            srgb(clair.r),
            srgb(clair.v),
            srgb(clair.b),
            a,
            srgb(sombre.r),
            srgb(sombre.v),
            srgb(sombre.b),
            a,
            srgb(pied.r),
            srgb(pied.v),
            srgb(pied.b),
            a,
        ];
        let etapes = [0., 0.71, 1.];
        let (hg, bd) = (r.origine, Point::new(r.droite(), r.bas()));
        self.ctx.sauver();
        self.ctx.opacite(presence.into());
        if !self.solide && h > 44. && w > 160. {
            self.ctx.sauver();
            self.ctx.translater(0., 2. * self.k);
            self.ctx.couleur_trait(0.002, 0.013, 0.047, 0.22);
            self.ctx.epaisseur(3. * self.k);
            self.ctx.ajouter(&p);
            self.ctx.tracer();
            self.ctx.restaurer();
        }
        self.ctx.sauver();
        self.ctx.ajouter(&p);
        self.ctx.decouper();
        lumiere(&surface, &etapes, hg, Point::new(hg.x, bd.y));
        if !self.solide {
            let reflets = [
                0.88, 0.99, 1., 0.16, 0.86, 0.96, 1., 0.028, 0.65, 0.93, 1., 0.,
            ];
            let coupe = [0., 0.36, 1.];
            lumiere(
                &reflets,
                &coupe,
                hg,
                Point::new(
                    hg.x + r.taille.largeur * 0.08,
                    hg.y + r.taille.hauteur * 0.45,
                ),
            );
        }
        self.ctx.restaurer();
        let bord = melange(
            rvba(0.19, 0.44, 0.56, 1.),
            accent,
            if actif { 0.89 } else { 0.34 },
        );
        self.ctx.ajouter(&p);
        self.ctx
            .epaisseur(trait_fin * if actif { 1.65 } else { 1. });
        self.ctx.remplacer_chemin_trait();
        self.ctx.decouper();
        let tranche = [
            0.94,
            1.,
            1.,
            0.94,
            srgb(bord.r),
            srgb(bord.v),
            srgb(bord.b),
            if actif { 0.93 } else { 0.67 },
            srgb(bord.r),
            srgb(bord.v),
            srgb(bord.b),
            if actif { 0.72 } else { 0.28 },
            0.80,
            0.97,
            1.,
            if actif { 0.91 } else { 0.64 },
        ];
        let segments = [0., 0.24, 0.68, 1.];
        lumiere(&tranche, &segments, hg, bd);
        self.ctx.restaurer();
    }
    /// Petite plaque entièrement arrondie.
    pub fn capsule(
        &self,
        x: impl Into<f64>,
        y: impl Into<f64>,
        w: impl Into<f64>,
        h: impl Into<f64>,
        c: Couleur,
    ) {
        let (w, h) = (w.into(), h.into());
        if w <= 0. || h <= 0. {
            return;
        }
        let rect = self.rect(x, y, w, h);
        let rayon = 0.5 * min_std(rect.taille.largeur, rect.taille.hauteur);
        if let Some(p) = Chemin::arrondi(rect, rayon, rayon) {
            self.encre(c);
            self.ctx.ajouter(&p);
            self.ctx.remplir();
        }
    }
    pub fn ligne(&self, points: &[V], c: Couleur, e: impl Into<f64>) {
        self.trait_(c, e.into());
        self.ctx.commencer();
        for (i, p) in points.iter().enumerate() {
            if i == 0 {
                self.ctx.aller(p.x * self.sx, p.y * self.sy);
            } else {
                self.ctx.ligne(p.x * self.sx, p.y * self.sy);
            }
        }
        self.ctx.tracer();
    }
    pub fn cercle(
        &self,
        x: impl Into<f64>,
        y: impl Into<f64>,
        r: impl Into<f64>,
        c: Couleur,
        e: impl Into<f64>,
    ) {
        let r = r.into();
        self.trait_(c, e.into());
        self.ctx.tracer_ellipse(Rect::new(
            x.into() * self.sx - r * self.k,
            y.into() * self.sy - r * self.k,
            2. * r * self.k,
            2. * r * self.k,
        ));
    }
    pub fn chemin(&self, a: V, b: V, c: V, d: V) {
        self.ctx.commencer();
        self.ctx.aller(a.x * self.sx, a.y * self.sy);
        for p in [b, c, d] {
            self.ctx.ligne(p.x * self.sx, p.y * self.sy);
        }
        self.ctx.fermer();
    }
    pub fn quad(&self, a: V, b: V, c: V, d: V, couleur: Couleur) {
        self.encre(couleur);
        self.chemin(a, b, c, d);
        self.ctx.remplir();
    }
    /// Quadrilatère en dégradé. Ses sommets viennent dans deux ordres
    /// différents selon la pièce : le dégradé suit la hauteur réelle de la
    /// facette.
    #[allow(clippy::too_many_arguments)]
    pub fn quad_degrade(
        &self,
        a: V,
        b: V,
        c: V,
        d: V,
        ca: Couleur,
        cb: Couleur,
        cc: Couleur,
        cd: Couleur,
    ) {
        let teinte = |v: Couleur| v.r + v.v + v.b;
        let croise = (teinte(ca) - teinte(cb)).abs() + (teinte(cc) - teinte(cd)).abs()
            > (teinte(ca) - teinte(cd)).abs() + (teinte(cb) - teinte(cc)).abs();
        let debut = melange(ca, if croise { cd } else { cb }, 0.5);
        let fin = melange(cc, if croise { cb } else { cd }, 0.5);
        let p = (a + if croise { d } else { b }) * 0.5;
        let q = (c + if croise { b } else { d }) * 0.5;
        let couleurs = [
            srgb(debut.r),
            srgb(debut.v),
            srgb(debut.b),
            debut.a.into(),
            srgb(fin.r),
            srgb(fin.v),
            srgb(fin.b),
            fin.a.into(),
        ];
        let degrade = Degrade::new(&couleurs);
        self.ctx.sauver();
        self.chemin(a, b, c, d);
        self.ctx.decouper();
        if let Some(degrade) = &degrade {
            self.ctx.degrade(
                degrade,
                Point {
                    x: p.x * self.sx,
                    y: p.y * self.sy,
                },
                Point {
                    x: q.x * self.sx,
                    y: q.y * self.sy,
                },
                3,
            );
        }
        self.ctx.restaurer();
    }
    fn ecrire(&self, r: Rect, s: &str, taille: f64, c: Couleur, gras: bool, centre: bool) {
        if s.is_empty() {
            return;
        }
        let Some(Some(ligne)) =
            avec_police(taille * self.k * 1.16, gras, |police| Ligne::new(s, police))
        else {
            return;
        };
        let (largeur, montee, descente) = ligne.mesures();
        let max = |a: f64, b: f64| if a < b { b } else { a };
        let e = if centre {
            plus_petit([
                1.,
                r.taille.largeur / max(1., largeur),
                r.taille.hauteur / max(1., montee + descente),
            ])
        } else {
            1.
        };
        let (x, y) = if centre {
            (
                r.milieu_x() - e * largeur * 0.5,
                r.milieu_y() + (montee - descente) * e * 0.5,
            )
        } else {
            (r.origine.x, r.origine.y + montee)
        };
        self.ctx.sauver();
        self.encre(c);
        self.ctx.translater(x, y);
        self.ctx.echelle(e, -e);
        self.ctx.matrice_texte_neutre();
        self.ctx.position_texte(0., 0.);
        self.ctx.ecrire(&ligne);
        self.ctx.restaurer();
    }
    /// Texte centré dans un cadre, réduit s'il déborde.
    #[allow(clippy::too_many_arguments)]
    pub fn centre(
        &self,
        x: impl Into<f64>,
        y: impl Into<f64>,
        w: impl Into<f64>,
        h: impl Into<f64>,
        s: &str,
        taille: impl Into<f64>,
        c: Couleur,
        gras: bool,
    ) {
        self.ecrire(self.rect(x, y, w, h), s, taille.into(), c, gras, true);
    }
    /// Texte dont le coin haut gauche est donné.
    pub fn texte(
        &self,
        x: impl Into<f64>,
        y: impl Into<f64>,
        s: &str,
        taille: impl Into<f64>,
        c: Couleur,
        gras: bool,
    ) {
        self.ecrire(self.rect(x, y, 0, 0), s, taille.into(), c, gras, false);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn srgb_aux_bornes() {
        assert_eq!(srgb(-3.), 0.);
        assert_eq!(srgb(0.), 0.);
        assert_eq!(srgb(7.), f64::from(1.055f32 - 0.055));
        assert_eq!(srgb(0.003), f64::from(0.003f32 * 12.92));
        assert!(srgb(f32::NAN).is_nan());
    }

    // Valeurs relevées sur l'original par le scénario « limites » du banc.
    #[test]
    fn corps_de_police_tronque_a_32_bits() {
        assert_eq!(corps_police(4.4), 5);
        assert_eq!(corps_police(255.5), 256);
        assert_eq!(corps_police(1e6), 256);
        assert_eq!(corps_police(2_147_483_647.5), 5);
        assert_eq!(corps_police(4_294_967_396.2), 100);
        assert_eq!(corps_police(f64::NAN), 5);
        assert_eq!(corps_police(f64::INFINITY), 5);
    }

    #[test]
    fn page_plus_large_que_l_image() {
        let ctx = Contexte::image_memoire(8, 8).unwrap();
        let c = Canevas::new(&ctx, 640., 720., 1280., 720., 4);
        assert_eq!((c.sx, c.sy, c.k), (0.5, 1., 0.5));
        assert_eq!(c.rect(10, 20, 30, 40), Rect::new(5., 20., 15., 40.));
        assert_eq!(c.tr("a", "b", "c"), "a");
    }
}
