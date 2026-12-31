//! Textures du menu Metal et tracés communs de Ferro.
use super::quartz::Contexte;
pub use ferro_arcade::tableau::toile::*;
use objc2::rc::Retained;
use objc2::runtime::ProtocolObject;
use objc2_metal::{
    MTLDevice, MTLPixelFormat, MTLStorageMode, MTLTexture, MTLTextureDescriptor, MTLTextureUsage,
};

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
