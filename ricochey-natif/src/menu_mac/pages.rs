//! Pages hors du vol : accueil, carte, options, aide, et le dialogue de
//! pause ou de fin posé sur le tableau de bord.
use super::pieces::{bille, bouton_encadre, chiffres_led, icone_orientation, remplir};
use super::quartz::{Chemin, Contexte, Degrade, Image, Point, Rect, information_du_paquet};
use super::toile::{CYAN, Canevas, ENCRE, MAGENTA, ORANGE, VERT, borner, melange, pt, rvb, rvba};
use super::verre;
use super::{Action, Ecran, Etat, Vol, Zones};
use ricochey::nombres::{max, max_std, min, min_std};
use ricochey::route_voyage::{Action as Route, EtatV3};
use ricochey::simulation;
use ricochey::textes::{Texte, texte};
use ricochey::types::{Couleur, V};
use std::cell::RefCell;

thread_local! {
    /// Une pose du jeu, décodée une fois. Le dessin de repli sert quand le
    /// fichier n'est pas livré, par exemple hors d'un paquet d'application.
    static PONT: Option<Image> = Image::du_paquet("Pont-R01", "jpg");
    /// Version et build lus dans le paquet de l'application lancée, jamais
    /// un numéro compilé dans le rendu.
    static IDENTIFICATION: [String; 2] =
        ["CFBundleShortVersionString", "CFBundleVersion"].map(information_du_paquet);
    /// Miniature filtrée du pont, calculée une fois, même sur Retina.
    static DIFFUSION: RefCell<Option<Option<Image>>> = const { RefCell::new(None) };
}

/// `FString::Printf` réduit aux `%s` et `%d`, valeurs déjà mises en texte.
pub(super) fn imprimer(modele: &str, valeurs: &[&str]) -> String {
    let mut sortie = String::new();
    let mut reste = modele;
    let mut valeurs = valeurs.iter();
    while let Some(i) = reste.find('%') {
        sortie.push_str(&reste[..i]);
        let suite = &reste[i + 1..];
        match suite.bytes().next() {
            Some(b's' | b'd') => {
                sortie.push_str(valeurs.next().copied().unwrap_or_default());
                reste = &suite[1..];
            }
            Some(b'%') => {
                sortie.push('%');
                reste = &suite[1..];
            }
            _ => {
                sortie.push('%');
                reste = suite;
            }
        }
    }
    sortie + reste
}

/// Fond du pont : l'illustration embarquée diffusée, puis l'éclairage du
/// pupitre. En verre opaque, le fond uni suffit.
pub(super) fn fond_du_pont(c: &Canevas, w: f64, h: f64) {
    let rectangle = c.rect(0, 0, w, h);
    c.boite(0, 0, w, h, rvba(0.003, 0.008, 0.025, 1.));
    if c.solide {
        return;
    }
    DIFFUSION.with(|cache| {
        let mut cache = cache.borrow_mut();
        if cache.is_none() {
            *cache = Some(PONT.with(|pont| {
                pont.as_ref().and_then(|source| {
                    let pixels = Contexte::image_diffusion()?;
                    pixels.interpolation_haute();
                    pixels.image_dans(Rect::new(0., 0., 18., 12.), source);
                    pixels.image()
                })
            }));
        }
        if let Some(Some(diffusion)) = cache.as_ref() {
            c.ctx.sauver();
            c.ctx.translater(0., rectangle.taille.hauteur);
            c.ctx.echelle(1., -1.);
            c.ctx.interpolation_haute();
            c.ctx.opacite(0.27);
            c.ctx.image_dans(rectangle, diffusion);
            c.ctx.restaurer();
        }
    });
    let halo = |x: f32, y: f32, rayon: f32, r: f64, v: f64, b: f64, a: f64| {
        let couleurs = [r, v, b, a, r, v, b, 0.];
        if let Some(degrade) = Degrade::avec_positions(&couleurs, None) {
            let centre = Point::new(
                f64::from(x) * rectangle.taille.largeur,
                f64::from(y) * rectangle.taille.hauteur,
            );
            c.ctx.degrade_radial(
                &degrade,
                centre,
                0.,
                centre,
                f64::from(rayon) * max_std(rectangle.taille.largeur, rectangle.taille.hauteur),
                0,
            );
        }
    };
    halo(0.02, 0.63, 0.44, 0.04, 0.68, 0.77, 0.25);
    halo(0.89, 0.13, 0.61, 0.38, 0.28, 0.96, 0.32);
    halo(0.59, 0.99, 0.64, 0.005, 0.028, 0.095, 0.89);
}

/// Statut de l'arrêt de l'avance dans la salle des six cibles, en cours de
/// vol seulement. Vide sans arrêt ou après une défaite.
pub(super) fn statut_effacement(
    jeu: &ricochey::partie::Partie,
    vue: &Etat,
    detruites: i32,
) -> String {
    if vue.ecran != Ecran::Jeu || vue.demo || !jeu.avance_suspendue() || jeu.perdu() {
        return String::new();
    }
    let n = 6 - detruites;
    if n == 0 {
        return vue_langue(
            vue,
            "Ouverture du sas",
            "Airlock opening",
            "Abriendo la esclusa",
        )
        .to_owned();
    }
    if n == 1 {
        return vue_langue(
            vue,
            "Avance suspendue · 1 cible à briser",
            "Holding position · 1 target left",
            "Avance en pausa · 1 blanco restante",
        )
        .to_owned();
    }
    let modele = vue_langue(
        vue,
        "Avance suspendue · %d cibles à briser",
        "Holding position · %d targets left",
        "Avance en pausa · %d blancos restantes",
    );
    imprimer(modele, &[&n.to_string()])
}
/// L'original borne la langue à 0..=2 avant de dessiner (`Menu.mm:1311`) :
/// une valeur trop grande donne l'espagnol, une valeur négative le français.
fn vue_langue<'a>(vue: &Etat, fr: &'a str, en: &'a str, es: &'a str) -> &'a str {
    match vue.langue.clamp(0, 2) {
        1 => en,
        2 => es,
        _ => fr,
    }
}

/// Pont de départ : une verrière de vol enchâssée dans le pupitre et deux
/// destinations sur le même bornier ; la démo appartient au service.
pub(super) fn titre(c: &Canevas, portrait: bool, e: &Etat, zones: &mut Zones) {
    let choisir = |debout: f32, couche: f32| if portrait { debout } else { couche };
    let taille = |debout: i32, couche: i32| if portrait { debout } else { couche };
    let (w, h, m) = (choisir(440., 1280.), choisir(956., 720.), choisir(24., 42.));
    let (nuit, acier, creux) = (
        rvb(0.003, 0.006, 0.012),
        rvb(0.025, 0.042, 0.060),
        rvb(0.007, 0.014, 0.024),
    );
    let (fil, claire) = (rvb(0.075, 0.13, 0.18), rvb(0.56, 0.71, 0.81));
    let (aqua, ambre, froid) = (
        rvb(0.16, 0.86, 0.79),
        rvb(1., 0.55, 0.19),
        rvb(0.56, 0.71, 0.79),
    );
    let y_service = choisir(774., 603.);
    fond_du_pont(c, w.into(), h.into());
    c.verre(m - 12., 9, w - 2. * m + 24., 50, 22, aqua, false, 0.48);
    c.capsule(m + 6., 21, 25, 4, aqua);
    c.capsule(m + 35., 21, 6, 4, ambre);
    c.texte(m + 6., 31, "VOYAGE C1", taille(13, 14), claire, true);

    let plaque = IDENTIFICATION.with(|[version, build]| {
        if version.is_empty() || build.is_empty() {
            return String::new();
        }
        let modele = c.tr(
            "VERSION %s  /  BUILD %s",
            "VERSION %s  /  BUILD %s",
            "VERSIÓN %s  /  BUILD %s",
        );
        imprimer(modele, &[version, build])
    });
    let ox = w - m - choisir(42., 57.);
    c.centre(
        w * 0.5 + choisir(-50., 61.),
        17,
        choisir(191., 336.),
        30,
        &plaque,
        taille(13, 15),
        froid,
        true,
    );
    c.verre(ox, 17, w - m - ox, 33, 13, aqua, false, 0.80);
    c.texte(ox + 7., 26, "D", 10, claire, true);
    icone_orientation(c, ox + choisir(19., 31.), 23., portrait, aqua);
    zones.ajouter(c.rect(ox, 17, w - m - ox, 33), Action::Orientation, 0);

    let (vx, vy) = (choisir(m, 543.), choisir(175., 97.));
    let (vw, vh, coin) = (w - vx - m, choisir(244., 473.), choisir(22., 30.));
    c.verre(vx, vy, vw, vh, coin, aqua, false, 0.38);
    let (v0, v1, v2, v3) = (
        pt(vx + 7., vy + 7.),
        pt(vx + vw - 7., vy + 7.),
        pt(vx + vw - 7., vy + vh - 7.),
        pt(vx + 7., vy + vh - 7.),
    );
    c.ctx.sauver();
    let contour = Chemin::arrondi(
        c.rect(vx + 7., vy + 7., vw - 14., vh - 14.),
        f64::from(coin - 6.) * c.k,
        f64::from(coin - 6.) * c.k,
    );
    if let Some(contour) = &contour {
        c.ctx.ajouter(contour);
        c.ctx.decouper();
    }
    PONT.with(|image| {
        if let Some(image) = image {
            let place = c.rect(vx + 5., vy + 7., vw - 10., vh - 14.);
            let (iw, ih) = (image.largeur() as f64, image.hauteur() as f64);
            let k = max_std(place.taille.largeur / iw, place.taille.hauteur / ih);
            let (iw_vue, ih_vue) = (iw * k, ih * k);
            let cadre = Rect::new(
                place.milieu_x() - iw_vue * 0.5,
                place.milieu_y() - ih_vue * 0.49,
                iw_vue,
                ih_vue,
            );
            c.ctx.sauver();
            c.ctx
                .translater(0., 2. * cadre.origine.y + cadre.taille.hauteur);
            c.ctx.echelle(1., -1.);
            c.ctx.image_dans(cadre, image);
            c.ctx.restaurer();
            return;
        }
        // Repli sans ressource : facettes et liserés du sas, sans autre
        // marque ni décor de vitrine.
        let g = pt(vx + vw * 0.54, vy + vh * 0.53);
        let (hl, hr, br, bl) = (
            pt(vx, vy),
            pt(vx + vw, vy),
            pt(vx + vw, vy + vh),
            pt(vx, vy + vh),
        );
        let vers = |p: V, u: f32| p + (g - p) * f64::from(u);
        c.quad_degrade(
            hl,
            hr,
            g,
            g,
            rvb(0.032, 0.070, 0.13),
            rvb(0.058, 0.031, 0.090),
            creux,
            creux,
        );
        c.quad_degrade(
            hl,
            g,
            g,
            bl,
            rvb(0.018, 0.094, 0.13),
            creux,
            creux,
            rvb(0.052, 0.13, 0.15),
        );
        c.quad_degrade(
            hr,
            br,
            g,
            g,
            rvb(0.085, 0.029, 0.075),
            rvb(0.11, 0.039, 0.055),
            creux,
            creux,
        );
        c.quad_degrade(bl, g, g, br, acier, creux, creux, rvb(0.092, 0.063, 0.09));
        for u in [0.04f32, 0.28, 0.47, 0.61, 0.72, 0.81, 0.89, 0.94] {
            let v = u + (1. - u) * 0.06;
            c.quad(
                vers(hl, u),
                vers(hr, u),
                vers(hr, v),
                vers(hl, v),
                melange(fil, aqua, 0.14 * (1. - u)),
            );
            c.quad(
                vers(hr, u),
                vers(br, u),
                vers(br, v),
                vers(hr, v),
                melange(fil, ambre, 0.22 * (1. - u)),
            );
            c.ligne(
                &[vers(bl, u), vers(hl, u), vers(hr, u), vers(br, u)],
                melange(fil, aqua, 0.46 * (1. - u)),
                1.6f32,
            );
            c.ligne(
                &[vers(bl, u), vers(br, u)],
                melange(fil, ambre, 0.34 * (1. - u)),
                1.2f32,
            );
        }
        bille(c, g.x as f32, g.y as f32, choisir(27., 43.), true);
    });
    let ombre = |a| rvba(0., 0., 0., a);
    c.quad_degrade(
        v0,
        v1,
        pt(v1.x, vy + 40.),
        pt(v0.x, vy + 40.),
        ombre(0.40),
        ombre(0.40),
        ombre(0.),
        ombre(0.),
    );
    c.quad_degrade(
        pt(vx, vy + vh - 60.),
        pt(vx + vw, vy + vh - 60.),
        v2,
        v3,
        ombre(0.),
        ombre(0.),
        ombre(0.28),
        ombre(0.32),
    );
    c.ctx.restaurer();
    c.trait_(rvba(0.43, 0.74, 0.85, 0.52), 0.84);
    if let Some(contour) = &contour {
        c.ctx.ajouter(contour);
        c.ctx.tracer();
    }

    c.texte(
        m - 2.,
        taille(81, 111),
        "RICOCHEY",
        taille(53, 69),
        ENCRE,
        true,
    );
    c.capsule(m, taille(151, 200), 33, 3, aqua);
    c.capsule(m + 37., taille(151, 200), 12, 3, ambre);
    let (x, cw, yo) = (m, choisir(w - 2. * m, 461.), choisir(442., 239.));
    c.texte(
        x,
        yo,
        c.tr("DESTINATIONS", "DESTINATIONS", "DESTINOS"),
        taille(15, 16),
        claire,
        true,
    );
    let (y, pas, ch) = (yo + 34., choisir(149., 144.), choisir(134., 130.));
    // Le tunnel reste dans sa propre verrière, hors du matériau de l'interface.
    let choix = if e.infini { e.vol } else { Vol::Voyage };
    let mut destination = |p: f32, infini: bool| {
        let actif = choix == if infini { Vol::Infini } else { Vol::Voyage };
        let moderne = !infini && e.route_voyage_v3;
        let porte = e.porte_voyage();
        let jouable = if infini {
            e.infini
        } else {
            !moderne || porte.principale != Route::Aucune
        };
        let sas = if moderne && porte.principale == Route::ReprendreCapsules {
            e.sas_voyage_v3
        } else {
            e.reprise_voyage
        };
        let reprise = !infini && sas >= 0;
        let accent = if infini { aqua } else { ambre };
        let band = choisir(57., 68.);
        let txt = x + band + 14.;
        c.verre(x, p, cw, ch, 22, accent, actif, 0.71);
        c.ligne(&[pt(x + band, p + 12.), pt(x + band, p + ch - 12.)], fil, 1);
        c.centre(
            x + 7.,
            p + 13.,
            band - 11.,
            19,
            if infini { "02" } else { "01" },
            14,
            accent,
            true,
        );
        let (px, py) = (x + band * 0.54, p + ch * 0.60);
        if infini {
            // Deux lacets croisés : parcours génératif et rebouclé.
            c.cercle(px, py, 15, fil, 1);
            let lacets = [
                [-14., 0.],
                [-8., -6.],
                [-3., -5.],
                [4., 5.],
                [9., 6.],
                [14., 0.],
                [9., -6.],
                [4., -5.],
                [-3., 5.],
                [-8., 6.],
                [-14., 0.],
            ];
            c.ligne(&lacets.map(|[dx, dy]| pt(px + dx, py + dy)), accent, 1.7f32);
        } else {
            // Trois sas en profondeur, distincts même en palette Confort.
            c.bordure(px - 14., py - 12., 28, 24, accent, 1.6f32);
            c.bordure(px - 8., py - 7., 16, 14, froid, 1.2f32);
            c.boite(px - 2., py - 1., 4, 2, accent);
        }
        let nom = if infini {
            c.tr("Infini", "Endless", "Infinito")
        } else {
            c.tr("Voyage", "Journey", "Viaje")
        };
        c.texte(txt, p + 8., nom, taille(31, 35), ENCRE, true);
        let detail = if infini {
            c.tr(
                "Parcours sans fin, généré à chaque vol",
                "A new endless route on each flight",
                "Ruta sin fin, distinta en cada vuelo",
            )
            .to_owned()
        } else if moderne && porte.capsules == EtatV3::Invalide {
            c.tr(
                "Sauvegarde capsules illisible",
                "Capsule save unreadable",
                "Guardado de cápsulas ilegible",
            )
            .to_owned()
        } else if moderne && porte.capsules == EtatV3::Termine {
            c.tr(
                "Voyage terminé · sauvegarde conservée",
                "Journey complete · save kept",
                "Viaje terminado · partida conservada",
            )
            .to_owned()
        } else if reprise {
            let modele = if moderne && porte.principale == Route::ReprendreAncien {
                c.tr(
                    "Ancien Voyage · sas %d / 160",
                    "Previous Journey · airlock %d / 160",
                    "Viaje anterior · esclusa %d / 160",
                )
            } else {
                c.tr(
                    "Reprise au sas %d / 160",
                    "Resume at airlock %d / 160",
                    "Continuar en esclusa %d / 160",
                )
            };
            imprimer(modele, &[&sas.wrapping_add(1).to_string()])
        } else {
            c.tr(
                "Campagne · 160 sections · 3 boss",
                "Campaign · 160 stages · 3 bosses",
                "Campaña · 160 tramos · 3 jefes",
            )
            .to_owned()
        };
        c.texte(txt, p + 56., &detail, taille(14, 15), claire, false);
        let (by, bw) = (p + ch - 38., if reprise { 147f32 } else { 188. });
        c.verre_presence(
            txt,
            by,
            bw,
            28,
            14,
            accent,
            actif && jouable,
            0.56,
            1.,
            actif && jouable,
        );
        let commande = if jouable {
            if infini {
                c.tr("DÉCOLLER", "TAKE OFF", "DESPEGAR")
            } else if reprise {
                c.tr("REPRENDRE", "CONTINUE", "CONTINUAR")
            } else if moderne && porte.principale == Route::RecommencerCapsules {
                c.tr("NOUVEAU", "NEW RUN", "NUEVA")
            } else {
                c.tr("COMMENCER", "BEGIN", "EMPEZAR")
            }
        } else if moderne {
            if porte.capsules == EtatV3::Termine {
                c.tr("TERMINÉ", "COMPLETE", "TERMINADO")
            } else {
                c.tr("INDISPONIBLE", "UNAVAILABLE", "NO DISPONIBLE")
            }
        } else {
            texte(Texte::Soon, c.langue)
        };
        c.centre(
            txt + 6.,
            by,
            bw - 12.,
            28,
            commande,
            taille(14, 15),
            if actif && jouable { nuit } else { ENCRE },
            true,
        );
        if jouable {
            zones.ajouter(
                c.rect(x, p, cw, ch),
                if infini {
                    Action::Infini
                } else {
                    Action::Arcade
                },
                if moderne { porte.principale as i32 } else { 0 },
            );
        }
        if (!moderne && reprise) || (moderne && porte.secondaire != Route::Aucune) {
            let bx = txt + bw + 10.;
            let nbw = cw - (bx - x) - 14.;
            c.verre(bx, by, nbw, 28, 13, accent, false, 0.80);
            let libelle = if moderne && porte.secondaire == Route::ReprendreAncien {
                c.tr("ANCIEN VOYAGE", "PREVIOUS JOURNEY", "VIAJE ANTERIOR")
            } else {
                c.tr("NOUVEAU", "NEW RUN", "NUEVA")
            };
            c.centre(
                bx + 4.,
                by,
                nbw - 8.,
                28,
                libelle,
                taille(12, 13),
                ENCRE,
                true,
            );
            zones.ajouter(
                c.rect(bx, by, nbw, 28),
                Action::NouveauVoyage,
                if moderne { porte.secondaire as i32 } else { 0 },
            );
        }
    };
    destination(y, false);
    destination(y + pas, true);

    c.ligne(&[pt(m, y_service), pt(w - m, y_service)], fil, 1);
    let (bouton_y, hauteur, demo_w) = (y_service + 9., choisir(68., 44.), choisir(177., 269.));
    let dx = m + 9.;
    c.verre(
        dx,
        bouton_y,
        demo_w,
        hauteur,
        taille(19, 21),
        ambre,
        false,
        0.80,
    );
    let my = bouton_y + hauteur * 0.5;
    c.quad(
        pt(dx + 14., my - 6.),
        pt(dx + 24., my),
        pt(dx + 14., my + 6.),
        pt(dx + 14., my - 6.),
        ambre,
    );
    let lib_x = dx + 35.;
    c.texte(
        lib_x,
        bouton_y + choisir(10., 3.),
        c.tr("Démo", "Demo", "Demo"),
        taille(19, 16),
        ENCRE,
        true,
    );
    c.texte(
        lib_x,
        bouton_y + choisir(39., 25.),
        c.tr("Vol automatique", "Autopilot", "Vuelo automático"),
        taille(13, 12),
        claire,
        false,
    );
    zones.ajouter(
        c.rect(dx, bouton_y, demo_w, hauteur),
        Action::Demonstration,
        0,
    );
    let mut borne = |x: f32, largeur: f32, libelle: &str, action: Action| {
        c.verre(
            x,
            bouton_y,
            largeur,
            hauteur,
            taille(19, 21),
            aqua,
            false,
            0.80,
        );
        c.centre(
            x + 4.,
            bouton_y,
            largeur - 8.,
            hauteur,
            libelle,
            taille(15, 16),
            ENCRE,
            true,
        );
        zones.ajouter(c.rect(x, bouton_y, largeur, hauteur), action, 0);
    };
    borne(
        dx + demo_w + 9.,
        choisir(80., 126.),
        c.tr("Aide", "Help", "Ayuda"),
        Action::Aide,
    );
    borne(
        dx + demo_w + choisir(98., 144.),
        choisir(90., 143.),
        texte(Texte::FooterOptions, c.langue),
        Action::Options,
    );

    // Port d'essai des capsules, présent dans le client d'atelier de C1.
    if e.proposer_voyage_v3 {
        let (bx, by) = (choisir(m, 755.), choisir(851., 603.));
        let (bw, bh) = (choisir(cw, 445.), choisir(35., 52.));
        let libelle = if e.reprise_voyage_v3 >= 0 {
            let modele = c.tr(
                "Reprendre les capsules · sas %d",
                "Resume capsule trial · airlock %d",
                "Retomar cápsulas · esclusa %d",
            );
            imprimer(modele, &[&e.reprise_voyage_v3.wrapping_add(1).to_string()])
        } else {
            c.tr(
                "Essai · capsules en vol",
                "Trial · capsules in flight",
                "Prueba · cápsulas en vuelo",
            )
            .to_owned()
        };
        c.verre(bx, by, bw, bh, 13, froid, false, 0.80);
        c.centre(
            bx + 8.,
            by,
            bw - 16.,
            bh,
            &libelle,
            taille(15, 16),
            ENCRE,
            true,
        );
        zones.ajouter(
            c.rect(bx, by, bw, bh),
            Action::VoyageV3,
            e.reprise_voyage_v3,
        );
    }

    c.texte(
        m,
        taille(885, 684),
        c.tr(
            "TAB / CROIX : CHOISIR   ·   ENTRÉE / A : OUVRIR",
            "TAB / D-PAD: SELECT   ·   ENTER / A: OPEN",
            "TAB / CRUCETA: ELEGIR   ·   INTRO / A: ABRIR",
        ),
        12,
        claire,
        true,
    );
    if e.voyage_non_sauve {
        let (ax, ay, aw) = (
            if portrait { m } else { w - m - 340. },
            if portrait { 912. } else { 672. },
            if portrait { cw } else { 340. },
        );
        c.verre(ax, ay, aw, 32, 16, ambre, true, 0.80);
        c.centre(
            ax + 8.,
            ay,
            aw - 16.,
            32,
            c.tr(
                "Sauvegarde Voyage indisponible",
                "Journey save unavailable",
                "Guardado de viaje no disponible",
            ),
            13,
            ENCRE,
            true,
        );
    }
}

/// Carte de l'épisode 1 : treize chapitres en serpentin.
pub(super) fn carte(c: &Canevas, e: &Etat, zones: &mut Zones) {
    let langue = c.langue;
    let termines = borner(e.termines[0], 0, 50);
    let record = e.records[0];
    c.centre(335, 53, 706, 130, "RICOCHEY", 77, ENCRE, true);
    c.capsule(640, 175, 63, 5, CYAN);
    c.capsule(711, 175, 25, 5, ORANGE);
    c.verre(91, 198, 1194, 697, 32, CYAN, false, 0.72);
    c.centre(
        370,
        213,
        636,
        45,
        texte(Texte::MapTitle, langue),
        32,
        ENCRE,
        true,
    );
    let prochain = min(termines, 49);
    let chapitre_choisi = prochain / 4;
    c.centre(
        430,
        258,
        516,
        20,
        &remplir(
            texte(Texte::MapStatsFormat, langue),
            &[&termines.to_string()],
        ),
        13,
        rvb(0.32, 0.66, 1.0),
        false,
    );
    c.capsule(112, 284, 1152, 1, rvba(0.13, 0.64, 0.76, 0.45));
    const CW: f32 = 223.;
    const CH: f32 = 159.;
    let position = |chapitre: i32| {
        let rang = chapitre / 5;
        let naturelle = chapitre % 5;
        let colonne = if rang % 2 == 1 {
            4 - naturelle
        } else {
            naturelle
        };
        pt(112. + colonne as f32 * 232., 293. + rang as f32 * 168.)
    };
    for chapitre in 0..12 {
        let milieu = pt(CW * 0.5, CH * 0.5);
        let trait_ = [position(chapitre) + milieu, position(chapitre + 1) + milieu];
        let t = melange(CYAN, MAGENTA, chapitre as f32 / 11.);
        c.ligne(&trait_, rvba(t.r, t.v, t.b, 0.20), 3);
        c.ligne(&trait_, rvba(t.r, t.v, t.b, 0.42), 1);
    }
    for chapitre in 0..13 {
        let p = position(chapitre);
        let (x, y) = (p.x as f32, p.y as f32);
        let premier = chapitre * 4;
        let dernier = min(49, premier + 3);
        let nombre = dernier - premier + 1;
        let faits = borner(termines - premier, 0, nombre);
        let ouvert = premier <= termines;
        let choisi = chapitre == chapitre_choisi;
        let accent = if choisi {
            MAGENTA
        } else if ouvert {
            VERT
        } else {
            rvb(0.05, 0.10, 0.18)
        };
        c.verre(x, y, CW, CH, 19, accent, choisi, 0.82);
        c.texte(
            x + 11.,
            y + 10.,
            &remplir(
                texte(Texte::MapChapterFormat, langue),
                &[&format!("{:02}", chapitre + 1)],
            ),
            21,
            if ouvert { ENCRE } else { rvb(0.28, 0.31, 0.34) },
            true,
        );
        c.texte(
            x + 11.,
            y + 39.,
            &format!("S{}–{}", premier + 1, dernier + 1),
            13,
            if ouvert { VERT } else { rvb(0.09, 0.14, 0.20) },
            false,
        );
        if ouvert {
            for section in 0..nombre {
                let sx = x + 30. + section as f32 * 50.;
                let faite = premier + section < termines;
                let suivante = premier + section == prochain;
                c.centre(
                    sx,
                    y + 83.,
                    35,
                    18,
                    &(premier + section + 1).to_string(),
                    11,
                    if faite {
                        rvb(0.38, 0.90, 0.55)
                    } else if suivante {
                        ENCRE
                    } else {
                        rvb(0.38, 0.56, 0.80)
                    },
                    false,
                );
                c.boite(
                    sx + 14.,
                    y + 104.,
                    7,
                    7,
                    if faite {
                        ORANGE
                    } else if suivante {
                        CYAN
                    } else {
                        rvb(0.12, 0.15, 0.20)
                    },
                );
            }
            c.centre(
                x + 70.,
                y + 126.,
                100,
                18,
                &format!("{faits}/{nombre}"),
                13,
                rvb(0.54, 0.66, 0.83),
                true,
            );
            c.capsule(x + 9., y + 149., CW - 18., 4, rvb(0.02, 0.05, 0.10));
            c.capsule(
                x + 9.,
                y + 149.,
                (CW - 18.) * faits as f32 / max(1, nombre) as f32,
                4,
                accent,
            );
        } else {
            let cadenas = rvb(0.12, 0.18, 0.27);
            c.bordure(x + CW - 33., y + 18., 17, 15, cadenas, 1.5);
            c.ligne(
                &[
                    pt(x + CW - 29., y + 18.),
                    pt(x + CW - 29., y + 14.),
                    pt(x + CW - 20., y + 14.),
                    pt(x + CW - 20., y + 18.),
                ],
                cadenas,
                1.5,
            );
            c.centre(
                x + 65.,
                y + 126.,
                100,
                18,
                &format!("0/{nombre}"),
                13,
                rvb(0.15, 0.22, 0.32),
                true,
            );
        }
    }
    c.centre(
        515,
        800,
        346,
        22,
        &remplir(
            texte(Texte::MapFooterFormat, langue),
            &[
                &format!("{:02}", chapitre_choisi + 1),
                &(prochain + 1).to_string(),
                &record.to_string(),
            ],
        ),
        13,
        rvb(0.58, 0.74, 0.92),
        false,
    );
    bouton_encadre(
        c,
        [111., 827., 390., 50.],
        texte(Texte::Close, langue),
        rvb(0.42, 0.55, 1.0),
        20,
    );
    bouton_encadre(
        c,
        [510., 827., 754., 50.],
        &remplir(
            texte(Texte::MapPlayFormat, langue),
            &[&(prochain + 1).to_string()],
        ),
        VERT,
        20,
    );
    zones.ajouter(c.rect(111, 827, 390, 50), Action::Retour, 0);
    zones.ajouter(c.rect(510, 827, 754, 50), Action::CarteJouer, prochain);
}

// Écrans secondaires : un seul bouton par réglage, tout son libellé se clique.
const ENCRE_UI: Couleur = rvba(0.004, 0.010, 0.022, 1.);
const RAIL_UI: Couleur = rvba(0.085, 0.17, 0.22, 0.95);
const ETIQUETTE_UI: Couleur = rvba(0.45, 0.61, 0.72, 0.96);
const BALISE_UI: Couleur = rvba(0.06, 0.76, 0.79, 1.);
const PRISME_UI: Couleur = rvba(0.91, 0.40, 0.68, 1.);

#[allow(clippy::too_many_arguments)]
fn bouton_ui(
    c: &Canevas,
    zones: &mut Zones,
    [x, y, w, h]: [f32; 4],
    titre: &str,
    accent: Couleur,
    taille: i32,
    action: Action,
    valeur: i32,
    premier: bool,
) {
    c.verre(x, y, w, h, min_std(16., h * 0.47), accent, premier, 0.80);
    c.centre(x + 5., y, w - 10., h, titre, taille, ENCRE, true);
    zones.ajouter(c.rect(x, y, w, h), action, valeur);
}

/// Options, ou aide quand l'écran le demande : même en-tête.
pub(super) fn options(c: &Canevas, portrait: bool, e: &Etat, zones: &mut Zones) {
    let choisir = |debout: f32, couche: f32| if portrait { debout } else { couche };
    let taille = |debout: i32, couche: i32| if portrait { debout } else { couche };
    let (w, h) = (choisir(672., 1280.), choisir(1210., 720.));
    let (gx, cw) = (choisir(32., 60.), choisir(608., 570.));
    let dx = choisir(gx, 650.);
    let ambre = rvb(0.91, 0.43, 0.12);
    fond_du_pont(c, w.into(), h.into());
    c.capsule(gx, 23, 25, 4, PRISME_UI);
    c.capsule(gx + 29., 23, 6, 4, ambre);
    c.ligne(&[pt(gx, 132), pt(w - gx, 132)], RAIL_UI, 1.3f32);
    c.texte(
        gx + 45.,
        17,
        c.tr(
            "FERRO   /   R-01   /   SERVICE",
            "FERRO   /   R-01   /   SERVICE",
            "FERRO   /   R-01   /   SERVICIO",
        ),
        13,
        BALISE_UI,
        true,
    );
    let aide = e.ecran == Ecran::Aide;
    let nom = if aide {
        Texte::FooterTutorial
    } else {
        Texte::OptionsTitle
    };
    c.texte(gx, 54, texte(nom, c.langue), taille(40, 48), ENCRE, true);
    bouton_ui(
        c,
        zones,
        [w - gx - 154., 53., 154., 43.],
        c.tr("RETOUR", "BACK", "VOLVER"),
        RAIL_UI,
        14,
        Action::Retour,
        0,
        false,
    );

    let panneau = |x: f32, y: f32, largeur: f32, haut: f32, titre: &str, accent: Couleur| {
        c.verre(x, y, largeur, haut, 22, accent, false, 0.72);
        c.texte(x + 16., y + 11., titre, 13, accent, true);
    };
    if aide {
        let (ax, aw, ay, pas) = (gx, w - 2. * gx, 164f32, choisir(107., 74.));
        panneau(
            ax,
            ay,
            aw,
            34. + 5. * pas,
            c.tr("COMMANDES DE VOL", "FLIGHT CONTROLS", "CONTROLES DE VUELO"),
            BALISE_UI,
        );
        let lignes = [
            (
                c.tr("Viser la bille", "Aim at the ball", "Apuntar a la bola"),
                c.tr("SOURIS / STICK", "MOUSE / STICK", "RATÓN / STICK"),
            ),
            (
                c.tr("Avancer / relancer", "Drive / serve", "Avanzar / lanzar"),
                c.tr(
                    "ESPACE / A / CLIC",
                    "SPACE / A / CLICK",
                    "ESPACIO / A / CLIC",
                ),
            ),
            (
                c.tr("Utiliser le turbo", "Use boost", "Usar el turbo"),
                c.tr(
                    "S / B / CLIC DROIT",
                    "S / B / RIGHT CLICK",
                    "S / B / CLIC DERECHO",
                ),
            ),
            (
                c.tr(
                    "Changer l’orientation",
                    "Switch orientation",
                    "Cambiar la orientación",
                ),
                "D",
            ),
            (
                c.tr("Mettre en pause", "Pause the game", "Pausar el juego"),
                c.tr("ÉCHAP", "ESC", "ESC"),
            ),
        ];
        for (i, (nom, touche)) in lignes.into_iter().enumerate() {
            let (xx, yy) = (ax + 17., ay + 37. + i as f32 * pas);
            let (ww, tw) = (aw - 34., choisir(198., 230.));
            c.verre(xx, yy, ww, pas - 8., 18, BALISE_UI, false, 0.56);
            c.verre(
                xx + ww - tw - 8.,
                yy + 12.,
                tw,
                pas - 32.,
                15,
                BALISE_UI,
                true,
                0.58,
            );
            c.texte(
                xx + 15.,
                yy + (pas - 8.) * 0.29,
                nom,
                taille(17, 20),
                ENCRE,
                true,
            );
            c.centre(
                xx + ww - tw - 8.,
                yy + 4.,
                tw,
                pas - 16.,
                touche,
                taille(12, 14),
                ETIQUETTE_UI,
                true,
            );
        }
        return;
    }
    let (y_aff, y_pilote) = (152f32, choisir(450., 444.));
    let (y_son, y_langue) = (choisir(664., 152.), choisir(974., 444.));
    panneau(
        gx,
        y_aff,
        cw,
        277.,
        c.tr(
            "AFFICHAGE & CONFORT",
            "DISPLAY & COMFORT",
            "PANTALLA Y COMODIDAD",
        ),
        BALISE_UI,
    );
    panneau(
        gx,
        y_pilote,
        cw,
        204.,
        c.tr("PILOTAGE", "FLIGHT CONTROL", "PILOTAJE"),
        ambre,
    );
    panneau(
        dx,
        y_son,
        cw,
        choisir(284., 277.),
        c.tr("AUDIO", "AUDIO", "AUDIO"),
        PRISME_UI,
    );
    panneau(
        dx,
        y_langue,
        cw,
        choisir(124., 179.),
        c.tr("LANGUE", "LANGUAGE", "IDIOMA"),
        BALISE_UI,
    );

    struct Bascule<'t> {
        place: [f32; 3],
        haut: i32,
        texte: &'t str,
        explication: Option<&'t str>,
        actif: bool,
        action: Action,
        voyant: Couleur,
    }
    let interrupteur = |zones: &mut Zones, b: Bascule| {
        let ([x, y, largeur], haut) = (b.place, b.haut as f32);
        c.ligne(
            &[pt(x, y + haut), pt(x + largeur, y + haut)],
            rvba(RAIL_UI.r, RAIL_UI.v, RAIL_UI.b, 0.52),
            0.8f32,
        );
        let marge = if b.explication.is_some() { 6. } else { 9. };
        c.texte(x + 12., y + marge, b.texte, 16, ENCRE, true);
        if let Some(explication) = b.explication {
            c.texte(x + 12., y + 27., explication, 11, ETIQUETTE_UI, false);
        }
        let (tx, ty) = (x + largeur - 96., y + (b.haut - 22) as f32 * 0.5);
        let teinte = if b.actif { b.voyant } else { ETIQUETTE_UI };
        c.verre(tx, ty, 80, 22, 11, b.voyant, b.actif, 0.80);
        c.capsule(tx + if b.actif { 61. } else { 4. }, ty + 4., 14, 14, teinte);
        let etat = if b.actif {
            c.tr("OUI", "ON", "SÍ")
        } else {
            c.tr("NON", "OFF", "NO")
        };
        c.centre(tx + 16., ty, 48, 22, etat, 11, teinte, true);
        zones.ajouter(c.rect(x, y, largeur, b.haut), b.action, i32::from(!b.actif));
    };
    let (xg, xd, largeur) = (gx + 16., dx + 16., cw - 32.);
    interrupteur(
        zones,
        Bascule {
            place: [xg, y_aff + 37., largeur],
            haut: 52,
            texte: c.tr("Mode confort", "Comfort mode", "Modo cómodo"),
            explication: Some(c.tr(
                "Réduit les effets intenses et les distorsions.",
                "Reduces intense effects and distortion.",
                "Reduce los efectos intensos y la distorsión.",
            )),
            actif: e.confort,
            action: Action::Confort,
            voyant: BALISE_UI,
        },
    );
    let simple = |y: f32, haut, x: f32, texte: &'static str, actif, action, voyant| Bascule {
        place: [x, y, largeur],
        haut,
        texte,
        explication: None,
        actif,
        action,
        voyant,
    };
    interrupteur(
        zones,
        simple(
            y_aff + 96.,
            47,
            xg,
            c.tr("Contraste renforcé", "High contrast", "Contraste alto"),
            e.palette,
            Action::Palette,
            BALISE_UI,
        ),
    );
    interrupteur(
        zones,
        simple(
            y_aff + 149.,
            47,
            xg,
            c.tr("Indicateurs agrandis", "Larger HUD", "Indicadores grandes"),
            e.grand_hud,
            Action::GrandHUD,
            BALISE_UI,
        ),
    );
    interrupteur(
        zones,
        simple(
            y_aff + 202.,
            47,
            xg,
            c.tr("Plein écran", "Full screen", "Pantalla completa"),
            e.plein_ecran,
            Action::PleinEcran,
            BALISE_UI,
        ),
    );

    struct Reglette<'t> {
        place: [f32; 3],
        legende: &'t str,
        action: Action,
        valeur: i32,
        bornes: [i32; 2],
        accent: Couleur,
    }
    let curseur = |zones: &mut Zones, r: Reglette| {
        let ([x, y, ww], [mini, maxi]) = (r.place, r.bornes);
        let fraction = borner(
            r.valeur.wrapping_sub(mini) as f32 / maxi.wrapping_sub(mini) as f32,
            0.,
            1.,
        );
        let (sx, sw, yy) = (x + 47., ww - 94., y + 26.);
        c.texte(x, y, r.legende, 13, ENCRE, true);
        c.centre(
            x + ww - 68.,
            y - 2.,
            68,
            22,
            &format!("{} %", r.valeur),
            13,
            r.accent,
            true,
        );
        c.capsule(sx, yy + 13., sw, 7, ENCRE_UI);
        c.capsule(sx, yy + 13., sw * fraction, 7, r.accent);
        c.verre_presence(
            sx + sw * fraction - 9.,
            yy + 7.5,
            18,
            18,
            9,
            r.accent,
            true,
            0.95,
            1.,
            true,
        );
        // Les boutons − et + recouvrent les bouts de la glissière.
        zones.ajouter(c.rect(sx, yy, sw, 33), r.action, -1);
        bouton_ui(
            c,
            zones,
            [x, yy, 37., 33.],
            "−",
            r.accent,
            17,
            r.action,
            max_std(mini, r.valeur.wrapping_sub(5)),
            false,
        );
        bouton_ui(
            c,
            zones,
            [x + ww - 37., yy, 37., 33.],
            "+",
            r.accent,
            17,
            r.action,
            min_std(maxi, r.valeur.wrapping_add(5)),
            false,
        );
    };
    curseur(
        zones,
        Reglette {
            place: [xg, y_pilote + 38., largeur],
            legende: c.tr("SENSIBILITÉ", "SENSITIVITY", "SENSIBILIDAD"),
            action: Action::Sensibilite,
            valeur: e.sensibilite,
            bornes: [25, 200],
            accent: ambre,
        },
    );
    c.texte(
        xg,
        y_pilote + 105.,
        c.tr("DIFFICULTÉ", "DIFFICULTY", "DIFICULTAD"),
        12,
        ETIQUETTE_UI,
        true,
    );
    let niveaux = [
        c.tr("Facile", "Easy", "Fácil"),
        c.tr("Normal", "Normal", "Normal"),
        c.tr("Difficile", "Hard", "Difícil"),
    ];
    let unite = (largeur - 16.) / 3.;
    for (i, niveau) in (0..).zip(niveaux) {
        bouton_ui(
            c,
            zones,
            [xg + i as f32 * (unite + 8.), y_pilote + 128., unite, 36.],
            niveau,
            ambre,
            14,
            Action::Difficulte,
            i,
            e.difficulte == i,
        );
    }
    interrupteur(
        zones,
        simple(
            y_pilote + 169.,
            30,
            xg,
            c.tr(
                "Croisière rapide (+5 %)",
                "Fast cruise (+5 %)",
                "Crucero rápido (+5 %)",
            ),
            e.croisiere_rapide,
            Action::CroisiereRapide,
            ambre,
        ),
    );

    interrupteur(
        zones,
        simple(
            y_son + 37.,
            34,
            xd,
            c.tr("Musique", "Music", "Música"),
            e.musique_active,
            Action::MusiqueActive,
            PRISME_UI,
        ),
    );
    curseur(
        zones,
        Reglette {
            place: [xd, y_son + 82., largeur],
            legende: c.tr("VOLUME MUSICAL", "MUSIC VOLUME", "VOLUMEN DE MÚSICA"),
            action: Action::Musique,
            valeur: e.musique,
            bornes: [0, 100],
            accent: PRISME_UI,
        },
    );
    interrupteur(
        zones,
        simple(
            y_son + 153.,
            34,
            xd,
            c.tr("Effets sonores", "Sound effects", "Efectos de sonido"),
            e.son_actif,
            Action::SonActif,
            PRISME_UI,
        ),
    );
    curseur(
        zones,
        Reglette {
            place: [xd, y_son + 198., largeur],
            legende: c.tr("VOLUME DES EFFETS", "EFFECTS VOLUME", "VOLUMEN DE EFECTOS"),
            action: Action::Effets,
            valeur: e.effets,
            bornes: [0, 100],
            accent: PRISME_UI,
        },
    );
    for (i, langue) in (0..).zip(["Français", "English", "Español"]) {
        bouton_ui(
            c,
            zones,
            [xd + i as f32 * (unite + 8.), y_langue + 42., unite, 39.],
            langue,
            BALISE_UI,
            15,
            Action::Langue,
            i,
            e.langue == i,
        );
    }
    if !portrait {
        c.texte(
            xd,
            y_langue + 104.,
            c.tr(
                "Choisis la langue affichée dans le jeu.",
                "Choose the language displayed in-game.",
                "Elige el idioma que se muestra en el juego.",
            ),
            12,
            ETIQUETTE_UI,
            false,
        );
    }
    let fy = choisir(1114., 648.);
    c.texte(
        gx,
        fy + 13.,
        c.tr(
            "TAB : PARCOURIR  ·  ENTRÉE : VALIDER",
            "TAB: BROWSE  ·  ENTER: SELECT",
            "TAB: RECORRER  ·  INTRO: ELEGIR",
        ),
        10,
        ETIQUETTE_UI,
        true,
    );
}

/// Dialogue de pause, de fin de vol ou de victoire. `sas` : pendant le
/// Voyage, sans record à comparer.
#[allow(clippy::too_many_arguments)]
pub(super) fn bilan(
    c: &Canevas,
    portrait: bool,
    e: &Etat,
    w: f32,
    h: f32,
    s: &simulation::Etat,
    zones: &mut Zones,
    sas: bool,
) {
    let taille = |debout: i32, couche: i32| if portrait { debout } else { couche };
    let (pause, victoire) = (e.ecran == Ecran::Pause, e.ecran == Ecran::Victoire);
    let cadre = verre::dialogue(portrait);
    let (pw, ph, px, py) = (cadre.w, cadre.h, cadre.x, cadre.y);
    let (or_clair, urgence) = (rvb(0.95, 0.65, 0.15), rvb(0.91, 0.21, 0.31));
    let accent = if pause {
        BALISE_UI
    } else if victoire {
        or_clair
    } else {
        urgence
    };
    c.boite(
        0,
        0,
        w,
        h,
        rvba(0., 0., 0.02, if pause { 0.32 } else { 0.48 }),
    );
    c.verre(px, py, pw, ph, cadre.rayon, accent, false, 0.62);
    let repere = if sas {
        c.tr("SAS PRISME", "PRISM AIRLOCK", "ESCLUSA PRISMA")
    } else {
        c.tr("NAVETTE R-01", "SHUTTLE R-01", "NAVE R-01")
    };
    c.texte(px + 22., py + 15., repere, 10, accent, true);
    let titre = if pause {
        texte(Texte::Pause, c.langue)
    } else if !victoire {
        c.tr("Fin du vol", "Flight ended", "Fin del vuelo")
    } else if sas {
        c.tr(
            "Traversée réussie",
            "Passage complete",
            "Travesía completada",
        )
    } else {
        c.tr("Mission accomplie", "Mission complete", "Misión cumplida")
    };
    c.texte(px + 22., py + 36., titre, taille(25, 32), ENCRE, true);
    c.ligne(
        &[pt(px + 22., py + 87.), pt(px + pw - 22., py + 87.)],
        RAIL_UI,
        1.25f32,
    );

    let section = format!(
        "{} {}",
        c.tr("SECTION", "STAGE", "SECCIÓN"),
        s.stage.wrapping_add(1)
    );
    if pause {
        c.texte(
            px + 22.,
            py + 106.,
            c.tr(
                "La partie est en attente.",
                "Your run is paused.",
                "La partida está en pausa.",
            ),
            taille(16, 18),
            ENCRE,
            false,
        );
        c.texte(
            px + 22.,
            py + 140.,
            c.tr(
                "Reprends là où tu en étais.",
                "Continue where you left off.",
                "Continúa donde lo dejaste.",
            ),
            13,
            ETIQUETTE_UI,
            false,
        );
        c.texte(px + 22., py + 164., &section, 12, accent, true);
    } else {
        let score = format!("{:03}", borner(s.score, 0, 9_999_999));
        let bareme = if e.bareme_score == 2 {
            c.tr("SCORE FERRO", "FERRO SCORE", "PUNTOS FERRO")
        } else {
            c.tr("SCORE CLASSIQUE", "CLASSIC SCORE", "PUNTOS CLÁSICOS")
        };
        c.texte(px + 22., py + 102., bareme, 11, ETIQUETTE_UI, true);
        let hauteur = min_std(
            if portrait { 29. } else { 34. },
            (pw * 0.49) / (0.88 * score.len() as f32),
        );
        chiffres_led(c, px + 22., py + 125., &score, hauteur, accent);
        if !sas {
            let record = e.records[borner(e.mode, 0, 4) as usize];
            let col = px + pw * 0.58;
            let libelle = if e.nouveau_record {
                texte(Texte::NewRecord, c.langue)
            } else {
                c.tr("RECORD", "BEST SCORE", "RÉCORD")
            };
            c.texte(col, py + 102., libelle, taille(10, 12), accent, true);
            c.texte(col, py + 125., &record.to_string(), 21, ENCRE, true);
            c.texte(col, py + 155., &section, 12, ETIQUETTE_UI, false);
        } else {
            let route = if victoire {
                c.tr("ROUTE VALIDÉE", "ROUTE CLEARED", "RUTA COMPLETADA")
            } else {
                &section
            };
            c.texte(
                px + pw * 0.55,
                py + 125.,
                route,
                taille(11, 13),
                ETIQUETTE_UI,
                true,
            );
        }
    }

    let (by, bw) = (py + ph - 64., (pw - 56.) * 0.5);
    bouton_ui(
        c,
        zones,
        [px + 22., by, bw, 43.],
        texte(if pause { Texte::Resume } else { Texte::Retry }, c.langue),
        accent,
        taille(14, 16),
        if pause {
            Action::Reprendre
        } else {
            Action::Rejouer
        },
        0,
        true,
    );
    if pause {
        bouton_ui(
            c,
            zones,
            [px + pw - 122., py + 18., 100., 34.],
            c.tr("Aide", "Help", "Ayuda"),
            RAIL_UI,
            14,
            Action::Aide,
            0,
            false,
        );
    }
    bouton_ui(
        c,
        zones,
        [px + 34. + bw, by, bw, 43.],
        c.tr("MENU PRINCIPAL", "MAIN MENU", "MENÚ PRINCIPAL"),
        RAIL_UI,
        taille(12, 14),
        Action::Menu,
        0,
        false,
    );
}

#[cfg(test)]
mod tests {
    use super::{Etat, imprimer, vue_langue};

    #[test]
    fn langue_hors_bornes() {
        let lue = |langue| {
            let vue = Etat {
                langue,
                ..Etat::default()
            };
            vue_langue(&vue, "FR", "EN", "ES")
        };
        assert_eq!([lue(-1), lue(0), lue(1)], ["FR", "FR", "EN"]);
        assert_eq!([lue(2), lue(3), lue(i32::MAX)], ["ES", "ES", "ES"]);
    }

    #[test]
    fn gabarits() {
        assert_eq!(imprimer("sas %d / 160", &["8"]), "sas 8 / 160");
        assert_eq!(imprimer("%s  /  %s", &["2.1", "54"]), "2.1  /  54");
        assert_eq!(imprimer("%d %%", &["40"]), "40 %");
        // Une valeur n'est jamais relue comme un gabarit.
        assert_eq!(imprimer("%s·%s", &["%s", "b"]), "%s·b");
        assert_eq!(imprimer("%d et %d", &["1"]), "1 et ");
    }
}
