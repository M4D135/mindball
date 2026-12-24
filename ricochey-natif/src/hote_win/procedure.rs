//! La fenêtre, son menu et sa procédure (`creerFenetre` et `traiter` de
//! `Fenetre.cpp`).
use super::application::{Application, FERMER};
use super::systeme::*;
use super::{CONFORT, CROISIERE, DEMO, INFINI, LANGUE_EN, LANGUE_ES, LANGUE_FR, MUET};
use super::{Echec, NOUVEAU, PAUSE, REJOUER, TITRE, TITRE_PONT, VOYAGE, executable, ressources};
use crate::menu_win::CibleAccueil;
use crate::menu_win::gdi::{Gdi, Poignee, Rect};
use std::path::Path;
use std::rc::{Rc, Weak};

/// Bit 30 de `lParam` : la touche était déjà tenue.
const REPETITION: isize = 1 << 30;
/// Plus grande fenêtre d'un essai, au-delà de l'écran.
const SUIVI_ESSAI: [i32; 2] = [4096, 4096];

fn touche(c: u8) -> usize {
    c.into()
}
/// `GET_X_LPARAM` et `GET_Y_LPARAM`.
fn point(lp: isize) -> (i32, i32) {
    let mot = |m: u16| i32::from(m as i16);
    (mot(mot_bas(lp as usize)), mot(mot_haut(lp as usize)))
}

impl<S: Systeme> Procedure for Application<S> {
    fn lier(&self, f: Fenetre) {
        self.fenetre.set(f);
    }
    fn en_dessin(&self) -> bool {
        Application::en_dessin(self)
    }
    fn traiter(&self, f: Fenetre, message: u32, wp: usize, lp: isize) -> isize {
        let s = &self.systeme;
        if message == WM_CLOSE && self.differer_v3(FERMER) {
            return 0;
        }
        if self.suite_v3.get() != 0 {
            if message == WM_KEYDOWN && wp == touche(b'R') && lp & REPETITION == 0 {
                self.action(REJOUER);
            }
            if matches!(
                message,
                WM_KEYDOWN | WM_KEYUP | WM_MOUSEFIRST..=WM_MOUSELAST
            ) {
                return 0;
            }
        }
        match message {
            WM_GETMINMAXINFO if self.taille_capture.get() => {
                let r = s.traiter_par_defaut(f, message, wp, lp);
                s.etendre_suivi(lp, SUIVI_ESSAI);
                return r;
            }
            WM_ERASEBKGND => return 1,
            WM_DESTROY => s.quitter(0),
            WM_PRINTCLIENT => {
                if !self.actif.get() {
                    self.peindre_accueil(Poignee(wp as isize));
                }
            }
            WM_PAINT => s.peindre(f, &mut |dc| self.peindre(dc)),
            WM_SIZE => {
                // Taille du client : l'image et la visée la suivent, le jeu
                // garde la sienne jusqu'au prochain départ.
                let (w, h) = (mot_bas(lp as usize), mot_haut(lp as usize));
                self.taille.set((w.into(), h.into()));
                self.repeindre();
            }
            WM_COMMAND => self.action(mot_bas(wp).into()),
            WM_KILLFOCUS => self.relacher(),
            WM_CAPTURECHANGED => {
                // Seul le pointeur est concerné. Rendre la capture après un
                // clic bref laisse son service au prochain pas.
                if self.clic.get() || self.droite.get() {
                    self.lancer_clic.set(false);
                }
                self.clic.set(false);
                self.droite.set(false);
            }
            WM_MOUSEMOVE => {
                let ((x, y), (avant_x, avant_y)) = (point(lp), self.souris.get());
                if (x - avant_x).abs() > 4 || (y - avant_y).abs() > 4 {
                    self.visee_pad.set(false);
                    self.lisse_pad.set(Default::default());
                }
                self.souris.set((x, y));
            }
            WM_LBUTTONDOWN | WM_RBUTTONDOWN if self.presentation.get() => self.quitter_demo(),
            WM_LBUTTONDOWN if !self.actif.get() => {
                let (x, y) = point(lp);
                self.agir_accueil(self.accueil().cible(x, y), (x, y));
            }
            WM_RBUTTONDOWN if !self.actif.get() => {}
            WM_LBUTTONDOWN => {
                s.capturer(f);
                self.clic.set(true);
                self.lancer_clic.set(true);
            }
            WM_RBUTTONDOWN => {
                s.capturer(f);
                self.droite.set(true);
            }
            WM_LBUTTONUP => {
                self.clic.set(false);
                self.rendre_capture(f, self.droite.get());
            }
            WM_RBUTTONUP => {
                self.droite.set(false);
                self.rendre_capture(f, self.clic.get());
            }
            WM_KEYDOWN | WM_KEYUP => {
                self.clavier(wp, message == WM_KEYDOWN, lp & REPETITION == 0);
            }
            _ => return s.traiter_par_defaut(f, message, wp, lp),
        }
        0
    }
}

impl<S: Systeme> Application<S> {
    fn rendre_capture(&self, f: Fenetre, autre_bouton: bool) {
        if !autre_bouton && self.systeme.capture() == f {
            self.systeme.relacher_capture();
        }
    }
    /// `WM_PAINT` : l'accueil, en une fois.
    fn peindre(&self, dc: Poignee) {
        if self.actif.get() || dc.nulle() {
            return;
        }
        let s = &self.systeme;
        let mut gdi = s.gdi();
        let (w, h) = self.taille.get();
        let (w, h) = (w as i32, h as i32);
        let memoire = gdi.create_compatible_dc(dc);
        let image = s.image_compatible(dc, w, h);
        if !memoire.nulle() && !image.nulle() {
            let ancienne = gdi.select_object(memoire, image);
            self.peindre_accueil(memoire);
            s.copier_image(dc, [w, h], memoire);
            gdi.select_object(memoire, ancienne);
        } else {
            self.peindre_accueil(dc);
        }
        if !image.nulle() {
            gdi.delete_object(image);
        }
        if !memoire.nulle() {
            gdi.delete_dc(memoire);
        }
    }
    fn clavier(&self, code: usize, enfoncee: bool, premiere: bool) {
        if self.presentation.get() {
            if enfoncee && premiere {
                self.quitter_demo();
            }
            return;
        }
        let q = code == touche(b'Q');
        if q || code == VK_SPACE {
            let avance = if q { &self.avance } else { &self.avance_bis };
            avance.set(enfoncee);
            if enfoncee && premiere {
                self.lancer.set(true);
            }
            return;
        }
        if code == touche(b'S') {
            return self.boost.set(enfoncee);
        }
        if !enfoncee || !premiere {
            return;
        }
        let au_titre = !self.actif.get();
        match code {
            VK_LEFT | VK_UP if au_titre => self.choisir(VOYAGE),
            VK_RIGHT | VK_DOWN if au_titre => self.choisir(INFINI),
            VK_RETURN if au_titre => self.confirmer_titre(),
            VK_TAB if au_titre => {
                let arriere = self.systeme.touche(VK_SHIFT) < 0;
                self.tabuler_titre(if arriere { -1 } else { 1 });
            }
            VK_ESCAPE => self.action(PAUSE),
            _ => match u8::try_from(code) {
                Ok(b'1') => self.action(VOYAGE),
                Ok(b'2') => self.action(INFINI),
                Ok(b'N') => self.action(NOUVEAU),
                Ok(b'D') => self.action(DEMO),
                Ok(b'T') => self.action(TITRE),
                Ok(b'R') => self.action(REJOUER),
                Ok(b'C') => self.action(CONFORT),
                Ok(b'M') => self.action(MUET),
                _ => {}
            },
        }
    }
    fn choisir(&self, selection: i32) {
        self.selection.set(selection);
        self.focus.set(CibleAccueil::Aucune);
        self.repeindre();
    }
}

/// `versionExecutable` : trois nombres, ou rien si l'exécutable n'en porte pas.
pub fn version_executable<S: Systeme>(s: &S, exe: &Path) -> String {
    let taille = s.taille_version(exe);
    if taille == 0 || taille > 1024 * 1024 {
        return String::new();
    }
    let mut donnees = vec![0; taille as usize];
    if !s.lire_version(exe, &mut donnees) {
        return String::new();
    }
    match s.version_fixe(&donnees) {
        Some(v) if v.signature == 0xfeef_04bd => {
            let (haute, basse) = (v.haute as usize, v.basse as usize);
            let (majeure, mineure) = (mot_haut(haute), mot_bas(haute));
            format!("{majeure}.{mineure}.{}", mot_haut(basse))
        }
        _ => String::new(),
    }
}

/// Crée la fenêtre, cachée, et son menu. `a` reste à l'appelant.
pub fn creer_fenetre<S: Systeme>(a: &Rc<Application<S>>) -> Result<Fenetre, Echec> {
    let s = &a.systeme;
    a.pont
        .borrow_mut()
        .ouvrir(&ressources(s)?.join("Pont-R01.jpg"));
    *a.version_pont.borrow_mut() = version_executable(s, &executable(s)?);
    let curseur = s.charger_curseur(IDC_ARROW);
    let icone = |x, y| s.charger_icone(ICONE, s.metrique(x), s.metrique(y));
    let classe = Classe {
        style: CS_HREDRAW | CS_VREDRAW,
        curseur,
        icone: icone(SM_CXICON, SM_CYICON),
        petite_icone: icone(SM_CXSMICON, SM_CYSMICON),
    };
    if !s.enregistrer_classe(&classe) {
        return Err("Classe de fenêtre indisponible".into());
    }
    let menu = s.creer_menu();
    let partie = s.creer_sous_menu();
    let reglages = s.creer_sous_menu();
    let ligne = |m, id: i32, texte| s.ajouter_ligne(m, MF_STRING, id as usize, Some(texte));
    let groupe = |m, contenu: Menu, texte| {
        s.ajouter_ligne(m, MF_POPUP, contenu.0 as usize, Some(texte));
    };
    ligne(partie, VOYAGE, "Commencer Voyage\t1");
    ligne(partie, NOUVEAU, "Nouveau Voyage…\tN");
    ligne(partie, DEMO, "Démonstration · trois minutes\tD");
    ligne(partie, INFINI, "Infini · nouveau parcours\t2");
    ligne(partie, PAUSE, "Pause\tÉchap");
    ligne(partie, REJOUER, "Rejouer\tR");
    ligne(partie, TITRE, "Retour au pont\tT");
    groupe(menu, partie, "Jouer");
    ligne(reglages, CONFORT, "Mode confort\tC");
    ligne(reglages, MUET, "Couper le son\tM");
    s.ajouter_ligne(reglages, MF_SEPARATOR, 0, None);
    let langue = s.creer_sous_menu();
    ligne(langue, LANGUE_FR, "Français");
    ligne(langue, LANGUE_EN, "English");
    ligne(langue, LANGUE_ES, "Español");
    s.cocher_parmi(langue, [LANGUE_FR, LANGUE_ES], LANGUE_FR);
    groupe(reglages, langue, "Langue · Accueil et aide en vol");
    let cochee = if a.croisiere_rapide() {
        MF_CHECKED
    } else {
        MF_UNCHECKED
    };
    s.ajouter_ligne(
        reglages,
        MF_STRING | cochee,
        CROISIERE as usize,
        Some("Croisière rapide · 525 cm/s (+5 %)"),
    );
    groupe(menu, reglages, "Options");
    s.suivre_echelle_ecran();
    let [largeur, hauteur] = cadre_de(s, 1100, 690);
    let procedure: Weak<Application<S>> = Rc::downgrade(a);
    s.creer_fenetre(
        TITRE_PONT,
        WS_OVERLAPPEDWINDOW,
        [CW_USEDEFAULT; 2],
        [largeur, hauteur],
        menu,
        procedure,
    )
    .ok_or_else(|| "Fenêtre Win32 indisponible".into())
}
/// Taille de la fenêtre entière pour une zone cliente donnée.
pub(super) fn cadre_de<S: Systeme>(s: &S, largeur: i32, hauteur: i32) -> [i32; 2] {
    let mut r = Rect {
        gauche: 0,
        haut: 0,
        droite: largeur,
        bas: hauteur,
    };
    s.ajuster_cadre(&mut r, WS_OVERLAPPEDWINDOW);
    [r.droite - r.gauche, r.bas - r.haut]
}
