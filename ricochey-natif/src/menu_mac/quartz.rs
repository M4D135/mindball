//! CoreGraphics, CoreText, ImageIO et CoreFoundation, tels que `Menu.mm` les
//! appelle : mêmes fonctions, mêmes arguments. Les objets du système sont
//! libérés à la fin de leur portée ; le reste du menu n'a aucun `unsafe`.
#![allow(non_snake_case, non_upper_case_globals)]
use std::ffi::{CStr, CString, c_char, c_void};
use std::ptr::{NonNull, null, null_mut};

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Point {
    pub x: f64,
    pub y: f64,
}
impl Point {
    pub const fn new(x: f64, y: f64) -> Self {
        Self { x, y }
    }
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Taille {
    pub largeur: f64,
    pub hauteur: f64,
}
/// `CGRect`.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Rect {
    pub origine: Point,
    pub taille: Taille,
}
#[repr(C)]
struct Transformation {
    a: f64,
    b: f64,
    c: f64,
    d: f64,
    tx: f64,
    ty: f64,
}

type Objet = *const c_void;
type Ctx = *mut c_void;

const ORDRE_32_PETIT: u32 = 2 << 12;
const ALPHA_PREMULTIPLIE_DEVANT: u32 = 2;
const ALPHA_PREMULTIPLIE_DERRIERE: u32 = 1;
const ALPHA_IGNORE_DERRIERE: u32 = 5;
const ROND: i32 = 1;
const FUSION_LUMIERE_DOUCE: i32 = 8;
const SANS_INTERPOLATION: i32 = 1;
const INTERPOLATION_HAUTE: i32 = 3;
const REMPLIR_ET_TRACER: i32 = 3;
const UTF8: u32 = 0x0800_0100;

#[link(name = "CoreFoundation", kind = "framework")]
unsafe extern "C" {
    static kCFTypeDictionaryKeyCallBacks: c_void;
    static kCFTypeDictionaryValueCallBacks: c_void;
    static kCFBooleanTrue: Objet;
    fn CFRelease(objet: Objet);
    fn CFGetTypeID(objet: Objet) -> usize;
    fn CFStringGetTypeID() -> usize;
    fn CFStringCreateWithCString(allocateur: Objet, texte: *const c_char, codage: u32) -> Objet;
    fn CFStringGetLength(texte: Objet) -> isize;
    fn CFStringGetMaximumSizeForEncoding(longueur: isize, codage: u32) -> isize;
    fn CFStringGetCString(texte: Objet, tampon: *mut c_char, taille: isize, codage: u32) -> u8;
    fn CFDictionaryCreate(
        allocateur: Objet,
        cles: *const Objet,
        valeurs: *const Objet,
        nombre: isize,
        rappels_cles: *const c_void,
        rappels_valeurs: *const c_void,
    ) -> Objet;
    fn CFAttributedStringCreate(allocateur: Objet, texte: Objet, attributs: Objet) -> Objet;
    fn CFDataCreate(allocateur: Objet, octets: *const u8, longueur: isize) -> Objet;
    fn CFAbsoluteTimeGetCurrent() -> f64;
    fn CFBundleGetMainBundle() -> Objet;
    fn CFBundleCopyResourceURL(paquet: Objet, nom: Objet, genre: Objet, dossier: Objet) -> Objet;
    fn CFBundleGetValueForInfoDictionaryKey(paquet: Objet, cle: Objet) -> Objet;
}

#[link(name = "CoreGraphics", kind = "framework")]
unsafe extern "C" {
    static kCGColorSpaceSRGB: Objet;
    static CGAffineTransformIdentity: Transformation;
    fn CGRectInset(r: Rect, dx: f64, dy: f64) -> Rect;
    fn CGRectGetMinY(r: Rect) -> f64;
    fn CGRectGetMaxY(r: Rect) -> f64;
    fn CGRectGetMaxX(r: Rect) -> f64;
    fn CGRectGetMidX(r: Rect) -> f64;
    fn CGRectGetMidY(r: Rect) -> f64;
    fn CGRectContainsPoint(r: Rect, p: Point) -> bool;
    fn CGRectIsEmpty(r: Rect) -> bool;
    fn CGColorSpaceCreateWithName(nom: Objet) -> Objet;
    fn CGColorSpaceRelease(espace: Objet);
    fn CGBitmapContextCreate(
        donnees: *mut c_void,
        largeur: usize,
        hauteur: usize,
        bits: usize,
        octets_par_ligne: usize,
        espace: Objet,
        format: u32,
    ) -> Ctx;
    fn CGBitmapContextGetData(c: Ctx) -> *mut c_void;
    fn CGBitmapContextGetBytesPerRow(c: Ctx) -> usize;
    fn CGBitmapContextGetHeight(c: Ctx) -> usize;
    fn CGBitmapContextCreateImage(c: Ctx) -> Objet;
    fn CGContextRelease(c: Ctx);
    fn CGContextSaveGState(c: Ctx);
    fn CGContextRestoreGState(c: Ctx);
    fn CGContextTranslateCTM(c: Ctx, x: f64, y: f64);
    fn CGContextScaleCTM(c: Ctx, x: f64, y: f64);
    fn CGContextSetLineJoin(c: Ctx, jointure: i32);
    fn CGContextSetLineCap(c: Ctx, bout: i32);
    fn CGContextSetLineWidth(c: Ctx, epaisseur: f64);
    fn CGContextSetRGBFillColor(c: Ctx, r: f64, v: f64, b: f64, a: f64);
    fn CGContextSetRGBStrokeColor(c: Ctx, r: f64, v: f64, b: f64, a: f64);
    fn CGContextSetAlpha(c: Ctx, a: f64);
    fn CGContextSetBlendMode(c: Ctx, mode: i32);
    fn CGContextSetInterpolationQuality(c: Ctx, qualite: i32);
    fn CGContextFillRect(c: Ctx, r: Rect);
    fn CGContextStrokeRect(c: Ctx, r: Rect);
    fn CGContextStrokeEllipseInRect(c: Ctx, r: Rect);
    fn CGContextBeginPath(c: Ctx);
    fn CGContextMoveToPoint(c: Ctx, x: f64, y: f64);
    fn CGContextAddLineToPoint(c: Ctx, x: f64, y: f64);
    fn CGContextClosePath(c: Ctx);
    fn CGContextAddPath(c: Ctx, chemin: Objet);
    fn CGContextFillPath(c: Ctx);
    fn CGContextStrokePath(c: Ctx);
    fn CGContextClip(c: Ctx);
    fn CGContextDrawLinearGradient(c: Ctx, degrade: Objet, de: Point, a: Point, options: u32);
    fn CGContextDrawRadialGradient(
        c: Ctx,
        degrade: Objet,
        debut: Point,
        rayon_debut: f64,
        fin: Point,
        rayon_fin: f64,
        options: u32,
    );
    fn CGContextReplacePathWithStrokedPath(c: Ctx);
    fn CGContextDrawPath(c: Ctx, mode: i32);
    fn CGContextDrawImage(c: Ctx, r: Rect, image: Objet);
    fn CGContextDrawTiledImage(c: Ctx, r: Rect, image: Objet);
    fn CGContextSetTextMatrix(c: Ctx, t: Transformation);
    fn CGContextSetTextPosition(c: Ctx, x: f64, y: f64);
    fn CGPathCreateWithRoundedRect(r: Rect, lx: f64, ly: f64, t: *const Transformation) -> Objet;
    fn CGPathRelease(chemin: Objet);
    fn CGGradientCreateWithColorComponents(
        espace: Objet,
        composantes: *const f64,
        positions: *const f64,
        nombre: usize,
    ) -> Objet;
    fn CGGradientRelease(degrade: Objet);
    fn CGDataProviderCreateWithCFData(donnees: Objet) -> Objet;
    fn CGDataProviderRelease(support: Objet);
    fn CGImageCreate(
        largeur: usize,
        hauteur: usize,
        bits_par_composante: usize,
        bits_par_pixel: usize,
        octets_par_ligne: usize,
        espace: Objet,
        format: u32,
        support: Objet,
        decodage: *const f64,
        interpoler: bool,
        intention: i32,
    ) -> Objet;
    fn CGImageCreateWithImageInRect(image: Objet, r: Rect) -> Objet;
    fn CGImageGetWidth(image: Objet) -> usize;
    fn CGImageGetHeight(image: Objet) -> usize;
    fn CGImageRelease(image: Objet);
}

#[link(name = "CoreText", kind = "framework")]
unsafe extern "C" {
    static kCTFontAttributeName: Objet;
    static kCTForegroundColorFromContextAttributeName: Objet;
    fn CTFontCreateWithName(nom: Objet, taille: f64, matrice: *const Transformation) -> Objet;
    fn CTLineCreateWithAttributedString(texte: Objet) -> Objet;
    fn CTLineGetTypographicBounds(
        ligne: Objet,
        montee: *mut f64,
        descente: *mut f64,
        interligne: *mut f64,
    ) -> f64;
    fn CTLineDraw(ligne: Objet, c: Ctx);
}

#[link(name = "ImageIO", kind = "framework")]
unsafe extern "C" {
    fn CGImageSourceCreateWithURL(adresse: Objet, options: Objet) -> Objet;
    fn CGImageSourceCreateImageAtIndex(source: Objet, rang: usize, options: Objet) -> Objet;
}

impl Rect {
    pub const fn new(x: f64, y: f64, largeur: f64, hauteur: f64) -> Self {
        Self {
            origine: Point { x, y },
            taille: Taille { largeur, hauteur },
        }
    }
    pub fn retrait(self, dx: f64, dy: f64) -> Self {
        // SAFETY: calcul pur sur une valeur.
        unsafe { CGRectInset(self, dx, dy) }
    }
    pub fn haut(self) -> f64 {
        // SAFETY: calcul pur sur une valeur.
        unsafe { CGRectGetMinY(self) }
    }
    pub fn bas(self) -> f64 {
        // SAFETY: calcul pur sur une valeur.
        unsafe { CGRectGetMaxY(self) }
    }
    pub fn droite(self) -> f64 {
        // SAFETY: calcul pur sur une valeur.
        unsafe { CGRectGetMaxX(self) }
    }
    pub fn milieu_x(self) -> f64 {
        // SAFETY: calcul pur sur une valeur.
        unsafe { CGRectGetMidX(self) }
    }
    pub fn milieu_y(self) -> f64 {
        // SAFETY: calcul pur sur une valeur.
        unsafe { CGRectGetMidY(self) }
    }
    pub fn contient(self, x: f64, y: f64) -> bool {
        // SAFETY: calcul pur sur des valeurs.
        unsafe { CGRectContainsPoint(self, Point { x, y }) }
    }
    pub fn vide(self) -> bool {
        // SAFETY: calcul pur sur une valeur.
        unsafe { CGRectIsEmpty(self) }
    }
}

/// `CFAbsoluteTimeGetCurrent`.
pub fn maintenant() -> f64 {
    // SAFETY: sans argument ni état.
    unsafe { CFAbsoluteTimeGetCurrent() }
}

/// Référence possédée sur un objet du système, rendue par la fonction donnée.
struct Possede(NonNull<c_void>, unsafe extern "C" fn(Objet));
impl Possede {
    fn new(objet: Objet, rendre: unsafe extern "C" fn(Objet)) -> Option<Self> {
        Some(Self(NonNull::new(objet.cast_mut())?, rendre))
    }
    fn lire(&self) -> Objet {
        self.0.as_ptr()
    }
}
impl Drop for Possede {
    fn drop(&mut self) {
        // SAFETY: l'objet vient d'une fonction Create ou Copy et n'est rendu
        // qu'une fois, ici.
        unsafe { (self.1)(self.lire()) }
    }
}

/// Texte de CoreFoundation, lu jusqu'au premier octet nul comme une chaîne C.
fn chaine(texte: &str) -> Option<Possede> {
    let fin = texte.find('\0').unwrap_or(texte.len());
    let c = CString::new(&texte[..fin]).ok()?;
    // SAFETY: `c` est une chaîne C valide pendant l'appel.
    Possede::new(
        unsafe { CFStringCreateWithCString(null(), c.as_ptr(), UTF8) },
        CFRelease,
    )
}
fn espace_srgb() -> Option<Possede> {
    // SAFETY: constante du système.
    Possede::new(
        unsafe { CGColorSpaceCreateWithName(kCGColorSpaceSRGB) },
        CGColorSpaceRelease,
    )
}

pub struct Chemin(Possede);
impl Chemin {
    /// `CGPathCreateWithRoundedRect`.
    pub fn arrondi(r: Rect, lx: f64, ly: f64) -> Option<Self> {
        // SAFETY: valeurs simples, sans transformation.
        Possede::new(
            unsafe { CGPathCreateWithRoundedRect(r, lx, ly, null()) },
            CGPathRelease,
        )
        .map(Self)
    }
}

pub struct Police(Possede);
impl Police {
    /// `CTFontCreateWithName`.
    pub fn nommee(nom: &str, taille: f64) -> Option<Self> {
        let nom = chaine(nom)?;
        // SAFETY: `nom` est une CFString vivante.
        Possede::new(
            unsafe { CTFontCreateWithName(nom.lire(), taille, null()) },
            CFRelease,
        )
        .map(Self)
    }
}

/// Ligne de texte prête à dessiner, de la couleur de remplissage du contexte.
pub struct Ligne(Possede);
impl Ligne {
    pub fn new(texte: &str, police: &Police) -> Option<Self> {
        let texte = chaine(texte)?;
        // SAFETY: deux clés et deux valeurs vivantes, retenues par le
        // dictionnaire ; les constantes sont celles du système.
        let ligne = unsafe {
            let cles = [
                kCTFontAttributeName,
                kCTForegroundColorFromContextAttributeName,
            ];
            let valeurs = [police.0.lire(), kCFBooleanTrue];
            let attributs = Possede::new(
                CFDictionaryCreate(
                    null(),
                    cles.as_ptr(),
                    valeurs.as_ptr(),
                    2,
                    &raw const kCFTypeDictionaryKeyCallBacks,
                    &raw const kCFTypeDictionaryValueCallBacks,
                ),
                CFRelease,
            )?;
            let riche = Possede::new(
                CFAttributedStringCreate(null(), texte.lire(), attributs.lire()),
                CFRelease,
            )?;
            CTLineCreateWithAttributedString(riche.lire())
        };
        Possede::new(ligne, CFRelease).map(Self)
    }
    /// Largeur, montée et descente typographiques.
    pub fn mesures(&self) -> (f64, f64, f64) {
        let (mut montee, mut descente) = (0., 0.);
        // SAFETY: ligne vivante et deux sorties valides.
        let largeur = unsafe {
            CTLineGetTypographicBounds(self.0.lire(), &mut montee, &mut descente, null_mut())
        };
        (largeur, montee, descente)
    }
}

pub struct Degrade(Possede);
impl Degrade {
    /// Deux couleurs sRGB, la première à l'origine.
    pub fn new(couleurs: &[f64; 8]) -> Option<Self> {
        Self::avec_positions(couleurs, None)
    }
    /// Dégradé de `n` couleurs, aux positions données ou par défaut.
    pub fn avec_positions(couleurs: &[f64], positions: Option<&[f64]>) -> Option<Self> {
        let espace = espace_srgb()?;
        let nombre = couleurs.len() / 4;
        if nombre == 0 {
            return None;
        }
        // SAFETY: composantes et positions vivent pendant l'appel.
        Possede::new(
            unsafe {
                CGGradientCreateWithColorComponents(
                    espace.lire(),
                    couleurs.as_ptr(),
                    positions.map_or(null(), |p| p.as_ptr()),
                    nombre,
                )
            },
            CGGradientRelease,
        )
        .map(Self)
    }
}

pub struct Image(Possede);
impl Image {
    /// Image opaque de pixels gris sur quatre octets, le dernier ignoré.
    pub fn grise(largeur: usize, hauteur: usize, pixels: &[u8]) -> Option<Self> {
        if pixels.len() != largeur.checked_mul(hauteur)?.checked_mul(4)? {
            return None;
        }
        // SAFETY: CFData copie les octets ; les dimensions décrivent exactement
        // cette copie, que l'image retient par son support.
        unsafe {
            let donnees = Possede::new(
                CFDataCreate(null(), pixels.as_ptr(), pixels.len() as isize),
                CFRelease,
            )?;
            let support = Possede::new(
                CGDataProviderCreateWithCFData(donnees.lire()),
                CGDataProviderRelease,
            )?;
            drop(donnees);
            let espace = espace_srgb()?;
            Possede::new(
                CGImageCreate(
                    largeur,
                    hauteur,
                    8,
                    32,
                    largeur * 4,
                    espace.lire(),
                    ALPHA_IGNORE_DERRIERE,
                    support.lire(),
                    null(),
                    false,
                    0,
                ),
                CGImageRelease,
            )
        }
        .map(Self)
    }
    /// Première image d'un fichier du paquet de l'application, décodée par
    /// ImageIO.
    pub fn du_paquet(nom: &str, extension: &str) -> Option<Self> {
        let (nom, extension) = (chaine(nom)?, chaine(extension)?);
        // SAFETY: le paquet principal vit autant que le processus ; les
        // autres objets sont vivants pendant chaque appel.
        unsafe {
            let paquet = CFBundleGetMainBundle();
            if paquet.is_null() {
                return None;
            }
            let adresse = Possede::new(
                CFBundleCopyResourceURL(paquet, nom.lire(), extension.lire(), null()),
                CFRelease,
            )?;
            let source = Possede::new(
                CGImageSourceCreateWithURL(adresse.lire(), null()),
                CFRelease,
            )?;
            Possede::new(
                CGImageSourceCreateImageAtIndex(source.lire(), 0, null()),
                CGImageRelease,
            )
        }
        .map(Self)
    }
    pub fn largeur(&self) -> usize {
        // SAFETY: image vivante.
        unsafe { CGImageGetWidth(self.0.lire()) }
    }
    pub fn hauteur(&self) -> usize {
        // SAFETY: image vivante.
        unsafe { CGImageGetHeight(self.0.lire()) }
    }
    /// `CGImageCreateWithImageInRect`.
    pub fn rogner(&self, r: Rect) -> Option<Self> {
        // SAFETY: image vivante.
        Possede::new(
            unsafe { CGImageCreateWithImageInRect(self.0.lire(), r) },
            CGImageRelease,
        )
        .map(Self)
    }
}

/// Texte d'une clé d'Info.plist du paquet principal, vide s'il manque ou
/// n'est pas une chaîne.
pub fn information_du_paquet(cle: &str) -> String {
    let Some(cle) = chaine(cle) else {
        return String::new();
    };
    // SAFETY: le paquet principal et ses valeurs vivent autant que le
    // processus ; le tampon a la taille annoncée.
    unsafe {
        let paquet = CFBundleGetMainBundle();
        if paquet.is_null() {
            return String::new();
        }
        let champ = CFBundleGetValueForInfoDictionaryKey(paquet, cle.lire());
        if champ.is_null() || CFGetTypeID(champ) != CFStringGetTypeID() {
            return String::new();
        }
        let taille = CFStringGetMaximumSizeForEncoding(CFStringGetLength(champ), UTF8) + 1;
        let Ok(octets) = usize::try_from(taille) else {
            return String::new();
        };
        let mut tampon = vec![0u8; octets];
        if CFStringGetCString(champ, tampon.as_mut_ptr().cast(), taille, UTF8) == 0 {
            return String::new();
        }
        CStr::from_bytes_until_nul(&tampon)
            .ok()
            .and_then(|c| c.to_str().ok())
            .unwrap_or_default()
            .to_owned()
    }
}

/// Contexte de dessin. Les tracés passent par `&self` : seul le système
/// touche aux pixels, que `octets` ne prête qu'en accès exclusif.
pub struct Contexte {
    ctx: NonNull<c_void>,
    possede: bool,
}
impl Drop for Contexte {
    fn drop(&mut self) {
        if self.possede {
            // SAFETY: contexte créé par `image_memoire`, rendu une seule fois.
            unsafe { CGContextRelease(self.ctx.as_ptr()) }
        }
    }
}
impl Contexte {
    /// Image en mémoire BGRA prémultipliée, sRGB, de `largeur` × `hauteur`
    /// pixels.
    pub fn image_memoire(largeur: usize, hauteur: usize) -> Option<Self> {
        Self::image_memoire_format(
            largeur,
            hauteur,
            largeur.checked_mul(4)?,
            ORDRE_32_PETIT | ALPHA_PREMULTIPLIE_DEVANT,
        )
    }
    /// Miniature de diffusion du pont : 18 × 12, pas de ligne imposé,
    /// alpha prémultiplié derrière.
    pub fn image_diffusion() -> Option<Self> {
        Self::image_memoire_format(
            18,
            12,
            0,
            ORDRE_32_PETIT | ALPHA_PREMULTIPLIE_DERRIERE,
        )
    }
    fn image_memoire_format(
        largeur: usize,
        hauteur: usize,
        octets_par_ligne: usize,
        format: u32,
    ) -> Option<Self> {
        let espace = espace_srgb()?;
        // SAFETY: mémoire allouée par CoreGraphics pour ces dimensions.
        let ctx = unsafe {
            CGBitmapContextCreate(
                null_mut(),
                largeur,
                hauteur,
                8,
                octets_par_ligne,
                espace.lire(),
                format,
            )
        };
        Some(Self {
            ctx: NonNull::new(ctx)?,
            possede: true,
        })
    }
    /// Contexte de l'hôte, qui en reste propriétaire.
    ///
    /// # Safety
    /// `ctx` doit être un `CGContextRef` valide aussi longtemps que la valeur
    /// rendue, et n'être employé par personne d'autre pendant ce temps.
    pub unsafe fn emprunter(ctx: *mut c_void) -> Option<Self> {
        Some(Self {
            ctx: NonNull::new(ctx)?,
            possede: false,
        })
    }
    fn c(&self) -> Ctx {
        self.ctx.as_ptr()
    }
    /// Pixels d'une image en mémoire, vide pour un autre contexte.
    pub fn octets(&mut self) -> &mut [u8] {
        // SAFETY: pour une image en mémoire, CoreGraphics donne un bloc de
        // `octets par ligne × hauteur` octets qui vit autant que le contexte ;
        // l'accès exclusif écarte tout tracé pendant le prêt.
        unsafe {
            let donnees = CGBitmapContextGetData(self.c());
            if donnees.is_null() {
                return &mut [];
            }
            let taille =
                CGBitmapContextGetBytesPerRow(self.c()) * CGBitmapContextGetHeight(self.c());
            std::slice::from_raw_parts_mut(donnees.cast(), taille)
        }
    }
    /// `CGBitmapContextCreateImage`.
    pub fn image(&self) -> Option<Image> {
        // SAFETY: contexte vivant ; rend nul si ce n'est pas une image.
        Possede::new(
            unsafe { CGBitmapContextCreateImage(self.c()) },
            CGImageRelease,
        )
        .map(Image)
    }
}
/// Chaque méthode est l'appel CoreGraphics du même nom sur un contexte vivant.
macro_rules! appels {
    ($($(#[$doc:meta])* $nom:ident($($arg:ident: $t:ty),*) => $f:ident($($e:expr),*);)*) => {
        impl Contexte {$(
            $(#[$doc])*
            pub fn $nom(&self $(, $arg: $t)*) {
                // SAFETY: contexte vivant, arguments passés par valeur ou
                // empruntés pendant l'appel.
                unsafe { $f(self.c() $(, $e)*) }
            }
        )*}
    };
}
appels! {
    sauver() => CGContextSaveGState();
    restaurer() => CGContextRestoreGState();
    translater(x: f64, y: f64) => CGContextTranslateCTM(x, y);
    echelle(x: f64, y: f64) => CGContextScaleCTM(x, y);
    jointures_rondes() => CGContextSetLineJoin(ROND);
    bouts_ronds() => CGContextSetLineCap(ROND);
    epaisseur(e: f64) => CGContextSetLineWidth(e);
    couleur_fond(r: f64, v: f64, b: f64, a: f64) => CGContextSetRGBFillColor(r, v, b, a);
    couleur_trait(r: f64, v: f64, b: f64, a: f64) => CGContextSetRGBStrokeColor(r, v, b, a);
    opacite(a: f64) => CGContextSetAlpha(a);
    fusion_lumiere_douce() => CGContextSetBlendMode(FUSION_LUMIERE_DOUCE);
    sans_interpolation() => CGContextSetInterpolationQuality(SANS_INTERPOLATION);
    interpolation_haute() => CGContextSetInterpolationQuality(INTERPOLATION_HAUTE);
    remplir_rect(r: Rect) => CGContextFillRect(r);
    tracer_rect(r: Rect) => CGContextStrokeRect(r);
    tracer_ellipse(r: Rect) => CGContextStrokeEllipseInRect(r);
    commencer() => CGContextBeginPath();
    aller(x: f64, y: f64) => CGContextMoveToPoint(x, y);
    ligne(x: f64, y: f64) => CGContextAddLineToPoint(x, y);
    fermer() => CGContextClosePath();
    ajouter(chemin: &Chemin) => CGContextAddPath(chemin.0.lire());
    remplir() => CGContextFillPath();
    tracer() => CGContextStrokePath();
    remplir_et_tracer() => CGContextDrawPath(REMPLIR_ET_TRACER);
    remplacer_chemin_trait() => CGContextReplacePathWithStrokedPath();
    decouper() => CGContextClip();
    /// `options` : 1 prolonge avant le départ, 2 après l'arrivée.
    degrade(d: &Degrade, de: Point, a: Point, options: u32) =>
        CGContextDrawLinearGradient(d.0.lire(), de, a, options);
    degrade_radial(d: &Degrade, debut: Point, rayon_debut: f64, fin: Point, rayon_fin: f64, options: u32) =>
        CGContextDrawRadialGradient(d.0.lire(), debut, rayon_debut, fin, rayon_fin, options);
    image_dans(r: Rect, image: &Image) => CGContextDrawImage(r, image.0.lire());
    paver(r: Rect, image: &Image) => CGContextDrawTiledImage(r, image.0.lire());
    position_texte(x: f64, y: f64) => CGContextSetTextPosition(x, y);
}
impl Contexte {
    pub fn matrice_texte_neutre(&self) {
        // SAFETY: contexte vivant et constante du système.
        unsafe {
            CGContextSetTextMatrix(
                self.c(),
                Transformation {
                    ..std::ptr::read(&raw const CGAffineTransformIdentity)
                },
            )
        }
    }
    pub fn ecrire(&self, ligne: &Ligne) {
        // SAFETY: ligne et contexte vivants.
        unsafe { CTLineDraw(ligne.0.lire(), self.c()) }
    }
}
