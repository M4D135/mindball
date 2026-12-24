//! `--essai-reprise-en-cours` : ce que devient une commande donnée pendant
//! une sauvegarde lente ou refusée.
use super::super::application::{Application, FERMER};
use super::super::entrees::bouton;
use super::super::procedure::creer_fenetre;
use super::super::systeme::*;
use super::super::{DELAI_CONTROLE, INFINI, REJOUER, TITRE};
use super::{Dossier, Echec, GRAINE, Journal, nombre, octets, verifier, voisin};
use crate::menu_win::AvisSauvegarde;
use ricochey::depot::VOYAGE_V3;
use ricochey::depot::win32::{
    DepotVoyageV3, FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ, GENERIC_READ, OPEN_EXISTING,
    Systeme as Disque,
};
use ricochey::pilote::V;
use ricochey::route_voyage::EtatV3;
use std::path::Path;
use std::rc::Rc;

/// Détruit la fenêtre si l'essai s'arrête en route.
struct Fermer<S: Systeme>(S, Fenetre);
impl<S: Systeme> Drop for Fermer<S> {
    fn drop(&mut self) {
        if self.0.est_fenetre(self.1) {
            self.0.detruire_fenetre(self.1);
        }
    }
}
/// Garde le fichier lisible tout en interdisant de le remplacer.
struct Verrou<D: Disque>(D, D::Poignee);
impl<D: Disque> Drop for Verrou<D> {
    fn drop(&mut self) {
        self.0.fermer(self.1);
    }
}

struct Essai<S: Systeme> {
    s: S,
    f: Fenetre,
    a: Rc<Application<S>>,
}
impl<S: Systeme> Essai<S> {
    fn ms(&self, depuis: i64) -> f64 {
        (self.s.maintenant() - depuis) as f64 / 1e6
    }
    fn titre(&self, occupe: bool) -> Result<(), Echec> {
        let nom = if self.s.est_visible(self.f) {
            String::new()
        } else {
            self.s.lire_titre(self.f)
        };
        verifier(!nom.is_empty(), "Titre masque inaccessible")?;
        verifier(
            nom.contains("0.1.9 (54)")
                && nom.contains("Voyage C1")
                && nom.contains("ECRITURE EN COURS") == occupe,
            "Titre C1 incorrect",
        )
    }
    fn touche(&self, code: u8) {
        self.a.message(WM_KEYDOWN, code.into(), 0);
        self.a.message(WM_KEYUP, code.into(), 0);
    }
    fn tailler(&self, w: i32, h: i32) {
        self.a.message(WM_SIZE, SIZE_RESTORED, assembler(w, h));
    }
    fn pomper(&self) -> Result<(), Echec> {
        while let Some(m) = self.s.prendre_message([0, 0]) {
            verifier(m.message != WM_QUIT, "Fermeture anticipee")?;
            self.s.distribuer(&m);
        }
        Ok(())
    }
    fn photo(&self, journal: &Path, nom: &str, texte: &str) -> Result<(), Echec> {
        self.a.dessiner(0., true, false, true)?;
        {
            let c = self.a.cockpit.borrow();
            verifier(
                c.aide_affichee() == texte && c.aide_complete(),
                "Avis absent ou tronque",
            )?;
        }
        let points = self.a.compter(Some(&voisin(journal, nom)))?;
        verifier(points > 500, "Capture WARP vide")
    }
    fn echec_affiche(&self) -> bool {
        self.a.avis_v3.get() == AvisSauvegarde::Echec
    }
}

pub fn essai<S: Systeme>(s: &S, journal: &Path) -> Result<i32, Echec> {
    let mut out = Journal::ouvrir(journal, "Journal de reprise inaccessible")?;
    let dossier = Dossier::creer(s, "Ricochey-reprise-C1-", "Profil de controle non isole")?;
    let racine = &dossier.0;
    let a = Rc::new(Application::new(
        s.clone(),
        &racine.join("Voyage-Prisme.sauve"),
        true,
    )?);
    a.taille_capture.set(true);
    a.controle_reprise.set(true);
    a.graine_recette.set(GRAINE);
    let f = creer_fenetre(&a)?;
    let _fermer = Fermer(s.clone(), f);
    let e = Essai {
        s: s.clone(),
        f,
        a: a.clone(),
    };
    verifier(
        !a.actif.get() && a.lecture_v3.get().etat == EtatV3::Absent,
        "Depart non isole",
    )?;
    e.titre(false)?;
    e.tailler(1280, 828);
    e.touche(b'1');
    let point = || a.jeu.borrow().point_voyage_loot().copied();
    verifier(
        a.actif.get()
            && a.file_v3.borrow().is_some()
            && point().is_some_and(|p| p.graine == a.graine_recette.get()),
        "Depart de campagne V3 absent",
    )?;
    let fichier = racine.join(VOYAGE_V3);
    let delai = DELAI_CONTROLE.as_nanos() as i64;
    for cas in [b'R', b'T', b'E', b'F'] {
        let (erreur, fermeture) = (cas == b'E', cas == b'F');
        let ordre = if cas == b'T' { b'T' } else { b'R' };
        let suite = match (fermeture, ordre) {
            (true, _) => FERMER,
            (false, b'T') => TITRE,
            _ => REJOUER,
        };
        if a.sans_rendu() {
            a.creer_rendu(f, true)?;
        }
        verifier(a.rendu_warp(), "WARP requis pour la capture de controle")?;
        let avant = octets(&fichier);
        let mut verrou = None;
        if erreur {
            let d = s.disque();
            let h = d.ouvrir(
                &fichier,
                GENERIC_READ,
                FILE_SHARE_READ,
                OPEN_EXISTING,
                FILE_ATTRIBUTE_NORMAL,
            );
            let h = h.map_err(|_| "Verrou de controle absent")?;
            verrou = Some(Verrou(d, h));
        }
        let precedent = a.depot_v3.lire().point;
        let Some(ancien) = precedent.filter(|_| precedent == point()) else {
            return Err("Point initial different du disque".into());
        };
        let section = ancien.reprise.section;
        let mut debut = 0;
        for _ in 0..120 * 90 {
            if a.jeu.borrow().etat().stage != section {
                break;
            }
            let cmd = a.jeu.borrow().pilote();
            let (w, h) = a.taille.get();
            let x = ((1. + f64::from(cmd.x)) * f64::from(w) * 0.5).round() as i32;
            let y = ((1. - f64::from(cmd.y)) * f64::from(h) * 0.5).round() as i32;
            a.message(WM_MOUSEMOVE, 0, assembler(x, y));
            let collee = a.jeu.borrow().etat().ball_stuck;
            if collee {
                a.message(WM_KEYUP, VK_SPACE, 0);
            }
            if !a.avance_bis.get() {
                a.enfoncer(VK_SPACE);
            }
            debut = s.maintenant();
            verifier(a.pas(), "Progression interrompue avant le sas")?;
        }
        let suivant = point();
        let Some(p) = suivant
            .filter(|p| p.reprise.section == section + 1 && a.lecture_v3.get().point == suivant)
        else {
            return Err("Sas non franchi".into());
        };
        let tick = || a.jeu.borrow().etat().tick;
        let franchi = tick();
        verifier(a.pas() && tick() == franchi + 1, "Pas suivant bloque")?;
        e.titre(true)?;
        verifier(
            a.depot_v3.lire().point == precedent && a.file_occupee(),
            "Ecriture deja terminee avant commande",
        )?;
        let commande = s.maintenant();
        e.touche(ordre);
        if fermeture {
            a.message(WM_CLOSE, 0, 0);
        }
        let retour = e.ms(commande);
        verifier(
            retour < 250. && a.suite_v3.get() == suite && a.file_occupee(),
            "Commande bloquante",
        )?;
        let sauvegarde = || a.jeu.borrow().sauvegarde_voyage();
        let etat = sauvegarde();
        let figer = || {
            verifier(
                s.est_fenetre(f)
                    && a.actif.get()
                    && a.suite_v3.get() == suite
                    && !a.pas()
                    && tick() == franchi + 1
                    && sauvegarde() == etat
                    && !a.lancer.get()
                    && !a.avance_bis.get()
                    && !a.clic.get(),
                "Navigation prematuree",
            )
        };
        // Ni le choix ni les commandes du prochain vol ne changent pendant
        // l'attente.
        e.touche(ordre);
        e.touche(if ordre == b'R' { b'T' } else { b'R' });
        e.touche(b'2');
        e.touche(VK_ESCAPE as u8);
        a.enfoncer(VK_SPACE);
        a.message(WM_LBUTTONDOWN, MK_LBUTTON, assembler(100, 100));
        a.message(WM_COMMAND, INFINI as usize, 0);
        let mut pad = EtatManette::default();
        a.router_pad(&pad, 0, true);
        pad.boutons = bouton::A | bouton::Y;
        a.router_pad(&pad, 0, true);
        if fermeture {
            a.message(WM_CLOSE, 0, 0);
        }
        let (w, h) = if ordre == b'T' {
            (440, 680)
        } else {
            (640, 414)
        };
        verifier(
            s.poster(f, WM_SIZE, SIZE_RESTORED, assembler(w, h)),
            "Envoi WM_SIZE",
        )?;
        e.pomper()?;
        a.avancer_attente_v3();
        figer()?;
        let taille = e.ms(commande);
        let titre = s.lire_titre(f);
        verifier(
            taille < 300.
                && a.largeur_hauteur() == (w, h)
                && a.avis_v3.get() == AvisSauvegarde::EnCours
                && titre.starts_with("Sauvegarde en cours…")
                && a.file_occupee()
                && octets(&fichier) == avant,
            "Fenetre en attente non reactive",
        )?;
        match cas {
            b'R' => e.photo(journal, "Attente-R.bmp", "Sauvegarde en cours…")?,
            b'T' => e.photo(journal, "Attente-T.bmp", "Sauvegarde en cours…")?,
            _ => {}
        }
        if fermeture || cas == b'R' {
            a.message(WM_SIZE, SIZE_MINIMIZED, 0);
        } else {
            e.tailler(1280, 828);
        }
        let attendre = || -> Result<i32, Echec> {
            let limite = s.maintenant() + 10_000_000_000;
            let mut tours = 0;
            while a.suite_v3.get() != 0 && !e.echec_affiche() {
                verifier(s.maintenant() < limite, "Attente interminable")?;
                e.pomper()?;
                figer()?;
                if cas == b'R' && a.taille.get().0 == 0 && !a.file_occupee() {
                    a.avancer_attente_v3();
                    figer()?;
                    e.tailler(440, 680);
                }
                a.avancer_attente_v3();
                if a.suite_v3.get() != 0 && !e.echec_affiche() {
                    tours += 1;
                    s.patienter(16);
                }
            }
            Ok(tours)
        };
        let tours = attendre()?;
        verifier(s.maintenant() - debut >= delai, "Resultat anticipe")?;
        out.ecrire(&format!(
            "CAS {} commande_ms={} WM_SIZE_ms={} tours={tours} resultat_ms={}\n",
            char::from(cas),
            nombre(retour),
            nombre(taille),
            nombre(e.ms(debut))
        ));
        if erreur {
            figer()?;
            verifier(
                e.echec_affiche()
                    && a.echec_v3.get()
                    && a.file_en_erreur()
                    && a.depot_v3.lire().point == precedent
                    && octets(&fichier) == avant,
                "Point precedent perdu",
            )?;
            a.message(WM_KEYDOWN, b'R'.into(), 1 << 30);
            e.touche(b'T');
            verifier(
                e.echec_affiche() && !a.file_occupee(),
                "Nouvelle tentative involontaire",
            )?;
            e.photo(journal, "Attente-Erreur.bmp", "Sauvegarde impossible")?;
            drop(verrou.take());
            let nouvel_essai = s.maintenant();
            e.touche(b'R');
            e.touche(b'R');
            e.touche(b'T');
            figer()?;
            verifier(
                a.file_occupee() && a.avis_v3.get() == AvisSauvegarde::EnCours,
                "Nouvel essai absent",
            )?;
            attendre()?;
            verifier(
                s.maintenant() - nouvel_essai >= delai,
                "Nouvel essai premature",
            )?;
            out.ecrire(&format!(
                "OK refus de remplacement, ancien point intact, nouvel essai ms={}\n",
                nombre(e.ms(nouvel_essai))
            ));
        }
        verifier(
            a.suite_v3.get() == 0
                && a.avis_v3.get() == AvisSauvegarde::Aucun
                && !a.file_occupee()
                && !a.echec_v3.get()
                && a.depot_v3.lire().point == suivant
                && a.lecture_v3.get().point == suivant
                && Some(octets(&fichier)) == p.encoder().map(String::into_bytes),
            "Point durable absent apres commande",
        )?;
        if fermeture {
            verifier(
                !s.est_fenetre(f)
                    && s.prendre_message([WM_QUIT, WM_QUIT]).is_some()
                    && DepotVoyageV3::new(s.disque(), racine.clone()).lire().point == suivant,
                "Fermeture incorrecte",
            )?;
            out.ecrire(
                "OK WM_CLOSE prioritaire, fenetre reduite, dernier sas relu apres fermeture\n",
            );
            break;
        }
        e.titre(false)?;
        if ordre == b'T' {
            verifier(
                !a.actif.get() && a.sas_principal() == section + 2,
                "Mauvais point au retour au titre",
            )?;
            e.touche(b'1');
        }
        let monde = || a.jeu.borrow().monde();
        verifier(
            a.actif.get()
                && !a.pause.get()
                && point() == suivant
                && a.jeu.borrow().etat().travel == 0.
                && sauvegarde() == p.reprise,
            "Reprise au mauvais point",
        )?;
        if cas == b'R' {
            verifier(
                monde() == V::new(360., 480.),
                "Reprise minimisee sans dimensions portrait",
            )?;
            e.tailler(1280, 828);
            // Hors écriture, R agit tout de suite et prend le format courant.
            e.touche(b'R');
            verifier(
                a.suite_v3.get() == 0 && monde().x > monde().y && sauvegarde() == p.reprise,
                "Reprise ordinaire alteree",
            )?;
            out.ecrire("OK reprise apres restauration en portrait puis R immediat en paysage\n");
        }
        out.ecrire(&format!(
            "OK {} sas={} tick={} delai_worker_ms={} repetitions ignorees\n",
            char::from(ordre),
            section + 2,
            p.reprise.tick,
            DELAI_CONTROLE.as_millis()
        ));
    }
    verifier(!s.est_fenetre(f), "Recette non isolee")?;
    Ok(0)
}
