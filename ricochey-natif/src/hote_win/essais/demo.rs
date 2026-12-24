//! `--essai-demo` : la Démo entière, par la vraie fenêtre, puis l'Infini
//! après un changement de format.
use super::super::application::{Application, partie_classique};
use super::super::entrees::HorlogePas;
use super::super::procedure::creer_fenetre;
use super::super::systeme::*;
use super::super::{CROISIERE, secondes};
use super::{Dossier, Echec, GRAINE, Journal, OCTETS_REPRISE, nombre, octets, voisin};
use ricochey::nombres::max_std;
use ricochey::pilote::V;
use ricochey::partie::{Partie, SECONDES_PRESENTATION};
use ricochey::simulation::genre;
use std::collections::BTreeSet;
use std::fs;
use std::path::Path;
use std::rc::Rc;

const PORTRAIT: V = V::new(360., 480.);
const PAYSAGE: V = V::new(414., 260.);

/// Même simulation, événements compris en nombre.
fn meme_simulation(a: &Partie, b: &Partie) -> bool {
    let (x, y) = (a.etat(), b.etat());
    x.tick == y.tick
        && x.travel == y.travel
        && x.stage == y.stage
        && x.speed == y.speed
        && x.paddle == y.paddle
        && x.ball == y.ball
        && x.ball_depth == y.ball_depth
        && x.ball_velocity == y.ball_velocity
        && x.ball_depth_velocity == y.ball_depth_velocity
        && x.score == y.score
        && x.lives == y.lives
        && x.ball_stuck == y.ball_stuck
        && a.monde() == b.monde()
        && a.evenements().len() == b.evenements().len()
}
fn tailler<S: Systeme>(
    a: &Application<S>,
    out: &mut Journal,
    w: i32,
    h: i32,
) -> Result<(), Echec> {
    let place = a.dimensionner(w, h);
    let zone = a.systeme.zone_cliente(a.fenetre.get());
    let r = zone.unwrap_or_default();
    let recu = a.largeur_hauteur();
    out.ecrire(&format!(
        "Win32 {w}x{h} demandé ; {}x{} obtenu ; {}x{} reçu.\n",
        r.droite, r.bas, recu.0, recu.1
    ));
    out.exiger(
        place && zone.is_some() && (r.droite, r.bas) == (w, h) && recu == (w, h),
        "Démarche Win32 : format client exact",
    )
}

pub fn essai<S: Systeme>(
    s: &S,
    warp: bool,
    journal: &Path,
    temps_reel: bool,
) -> Result<i32, Echec> {
    let dossier = Dossier::creer(s, "Ricochey-demo-test-", "Dossier d'essai non isolé")?;
    let fichier = dossier.0.join("Voyage-Prisme.sauve");
    fs::write(&fichier, OCTETS_REPRISE).map_err(|_| "Donnée démo inaccessible")?;
    let mut out = Journal::ouvrir(journal, "Journal démo inaccessible")?;
    let a = Rc::new(Application::new(s.clone(), &fichier, false)?);
    // Les deux formats de capture, même sur un écran plus étroit.
    a.taille_capture.set(true);
    let f = creer_fenetre(&a)?;
    a.dimensionner(800, 600);
    out.exiger(
        a.largeur_hauteur() == (800, 600)
            && !a.actif.get()
            && !a.presentation.get()
            && a.point.get().is_some_and(|p| p.section == 105),
        "Fenetre normale 800x600, pas de depart automatique, reprise chargee",
    )?;
    let ecriture = || {
        fs::metadata(&fichier)
            .and_then(|m| m.modified())
            .map_err(|_| "Donnée démo inaccessible")
    };
    let avant = ecriture()?;
    let l = a.accueil();
    let b = l.demo();
    let clic = assembler(
        ((b.x + b.w / 2.) * l.sx()).round() as i32,
        ((b.y + b.h / 2.) * l.sy()).round() as i32,
    );
    a.message(WM_LBUTTONDOWN, MK_LBUTTON, clic);
    out.exiger(
        a.actif.get() && a.presentation.get() && !a.jeu.borrow().voyage_long(),
        "Le bouton réel ouvre le vrai parcours de démonstration",
    )?;
    a.creer_rendu(f, warp)?;
    for _ in 0..240 {
        if !a.presentation.get() {
            break;
        }
        a.pas();
    }
    let tick = || a.jeu.borrow().etat().tick;
    let monde = || a.jeu.borrow().monde();
    out.exiger(
        a.presentation.get() && tick() == 240,
        "Le pilote respecte la simulation à vitesse normale",
    )?;
    let milieu = assembler(100, 50);
    a.message(WM_MOUSEMOVE, 0, milieu);
    out.exiger(
        a.presentation.get(),
        "Un simple mouvement de souris ne coupe pas la démonstration commandée",
    )?;
    let photo = |nom: &str| a.photo(&voisin(journal, nom), true);
    out.exiger(
        photo("Demo-Windows.bmp")? > 500,
        "La vraie fenêtre rend la démonstration sous D3D",
    )?;
    a.enfoncer(VK_ESCAPE);
    out.exiger(
        !a.actif.get() && !a.presentation.get() && a.sans_rendu(),
        "Échap rend le pont et libère la surface DXGI",
    )?;
    tailler(&a, &mut out, 440, 680)?;
    // Le vrai réglage du menu : cette application d'essai n'écrit pas au
    // registre.
    a.message(WM_COMMAND, CROISIERE as usize, 0);
    out.exiger(
        a.croisiere_rapide(),
        "Le réglage rapide du menu est actif dans le profil isolé",
    )?;
    let touche_d = usize::from(b'D');
    a.enfoncer(usize::from(b'C'));
    a.enfoncer(touche_d);
    out.exiger(
        a.presentation.get() && tick() == 0 && a.confort.get() && monde() == PORTRAIT,
        "D démarre en portrait, en Confort, sans changer de graine ni lancer Voyage",
    )?;
    a.creer_rendu(f, warp)?;
    let capture = |out: &mut Journal, nom: &str| {
        out.exiger(
            photo(nom)? > 500,
            "Image réelle D3D à ce point de la démo",
        )
    };
    let debut = s.maintenant();
    let mut ancien = debut;
    let mut cadence = HorlogePas::default();
    let (mut bonus, mut contacts, mut raccords, mut poussees) = (0, 0, 0, 0);
    let mut types = BTreeSet::new();
    let mut vitesse_max = 0.;
    let (mut portrait, mut paysage) = (false, false);
    let mut temoin = partie_classique();
    temoin.fenetre(440., 680.);
    out.exiger(
        temoin.demarrer_presentation(1, true),
        "Témoin Démo vraie sans redimensionnement, mêmes commandes",
    )?;
    let mut identique = true;
    let limite = debut + 196_000_000_000;
    while a.presentation.get() && s.maintenant() < limite {
        while let Some(m) = s.prendre_message([0, 0]) {
            if m.message == WM_QUIT {
                return Err("La fenêtre de démo a fermé avant la fin".into());
            }
            s.distribuer(&m);
        }
        let maintenant = s.maintenant();
        cadence.ajouter(if temps_reel {
            secondes(maintenant - ancien)
        } else {
            HorlogePas::PAS
        });
        ancien = maintenant;
        while a.presentation.get() && cadence.prelever() {
            let secteur = a.jeu.borrow().etat().stage;
            a.pas();
            let tick = {
                let jeu = a.jeu.borrow();
                let e = jeu.etat();
                temoin.pas(&a.entree.get());
                raccords += u32::from(e.stage != secteur);
                identique &= meme_simulation(&jeu, &temoin);
                poussees += u32::from(a.entree.get().turbo);
                vitesse_max = max_std(vitesse_max, f64::from(e.speed));
                for evenement in jeu.evenements() {
                    if evenement.genre == genre::BONUS {
                        bonus += 1;
                        types.insert(evenement.aux);
                    }
                    contacts += u32::from(
                        evenement.genre == genre::PORTE || evenement.genre == genre::OBSTACLE,
                    );
                }
                e.tick
            };
            if tick == 240 {
                capture(&mut out, "Demo-Windows-D-Portrait.bmp")?;
                portrait = true;
                // Un D déjà tenu qui se répète.
                a.message(WM_KEYDOWN, touche_d, 1 << 30);
                a.message(WM_KEYUP, touche_d, 1 << 30);
                a.message(WM_MOUSEMOVE, 0, milieu);
                out.exiger(
                    a.presentation.get(),
                    "Ni la répétition de D ni le mouvement souris ne coupent la démo",
                )?;
            }
            if tick == 10_800 {
                tailler(&a, &mut out, 1100, 690)?;
                let jeu_intact = a.jeu.borrow().etat().tick == tick && monde() == PORTRAIT;
                out.exiger(
                    a.presentation.get() && jeu_intact,
                    "Le retour large change seulement le client, le monde de départ reste 360x480",
                )?;
                capture(&mut out, "Demo-Windows-D-Large.bmp")?;
                paysage = true;
            }
        }
        if temps_reel {
            s.sommeiller(1);
        }
    }
    let duree = secondes(s.maintenant() - debut);
    let horloge = if temps_reel {
        "temps réel"
    } else {
        "horloge accélérée"
    };
    out.ecrire(&format!(
        "Démo fenêtre : {} pas ; {raccords} raccords ; {bonus} bonus ; {contacts} contacts ; {} s monotones ({horloge}).\n",
        tick(),
        nombre(duree)
    ));
    let types: String = types.iter().map(|t| format!(" {t}")).collect();
    out.ecrire(&format!(
        "Poussée {poussees} pas ; vitesse maximale {} cm/s ; types collectés :{types}\n",
        nombre(vitesse_max)
    ));
    let fini = {
        let jeu = a.jeu.borrow();
        !jeu.perdu()
            && !jeu.victoire()
            && jeu.etat().tick == i64::from(120 * SECONDES_PRESENTATION)
    };
    out.exiger(
        !a.presentation.get()
            && !a.actif.get()
            && fini
            && portrait
            && paysage
            && a.confort.get()
            && raccords >= 6
            && contacts > 0
            && poussees > 30
            && vitesse_max > 700.,
        "Retour au titre après trois minutes de la vraie Dérive, même après redimensionnement",
    )?;
    if temps_reel {
        out.exiger(
            (179.97..=195.).contains(&duree),
            "180 s mesurées à l’horloge monotone du client Windows",
        )?;
    }
    out.exiger(
        identique,
        "21600 pas et événements identiques au témoin Démo non redimensionné",
    )?;
    // Un joueur garde le monde paysage en pause et en vol, et ne prend le
    // nouveau format qu'au départ suivant.
    out.exiger(
        !s.est_visible(f) && a.taille_capture.get(),
        "Capture Infini masquee",
    )?;
    a.graine_recette.set(GRAINE);
    out.ecrire(&format!("Infini capture graine={GRAINE}\n"));
    tailler(&a, &mut out, 1100, 690)?;
    a.enfoncer(usize::from(b'2'));
    out.exiger(
        a.actif.get() && !a.presentation.get() && monde() == PAYSAGE,
        "Vrai départ Infini paysage",
    )?;
    a.creer_rendu(f, warp)?;
    a.enfoncer(VK_ESCAPE);
    let etat = || {
        let jeu = a.jeu.borrow();
        let e = jeu.etat();
        (e.tick, e.travel, e.ball)
    };
    let en_pause = etat();
    tailler(&a, &mut out, 440, 680)?;
    capture(&mut out, "Resize-Windows-Portrait-Pause.bmp")?;
    out.exiger(
        a.pause.get() && !a.pas() && monde() == PAYSAGE && etat() == en_pause,
        "WM_SIZE et rendu pendant Pause préservent monde, tick et positions",
    )?;
    let focale = a.jeu.borrow().focale(a.confort.get());
    out.exiger(
        a.cadre.borrow().vue.projection.0[2] < focale,
        "Vrai rendu portrait : focale élargie, œil physique conservé",
    )?;
    a.enfoncer(VK_ESCAPE);
    for x in [11, 429] {
        for y in [17, 663] {
            a.message(WM_MOUSEMOVE, 0, assembler(x, y));
            for _ in 0..50 {
                a.pas();
            }
            let p = a.jeu.borrow().etat().paddle;
            out.exiger(
                monde() == PAYSAGE
                    && p[0].abs() > 0.85
                    && p[1].abs() > 0.85
                    && (p[0] > 0.) == (x > 220)
                    && (p[1] > 0.) == (y < 340),
                "Même visée normalisée aux quatre coins du nouveau client",
            )?;
        }
    }
    capture(&mut out, "Resize-Windows-Portrait-Vol.bmp")?;
    a.enfoncer(usize::from(b'T'));
    a.enfoncer(usize::from(b'2'));
    out.exiger(
        a.actif.get() && !a.presentation.get() && tick() == 0 && monde() == PORTRAIT,
        "Un nouveau vol lancé en portrait adopte enfin 360x480",
    )?;
    a.sauvegardes.borrow_mut().fermer();
    out.exiger(
        a.point.get().is_some_and(|p| p.section == 105)
            && ecriture()? == avant
            && octets(&fichier) == OCTETS_REPRISE.as_bytes(),
        "La sauvegarde Voyage ne change ni d'octets ni d'heure d'écriture",
    )?;
    s.detruire_fenetre(f);
    Ok(0)
}
