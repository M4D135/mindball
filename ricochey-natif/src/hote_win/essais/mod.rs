//! Essais de l'exécutable (`--essai*`). Chacun conduit la vraie fenêtre,
//! cachée, par des messages, et écrit un journal comparable à celui de
//! l'original. Aucun ne touche au profil du joueur.
pub mod accueil;
pub mod demo;
pub mod en_cours;
pub mod endurance;
pub mod reprise;

use super::application::{Application, SANS_MANETTE, partie_classique};
use super::entrees::{XInput, bouton};
use super::procedure::{cadre_de, creer_fenetre};
use super::systeme::*;
use super::{Echec, INFINI, LANGUE_FR, mode_texte, ressources};
use crate::menu_win::CibleAccueil;
use crate::menu_win::cockpit::{Affichage, cockpit_etat};
use crate::menu_win::consigne::{self, Phase};
use crate::rendu_dx::identite::identifier_dxgi;
use crate::rendu_dx::{Image, Moteur, Reglages};
use ferro_rendu::V4;
use ricochey::depot::win32::Systeme as Disque;
use ricochey::effets::{Effets, impact_paroi};
use ricochey::modes::Mode;
use ricochey::partie::Partie;
use ricochey::reprise::Reprise;
use ricochey::scene::{Options, Scene};
use ricochey::simulation::genre;
use ricochey::types::GenreBonus;
use std::fs::{self, File};
use std::io::Write;
use std::path::{Path, PathBuf};

/// Reprise d'essai au sas 106 et ses octets, au format du Mac.
const REPRISE: Reprise = Reprise {
    section: 105,
    polarite: 1,
    score: 43210,
    vies: 3,
    tick: 8712,
    bouclier: true,
    bareme: 1,
};
const OCTETS_REPRISE: &str = "RICOCHEY-PRISME/1\n105,1,43210,3,8712,1\n";
/// Graine des essais qui comparent des images.
const GRAINE: u64 = 0x5ba9_df30_0001;
const SANS_BOUGER: u32 = SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE;

/// Journal d'un essai, écrit au fil de l'eau.
struct Journal(File);
impl Journal {
    fn ouvrir(chemin: &Path, erreur: &str) -> Result<Self, Echec> {
        File::create(chemin).map(Self).map_err(|_| erreur.into())
    }
    fn ecrire(&mut self, texte: &str) {
        // Comme le flux de l'original, un disque plein n'arrête pas l'essai.
        let _ = self.0.write_all(&mode_texte(texte.as_bytes()));
    }
    fn exiger(&mut self, ok: bool, preuve: &str) -> Result<(), Echec> {
        self.ecrire(&format!("{}{preuve}\n", if ok { "OK " } else { "ECHEC " }));
        verifier(ok, preuve)
    }
}
fn verifier(ok: bool, erreur: &str) -> Result<(), Echec> {
    if ok { Ok(()) } else { Err(erreur.into()) }
}

/// Dossier neuf, effacé à la fin de l'essai.
struct Dossier(PathBuf);
impl Dossier {
    fn creer<S: Systeme>(s: &S, nom: &str, erreur: &str) -> Result<Self, Echec> {
        let d = s.disque();
        let chemin = std::env::temp_dir().join(format!("{nom}{}-{}", d.processus(), d.tic()));
        verifier(s.creer_dossier(&chemin), erreur)?;
        Ok(Self(chemin))
    }
}
impl Drop for Dossier {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}
/// Octets d'un fichier, aucun s'il manque.
fn octets(chemin: &Path) -> Vec<u8> {
    fs::read(chemin).unwrap_or_default()
}
/// `std::ostream << double` : six chiffres significatifs, zéros de fin ôtés.
fn nombre(x: f64) -> String {
    if !x.is_finite() || x == 0. {
        return if x.is_nan() {
            "nan".into()
        } else if x == 0. {
            if x.is_sign_negative() { "-0" } else { "0" }.into()
        } else if x > 0. {
            "inf".into()
        } else {
            "-inf".into()
        };
    }
    let exposant = |t: &str| t.split_once('e').and_then(|(_, e)| e.parse::<i32>().ok());
    let court = |t: &str| {
        if t.contains('.') {
            t.trim_end_matches('0').trim_end_matches('.').to_owned()
        } else {
            t.to_owned()
        }
    };
    let savant = format!("{x:.5e}");
    let e = exposant(&savant).unwrap_or(0);
    if (-4..6).contains(&e) {
        return court(&format!("{x:.*}", (5 - e) as usize));
    }
    let mantisse = savant.split('e').next().unwrap_or_default();
    let signe = if e < 0 { '-' } else { '+' };
    format!("{}e{signe}{:02}", court(mantisse), e.abs())
}

impl<S: Systeme> Application<S> {
    fn message(&self, message: u32, wp: usize, lp: isize) {
        self.systeme.envoyer(self.fenetre.get(), message, wp, lp);
    }
    fn enfoncer(&self, code: usize) {
        self.message(WM_KEYDOWN, code, 0);
    }
    fn largeur_hauteur(&self) -> (i32, i32) {
        let (w, h) = self.taille.get();
        (w as i32, h as i32)
    }
    /// Donne à la zone cliente ces dimensions exactes.
    fn dimensionner(&self, largeur: i32, hauteur: i32) -> bool {
        let taille = cadre_de(&self.systeme, largeur, hauteur);
        self.systeme.placer(self.fenetre.get(), taille, SANS_BOUGER)
    }
    fn compter(&self, bmp: Option<&Path>) -> Result<u32, Echec> {
        match self.rendu.borrow().as_ref() {
            Some(rendu) => Ok(rendu.couleurs(bmp)?),
            None => Err("Moteur Direct3D absent".into()),
        }
    }
    /// Image complète, ou sans tableau de bord, copiée dans `bmp`.
    fn photo(&self, bmp: &Path, cockpit: bool) -> Result<u32, Echec> {
        self.dessiner(0., cockpit, false, true)?;
        self.compter(Some(bmp))
    }
}
/// À côté du journal.
fn voisin(journal: &Path, nom: &str) -> PathBuf {
    journal.parent().unwrap_or(Path::new("")).join(nom)
}

/// Chaque rebond de bille sur une paroi laisse une onde à son point de
/// contact ; un bonus seul n'en laisse pas.
fn verifier_impact_reel(out: &mut Journal) -> bool {
    let mut jeu = partie_classique();
    if !jeu.demarrer(Mode::EPISODE_1, 0, 1) {
        return false;
    }
    jeu.fenetre(1100., 690.);
    let (mut effets, mut bonus) = (Effets::default(), Effets::default());
    bonus.bonus(GenreBonus::Multi);
    let mut image = Scene::default();
    image.construire(&jeu, 1100., 690., &Options::default(), Some(&bonus), None);
    let silencieux = image.reflet.onde.0[3] == 0. && image.reflet.onde_bis.0[3] == 0.;
    let (mut observables, mut corrects) = (0, 0);
    for _ in 0..960 {
        if jeu.perdu() {
            break;
        }
        jeu.pas(&jeu.pilote());
        effets.pas(&jeu, V4([0.05, 0.6, 1., 1.]), false, false);
        for e in jeu.evenements() {
            if e.genre != genre::PAROI || e.aux == 0 {
                continue;
            }
            observables += 1;
            let c = impact_paroi(e, jeu.etat().travel, jeu.monde()).0;
            let ancree = |rang| {
                let o = effets.onde(false, rang).0;
                o[3] > 0. && (0..3).all(|k| (o[k] - c[k]).abs() < 0.01)
            };
            corrects += i32::from(ancree(0) || ancree(1));
        }
    }
    out.ecrire(&format!(
        "Onde physique : {corrects}/{observables} rebonds ancrés à la bille ; bonus seul sans onde {}.\n",
        if silencieux { "OK" } else { "ECHEC" }
    ));
    corrects > 0 && silencieux
}
/// `--essai` : Direct3D hors écran, un épisode, le Voyage et l'Infini.
pub(super) fn direct3d<S: Systeme>(s: &S, warp: bool, journal: &Path) -> Result<i32, Echec> {
    let d3d = s.d3d();
    let mut gpu = Moteur::nouveau(d3d.clone(), 0, warp, &ressources(s)?, Reglages::default())?;
    let mut jeu = partie_classique();
    if !jeu.demarrer(Mode::EPISODE_1, 0, 1) {
        return Err("Épisode 1 absent".into());
    }
    const W: u32 = 640;
    const H: u32 = 400;
    jeu.fenetre(W.into(), H.into());
    gpu.dimensionner(W, H)?;
    let mut image = Scene::default();
    let mut dessiner = |jeu: &Partie, gpu: &mut Moteur<S::D3d>| -> Result<usize, Echec> {
        image.construire(jeu, W as f32, H as f32, &Options::default(), None, None);
        gpu.rendre(&image, &Image::default())?;
        Ok(image.objets.len())
    };
    let (mut contacts, mut objets) = (0, 0);
    for i in 0..240 {
        jeu.pas(&jeu.pilote());
        contacts += jeu.evenements().len() as u32;
        if i % 12 == 0 {
            objets = dessiner(&jeu, &mut gpu)?;
        }
    }
    let pixels = gpu.couleurs(None)?;
    let e = jeu.etat();
    let episode = pixels > 500 && objets > 20 && e.tick == 240 && e.travel > 1. && contacts > 0;
    let mut out = Journal::ouvrir(journal, "Impossible d’écrire le journal d’essai")?;
    let materiel = !gpu.warp();
    let Some(peripherique) = gpu.peripherique() else {
        return Err("Moteur Direct3D absent".into());
    };
    let id = identifier_dxgi(&d3d, peripherique, materiel)?;
    let admissible = materiel && !id.refus;
    let genre = |warp| if warp { "WARP" } else { "HARDWARE" };
    let verdict = |ok| if ok { "OK" } else { "ECHEC" };
    out.ecrire(&format!(
        "CLASSIQUE demande={} pilote=D3D_DRIVER_TYPE_{} repli={} admissible_materiel={}\n{}\n",
        genre(warp),
        genre(gpu.warp()),
        if !warp && gpu.warp() { "oui" } else { "non" },
        u8::from(admissible),
        id.ligne,
    ));
    out.ecrire(&format!(
        "Direct3D11 {} ; 240 pas ; {pixels} pixels eclaires ; {objets} objets ; {contacts} evenements ; episode {}\n",
        if gpu.warp() {
            "WARP"
        } else if admissible {
            "HARDWARE"
        } else {
            "HARDWARE non qualifiable"
        },
        verdict(episode),
    ));
    let voyage = jeu.demarrer_voyage(0, 0)
        && jeu.arcade()
        && jeu.nombre_sections() == 160
        && jeu.suivante().is_some()
        && jeu.longueur_voyage() > 1_799_992.;
    dessiner(&jeu, &mut gpu)?;
    let pixels_voyage = gpu.couleurs(None)?;
    let infini = jeu.demarrer(Mode::INFINI, 0, 1) && !jeu.arcade() && jeu.suivante().is_some();
    for _ in 0..22_000 {
        if jeu.etat().stage != 0 || jeu.perdu() {
            break;
        }
        jeu.pas(&jeu.pilote());
    }
    dessiner(&jeu, &mut gpu)?;
    let pixels_infini = gpu.couleurs(None)?;
    let secteur = jeu.etat().stage;
    let continue_ = !jeu.victoire() && !jeu.perdu();
    let ok = episode
        && voyage
        && pixels_voyage > 500
        && infini
        && secteur == 1
        && continue_
        && pixels_infini > 500
        && verifier_impact_reel(&mut out);
    out.ecrire(&format!(
        "Voyage : {pixels_voyage} pixels eclaires ; Infini : {pixels_infini} pixels eclaires, secteur {}; resultat {}\n",
        secteur + 1,
        verdict(ok),
    ));
    Ok(if ok { 0 } else { 4 })
}

/// `--essai-cockpit` : le tableau de bord sur de vraies images.
pub(super) fn cockpit<S: Systeme>(s: &S, warp: bool, journal: &Path) -> Result<i32, Echec> {
    let mut out = Journal::ouvrir(journal, "Journal cockpit inaccessible")?;
    let a = std::rc::Rc::new(Application::new(s.clone(), Path::new(""), false)?);
    a.taille_capture.set(true);
    let f = creer_fenetre(&a)?;
    a.point.set(Some(REPRISE));
    a.enfoncer(VK_RETURN);
    out.exiger(
        a.actif.get() && a.jeu.borrow().etat().stage == 105,
        "Entree au pont : vrai Voyage repris au sas 106",
    )?;
    s.placer(f, [800, 540], SANS_BOUGER);
    a.creer_rendu(f, warp)?;
    let photo = |nom: &str, avec: bool| a.photo(&voisin(journal, nom), avec);
    let touche_c = usize::from(b'C');
    let avant = a.jeu.borrow().sauvegarde_voyage();
    let info = {
        let jeu = a.jeu.borrow();
        let vue = Affichage {
            nom: super::application::nom_section(&jeu).to_owned(),
            ..Affichage::default()
        };
        cockpit_etat(&jeu, vue)
    };
    out.exiger(
        info.voyage
            && info.section == 106
            && info.cap == 1
            && info.armure
            && info.vies == 3
            && info.score == 43210,
        "Télémétrie du HUD lue depuis la simulation",
    )?;
    out.exiger(
        photo("Cockpit-Windows-Voyage.bmp", true)? > 100
            && photo("Cockpit-Windows-sans-HUD.bmp", false)? > 100,
        "Même pose de la vraie fenêtre D3D avec et sans HUD",
    )?;
    a.enfoncer(touche_c);
    out.exiger(
        a.confort.get(),
        "Touche C active réellement le mode Confort",
    )?;
    let portrait = cadre_de(s, 409, 606);
    s.placer(f, portrait, SANS_BOUGER);
    let (w, h) = a.taille.get();
    out.exiger(
        h > w
            && photo("Cockpit-Windows-Confort.bmp", true)? > 100
            && photo("Cockpit-Windows-Confort-sans-HUD.bmp", false)? > 100,
        "Vraie petite fenêtre portrait avec Confort et HUD",
    )?;
    out.exiger(
        a.taille.get() == (409, 606) && a.cockpit.borrow().compteur_complet(),
        "409x606 : les glyphes complets de 106 / 160 entrent dans la colonne, sans ellipse",
    )?;
    out.exiger(
        photo("Ferrures-Portrait-Avec.bmp", true)? > 100,
        "Ferrures 3D visibles dans le client portrait",
    )?;
    let sans_ferrures = |nom: &str| -> Result<(), Echec> {
        a.dessiner(0., true, false, false)?;
        a.compter(Some(&voisin(journal, nom))).map(|_| ())
    };
    sans_ferrures("Ferrures-Portrait-Sans.bmp")?;
    a.enfoncer(touche_c);
    a.dimensionner(1100, 690);
    out.exiger(
        a.taille.get() == (1100, 690) && photo("Ferrures-Paysage-Avec.bmp", true)? > 100,
        "Ferrures 3D dans le même client paysage",
    )?;
    sans_ferrures("Ferrures-Paysage-Sans.bmp")?;
    a.enfoncer(touche_c);
    s.placer(f, portrait, SANS_BOUGER);
    out.exiger(
        info.phase == Phase::Duel && !info.passage_boss,
        "Le boss fermé conseille de viser les modules",
    )?;
    let aides = [
        ("Cockpit-Aide-FR.bmp", "RENVOIE LA BILLE SUR LES MODULES"),
        ("Cockpit-Aide-EN.bmp", "RETURN THE BALL AT THE MODULES"),
        ("Cockpit-Aide-ES.bmp", "DEVUELVE LA BOLA A LOS MÓDULOS"),
    ];
    for (langue, (fichier, aide)) in (LANGUE_FR..).zip(aides) {
        a.message(WM_COMMAND, langue as usize, 0);
        let menu = s.sous_menu(s.sous_menu(s.menu_de(f), 1), 3);
        out.exiger(
            !menu.nul()
                && s.etat_ligne(menu, langue) & MF_CHECKED != 0
                && photo(fichier, true)? > 100
                && a.cockpit.borrow().aide_complete()
                && a.cockpit.borrow().aide_affichee() == aide,
            "Menu réel change la langue; aide du boss rendue en entier",
        )?;
    }
    out.exiger(
        phases_partagees(),
        "Règles partagées : retour, service, sas réellement franchissable",
    )?;
    a.message(WM_COMMAND, LANGUE_FR as usize, 0);
    a.enfoncer(VK_ESCAPE);
    out.exiger(
        a.pause.get() && photo("Cockpit-Windows-Pause.bmp", true)? > 100,
        "Échap met en pause et peint le bandeau",
    )?;
    out.exiger(
        a.jeu.borrow().sauvegarde_voyage() == avant,
        "Le rendu et le redimensionnement sont sans effet sur la progression",
    )?;
    s.detruire_fenetre(f);
    Ok(0)
}
/// Conseils du tableau de bord, du premier service au sas du boss.
fn phases_partagees() -> bool {
    let e = |[collee, premier, ouvert, boss, passable]: [bool; 5],
             [cibles, volees, requis]: [i32; 3]| {
        consigne::lire(consigne::Etat {
            bille_collee: collee,
            premier_sas: premier,
            sas_initial_ouvert: ouvert,
            boss,
            sas_boss_passable: passable,
            cibles,
            volees,
            requis,
            ..Default::default()
        })
    };
    let (o, n) = (true, false);
    e([n, o, n, n, n], [0, 0, 0]) == Phase::Viser
        && e([n, o, n, n, n], [0, 1, 0]) == Phase::Renvoyer
        && e([n, o, n, n, n], [6, 1, 0]) == Phase::SasInitial
        && e([n, o, o, n, n], [6, 1, 0]) == Phase::Avancer
        && e([o, n, n, o, n], [4, 1, 4]) == Phase::Relancer
        && e([n, n, n, o, n], [4, 1, 4]) == Phase::SasBossOuvre
        && e([n, n, n, o, o], [4, 1, 4]) == Phase::Avancer
}

/// `--essai-manette` : des états de manette, sans manette.
pub(super) fn manette<S: Systeme>(s: &S, warp: bool, journal: &Path) -> Result<i32, Echec> {
    use bouton::{A, B, DROITE, START, Y};
    let dossier = Dossier::creer(s, "Ricochey-pad-test-", "Dossier d'essai non isolé")?;
    let fichier = dossier.0.join("Voyage-Prisme.sauve");
    fs::write(&fichier, OCTETS_REPRISE).map_err(|_| "Donnée manette inaccessible")?;
    let mut out = Journal::ouvrir(journal, "Journal manette inaccessible")?;
    let xinput = XInput::ouvrir(s);
    out.exiger(
        xinput.supportee(),
        "XInput charge depuis les DLL du système, pas de pilote supposé",
    )?;
    let a = std::rc::Rc::new(Application::new(s.clone(), &fichier, false)?);
    let f = creer_fenetre(&a)?;
    let etat = |boutons, [x, y]: [i16; 2], droite, gauche| EtatManette {
        boutons,
        gauche: [x, y],
        gachette_droite: droite,
        gachette_gauche: gauche,
        ..EtatManette::default()
    };
    let presser = |boutons| a.router_pad(&etat(boutons, [0, 0], 0, 0), 0, true);
    let incliner = |x, y| a.router_pad(&etat(0, [x, y], 0, 0), 0, true);
    let fois = |n, p: &EtatManette, actif| (0..n).for_each(|_| a.router_pad(p, 0, actif));
    let tenu = etat(A | START, [0, 0], 255, 0);
    fois(2, &tenu, true);
    out.exiger(
        !a.actif.get(),
        "Une manette branchée avec A, Menu et RT maintenus ne lance rien",
    )?;
    presser(0);
    presser(DROITE);
    presser(DROITE);
    out.exiger(
        a.focus.get() == CibleAccueil::Infini && a.selection.get() == INFINI && !a.actif.get(),
        "Croix droit : focus sur Infini, pas de réengagement tant que maintenue",
    )?;
    presser(0);
    presser(A);
    out.exiger(
        a.actif.get() && !a.presentation.get() && a.jeu.borrow().mode() == Mode::INFINI,
        "A confirme le vrai mode Infini",
    )?;
    presser(A);
    a.pas();
    let e = || a.entree.get();
    out.exiger(
        !e().avance && !e().lancer,
        "A maintenu à la transition ne tire ni ne propulse",
    )?;
    presser(0);
    incliner(2000, 1500);
    a.pas();
    out.exiger(
        e().absolue && !a.visee_pad.get(),
        "Une dérive faible ne vole pas la visée souris",
    )?;
    let raquette = || a.jeu.borrow().etat().paddle;
    let avant = raquette();
    incliner(22528, 16500);
    (0..16).for_each(|_| {
        a.pas();
    });
    out.exiger(
        a.visee_pad.get()
            && !e().absolue
            && e().x > e().y
            && e().y > 0.
            && raquette()[0] > avant[0]
            && raquette()[1] > avant[1],
        "Stick lissé et relatif, la raquette se déplace réellement",
    )?;
    a.router_pad(&etat(0, [0, 0], 255, 255), 0, true);
    a.pas();
    out.exiger(
        e().avance && e().turbo && e().lancer,
        "RT lance et propulse, LT commande le turbo",
    )?;
    a.pas();
    out.exiger(
        !e().lancer,
        "Le service est une impulsion, pas une répétition",
    )?;
    fois(2, &etat(START, [0, 0], 255, 255), true);
    out.exiger(
        a.pause.get(),
        "Menu met en pause sans rebasculer par maintien",
    )?;
    let tick = || a.jeu.borrow().etat().tick;
    let fige = tick();
    out.exiger(!a.pas() && tick() == fige, "Pause fige la simulation")?;
    a.creer_rendu(f, warp)?;
    out.exiger(
        a.photo(&voisin(journal, "Manette-Windows-Pause.bmp"), true)? > 500,
        "La vraie fenêtre rend la pause",
    )?;
    presser(0);
    presser(B);
    presser(B);
    a.pas();
    out.exiger(
        !a.pause.get() && !e().turbo,
        "B reprend sans transmettre un turbo maintenu",
    )?;
    let incline = etat(0, [28000, 0], 255, 255);
    fois(1, &incline, false);
    fois(2, &incline, true);
    a.pas();
    out.exiger(
        !a.visee_pad.get() && !e().avance && !e().turbo && !e().lancer,
        "Le retour focus avec stick incliné et gâchettes tenues ne transmet aucun ancien geste",
    )?;
    presser(0);
    presser(START);
    presser(0);
    presser(Y);
    out.exiger(
        !a.actif.get() && !a.presentation.get() && a.sans_rendu(),
        "Y depuis la pause rend le pont sans recréer de partie",
    )?;
    // Infini, puis Nouveau, puis Démo.
    presser(0);
    presser(DROITE);
    presser(0);
    presser(DROITE);
    presser(0);
    out.exiger(
        a.focus.get() == CibleAccueil::Demo,
        "La croix atteint la Démo, distincte du Nouveau Voyage",
    )?;
    presser(A);
    presser(A);
    a.pas();
    out.exiger(
        a.presentation.get() && tick() == 1,
        "Le A ayant choisi la démo ne l'interrompt pas",
    )?;
    presser(0);
    presser(B);
    presser(B);
    out.exiger(
        !a.presentation.get() && !a.actif.get(),
        "B quitte la démo et reste au pont",
    )?;
    a.router_pad(&etat(0, [0, 0], 0, 0), SANS_MANETTE, true);
    let confirme = etat(A, [0, 0], 0, 0);
    a.router_pad(&confirme, 1, true);
    a.router_pad(&confirme, 1, true);
    out.exiger(
        !a.actif.get(),
        "Un autre contrôleur peut se rebrancher sans valider A maintenu",
    )?;
    a.enfoncer(usize::from(b'2'));
    out.exiger(
        a.actif.get() && !a.presentation.get(),
        "Le parcours pointeur utilise le même Infini Win32",
    )?;
    let (ici, turbo) = (assembler(120, 140), usize::from(b'S'));
    a.enfoncer(VK_SPACE);
    a.enfoncer(turbo);
    a.message(WM_RBUTTONDOWN, MK_RBUTTON, ici);
    a.message(WM_RBUTTONUP, 0, ici);
    a.message(WM_CAPTURECHANGED, 0, 0);
    a.pas();
    out.exiger(
        e().avance && e().turbo && e().lancer,
        "La libération de la capture souris conserve Espace/S tenus et leur impulsion",
    )?;
    a.message(WM_KEYUP, VK_SPACE, 0);
    a.message(WM_KEYUP, turbo, 0);
    a.message(WM_LBUTTONDOWN, MK_LBUTTON, ici);
    a.message(WM_LBUTTONUP, 0, ici);
    a.message(WM_CAPTURECHANGED, 0, 0);
    a.pas();
    out.exiger(
        !e().avance && !e().turbo && e().lancer,
        "Un clic bref fini entre deux pas sert la bille une seule fois",
    )?;
    a.pas();
    out.exiger(!e().lancer, "Le clic bref ne se répète pas")?;
    a.enfoncer(VK_SPACE);
    a.message(WM_LBUTTONDOWN, MK_LBUTTON, ici);
    a.message(WM_KILLFOCUS, 0, 0);
    a.pas();
    out.exiger(
        !e().lancer && !e().avance && !e().turbo,
        "La vraie perte de focus efface toutes les sources",
    )?;
    if s.capture() == f {
        s.relacher_capture();
    }
    a.revenir_titre();
    a.sauvegardes.borrow_mut().fermer();
    out.exiger(
        a.point.get().is_some_and(|p| p.section == 105)
            && octets(&fichier) == OCTETS_REPRISE.as_bytes(),
        "Infini, pause et démo à la manette préservent les octets du Voyage",
    )?;
    s.detruire_fenetre(f);
    Ok(0)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn nombres_du_flux_cpp() {
        for (x, attendu) in [
            (0., "0"),
            (1., "1"),
            (-2.5, "-2.5"),
            (525.123_456, "525.123"),
            (999_999.5, "1e+06"),
            (123_456., "123456"),
            (1_234_567., "1.23457e+06"),
            (0.000_123_456_7, "0.000123457"),
            (0.000_012_345, "1.2345e-05"),
            (180.004, "180.004"),
            (100., "100"),
            (f64::INFINITY, "inf"),
        ] {
            assert_eq!(nombre(x), attendu);
        }
    }
}
