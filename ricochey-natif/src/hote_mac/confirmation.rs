//! Boîte de confirmation en verre (`VerreConfirmation.hpp`) : AppKit garde la
//! feuille, l'ordre de tabulation et le choix sûr ; seule l'explication se
//! glisse dans le verre.
use objc2::rc::{Retained, autoreleasepool};
use objc2::runtime::{AnyClass, AnyObject};
use objc2::{class, msg_send};
use objc2_core_foundation::{CGPoint, CGRect, CGSize};
use objc2_foundation::{NSString, ns_string};

type Objet = Retained<AnyObject>;

#[link(name = "AppKit", kind = "framework")]
unsafe extern "C" {
    static NSFontWeightMedium: f64;
}
#[link(name = "Foundation", kind = "framework")]
unsafe extern "C" {
    fn NSClassFromString(nom: &NSString) -> Option<Retained<AnyClass>>;
}

/// `NSVisualEffectMaterialHUDWindow`.
const MATERIAU_HUD: isize = 13;
/// `NSVisualEffectBlendingModeWithinWindow`.
const MELANGE_DANS_FENETRE: isize = 1;
/// `NSTextAlignmentCenter`.
const CENTRE: isize = 1;

fn teal(alpha: f64) -> Objet {
    unsafe {
        let couleur: Objet = msg_send![class!(NSColor), systemTealColor];
        msg_send![&*couleur, colorWithAlphaComponent: alpha]
    }
}

fn plaque_verre(plaque: &Objet, sobre: bool) {
    unsafe {
        let _: () = msg_send![plaque, setWantsLayer: true];
        let calque: Objet = msg_send![plaque, layer];
        let _: () = msg_send![&*calque, setMasksToBounds: true];
        let _: () = msg_send![&*calque, setCornerRadius: 19f64];
        let _: () = msg_send![&*calque, setBorderWidth: 1f64];
        let teinte: Objet = msg_send![class!(NSColor), systemTealColor];
        let teinte: Objet = msg_send![&*teinte, colorWithAlphaComponent: 0.48f64];
        let bordure: *const std::ffi::c_void = msg_send![&*teinte, CGColor];
        let _: () = msg_send![&*calque, setBorderColor: bordure];
        if sobre {
            let fond: Objet = msg_send![class!(NSColor), controlBackgroundColor];
            let fond: *const std::ffi::c_void = msg_send![&*fond, CGColor];
            let _: () = msg_send![&*calque, setBackgroundColor: fond];
        }
    }
}

/// Alerte de confirmation : premier bouton sûr, second qui accepte.
pub fn confirmation(
    titre: &str,
    explication: &str,
    garder: &str,
    recommencer: &str,
    sobre: bool,
) -> Objet {
    autoreleasepool(|_| {
        unsafe {
            let boite: Objet = msg_send![class!(NSAlert), new];
            let _: () = msg_send![&*boite, setMessageText: &*NSString::from_str(titre)];
            let _: () = msg_send![&*boite, setInformativeText: &*ns_string!("")];
            let bouton: Objet = msg_send![&*boite, addButtonWithTitle: &*NSString::from_str(garder)];
            let _: () = msg_send![&*bouton, setKeyEquivalent: &*ns_string!("\r")];
            let bouton: Objet =
                msg_send![&*boite, addButtonWithTitle: &*NSString::from_str(recommencer)];
            let _: () = msg_send![&*bouton, setKeyEquivalent: &*ns_string!("")];
            let large: f64 = 260.;
            let marge: f64 = 16.;
            let texte: Objet =
                msg_send![class!(NSTextField), wrappingLabelWithString: &*NSString::from_str(explication)];
            let police: Objet =
                msg_send![class!(NSFont), systemFontOfSize: 13f64, weight: NSFontWeightMedium];
            let _: () = msg_send![&*texte, setFont: &*police];
            let _: () = msg_send![&*texte, setAlignment: CENTRE];
            let couleur: Objet = msg_send![class!(NSColor), labelColor];
            let _: () = msg_send![&*texte, setTextColor: &*couleur];
            let _: () = msg_send![&*texte, setMaximumNumberOfLines: 0isize];
            let _: () = msg_send![&*texte, setPreferredMaxLayoutWidth: large - 2. * marge];
            let cellule: Objet = msg_send![&*texte, cell];
            let taille: CGSize = msg_send![
                &*cellule,
                cellSizeForBounds: CGRect::new(
                    CGPoint::new(0., 0.),
                    CGSize::new(large - 2. * marge, 1000.)
                )
            ];
            let hauteur = taille.height.ceil() + 2.;
            let _: () = msg_send![
                &*texte,
                setFrame: CGRect::new(
                    CGPoint::new(marge, marge),
                    CGSize::new(large - 2. * marge, hauteur)
                )
            ];
            let cadre = CGRect::new(
                CGPoint::new(0., 0.),
                CGSize::new(large, hauteur + 2. * marge),
            );
            let alloue: objc2::rc::Allocated<AnyObject> = msg_send![class!(NSView), alloc];
            let contenu: Objet = msg_send![alloue, initWithFrame: cadre];
            let _: () = msg_send![&*contenu, addSubview: &*texte];
            if !sobre {
                if let Some(classe) = NSClassFromString(ns_string!("NSGlassEffectView")) {
                    let alloue: objc2::rc::Allocated<AnyObject> = msg_send![&*classe, alloc];
                    let verre: Objet = msg_send![alloue, initWithFrame: cadre];
                    let _: () = msg_send![&*verre, setCornerRadius: 19f64];
                    let teinte: Objet = teal(0.12);
                    let _: () = msg_send![&*verre, setTintColor: &*teinte];
                    let _: () = msg_send![&*verre, setContentView: &*contenu];
                    let _: () = msg_send![&*boite, setAccessoryView: &*verre];
                    return boite;
                }
                let alloue: objc2::rc::Allocated<AnyObject> = msg_send![class!(NSVisualEffectView), alloc];
                let mat: Objet = msg_send![alloue, initWithFrame: cadre];
                let _: () = msg_send![&*mat, setMaterial: MATERIAU_HUD];
                let _: () = msg_send![&*mat, setBlendingMode: MELANGE_DANS_FENETRE];
                let _: () = msg_send![&*mat, addSubview: &*contenu];
                let _: () = msg_send![&*boite, setAccessoryView: &*mat];
            } else {
                let _: () = msg_send![&*boite, setAccessoryView: &*contenu];
            }
            let plaque: Objet = msg_send![&*boite, accessoryView];
            plaque_verre(&plaque, sobre);
            boite
        }
    })
}
