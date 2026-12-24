//! Application Windows de RICOCHEY C1 (`windows/Fenetre.cpp`).
//!
//! [`application`] tient l'état et les actions, [`procedure`] la fenêtre,
//! [`entrees`] la manette et la cadence, [`essais`] les commandes `--essai*`.
//! Tout ce qui touche à Windows passe par [`systeme::Systeme`], ce qui permet
//! de comparer le déroulement à l'original sur Mac
//! (`controles/comparer-hote-win.sh`).
pub mod application;
pub mod entrees;
pub mod essais;
pub mod procedure;
pub mod systeme;
#[cfg(windows)]
pub mod windows;

use crate::rendu_dx::d3d::Erreur;
use application::Application;
use entrees::{HorlogePas, XInput};
use procedure::creer_fenetre;
use std::io::Write;
use std::path::{Path, PathBuf};
use std::rc::Rc;
use std::time::Duration;
use systeme::{MB_ICONERROR, MB_OK, Systeme, WM_QUIT};

/// Une exception de l'original : son texte va au journal ou au joueur.
pub type Echec = Box<dyn std::error::Error>;

pub const TITRE_PONT: &str = "Ricochey 0.1.9 (54) · Voyage C1 · Profil temporaire";
/// Durée ajoutée à chaque écriture par `--controle-reprise`.
const DELAI_CONTROLE: Duration = Duration::from_millis(1200);

// Commandes du menu.
pub const VOYAGE: i32 = 102;
pub const INFINI: i32 = 103;
pub const PAUSE: i32 = 104;
pub const CONFORT: i32 = 105;
pub const MUET: i32 = 106;
pub const REJOUER: i32 = 107;
pub const NOUVEAU: i32 = 108;
pub const DEMO: i32 = 109;
pub const TITRE: i32 = 110;
pub const CROISIERE: i32 = 111;
pub const LANGUE_FR: i32 = 201;
pub const LANGUE_EN: i32 = 202;
pub const LANGUE_ES: i32 = 203;

fn executable<S: Systeme>(s: &S) -> Result<PathBuf, Echec> {
    s.module()
        .ok_or_else(|| "Chemin de lancement indisponible".into())
}
/// Le dossier `Ressources`, à côté de l'exécutable.
fn ressources<S: Systeme>(s: &S) -> Result<PathBuf, Echec> {
    let exe = executable(s)?;
    Ok(exe.parent().unwrap_or(Path::new("")).join("Ressources"))
}
fn secondes(ns: i64) -> f64 {
    ns as f64 / 1e9
}

/// Coupe le son à la sortie, quelle qu'en soit la raison.
struct SortieAudio<S: Systeme>(S);
impl<S: Systeme> Drop for SortieAudio<S> {
    fn drop(&mut self) {
        self.0.son_fermer();
    }
}

/// Le jeu, jusqu'à la fermeture de sa fenêtre.
fn jouer<S: Systeme>(s: &S, montrer: i32, warp: bool, controle: bool) -> Result<i32, Echec> {
    let profil = std::env::temp_dir().join("Ricochey-Voyage-C1");
    let a = Rc::new(Application::new(
        s.clone(),
        &profil.join("Voyage-Prisme.sauve"),
        true,
    )?);
    a.controle_reprise.set(controle);
    let mut manette = XInput::ouvrir(s);
    let f = creer_fenetre(&a)?;
    a.afficher_point();
    // L'accueil ne joue pas et ne sauvegarde rien.
    if !a.jeu.borrow_mut().demarrer_voyage(0, 0) {
        return Err("Le Voyage est indisponible".into());
    }
    s.son_ouvrir();
    s.son_volumes(0.7, 0.55);
    let _sortie = SortieAudio(s.clone());
    s.montrer(f, montrer);
    s.rafraichir(f);
    let mut ancien = s.maintenant();
    let mut titre = ancien;
    let mut cadence = HorlogePas::default();
    loop {
        while let Some(m) = s.prendre_message([0, 0]) {
            if m.message == WM_QUIT {
                return Ok(0);
            }
            s.distribuer(&m);
        }
        let maintenant = s.maintenant();
        let (pad, source) = manette.echantillon();
        a.router_pad(&pad, source, s.premier_plan() == f && !s.est_reduite(f));
        if a.suite_v3.get() != 0 {
            a.avancer_attente_v3();
            if a.suite_v3.get() != 0 {
                let (w, h) = a.taille.get();
                if w != 0 && h != 0 && !s.est_reduite(f) && !a.sans_rendu() {
                    a.dessiner(0., true, true, true)?;
                }
                s.patienter(16);
            }
            // Le temps passé sur le disque ne se rattrape jamais en jeu.
            cadence.reinitialiser();
            ancien = s.maintenant();
            continue;
        }
        let (w, h) = a.taille.get();
        if w == 0 || h == 0 || !a.actif.get() {
            cadence.reinitialiser();
            ancien = maintenant;
            if manette.supportee() {
                s.patienter(if manette.branchee() { 16 } else { 125 });
            } else {
                s.attendre_message();
            }
            continue;
        }
        if a.sans_rendu() {
            a.creer_rendu(f, warp)?;
        }
        let ecoule = secondes(maintenant - ancien);
        cadence.ajouter(ecoule);
        ancien = maintenant;
        while a.actif.get() && cadence.prelever() {
            a.pas();
        }
        if !a.actif.get() {
            continue;
        }
        if maintenant - titre >= 200_000_000 {
            titre = maintenant;
            a.afficher_titre_vol();
        }
        a.dessiner(ecoule as f32, true, true, true)?;
    }
}

/// Un essai de la ligne de commande.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Essai {
    Manette,
    Demo { temps_reel: bool },
    Cockpit,
    Accueil,
    Reprise,
    Direct3d,
}
/// Options de la ligne de commande. Une option inconnue est ignorée.
#[derive(Clone, Debug, PartialEq, Eq)]
struct Options {
    endurance: bool,
    controle_reprise: bool,
    essai_en_cours: bool,
    essai: bool,
    reprise: bool,
    accueil: bool,
    cockpit: bool,
    demo: bool,
    temps_reel: bool,
    manette: bool,
    musique: bool,
    warp: bool,
    journal: PathBuf,
}
impl Options {
    fn lire(arguments: impl IntoIterator<Item = std::ffi::OsString>) -> Self {
        let mut o = Self {
            endurance: false,
            controle_reprise: false,
            essai_en_cours: false,
            essai: false,
            reprise: false,
            accueil: false,
            cockpit: false,
            demo: false,
            temps_reel: false,
            manette: false,
            musique: false,
            warp: false,
            journal: "Ricochey-Essai.txt".into(),
        };
        let mut suite = arguments.into_iter().skip(1).peekable();
        while let Some(a) = suite.next() {
            match a.to_str().unwrap_or_default() {
                "--essai-endurance" => o.endurance = true,
                "--controle-reprise" => o.controle_reprise = true,
                "--essai-reprise-en-cours" => o.essai_en_cours = true,
                "--essai" => o.essai = true,
                "--essai-reprise" => o.reprise = true,
                "--essai-accueil" => o.accueil = true,
                "--essai-cockpit" => o.cockpit = true,
                "--essai-demo" => o.demo = true,
                "--essai-demo-temps-reel" => (o.demo, o.temps_reel) = (true, true),
                "--essai-manette" => o.manette = true,
                "--essai-musique-infini" => o.musique = true,
                "--warp" => o.warp = true,
                "--journal" => {
                    if let Some(chemin) = suite.next() {
                        o.journal = chemin.into();
                    }
                }
                _ => {}
            }
        }
        o
    }
    /// Un essai du corps principal est demandé.
    fn courant(&self) -> bool {
        self.essai
            || self.reprise
            || self.accueil
            || self.cockpit
            || self.demo
            || self.manette
            || self.musique
    }
    fn choisi(&self) -> Option<Essai> {
        let temps_reel = self.temps_reel;
        [
            (self.manette, Essai::Manette),
            (self.demo, Essai::Demo { temps_reel }),
            (self.cockpit, Essai::Cockpit),
            (self.accueil, Essai::Accueil),
            (self.reprise, Essai::Reprise),
            (self.essai, Essai::Direct3d),
        ]
        .into_iter()
        .find_map(|(demande, essai)| demande.then_some(essai))
    }
}
/// `what()` de l'exception d'origine. Une erreur de Windows y joint le texte du
/// système.
fn texte<S: Systeme>(s: &S, e: &Echec) -> Vec<u8> {
    match e.downcast_ref() {
        Some(&Erreur::Systeme(code, operation)) => {
            [operation.as_bytes(), b": ", &s.message_systeme(code)].concat()
        }
        _ => e.to_string().into_bytes(),
    }
}
/// Les journaux de l'original sont des flux en mode texte : Windows y termine
/// les lignes par `\r\n`.
fn mode_texte(texte: &[u8]) -> Vec<u8> {
    if cfg!(not(windows)) {
        return texte.to_vec();
    }
    let un = |c: &u8| {
        if *c == b'\n' {
            &b"\r\n"[..]
        } else {
            std::slice::from_ref(c)
        }
        .to_vec()
    };
    texte.iter().flat_map(un).collect()
}
/// Ajoute une ligne au journal d'un essai interrompu.
fn consigner(journal: &Path, ligne: &[u8]) {
    let f = std::fs::File::options()
        .append(true)
        .create(true)
        .open(journal);
    if let Ok(mut f) = f {
        let _ = f.write_all(&mode_texte(&[ligne, b"\n"].concat()));
    }
}
/// `wWinMain` : rend le code de sortie du programme.
pub fn principal<S: Systeme>(s: &S, montrer: i32) -> i32 {
    let o = Options::lire(s.arguments());
    let echouer = |r: Result<i32, Echec>| {
        r.unwrap_or_else(|e| {
            consigner(&o.journal, &[b"ECHEC ", &*texte(s, &e)].concat());
            2
        })
    };
    if (o.controle_reprise || o.essai_en_cours) && (o.endurance || o.courant()) {
        return 2;
    }
    if o.essai_en_cours {
        if !o.controle_reprise {
            return 2;
        }
        return echouer(essais::en_cours::essai(s, &o.journal));
    }
    if o.endurance {
        if o.courant() {
            return 2;
        }
        return echouer(essais::endurance::essai(s, &o.journal, o.warp));
    }
    if o.musique {
        return 2;
    }
    let r = match o.choisi() {
        Some(Essai::Manette) => essais::manette(s, o.warp, &o.journal),
        Some(Essai::Demo { temps_reel }) => essais::demo::essai(s, o.warp, &o.journal, temps_reel),
        Some(Essai::Cockpit) => essais::cockpit(s, o.warp, &o.journal),
        Some(Essai::Accueil) => essais::accueil::essai(s, &o.journal),
        Some(Essai::Reprise) => essais::reprise::essai(s, &o.journal),
        Some(Essai::Direct3d) => essais::direct3d(s, o.warp, &o.journal),
        None => jouer(s, montrer, o.warp, o.controle_reprise),
    };
    r.unwrap_or_else(|e| {
        if o.courant() {
            consigner(&o.journal, &texte(s, &e));
        } else {
            s.avertir_octets(&texte(s, &e), "Ricochey FERRO", MB_ICONERROR | MB_OK);
        }
        2
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn lire(a: &[&str]) -> Options {
        Options::lire(a.iter().map(Into::into))
    }

    #[test]
    fn fins_de_ligne_des_journaux() {
        let attendu: &[u8] = if cfg!(windows) { b"a\r\nb" } else { b"a\nb" };
        assert_eq!(mode_texte(b"a\nb"), attendu);
    }

    #[test]
    fn options_de_la_ligne_de_commande() {
        let o = lire(&[
            "Ricochey.exe",
            "--warp",
            "--inconnue",
            "--essai-demo-temps-reel",
        ]);
        assert!(o.warp && o.demo && o.temps_reel && o.courant());
        assert_eq!(o.choisi(), Some(Essai::Demo { temps_reel: true }));
        assert_eq!(o.journal, Path::new("Ricochey-Essai.txt"));
        // Le nom du programme n'est pas une option.
        assert!(!lire(&["--essai"]).essai);
        let o = lire(&[
            "x",
            "--journal",
            "--essai",
            "--essai-manette",
            "--essai-reprise",
        ]);
        assert_eq!(o.journal, Path::new("--essai"));
        assert_eq!(o.choisi(), Some(Essai::Manette));
        // Sans chemin, l'option est ignorée.
        assert_eq!(lire(&["x", "--journal"]).choisi(), None);
    }
}
