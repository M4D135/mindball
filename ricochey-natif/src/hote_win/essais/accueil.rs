//! `--essai-accueil` : l'accueil peint par la vraie fenêtre, ses images et
//! ses zones.
use super::super::application::Application;
use super::super::procedure::{creer_fenetre, version_executable};
use super::super::systeme::*;
use super::super::{INFINI, VOYAGE, executable};
use super::{Dossier, Echec, Journal, REPRISE, voisin};
use crate::menu_win::CibleAccueil;
use crate::menu_win::gdi::{BI_RGB, DIB_RGB_COLORS, EnteteImage, Gdi, Poignee, rgb};
use ricochey::modes::Mode;
use std::fs::File;
use std::io::Write;
use std::path::Path;
use std::rc::Rc;

/// `int(std::lround(x))`.
fn arrondi(x: f32) -> i32 {
    x.round() as i32
}
/// Peint l'accueil dans une image, la copie dans `chemin` et vérifie la carte
/// choisie et la photo.
fn capturer<S: Systeme>(
    a: &Application<S>,
    out: &mut Journal,
    chemin: &Path,
) -> Result<(), Echec> {
    let s = &a.systeme;
    let mut gdi = s.gdi();
    let (w, h) = a.largeur_hauteur();
    let entete = EnteteImage {
        largeur: w,
        hauteur: -h,
        plans: 1,
        bits: 32,
        compression: BI_RGB,
    };
    let dc = gdi.create_compatible_dc(Poignee::NULLE);
    let (image, pixels) = gdi.create_dib_section(dc, &entete, DIB_RGB_COLORS);
    if dc.nulle() || image.nulle() || pixels.is_null() {
        if !image.nulle() {
            gdi.delete_object(image);
        }
        if !dc.nulle() {
            gdi.delete_dc(dc);
        }
        return Err("Tampon de capture accueil".into());
    }
    let ancienne = gdi.select_object(dc, image);
    a.message(WM_PRINTCLIENT, dc.0 as usize, PRF_CLIENT);
    gdi.gdi_flush();
    let l = a.accueil();
    let (sx, sy) = (l.sx(), l.sy());
    let infini = a.selection.get() == INFINI;
    let r = l.carte(infini);
    let couleur = s.lire_point(
        dc,
        arrondi((r.x + 1.) * sx),
        arrondi((r.y + r.h / 2.) * sy),
    );
    let p = l.photo();
    let mut echantillons = Vec::new();
    for yi in 5..9 {
        for xi in 5..8 {
            let x = ((p.x + p.w * xi as f32 / 10.) * sx) as i32;
            let y = ((p.y + p.h * yi as f32 / 10.) * sy) as i32;
            let c = s.lire_point(dc, x, y);
            if c != CLR_INVALID && !echantillons.contains(&c) {
                echantillons.push(c);
            }
        }
    }
    let c = l.recadrage(1100., 690.);
    let milieu = p.y * sy + p.h * sy * 0.5 - c.h * 0.49;
    let recadre = c.w >= p.w * sx - 0.01
        && c.h >= p.h * sy - 0.01
        && (c.w / c.h - 1100. / 690.).abs() < 0.001
        && (c.y - milieu).abs() < 0.001;
    let accent = if infini {
        rgb(83, 232, 218)
    } else {
        rgb(255, 168, 97)
    };
    let taille = w as usize * h as usize * 4;
    // SAFETY : la section DIB vient d'être créée à cette taille et vit encore.
    let points = unsafe { std::slice::from_raw_parts(pixels.cast::<u8>(), taille) };
    let ecrit = ecrire_bmp(chemin, w, h, points).is_ok();
    gdi.select_object(dc, ancienne);
    gdi.delete_object(image);
    gdi.delete_dc(dc);
    out.exiger(
        ecrit && couleur == accent,
        "La carte active est peinte par la vraie fenetre, avec le bon accent",
    )?;
    out.exiger(
        echantillons.len() >= 8 && recadre,
        "La photo est réellement peinte et recadrée aux mêmes proportions que le Mac",
    )
}
/// Image BGRA de haut en bas.
fn ecrire_bmp(chemin: &Path, w: i32, h: i32, points: &[u8]) -> std::io::Result<()> {
    let taille = points.len() as u32;
    let mut f = File::create(chemin)?;
    let mut entete = Vec::with_capacity(54);
    entete.extend(0x4d42u16.to_le_bytes());
    for x in [54 + taille, 0, 54, 40, w as u32, (-h) as u32] {
        entete.extend(x.to_le_bytes());
    }
    entete.extend(1u16.to_le_bytes());
    entete.extend(32u16.to_le_bytes());
    entete.extend([0; 24]);
    f.write_all(&entete)?;
    f.write_all(points)
}

pub fn essai<S: Systeme>(s: &S, journal: &Path) -> Result<i32, Echec> {
    let mut out = Journal::ouvrir(journal, "Journal d'accueil inaccessible")?;
    let dossier = Dossier::creer(s, "Ricochey-pont-test-", "Dossier d'essai non isolé")?;
    let a = Rc::new(Application::new(
        s.clone(),
        &dossier.0.join("Voyage-Prisme.sauve"),
        false,
    )?);
    // Le bureau peut être plus petit que la surface à comparer.
    a.taille_capture.set(true);
    let f = creer_fenetre(&a)?;
    out.exiger(
        !a.actif.get() && a.point.get().is_none(),
        "La fenetre normale attend le choix, sans partie lancee",
    )?;
    out.exiger(
        s.etat_ligne(s.sous_menu(s.menu_de(f), 0), 117) == u32::MAX,
        "Seul le Voyage de campagne est au menu",
    )?;
    a.enfoncer(usize::from(b'V'));
    out.exiger(
        !a.actif.get(),
        "Le raccourci de laboratoire est absent du candidat",
    )?;
    let redimensionner = |out: &mut Journal, w: i32, h: i32| {
        a.dimensionner(w, h);
        let r = s.zone_cliente(f).unwrap_or_default();
        out.ecrire(&format!(
            "Zone cliente {}x{} (attendu {w}x{h}).\n",
            r.droite, r.bas
        ));
        out.exiger(
            (r.droite, r.bas) == (w, h) && a.largeur_hauteur() == (w, h),
            "Fenetre aux dimensions clientes exactes de comparaison Mac",
        )
    };
    let photo = a.pont.borrow().image();
    let mut gdi = s.gdi();
    out.exiger(
        photo.is_some_and(|p| {
            gdi.gdip_get_image_width(p) == 1100 && gdi.gdip_get_image_height(p) == 690
        }),
        "Photo originale du pont chargée depuis les Ressources du jeu",
    )?;
    let version = a.version_pont.borrow().clone();
    out.exiger(
        !version.is_empty() && a.accueil().version == version_executable(s, &executable(s)?),
        "Le vrai PE Windows fournit la version affichée",
    )?;
    out.ecrire(&format!("Version produit PE : {version}.\n"));
    redimensionner(&mut out, 1280, 720)?;
    let capture = |out: &mut Journal, nom| capturer(&a, out, &voisin(journal, nom));
    capture(&mut out, "Accueil-Windows-Voyage.bmp")?;
    a.enfoncer(VK_RIGHT);
    out.exiger(
        a.selection.get() == INFINI && !a.actif.get(),
        "Fleche droite selectionne Infini sans lancer",
    )?;
    capture(&mut out, "Accueil-Windows-Infini.bmp")?;
    a.point.set(Some(REPRISE));
    a.enfoncer(VK_TAB);
    out.exiger(
        a.focus.get() == CibleAccueil::Nouveau && !a.actif.get(),
        "Tab sélectionne Nouveau sans lancer une partie",
    )?;
    a.enfoncer(VK_TAB);
    a.enfoncer(VK_TAB);
    a.enfoncer(VK_TAB);
    out.exiger(
        a.focus.get() == CibleAccueil::Demo && !a.actif.get(),
        "Tab atteint la Démo sans confondre les deux vols",
    )?;
    a.enfoncer(VK_RETURN);
    out.exiger(
        a.presentation.get() && a.actif.get(),
        "Entrée sur Démo démarre la démonstration",
    )?;
    a.enfoncer(VK_ESCAPE);
    a.enfoncer(VK_RIGHT);
    a.enfoncer(VK_RETURN);
    let infini = {
        let jeu = a.jeu.borrow();
        jeu.mode() == Mode::INFINI && jeu.etat().tick == 0
    };
    out.exiger(
        a.actif.get() && infini && a.point.get().is_some_and(|p| p.section == 105),
        "Entree lance le vrai Infini sans modifier la reprise",
    )?;
    a.actif.set(false);
    let l = a.accueil();
    let (v, n) = (l.carte(false), l.nouveau());
    // L'original passe par des entiers avant l'échelle.
    let x = |p: f32| arrondi((p as i32) as f32 * l.sx());
    let y = |p: f32| arrondi((p as i32) as f32 * l.sy());
    out.exiger(
        l.cible(x(n.x + n.w / 2.), y(n.y + n.h / 2.)) == CibleAccueil::Nouveau
            && l.cible(0, 0) == CibleAccueil::Aucune,
        "Zones Nouveau et marge distinctes",
    )?;
    let ici = assembler(x(v.x + 40.), y(v.y + 65.));
    a.message(WM_LBUTTONDOWN, MK_LBUTTON, ici);
    let repris = {
        let jeu = a.jeu.borrow();
        jeu.etat().stage == 105 && jeu.etat().score == 43210
    };
    out.exiger(
        a.actif.get() && repris && !a.clic.get() && !a.lancer.get(),
        "Clic sur Voyage reprend au sas 106, sans mouvement ni tir parasite",
    )?;
    a.actif.set(false);
    a.selection.set(VOYAGE);
    redimensionner(&mut out, 440, 956)?;
    out.exiger(
        a.accueil().vertical(),
        "Une fenetre etroite empile les deux cartes",
    )?;
    capture(&mut out, "Accueil-Windows-Portrait-Reprise.bmp")?;
    a.point.set(None);
    capture(&mut out, "Accueil-Windows-Portrait.bmp")?;
    s.detruire_fenetre(f);
    Ok(0)
}
