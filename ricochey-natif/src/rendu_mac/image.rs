//! Images du disque : lecture des cartes PNG par le chargeur de MetalKit,
//! celui du client d'origine (conversion sRGB et niveaux réduits compris), et
//! écriture d'une capture en PNG (`png` de `Mac.mm`).
use super::ressources::{Appareil, Texture};
use objc2::msg_send;
use objc2::rc::{Allocated, Retained};
use objc2::runtime::{AnyClass, NSObject};
use objc2_foundation::{NSDictionary, NSError, NSNumber, NSString, NSURL};
use std::ffi::c_void;
use std::path::Path;
use std::ptr::{null, null_mut};

#[link(name = "MetalKit", kind = "framework")]
unsafe extern "C" {
    static MTKTextureLoaderOptionSRGB: &'static NSString;
    static MTKTextureLoaderOptionGenerateMipmaps: &'static NSString;
}
type Objet = *const c_void;
type Ctx = *mut c_void;
/// `kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst`.
const BGRX: u32 = (2 << 12) | 6;
#[link(name = "CoreGraphics", kind = "framework")]
unsafe extern "C" {
    static kCGColorSpaceSRGB: Objet;
    fn CGColorSpaceCreateWithName(nom: Objet) -> Objet;
    fn CGColorSpaceRelease(espace: Objet);
    fn CGBitmapContextCreate(
        donnees: *mut c_void,
        largeur: usize,
        hauteur: usize,
        bits: usize,
        pas: usize,
        espace: Objet,
        format: u32,
    ) -> Ctx;
    fn CGBitmapContextCreateImage(contexte: Ctx) -> Objet;
    fn CGContextRelease(contexte: Ctx);
    fn CGImageRelease(image: Objet);
}
#[link(name = "ImageIO", kind = "framework")]
unsafe extern "C" {
    fn CGImageDestinationCreateWithURL(
        adresse: Objet,
        genre: Objet,
        nombre: usize,
        options: Objet,
    ) -> Objet;
    fn CGImageDestinationAddImage(sortie: Objet, image: Objet, proprietes: Objet);
    fn CGImageDestinationFinalize(sortie: Objet) -> bool;
}
#[link(name = "CoreFoundation", kind = "framework")]
unsafe extern "C" {
    fn CFRelease(objet: Objet);
}

fn adresse(chemin: &Path) -> Option<Retained<NSURL>> {
    Some(NSURL::fileURLWithPath(&NSString::from_str(
        chemin.to_str()?,
    )))
}

/// `MTKTextureLoader` du périphérique.
pub struct Chargeur(Retained<NSObject>);
impl Chargeur {
    pub fn nouveau(gpu: &Appareil) -> Option<Self> {
        let classe = AnyClass::get(c"MTKTextureLoader")?;
        // SAFETY: `initWithDevice:` de MetalKit prend un périphérique Metal et
        // rend le chargeur, ou rien.
        let chargeur: Option<Retained<NSObject>> = unsafe {
            let brut: Allocated<NSObject> = msg_send![classe, alloc];
            msg_send![brut, initWithDevice: gpu]
        };
        chargeur.map(Self)
    }
    /// Carte PNG avec tous ses niveaux ; `srgb` pour une couleur, pas pour
    /// une normale.
    pub fn charger(&self, chemin: &Path, srgb: bool) -> Option<Retained<Texture>> {
        let adresse = adresse(chemin)?;
        // SAFETY: constantes de MetalKit, valides pour tout le processus.
        let cles = unsafe {
            [
                MTKTextureLoaderOptionSRGB,
                MTKTextureLoaderOptionGenerateMipmaps,
            ]
        };
        let options = NSDictionary::from_slices(
            &cles,
            &[&*NSNumber::new_bool(srgb), &*NSNumber::new_bool(true)],
        );
        // SAFETY: signature de `newTextureWithContentsOfURL:options:error:` ;
        // l'erreur n'est pas demandée, comme dans le client.
        unsafe {
            msg_send![
                &*self.0,
                newTextureWithContentsOfURL: &*adresse,
                options: &*options,
                error: null_mut::<*mut NSError>(),
            ]
        }
    }
}

/// Pixels BGRA d'une image rendue, tels que le GPU les a copiés.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Capture {
    pub largeur: usize,
    pub hauteur: usize,
    /// Octets par ligne, alignés sur 256.
    pub pas: usize,
    pub octets: Vec<u8>,
}
impl Capture {
    /// Écrit la capture en PNG sRGB, sans transparence.
    pub fn ecrire_png(&mut self, chemin: &Path) -> bool {
        if self.pas < self.largeur.saturating_mul(4)
            || self.octets.len() < self.pas.saturating_mul(self.hauteur)
        {
            return false;
        }
        let Some(adresse) = adresse(chemin) else {
            return false;
        };
        let genre = NSString::from_str("public.png");
        // SAFETY: le contexte lit `octets`, vivant et assez long (vérifié
        // ci-dessus) jusqu'à sa libération en fin de bloc. Chaque objet créé
        // est rendu une fois ; NSURL et NSString valent CFURL et CFString.
        unsafe {
            let espace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
            let contexte = CGBitmapContextCreate(
                self.octets.as_mut_ptr().cast(),
                self.largeur,
                self.hauteur,
                8,
                self.pas,
                espace,
                BGRX,
            );
            CGColorSpaceRelease(espace);
            if contexte.is_null() {
                return false;
            }
            let image = CGBitmapContextCreateImage(contexte);
            let sortie = CGImageDestinationCreateWithURL(
                Retained::as_ptr(&adresse).cast(),
                Retained::as_ptr(&genre).cast(),
                1,
                null(),
            );
            let mut ecrit = false;
            if !sortie.is_null() && !image.is_null() {
                CGImageDestinationAddImage(sortie, image, null());
                ecrit = CGImageDestinationFinalize(sortie);
            }
            if !sortie.is_null() {
                CFRelease(sortie);
            }
            if !image.is_null() {
                CGImageRelease(image);
            }
            CGContextRelease(contexte);
            ecrit
        }
    }
}
