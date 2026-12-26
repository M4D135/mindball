//! Fenêtre, vue Metal et délégué d'AppKit : les mêmes classes et les mêmes
//! appels que `Mac.mm`, déclarés à la main.
//!
//! La vue reste une `MTKView` : c'est elle qui cadence les images, fournit la
//! surface de la fenêtre et la redessine pendant un redimensionnement.
use super::dessin::Sortie;
use super::entrees::{Manette, Touche};
use super::etats::Application;
use super::format::Rect;
use super::systeme::{CapSonore, Demande, Systeme};
use super::{Arret, Resultat, captures::Essai};
use crate::rendu_mac::Cible;
use crate::rendu_mac::ressources::{Appareil, Texture};
use block2::RcBlock;
use objc2::rc::{Retained, Weak, autoreleasepool};
use objc2::runtime::{AnyClass, AnyObject, NSObject, NSObjectProtocol, ProtocolObject, Sel};
use objc2::{
    DefinedClass, MainThreadMarker, MainThreadOnly, class, define_class, extern_class, msg_send,
    sel,
};
use objc2_core_foundation::{CGPoint, CGRect, CGSize};
use objc2_foundation::{NSArray, NSBundle, NSString, ns_string};
use objc2_metal::{MTLClearColor, MTLCreateSystemDefaultDevice, MTLPixelFormat};
use objc2_quartz_core::{CACurrentMediaTime, CAMetalDrawable};
use ricochey::partie::Partie;
use ricochey::reglages::Reglages;
use ricochey::son::{PhaseMusicale, Son, Variante};
use ricochey::types::GenreBonus;
use std::cell::{OnceCell, RefCell};
use std::path::PathBuf;

const TITRE: &str = "Ricochey · Voyage C1 · 0.1.11 (56) · Profil temporaire";
// NSWindowStyleMask : titre, fermeture, réduction, redimensionnement.
const STYLE: usize = 1 | 1 << 1 | 1 << 2 | 1 << 3;
const PLEIN_ECRAN: usize = 1 << 14;
// NSEventModifierFlags.
const MAJUSCULE: usize = 1 << 17;
const RACCOURCI: usize = 1 << 18 | 1 << 19 | 1 << 20;
/// `NSAlertSecondButtonReturn`.
const SECOND_BOUTON: isize = 1001;
/// `NSTrackingMouseMoved | NSTrackingInVisibleRect | NSTrackingActiveInKeyWindow`.
const SUIVI: usize = 1 << 1 | 1 << 9 | 1 << 5;

type Objet = Retained<AnyObject>;

#[link(name = "MetalKit", kind = "framework")]
unsafe extern "C" {}
#[link(name = "GameController", kind = "framework")]
unsafe extern "C" {}
#[link(name = "AppKit", kind = "framework")]
unsafe extern "C" {
    fn arc4random_buf(octets: *mut std::ffi::c_void, taille: usize);
    fn NSTemporaryDirectory() -> Option<Retained<NSString>>;
}

extern_class!(
    /// `MTKView`, vue en NSObject : ses autres parents ne servent pas ici.
    #[unsafe(super(NSObject))]
    #[thread_kind = MainThreadOnly]
    pub struct MTKView;
);

define_class!(
    // SAFETY: MTKView accepte les sous-classes ; aucune méthode de vie d'objet
    // n'est redéfinie, et les signatures suivent les en-têtes d'AppKit.
    #[unsafe(super(MTKView))]
    #[thread_kind = MainThreadOnly]
    #[name = "Jeu"]
    // Une variable d'instance ne suit pas l'alignement sur 16 octets du jeu.
    #[ivars = OnceCell<Box<Application<Mac>>>]
    pub struct Jeu;

    impl Jeu {
        #[unsafe(method(isFlipped))]
        fn retournee(&self) -> bool {
            true
        }
        #[unsafe(method(acceptsFirstResponder))]
        fn accepte_le_clavier(&self) -> bool {
            true
        }
        #[unsafe(method(updateTrackingAreas))]
        fn suivre_souris(&self) {
            // SAFETY: méthodes de NSView et de NSTrackingArea, sur le fil principal.
            unsafe {
                let _: () = msg_send![super(self), updateTrackingAreas];
                let zones: Retained<NSArray<AnyObject>> = msg_send![self, trackingAreas];
                for zone in zones.iter() {
                    let _: () = msg_send![self, removeTrackingArea: &*zone];
                }
                let zone: objc2::rc::Allocated<AnyObject> =
                    msg_send![class!(NSTrackingArea), alloc];
                let zone: Objet = msg_send![
                    zone,
                    initWithRect: CGRect::ZERO,
                    options: SUIVI,
                    owner: self,
                    userInfo: None::<&AnyObject>
                ];
                let _: () = msg_send![self, addTrackingArea: &*zone];
            }
        }

        #[unsafe(method(mouseMoved:))]
        fn souris_bougee(&self, e: &AnyObject) {
            self.pointer(e, Application::souris_bougee);
        }
        #[unsafe(method(mouseDragged:))]
        fn souris_glissee(&self, e: &AnyObject) {
            self.pointer(e, Application::souris_glissee);
        }
        #[unsafe(method(rightMouseDragged:))]
        fn souris_glissee_droite(&self, e: &AnyObject) {
            self.pointer(e, Application::souris_glissee);
        }
        #[unsafe(method(mouseDown:))]
        fn bouton_gauche(&self, e: &AnyObject) {
            self.pointer(e, Application::bouton_gauche);
        }
        #[unsafe(method(mouseUp:))]
        fn bouton_gauche_relache(&self, _: &AnyObject) {
            self.avec(Application::bouton_gauche_relache);
        }
        #[unsafe(method(rightMouseDown:))]
        fn bouton_droit(&self, _: &AnyObject) {
            self.avec(Application::bouton_droit);
        }
        #[unsafe(method(rightMouseUp:))]
        fn bouton_droit_relache(&self, _: &AnyObject) {
            self.avec(Application::bouton_droit_relache);
        }
        #[unsafe(method(otherMouseDown:))]
        fn autre_bouton(&self, _: &AnyObject) {
            self.avec(Application::autre_bouton);
        }
        #[unsafe(method(scrollWheel:))]
        fn molette(&self, e: &AnyObject) {
            if self.app().is_some_and(|a| !a.molette()) {
                // SAFETY: évènement reçu, rendu à la classe mère.
                let _: () = unsafe { msg_send![super(self), scrollWheel: e] };
            }
        }
        #[unsafe(method(keyDown:))]
        fn touche(&self, e: &AnyObject) {
            if !self.clavier(e, Application::touche) {
                // SAFETY: évènement reçu, rendu à la classe mère.
                let _: () = unsafe { msg_send![super(self), keyDown: e] };
            }
        }
        #[unsafe(method(keyUp:))]
        fn touche_relachee(&self, e: &AnyObject) {
            if !self.clavier(e, Application::touche_relachee) {
                // SAFETY: évènement reçu, rendu à la classe mère.
                let _: () = unsafe { msg_send![super(self), keyUp: e] };
            }
        }

        // MTKViewDelegate : la vue est son propre délégué.
        #[unsafe(method(mtkView:drawableSizeWillChange:))]
        fn redimensionnee(&self, _: &AnyObject, _: CGSize) {
            self.avec(Application::redimensionner);
        }
        #[unsafe(method(drawInMTKView:))]
        fn dessiner(&self, _: &AnyObject) {
            if let Err(arret) = autoreleasepool(|_| self.image()) {
                arreter(arret);
            }
        }
    }
);

impl Jeu {
    fn creer(gpu: &Appareil, essai: bool, m: MainThreadMarker) -> Option<Retained<Self>> {
        let vue = Self::alloc(m).set_ivars(OnceCell::new());
        let cadre = rect(Rect::new(0., 0., 1100., 690.));
        // SAFETY: initialiseur désigné de MTKView, puis réglages de la vue.
        unsafe {
            let vue: Option<Retained<Self>> =
                msg_send![super(vue), initWithFrame: cadre, device: gpu];
            let vue = vue?;
            let _: () = msg_send![&vue, setDelegate: &*vue];
            let _: () = msg_send![&vue, setPreferredFramesPerSecond: 60isize];
            if essai {
                let _: () = msg_send![&vue, setFramebufferOnly: false];
            }
            let _: () = msg_send![&vue, setColorPixelFormat: MTLPixelFormat::BGRA8Unorm_sRGB];
            let _: () = msg_send![&vue, setDepthStencilPixelFormat: MTLPixelFormat::Depth32Float];
            let fond = MTLClearColor {
                red: 0.002,
                green: 0.003,
                blue: 0.008,
                alpha: 1.,
            };
            let _: () = msg_send![&vue, setClearColor: fond];
            let _: () = msg_send![&vue, setClearDepth: 1f64];
            Some(vue)
        }
    }
    /// Absente pendant le chargement.
    fn app(&self) -> Option<&Application<Mac>> {
        self.ivars().get().map(|a| &**a)
    }
    fn avec(&self, f: impl FnOnce(&Application<Mac>)) {
        if let Some(a) = self.app() {
            f(a);
        }
    }
    fn pointer(&self, e: &AnyObject, f: impl FnOnce(&Application<Mac>, f64, f64)) {
        // SAFETY: évènement de souris et méthode de NSView.
        let p: CGPoint = unsafe {
            let p: CGPoint = msg_send![e, locationInWindow];
            msg_send![self, convertPoint: p, fromView: None::<&AnyObject>]
        };
        self.avec(|a| f(a, p.x, p.y));
    }
    fn clavier(&self, e: &AnyObject, f: impl FnOnce(&Application<Mac>, &Touche) -> bool) -> bool {
        // SAFETY: accesseurs d'un évènement de clavier.
        let (code, repetee, mod_, lettres) = unsafe {
            let lettres: Option<Retained<NSString>> = msg_send![e, charactersIgnoringModifiers];
            let mod_: usize = msg_send![e, modifierFlags];
            let (code, repetee) = (msg_send![e, keyCode], msg_send![e, isARepeat]);
            (code, repetee, mod_, lettres)
        };
        let lettres = lettres.map(|l| l.to_string()).unwrap_or_default();
        let t = Touche {
            code,
            repetee,
            majuscule: mod_ & MAJUSCULE != 0,
            raccourci: mod_ & RACCOURCI != 0,
            lettres: &lettres,
        };
        self.app().is_some_and(|a| f(a, &t))
    }
    fn image(&self) -> Resultat<()> {
        let Some(app) = self.app() else {
            return Ok(());
        };
        // SAFETY: accesseurs de MTKView, sur le fil principal.
        let (surface, passe, profondeur) = unsafe {
            let surface: Option<Retained<ProtocolObject<dyn CAMetalDrawable>>> =
                msg_send![self, currentDrawable];
            let passe: Option<Objet> = msg_send![self, currentRenderPassDescriptor];
            let profondeur: Option<Retained<Texture>> = msg_send![self, depthStencilTexture];
            (surface, passe, profondeur)
        };
        let (Some(surface), Some(_), Some(profondeur)) = (surface, passe, profondeur) else {
            return Ok(());
        };
        app.dessiner(Sortie::Fenetre(Cible::Ecran {
            couleur: &surface.texture(),
            profondeur: &profondeur,
            image: (*surface).as_ref(),
        }))?;
        Ok(())
    }
}

define_class!(
    // SAFETY: NSObject sans contrainte ; signatures de NSApplicationDelegate
    // et de NSWindowDelegate.
    #[unsafe(super(NSObject))]
    #[thread_kind = MainThreadOnly]
    #[name = "RicocheyApp"]
    #[ivars = OnceCell<Weak<Jeu>>]
    struct Delegue;

    unsafe impl NSObjectProtocol for Delegue {}

    impl Delegue {
        #[unsafe(method(applicationShouldTerminateAfterLastWindowClosed:))]
        fn quitter_sans_fenetre(&self, _: &AnyObject) -> bool {
            true
        }
        #[unsafe(method(applicationWillTerminate:))]
        fn fermer(&self, _: &AnyObject) {
            self.avec(Application::fermer_partie);
        }
        #[unsafe(method(windowWillEnterFullScreen:))]
        fn entre(&self, _: &AnyObject) {
            self.avec(Application::transition_plein_ecran);
        }
        #[unsafe(method(windowWillExitFullScreen:))]
        fn sort(&self, _: &AnyObject) {
            self.avec(Application::transition_plein_ecran);
        }
        #[unsafe(method(windowDidFailToEnterFullScreen:))]
        fn entree_echouee(&self, _: &AnyObject) {
            self.avec(Application::plein_ecran_echoue);
        }
        #[unsafe(method(windowDidFailToExitFullScreen:))]
        fn sortie_echouee(&self, _: &AnyObject) {
            self.avec(Application::plein_ecran_echoue);
        }
        #[unsafe(method(windowDidEnterFullScreen:))]
        fn entree(&self, _: &AnyObject) {
            self.avec(|a| a.plein_ecran_reel(true));
        }
        #[unsafe(method(windowDidExitFullScreen:))]
        fn sortie(&self, _: &AnyObject) {
            self.avec(|a| a.plein_ecran_reel(false));
        }
        #[unsafe(method(windowDidResignKey:))]
        fn premier_plan_perdu(&self, _: &AnyObject) {
            self.avec(Application::perdre_premier_plan);
        }
    }
);
impl Delegue {
    fn avec(&self, f: impl FnOnce(&Application<Mac>)) {
        if let Some(jeu) = self.ivars().get().and_then(Weak::load) {
            jeu.avec(f);
        }
    }
}

/// Le vrai Mac.
pub struct Mac {
    /// La vue possède l'application, donc ce système.
    vue: Weak<Jeu>,
    /// Manette suivie : retenue, son adresse ne resservira pas à une autre.
    manette: RefCell<Option<Objet>>,
    son: RefCell<Son>,
}
impl Mac {
    fn fenetre(&self) -> Option<Objet> {
        let vue = self.vue.load()?;
        // SAFETY: accesseur de NSView.
        unsafe { msg_send![&*vue, window] }
    }
}
fn rect(r: Rect) -> CGRect {
    CGRect::new(CGPoint::new(r.x, r.y), CGSize::new(r.largeur, r.hauteur))
}
fn du_rect(r: CGRect) -> Rect {
    Rect::new(r.origin.x, r.origin.y, r.size.width, r.size.height)
}

// SAFETY de tout le bloc : messages d'AppKit et de GameController aux
// signatures des en-têtes, envoyés depuis le fil principal, celui de la vue.
impl Systeme for Mac {
    fn maintenant(&self) -> f64 {
        CACurrentMediaTime()
    }
    fn graine(&self) -> u64 {
        let mut g = 0u64;
        unsafe { arc4random_buf((&raw mut g).cast(), size_of::<u64>()) };
        g
    }

    fn taille(&self) -> (f64, f64) {
        let Some(vue) = self.vue.load() else {
            return (0., 0.);
        };
        let b: CGRect = unsafe { msg_send![&*vue, bounds] };
        (b.size.width, b.size.height)
    }
    fn poser_taille(&self, largeur: f64, hauteur: f64) {
        if let Some(vue) = self.vue.load() {
            let cadre = rect(Rect::new(0., 0., largeur, hauteur));
            let _: () = unsafe { msg_send![&*vue, setFrame: cadre] };
        }
    }

    fn fenetre_active(&self) -> bool {
        self.fenetre()
            .is_some_and(|f| unsafe { msg_send![&*f, isKeyWindow] })
    }
    fn feuille(&self) -> bool {
        self.fenetre().is_some_and(|f| {
            let feuille: Option<Objet> = unsafe { msg_send![&*f, attachedSheet] };
            feuille.is_some()
        })
    }
    fn plein_ecran(&self) -> bool {
        self.fenetre().is_some_and(|f| {
            let style: usize = unsafe { msg_send![&*f, styleMask] };
            style & PLEIN_ECRAN != 0
        })
    }
    fn basculer_plein_ecran(&self) {
        if let Some(f) = self.fenetre() {
            let _: () = unsafe { msg_send![&*f, toggleFullScreen: None::<&AnyObject>] };
        }
    }
    fn ecran_visible(&self) -> Option<Rect> {
        let f = self.fenetre()?;
        unsafe {
            let ecran: Option<Objet> = msg_send![&*f, screen];
            let ecran: Objet = match ecran {
                Some(e) => e,
                None => {
                    let principal: Option<Objet> = msg_send![class!(NSScreen), mainScreen];
                    principal?
                }
            };
            Some(du_rect(msg_send![&*ecran, visibleFrame]))
        }
    }
    fn cadre(&self) -> Rect {
        self.fenetre()
            .map_or_else(Rect::default, |f| du_rect(unsafe { msg_send![&*f, frame] }))
    }
    fn contenu_du_cadre(&self, cadre: Rect) -> Rect {
        self.fenetre().map_or(cadre, |f| {
            du_rect(unsafe { msg_send![&*f, contentRectForFrameRect: rect(cadre)] })
        })
    }
    fn cadre_du_contenu(&self, contenu: Rect) -> Rect {
        self.fenetre().map_or(contenu, |f| {
            du_rect(unsafe { msg_send![&*f, frameRectForContentRect: rect(contenu)] })
        })
    }
    fn poser_cadre(&self, cadre: Rect) {
        if let Some(f) = self.fenetre() {
            let _: () = unsafe { msg_send![&*f, setFrame: rect(cadre), display: true] };
        }
    }
    fn poser_minimum(&self, largeur: f64, hauteur: f64) {
        if let Some(f) = self.fenetre() {
            let taille = CGSize::new(largeur, hauteur);
            let _: () = unsafe { msg_send![&*f, setContentMinSize: taille] };
        }
    }
    fn poser_contenu(&self, largeur: f64, hauteur: f64) {
        if let Some(f) = self.fenetre() {
            let taille = CGSize::new(largeur, hauteur);
            let _: () = unsafe { msg_send![&*f, setContentSize: taille] };
        }
    }
    fn demander(&self, d: Demande) {
        let Some(f) = self.fenetre() else {
            return;
        };
        let vue = self.vue.clone();
        let reponse = RcBlock::new(move |bouton: isize| {
            if let Some(jeu) = vue.load() {
                jeu.avec(|a| a.repondre(&d.termine, bouton == SECOND_BOUTON));
            }
        });
        let boite = super::confirmation::confirmation(
            d.message,
            d.detail,
            d.boutons[0].0,
            d.boutons[1].0,
            d.sobre,
        );
        unsafe {
            let _: () =
                msg_send![&*boite, beginSheetModalForWindow: &*f, completionHandler: &*reponse];
        }
    }
    fn reduire_transparence(&self) -> bool {
        unsafe {
            let bureau: Objet = msg_send![class!(NSWorkspace), sharedWorkspace];
            msg_send![&*bureau, accessibilityDisplayShouldReduceTransparency]
        }
    }

    fn manette(&self) -> Option<(usize, Manette)> {
        let trouvee = unsafe {
            let liste: Retained<NSArray<AnyObject>> = msg_send![class!(GCController), controllers];
            liste.iter().find_map(|c| {
                let profil: Option<Objet> = msg_send![&*c, extendedGamepad];
                profil.map(|p| (c, lire_profil(&p)))
            })
        };
        let id = trouvee
            .as_ref()
            .map(|(c, m)| (Retained::as_ptr(c) as usize, *m));
        self.manette.replace(trouvee.map(|(c, _)| c));
        id
    }

    fn son_ouvrir(&self) -> bool {
        self.son.borrow_mut().ouvrir()
    }
    fn son_reglages(&self, r: &Reglages) {
        self.son.borrow().reglages(r);
    }
    fn son_volumes(&self, effets: f32, musique: f32) {
        self.son.borrow().volumes(effets, musique);
    }
    fn son_interface(&self, genre: u8) {
        self.son.borrow_mut().interface(genre);
    }
    fn son_lancer(&self) {
        self.son.borrow_mut().lancer();
    }
    fn son_pas(&self, jeu: &Partie, turbo: bool, reactif: bool) {
        self.son.borrow_mut().pas(jeu, turbo, reactif);
    }
    fn son_ambiance(&self, en_jeu: bool, turbo: bool, vies: i32, arcade: i32) {
        self.son.borrow().ambiance(en_jeu, turbo, vies, arcade);
    }
    fn son_filtre(&self, dose: f32, capsule: GenreBonus, variante: Variante, confort: bool) {
        self.son
            .borrow()
            .filtre_bonus(dose, capsule, variante, confort);
    }
    fn son_infini(&self, atelier: i32) {
        self.son.borrow().infini(atelier);
    }
    fn son_voyage(&self, c: CapSonore) {
        self.son.borrow_mut().voyage(
            c.actif, c.cibles, c.etape, c.arrivee, c.turbo, c.inverse, c.polarite,
        );
    }
    fn son_phase(&self) -> PhaseMusicale {
        self.son.borrow().phase_musicale()
    }
}
/// Lit un `GCExtendedGamepad`.
fn lire_profil(p: &AnyObject) -> Manette {
    // SAFETY: sticks, croix, boutons, épaules et gâchettes existent sur tout
    // profil complet.
    unsafe {
        let axes = |s: Sel| -> [f32; 2] {
            let baton: Objet = msg_send![p, performSelector: s];
            let x: Objet = msg_send![&*baton, xAxis];
            let y: Objet = msg_send![&*baton, yAxis];
            [msg_send![&*x, value], msg_send![&*y, value]]
        };
        let bouton = |s: Sel| -> Objet { msg_send![p, performSelector: s] };
        let presse = |s: Sel| -> bool { msg_send![&*bouton(s), isPressed] };
        let valeur = |s: Sel| -> f32 { msg_send![&*bouton(s), value] };
        Manette {
            gauche: axes(sel!(leftThumbstick)),
            droite: axes(sel!(rightThumbstick)),
            croix: axes(sel!(dpad)),
            a: presse(sel!(buttonA)),
            b: presse(sel!(buttonB)),
            x: presse(sel!(buttonX)),
            menu: presse(sel!(buttonMenu)),
            epaules: [presse(sel!(leftShoulder)), presse(sel!(rightShoulder))],
            gachettes: [valeur(sel!(leftTrigger)), valeur(sel!(rightTrigger))],
        }
    }
}

fn arreter(arret: Arret) -> ! {
    match arret {
        Arret::Code(code) => std::process::exit(code),
        // L'original laisse passer son exception : macOS relève la panne.
        Arret::Panne(texte) => {
            eprintln!("Ricochey: {texte}");
            std::process::abort()
        }
    }
}

/// Profil du joueur, dans le dossier temporaire de l'utilisateur : C1 est un
/// candidat, il ne touche pas aux sauvegardes du jeu publié.
fn chemin_profil() -> Option<String> {
    // SAFETY: fonction de Foundation, sans argument.
    let tmp = unsafe { NSTemporaryDirectory() }?;
    Some(
        PathBuf::from(tmp.to_string())
            .join("Ricochey-Voyage-C1/Ricochey FERRO/Profil.plist")
            .to_string_lossy()
            .into_owned(),
    )
}

/// Comment le programme démarre.
pub enum Demarrage {
    Normal,
    Essai,
    /// Quatre images du titre, sans fenêtre, profil ni audio.
    Verification,
}

fn executer(demarrage: Demarrage) -> Resultat<i32> {
    let m = MainThreadMarker::new().ok_or("Fil principal attendu")?;
    let essai = match demarrage {
        Demarrage::Essai => Some(Essai::lire(|nom| std::env::var(nom).ok())?),
        Demarrage::Verification => Some(Essai::verification()),
        Demarrage::Normal => None,
    };
    let hors_ecran = essai.as_ref().filter(|e| e.hors_ecran);
    let hors_ecran = hors_ecran.map(Essai::images_hors_ecran);
    let controle = essai.is_some();
    let profil = match &essai {
        Some(e) => e.profil().map(str::to_owned),
        None => chemin_profil(),
    };
    // SAFETY de la fonction : messages d'AppKit aux signatures des en-têtes,
    // depuis le fil principal.
    let app: Objet = unsafe { msg_send![class!(NSApplication), sharedApplication] };
    let delegue = Delegue::alloc(m).set_ivars(OnceCell::new());
    let delegue: Retained<Delegue> = unsafe { msg_send![super(delegue), init] };
    unsafe {
        let _: () = msg_send![&*app, setDelegate: &*delegue];
        let _: bool = msg_send![&*app, setActivationPolicy: isize::from(controle)];
    }
    let gpu = MTLCreateSystemDefaultDevice().ok_or("Metal n’a pas trouvé de GPU")?;
    let vue = Jeu::creer(&gpu, controle, m).ok_or("Vue Metal indisponible")?;
    let ressources = NSBundle::mainBundle()
        .resourcePath()
        .map(|p| PathBuf::from(p.to_string()))
        .ok_or("Ressources absentes")?;
    let mac = Mac {
        vue: Weak::from_retained(&vue),
        manette: RefCell::default(),
        son: RefCell::default(),
    };
    let jeu = Application::new(mac, &gpu, &ressources, profil, essai)?;
    // Une seule application par vue : la cellule est encore vide.
    let _ = vue.ivars().set(Box::new(jeu));
    let _ = delegue.ivars().set(Weak::from_retained(&vue));

    if matches!(demarrage, Demarrage::Verification) {
        let Some(jeu) = vue.app() else {
            return Err("Application absente".into());
        };
        jeu.changer(|e| e.route_voyage_v3 = true);
        for _ in 0..4 {
            if let Err(_) = autoreleasepool(|_| jeu.dessiner(Sortie::HorsEcran { capturer: false }))
            {
                return Err(Arret::Code(3));
            }
        }
        let ok = jeu.images() == 4
            && jeu.etat().ecran == crate::menu_mac::Ecran::Titre
            && !jeu.a_profil()
            && !jeu.partie_profil()
            && !jeu.audio();
        if ok {
            println!(
                "Démarrage Metal {}, quatre images du titre, sans fenêtre, profil ni audio.",
                jeu.gpu_nom()
            );
            return Ok(0);
        }
        return Err(Arret::Code(3));
    }

    let fenetre = unsafe {
        let cadre: CGRect = msg_send![&*vue, frame];
        let f: objc2::rc::Allocated<AnyObject> = msg_send![class!(NSWindow), alloc];
        let f: Objet = msg_send![
            f,
            initWithContentRect: cadre,
            styleMask: STYLE,
            backing: 2usize,
            defer: false
        ];
        let _: () = msg_send![&*app, setMainMenu: &*barre()];
        let _: () = msg_send![&*f, setDelegate: &*delegue];
        let _: () = msg_send![&*f, setReleasedWhenClosed: false];
        let _: () = msg_send![&*f, setTitle: &*NSString::from_str(TITRE)];
        let _: () = msg_send![&*f, setContentMinSize: CGSize::new(400., 330.)];
        let _: () = msg_send![&*f, setContentView: &*vue];
        let _: () = msg_send![&*f, center];
        f
    };
    let Some(jeu) = vue.app() else {
        return Err("Application absente".into());
    };
    if let Some(images) = hors_ecran {
        println!("QA HORS ÉCRAN : aucune présentation AppKit.");
        for _ in 0..images {
            autoreleasepool(|_| jeu.dessiner(Sortie::HorsEcran { capturer: false }))?;
        }
        return Ok(95);
    }
    let cadre: CGRect = unsafe { msg_send![&*vue, frame] };
    if cadre.size.height > cadre.size.width {
        jeu.dimensionner(true);
    }
    unsafe {
        let _: () = msg_send![&*fenetre, makeKeyAndOrderFront: None::<&AnyObject>];
        let _: bool = msg_send![&*fenetre, makeFirstResponder: &*vue];
        if !controle {
            let _: () = msg_send![&*app, activate];
            if jeu.etat().plein_ecran {
                let _: () = msg_send![&*fenetre, toggleFullScreen: None::<&AnyObject>];
            }
        }
        let _: () = msg_send![&*app, run];
        let _: () = msg_send![&*app, setDelegate: None::<&AnyObject>];
    }
    Ok(0)
}
/// Barre de menus : Quitter, avec son raccourci.
fn barre() -> Objet {
    let nouveau = |classe: &AnyClass| -> Objet {
        // SAFETY: `new` d'un menu ou d'une ligne de menu.
        unsafe { msg_send![classe, new] }
    };
    let (barre, application) = (nouveau(class!(NSMenu)), nouveau(class!(NSMenuItem)));
    let commandes = nouveau(class!(NSMenu));
    // SAFETY: messages de NSMenu ; `terminate:` va à l'application.
    unsafe {
        let _: () = msg_send![&*barre, addItem: &*application];
        let _: Objet = msg_send![
            &*commandes,
            addItemWithTitle: ns_string!("Quitter Ricochey"),
            action: sel!(terminate:),
            keyEquivalent: ns_string!("q")
        ];
        let _: () = msg_send![&*application, setSubmenu: &*commandes];
    }
    barre
}

/// Le programme entier ; rend son code de sortie.
pub fn principal(demarrage: Demarrage) -> i32 {
    autoreleasepool(|_| match executer(demarrage) {
        Ok(code) | Err(Arret::Code(code)) => code,
        Err(Arret::Panne(texte)) => {
            eprintln!("Ricochey: {texte}");
            2
        }
    })
}
