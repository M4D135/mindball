//! `--essai-endurance` (`EnduranceVoyage.hpp`) : quinze minutes de Voyage
//! pilotées par des messages, sans écran ni sortie sonore. Ni la cadence de
//! présentation ni la sortie audio du joueur n'y sont jugées.
use super::super::application::Application;
use super::super::procedure::creer_fenetre;
use super::super::systeme::*;
use super::{Dossier, Echec, GRAINE, Journal, nombre, verifier, voisin};
use crate::menu_win::AvisSauvegarde;
use crate::rendu_dx::Moteur;
use crate::rendu_dx::identite::identifier_dxgi;
use ricochey::nombres::{borner, max_std};
use ricochey::reprise::Point;
use ricochey::son::FREQUENCE;
use std::path::Path;
use std::rc::Rc;

const TRAMES: usize = FREQUENCE as usize / 120;
const VOL: (i32, i32) = (1280, 828);
const TEXTURE: (i32, i32) = (320, 207);

struct Fermer<S: Systeme>(S, Fenetre);
impl<S: Systeme> Drop for Fermer<S> {
    fn drop(&mut self) {
        self.0.detruire_fenetre(self.1);
    }
}
struct Couper<S: Systeme>(S);
impl<S: Systeme> Drop for Couper<S> {
    fn drop(&mut self) {
        self.0.son_arreter();
    }
}

/// Mesures au fil de l'essai.
#[derive(Default)]
struct Mesures {
    pire_pas: f64,
    pire_rendu: f64,
    pire_mixage: f64,
    pire_reprise: f64,
    pire_raccord: f64,
    images: u32,
    raccords: u32,
    reprises: u32,
    pas: u32,
    sans_avance: u32,
    max_sans_avance: u32,
    avec_son: u32,
    photos: usize,
    /// Défaites au même sas, et la plus longue série.
    echecs_ici: u32,
    serie_max: u32,
}
struct Endurance<'a, S: Systeme> {
    s: &'a S,
    f: Fenetre,
    a: Rc<Application<S>>,
    out: Journal,
    journal: &'a Path,
    debut: i64,
    m: Mesures,
}
impl<S: Systeme> Endurance<'_, S> {
    fn ms(&self, depuis: i64) -> f64 {
        (self.s.maintenant() - depuis) as f64 / 1e6
    }
    fn tailler(&self, (w, h): (i32, i32)) {
        self.a.message(WM_SIZE, SIZE_RESTORED, assembler(w, h));
    }
    fn section(&self) -> i32 {
        self.a.jeu.borrow().etat().stage
    }
    fn travel(&self) -> f64 {
        self.a.jeu.borrow().etat().travel
    }
    fn tick(&self) -> i64 {
        self.a.jeu.borrow().etat().tick
    }
    fn perdu(&self) -> bool {
        self.a.jeu.borrow().perdu()
    }
    fn point(&self) -> Option<Point> {
        self.a.jeu.borrow().point_voyage_loot().copied()
    }
    fn demande(&self) -> Option<Point> {
        self.a.lecture_v3.get().point
    }
    /// Une image de mesure, ou à la taille du vol dans le fichier `capture`.
    fn image(&mut self, capture: Option<&str>) -> Result<(), Echec> {
        if capture.is_none() {
            self.tailler(TEXTURE);
        }
        let t = self.s.maintenant();
        self.a.dessiner(1. / 60., true, false, true)?;
        // Relire l'image attend la fin du rendu.
        let fichier = capture.map(|nom| voisin(self.journal, nom));
        let points = self.a.compter(fichier.as_deref())?;
        verifier(points > 100, "Image D3D11 vide")?;
        self.m.pire_rendu = max_std(self.m.pire_rendu, self.ms(t));
        self.m.images += 1;
        if capture.is_none() {
            self.tailler(VOL);
        }
        Ok(())
    }
    fn bilan(&mut self, phase: &str) -> Result<(), Echec> {
        let Some(c) = self.s.compteurs() else {
            return Err("Compteurs processus inaccessibles".into());
        };
        let jeu = self.a.jeu.borrow();
        let (e, m, s) = (jeu.etat(), &self.m, self.s);
        let mio = |octets: usize| nombre(octets as f64 / 1_048_576.);
        let (gdi, user) = (
            s.objets_graphiques(GR_GDIOBJECTS),
            s.objets_graphiques(GR_USEROBJECTS),
        );
        let ligne = format!(
            "{phase} pas={} tick={} section={} z={} vies={} images={} raccords={} reprises={} handles={} GDI={gdi} USER={user} prive_Mio={} rss_Mio={} max_pas_ms={} max_raccord_ms={} max_rendu_lecture_ms={} max_mixage_ms={} max_R_ms={} max_stationnaire_pas={} pcm_non_nul={} reel_s={}\n",
            m.pas,
            e.tick,
            e.stage + 1,
            nombre(e.travel),
            e.lives,
            m.images,
            m.raccords,
            m.reprises,
            c.poignees,
            mio(c.prive),
            mio(c.residente),
            nombre(m.pire_pas),
            nombre(m.pire_raccord),
            nombre(m.pire_rendu),
            nombre(m.pire_mixage),
            nombre(m.pire_reprise),
            m.max_sans_avance,
            m.avec_son,
            nombre(self.ms(self.debut) / 1000.),
        );
        drop(jeu);
        self.out.ecrire(&ligne);
        Ok(())
    }
    fn pomper(&self) -> Result<(), Echec> {
        while let Some(m) = self.s.prendre_message([0, 0]) {
            verifier(m.message != WM_QUIT, "Fermeture inattendue")?;
            self.s.distribuer(&m);
        }
        Ok(())
    }
    /// Un pas conduit par le pilote, à travers la souris et le clavier.
    fn avancer(&mut self, rater: bool) -> Result<(), Echec> {
        let a = self.a.clone();
        let (avant, section, z, cmd, bille, collee) = {
            let jeu = a.jeu.borrow();
            let e = jeu.etat();
            let cmd = jeu.pilote();
            (e.tick, e.stage, e.travel, cmd, e.ball, e.ball_stuck)
        };
        // Après deux échecs au même sas, viser un peu à côté pour ne pas
        // rejouer sans fin la même défaite.
        let n = self.m.echecs_ici as i32;
        let ecart = if n < 2 {
            0
        } else {
            (if n % 2 != 0 { 1 } else { -1 }) * (1 + n / 2 % 6)
        };
        let (w, h) = a.largeur_hauteur();
        let vise = |v: f64, taille: i32| (v * f64::from(taille) * 0.5).round() as i32;
        let (x, y) = if rater {
            (
                if bille[0] > 0. { 0 } else { w },
                if bille[1] > 0. { h } else { 0 },
            )
        } else {
            (
                borner(vise(1. + f64::from(cmd.x), w) + ecart, 0, w),
                vise(1. - f64::from(cmd.y), h),
            )
        };
        a.message(WM_MOUSEMOVE, 0, assembler(x, y));
        if !a.avance_bis.get() {
            a.enfoncer(VK_SPACE);
        }
        if collee {
            a.message(WM_KEYUP, VK_SPACE, 0);
            a.enfoncer(VK_SPACE);
        }
        let t = self.s.maintenant();
        verifier(a.pas() && self.tick() == avant + 1, "Pas de jeu interrompu")?;
        let duree = self.ms(t);
        self.m.pire_pas = max_std(self.m.pire_pas, duree);
        self.m.pas += 1;
        if section != self.section() {
            self.m.echecs_ici = 0;
            self.m.raccords += 1;
            self.m.pire_raccord = max_std(self.m.pire_raccord, duree);
            // Le pas suivant n'attend pas le disque.
            let demande = self.demande();
            verifier(
                !a.echec_v3.get() && demande.is_some() && demande == self.point(),
                "Demande absente",
            )?;
            self.bilan("SAS")?;
        }
        self.m.sans_avance = if !rater && self.travel() == z {
            self.m.sans_avance + 1
        } else {
            0
        };
        self.m.max_sans_avance = self.m.max_sans_avance.max(self.m.sans_avance);
        let t = self.s.maintenant();
        let mut pcm = [0.; 2 * TRAMES];
        self.s.son_melanger(&mut pcm);
        self.m.pire_mixage = max_std(self.m.pire_mixage, self.ms(t));
        self.m.avec_son += u32::from(pcm.iter().any(|v| *v != 0.));
        if self.m.pas.is_multiple_of(120) {
            self.pomper()?;
            verifier(
                !self.s.est_visible(self.f) && a.actif.get() && !a.pause.get(),
                "Etat Win32 inattendu",
            )?;
        }
        Ok(())
    }
    fn achever_commande(&self) -> Result<(), Echec> {
        let fin = self.s.maintenant() + 10_000_000_000;
        while self.a.suite_v3.get() != 0 {
            verifier(
                self.s.maintenant() < fin && self.a.avis_v3.get() != AvisSauvegarde::Echec,
                "Commande de navigation non terminee",
            )?;
            self.pomper()?;
            self.a.avancer_attente_v3();
            if self.a.suite_v3.get() != 0 {
                self.s.patienter(8);
            }
        }
        Ok(())
    }
    fn rejouer(&mut self) -> Result<(), Echec> {
        let demande = self.demande();
        let Some(p) = demande.filter(|_| self.perdu()) else {
            return Err("Pas de point de reprise".into());
        };
        let t = self.s.maintenant();
        let touche = usize::from(b'R');
        self.a.enfoncer(touche);
        self.a.message(WM_KEYUP, touche, 0);
        self.m.pire_reprise = max_std(self.m.pire_reprise, self.ms(t));
        self.achever_commande()?;
        let a = &self.a;
        verifier(
            !a.echec_v3.get()
                && a.depot_v3.lire().point == demande
                && !self.perdu()
                && a.jeu.borrow().sauvegarde_voyage() == p.reprise
                && self.travel() == 0.
                && self.point() == demande
                && !a.pause.get()
                && a.actif.get(),
            "Reprise R depuis le dernier sas",
        )?;
        self.m.echecs_ici += 1;
        self.m.serie_max = self.m.serie_max.max(self.m.echecs_ici);
        self.m.reprises += 1;
        self.m.sans_avance = 0;
        Ok(())
    }
    fn vol(&mut self) -> Result<(), Echec> {
        let a = self.a.clone();
        self.image(None)?;
        self.bilan("DEBUT")?;
        for _ in 0..60_000 {
            if self.section() != 0 || self.perdu() {
                break;
            }
            self.avancer(false)?;
        }
        let sas_deux = self.demande();
        verifier(
            sas_deux.is_some_and(|p| p.reprise.section == 1)
                && self.section() == 1
                && !self.perdu(),
            "Sas 2 absent",
        )?;
        for _ in 0..60_000 {
            if self.perdu() || self.section() != 1 {
                break;
            }
            self.avancer(self.travel() > 4000.)?;
        }
        verifier(
            self.perdu()
                && self.section() == 1
                && self.travel() > 4000.
                && self.demande() == sas_deux,
            "Defaite en courbe ou sauvegarde du sas 2 incorrecte",
        )?;
        let fin = self.tick();
        for _ in 0..120 {
            verifier(!a.pas() && self.tick() == fin, "Fin instable")?;
        }
        self.image(Some("fin-partie.bmp"))?;
        {
            let c = a.cockpit.borrow();
            verifier(
                c.aide_complete() && c.aide_affichee().contains("REPRENDRE"),
                "Aide de reprise manquante",
            )?;
        }
        self.bilan("FIN_VIES")?;
        self.rejouer()?;
        verifier(
            self.section() == 1 && self.point() == sas_deux,
            "Mauvais sas apres R",
        )?;
        self.avancer(false)?;
        self.image(Some("reprise.bmp"))?;
        self.bilan("REPRISE")?;
        const POSES: [(f64, &str); 3] = [
            (4200., "virage-entree.bmp"),
            (4950., "virage-milieu.bmp"),
            (5650., "virage-sortie.bmp"),
        ];
        for i in 1..=15 * 60 * 120 {
            self.avancer(false)?;
            if self.section() == 1
                && let Some((pose, nom)) = POSES.get(self.m.photos)
                && self.travel() >= *pose
            {
                self.image(Some(nom))?;
                let courbe = a.jeu.borrow().debut_virage();
                let [x, y, z, ancre] = a.cadre.borrow().vue.oeil.0;
                verifier(
                    courbe > 0. && (f64::from(ancre) - courbe).abs() < 0.01 && x == 0. && y == 0.,
                    "Ancre de projection de la courbe absente ou decentrage au sas",
                )?;
                self.out.ecrire(&format!(
                    "PROJECTION ancre={} oeil_z={}\n",
                    nombre(ancre.into()),
                    nombre(z.into())
                ));
                self.m.photos += 1;
                self.bilan("COURBE")?;
            }
            if i % 240 == 0 {
                self.image(None)?;
            }
            if i % 3600 == 0 {
                self.bilan("VOL")?;
            }
            if self.perdu() {
                self.rejouer()?;
            }
        }
        self.out.ecrire(&format!(
            "SERIE_MAX echecs_au_meme_sas={}\n",
            self.m.serie_max
        ));
        verifier(
            self.m.raccords >= 2
                && self.m.photos == 3
                && self.m.avec_son != 0
                && self.m.images >= 450
                && a.point.get().is_none(),
            "Endurance incomplete",
        )?;
        let dernier = self.demande();
        a.enfoncer(usize::from(b'T'));
        self.achever_commande()?;
        verifier(
            !a.echec_v3.get() && a.depot_v3.lire().point == dernier,
            "Dernier point non conserve au titre",
        )?;
        verifier(
            !a.actif.get() && a.sans_rendu() && !self.s.est_visible(self.f),
            "Retour au titre",
        )?;
        self.bilan("PASS")
    }
}

pub fn essai<S: Systeme>(s: &S, journal: &Path, warp: bool) -> Result<i32, Echec> {
    let mut out = Journal::ouvrir(journal, "Journal endurance inaccessible")?;
    let dossier = Dossier::creer(s, "Ricochey-endurance-", "Dossier temporaire non isole")?;
    let a = Rc::new(Application::new(
        s.clone(),
        &dossier.0.join("Voyage-Prisme.sauve"),
        true,
    )?);
    a.taille_capture.set(true);
    let f = creer_fenetre(&a)?;
    let _fermer = Fermer(s.clone(), f);
    verifier(!s.est_visible(f) && !a.actif.get(), "Depart hors ecran")?;
    // Le vaisseau prend sa taille au départ. Seule l'image est ensuite
    // réduite, pour le rendu logiciel.
    a.message(WM_SIZE, SIZE_RESTORED, assembler(VOL.0, VOL.1));
    s.son_demarrer();
    let _couper = Couper(s.clone());
    s.son_volumes(0.7, 0.55);
    a.graine_recette.set(GRAINE);
    let touche = usize::from(b'1');
    a.enfoncer(touche);
    a.message(WM_KEYUP, touche, 0);
    let depart = {
        let jeu = a.jeu.borrow();
        let graine = jeu.point_voyage_loot().map(|p| p.graine);
        jeu.voyage_long() && graine == Some(a.graine_recette.get())
    };
    verifier(a.actif.get() && depart, "Commande Voyage au titre")?;
    out.ecrire("VOYAGE C1 titre, touche 1 et profil V3 isole\n");
    let genre = |warp| if warp { "WARP" } else { "HARDWARE" };
    out.ecrire(&format!(
        "ENDURANCE demande={} texture 320x207, pas 120 Hz, PCM sans sortie, sans Present\n",
        genre(warp)
    ));
    a.creer_rendu(Fenetre::default(), warp)?;
    out.ecrire(&format!(
        "pilote=D3D_DRIVER_TYPE_{}\n",
        genre(a.rendu_warp())
    ));
    // L'adaptateur identifié vit jusqu'à la fin de l'essai.
    let id = {
        let rendu = a.rendu.borrow();
        let Some(gpu) = rendu.as_ref().and_then(Moteur::peripherique) else {
            return Err("Moteur Direct3D absent".into());
        };
        identifier_dxgi(&s.d3d(), gpu, !warp)?
    };
    out.ecrire(&format!("{}\n", id.ligne));
    verifier(
        !id.refus,
        "Adaptateur non admissible pour le test materiel",
    )?;
    verifier(
        a.rendu_warp() == warp,
        "Repli logiciel non admissible pour le test materiel",
    )?;
    let mut e = Endurance {
        s,
        f,
        a: a.clone(),
        out,
        journal,
        debut: s.maintenant(),
        m: Mesures::default(),
    };
    e.vol()?;
    Ok(0)
}
