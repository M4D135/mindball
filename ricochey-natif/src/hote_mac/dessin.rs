//! Une image du jeu (`drawInMTKView:` de `Mac.mm`) : entrées, pas de
//! simulation à 120 Hz, son, scène puis rendu.
use super::Resultat;
use super::captures::Photo;
use super::etats::Application;
use super::systeme::{CapSonore, Systeme};
use crate::menu_mac::{Ecran, Etat, Menu, Toile, verre};
use crate::rendu_mac::ressources::{Appareil, Texture};
use crate::rendu_mac::{Capture, Cible, Image, Jeu, Navette, Phase, Tableau, Vol, envoyer};
use objc2::Message;
use objc2::rc::Retained;
use ricochey::decors::vitrail::Instant;
use ricochey::nombres::{borner, min_std};
use ricochey::partie::{Partie, SECONDES_PRESENTATION, repos, reprise_ui};
use ricochey::realisation;
use ricochey::scene::{self, Options};
use ricochey::simulation::genre;
use ricochey::son::Variante;
use ricochey::types::GenreBonus;
use std::cell::RefCell;

/// Où va l'image.
pub enum Sortie<'a> {
    /// Sans fenêtre, à deux pixels par point. `capturer` rend les pixels.
    HorsEcran { capturer: bool },
    /// Image de la fenêtre.
    Fenetre(Cible<'a>),
}
/// Un pas de simulation.
const PAS: f64 = 1. / 120.;
/// Temps rattrapé au plus par une image.
const RATTRAPAGE: f64 = 0.1;

impl<S: Systeme> Application<S> {
    /// Dessine une image. Sans place dans la file du GPU, rien n'avance.
    pub fn dessiner(&self, sortie: Sortie) -> Resultat<Option<Capture>> {
        let libre = self.moteur.borrow_mut().file_libre()?;
        let taille = self.systeme.taille();
        if taille.0 < 1. || taille.1 < 1. || !libre {
            return Ok(None);
        }
        self.relever_ecritures();
        let t = match &self.essai {
            // Les essais comparent des images : soixante par seconde, quel
            // que soit le temps passé.
            Some(_) => 10. + f64::from(self.images.get()) / 60.,
            None => self.systeme.maintenant(),
        };
        let ancien = self.ancien.replace(t);
        let dt = if ancien != 0. {
            min_std(t - ancien, RATTRAPAGE)
        } else {
            0.
        };
        if let Some(essai) = &self.essai {
            self.jouer_essai(essai)?;
        } else {
            if !self.systeme.fenetre_active() {
                self.relacher_clavier();
            }
            self.lire_manette();
        }
        // C1 ne lance aucune démonstration de lui-même, mais compte
        // toujours le temps passé au titre.
        let au_titre = self.etat.get().ecran == Ecran::Titre;
        self.attract.borrow_mut().prochain(t, au_titre, false);
        if let Some(essai) = &self.essai {
            self.reprendre_campagne(essai)?;
        }
        if self.etat.get().ecran == Ecran::Jeu {
            self.simuler(t, dt, taille)?;
        }
        let e = self.etat.get();
        if matches!(e.ecran, Ecran::Victoire | Ecran::Fin) {
            self.effets.borrow_mut().avancer(dt as f32, e.confort);
            self.menu.borrow_mut().temps_effets(dt as f32);
        }
        if e.demo && self.attract.borrow().a_rendre(t, false) {
            self.geste_attract();
        }
        self.sonoriser();
        let capture = self.composer(sortie, taille, dt)?;
        if let Some(essai) = &self.essai {
            self.conclure_essai(essai)?;
        }
        Ok(capture)
    }

    fn simuler(&self, t: f64, dt: f64, taille: (f64, f64)) -> Resultat<()> {
        self.reste.update(|r| {
            r + match &self.essai {
                Some(e) => e.temps(self.presentation(), dt),
                None => dt,
            }
        });
        while self.reste.get() >= PAS && self.etat.get().ecran == Ecran::Jeu {
            let demo = self.etat.get().demo;
            if demo && self.partie.borrow().obstruction_demo().is_some() {
                self.geste_attract();
                break;
            }
            let avant = {
                let p = self.partie.borrow();
                (p.etat().stage, p.cibles_arcade())
            };
            self.pas(avant, taille);
            self.reste.update(|r| r - PAS);
            let (stage, long, perdu, victoire, tick) = {
                let p = self.partie.borrow();
                let e = p.etat();
                (e.stage, p.voyage_long(), p.perdu(), p.victoire(), e.tick)
            };
            if long && !victoire && stage != avant.0 {
                self.enregistrer_point_voyage();
            }
            if let Some(essai) = &self.essai
                && stage != avant.0
                && self.controler_sas(essai, avant.0)?
            {
                break;
            }
            let dernier = self.dernier_stage_profil.get();
            if self.partie_profil.get() && dernier >= 0 && stage != dernier {
                self.terminer_stage();
            }
            if demo {
                let fini = self.attract.borrow().a_rendre(t, perdu || victoire);
                if fini || (self.presentation() && tick >= i64::from(120 * SECONDES_PRESENTATION)) {
                    self.geste_attract();
                }
            } else if victoire {
                self.terminer_partie(true);
                self.changer(|e| e.ecran = Ecran::Victoire);
            } else if perdu {
                self.terminer_partie(false);
                self.changer(|e| e.ecran = Ecran::Fin);
            }
        }
        Ok(())
    }
    /// Pilotage automatique du Voyage : prévision puis commande, si le
    /// pilote accepte la partie. Sinon, la commande de repli du jeu.
    fn pilote_auto(
        &self,
        p: &Partie,
        largeur: f64,
        hauteur: f64,
    ) -> Option<ricochey::simulation::Commandes> {
        let mut pilote = self.pilote_voyage.borrow_mut();
        if !pilote.prevoir(p) {
            return None;
        }
        let w = (largeur.round() as i32).max(1);
        let h = (hauteur.round() as i32).max(1);
        Some(pilote.pas(p, w, h))
    }
    /// Un pas de la partie et de tout ce qui le suit : menu, son, effets.
    fn pas(&self, (salle, cibles): (i32, i32), (largeur, hauteur): (f64, f64)) {
        let e = self.etat.get();
        let presentation = self.presentation();
        let essai = self.essai.as_ref();
        let auto = reprise_ui::pilotage_auto(
            e.demo,
            essai.is_some(),
            essai.is_some_and(|e| e.manette.is_some()),
            false,
        );
        let mut entree = repos();
        if auto {
            let p = self.partie.borrow();
            if presentation {
                entree = p.pilote_presentation();
            } else if let Some(commande) = self.pilote_auto(&p, largeur, hauteur) {
                entree = commande;
            } else {
                entree = p.pilote();
            }
        } else {
            self.commandes(&mut entree);
        }
        if let Some(essai) = essai {
            self.commandes_essai(essai, &mut entree);
        }
        let mut p = self.partie.borrow_mut();
        p.pas(&entree);
        let p = &*p;
        let turbo =
            entree.turbo && p.boost() > 0.02 && p.choc_coque() <= 0.08 && !p.etat().ball_stuck;
        self.changer(|e| (e.avance, e.boost) = (entree.avance, turbo));
        self.menu.borrow_mut().pas(p);
        self.systeme.son_pas(p, turbo, !e.demo || presentation);

        let mut effets = self.effets.borrow_mut();
        let etat = p.etat();
        if p.arcade() {
            if p.cibles_arcade() != cibles {
                effets.accent_arcade(GenreBonus::Double);
            } else if p.chapitre(etat.stage) != p.chapitre(salle) {
                effets.accent_arcade(GenreBonus::Bouclier);
            }
        }
        let neon = scene::palette_neon(&p.section().theme, e.palette);
        let mut collecte = self.collecte.get();
        let prises = p.evenements().iter().filter(|q| q.genre == genre::BONUS);
        collecte.avancer(
            Instant {
                tick: etat.tick,
                section: etat.stage,
                trajet: etat.travel,
                span: p.section().longueur,
            },
            prises.map(|q| GenreBonus::du_rang(q.aux)),
        );
        self.collecte.set(collecte);
        effets.pas(p, neon, e.confort, false);
        if presentation {
            let confort = e.confort || self.bascule_plein_ecran.get();
            let vision = effets.dose_capsule(e.confort) > 0.001;
            let mut plan = self.realisateur.borrow_mut();
            plan.pas(p, true, confort, largeur, hauteur, vision);
        }
        if let Some(essai) = essai {
            essai.compter(p, &effets);
        }
    }

    /// Ambiance, filtre des visions et cap musical de l'image.
    fn sonoriser(&self) {
        let e = self.etat.get();
        let en_vol = self.en_vol();
        let p = &*self.partie.borrow();
        let effets = &*self.effets.borrow();
        let s = &self.systeme;
        let arcade = p.arcade();
        let cibles = if arcade { p.cibles_arcade() } else { -1 };
        s.son_ambiance(en_vol, e.boost, p.etat().lives, cibles);
        let dose = if en_vol {
            effets.deformation_son(e.confort)
        } else {
            0.
        };
        s.son_filtre(dose, effets.capsule_son, Variante::Classique, e.confort);
        if e.ecran == Ecran::Pause {
            return;
        }
        let atelier = p.section().theme.atelier_musical;
        if en_vol && atelier >= 0 {
            return s.son_infini(atelier);
        }
        let arrivee = e.ecran == Ecran::Victoire;
        s.son_voyage(CapSonore {
            actif: arcade && (en_vol || arrivee),
            cibles: p.cibles_arcade(),
            etape: p.chapitre(p.etat().stage),
            arrivee,
            turbo: p.boost() > 0.38,
            inverse: p.etat().pierce_time > 0.,
            polarite: p.polarite(),
        });
    }

    fn composer(
        &self,
        sortie: Sortie,
        (largeur, hauteur): (f64, f64),
        dt: f64,
    ) -> Resultat<Option<Capture>> {
        let images = self.images.get();
        // Réglage de macOS, relu chaque seconde.
        if images < 2 || images.is_multiple_of(60) {
            let reduire = self.systeme.reduire_transparence();
            self.changer(|e| e.reduire_transparence = reduire);
        }
        let e = self.etat.get();
        let partie = &*self.partie.borrow();
        let effets = &*self.effets.borrow();
        let moteur = &mut *self.moteur.borrow_mut();
        let presentation =
            e.ecran == Ecran::Jeu && e.demo && self.presentation() && !self.partie_profil.get();
        let cadre_navette =
            realisation::format(largeur, hauteur) && !e.confort && !self.bascule_plein_ecran.get();
        // Préparer le vaisseau aussi tôt que possible, pas à la coupe.
        let navette_prete = moteur.navette_prete(presentation && cadre_navette);
        let plan = self.realisateur.borrow().plan;
        let montrer = presentation && cadre_navette && plan.exterieur() && navette_prete;

        let scene = &mut *self.scene.borrow_mut();
        let en_jeu = e.ecran >= Ecran::Jeu;
        if en_jeu {
            let mut suivi = if e.demo {
                Default::default()
            } else {
                self.suivi_sas_mobile.get()
            };
            let options = Options {
                palette: e.palette,
                confort: e.confort,
                ajuster_portrait: !e.demo,
                ..Options::default()
            };
            let suivre = (!e.demo).then_some(&mut suivi);
            let (w, h) = (largeur as f32, hauteur as f32);
            scene.construire(partie, w, h, &options, Some(effets), suivre);
            self.suivi_sas_mobile.set(suivi);
            if montrer {
                scene.vue.oeil = ferro_rendu::V4([plan.oeil.x, plan.oeil.y, plan.oeil.z, 0.]);
                scene.vue.projection.0[2] = plan.focale;
            }
            let son = self.systeme.son_phase();
            let rejouee = match &self.essai {
                Some(essai) => essai.phase(images)?,
                None => None,
            };
            let phase = rejouee.unwrap_or(Phase {
                temps: son.temps,
                mesure: son.mesure,
                basses: son.basses,
                audible: son.audible,
            });
            let en_musique = e.musique_active && e.musique > 0 && self.en_vol();
            let mut rythme = self.rythme.get();
            scene.reflet.rythme = rythme.avancer(phase, en_musique, e.confort, dt);
            self.rythme.set(rythme);
            let vibre = son.audible
                && e.musique_active
                && e.musique > 0
                && e.ecran == Ecran::Jeu
                && (!e.demo || self.presentation())
                && !e.confort;
            let mut pulsation = self.pulsation.get();
            scene.reflet.pulsation =
                ferro_rendu::V4(pulsation.suivre(&son, dt as f32, vibre && partie.voyage_long()));
            self.pulsation.set(pulsation);
        }
        let collecte = self.collecte.get();
        let image = Image {
            largeur,
            hauteur,
            jeu: en_jeu.then(|| Jeu {
                scene,
                effets,
                collecte: &collecte,
                vol: Vol::lire(partie),
                navette: montrer.then(|| Navette {
                    lacet: plan.lacet,
                    tangage: plan.tangage,
                    position: realisation::position_navette(partie),
                }),
            }),
            confort: e.confort,
            panneau: verre::diffusion(e.ecran >= Ecran::Pause, e.confort, e.reduire_transparence),
        };
        let mut tableau = Peintre {
            toile: &self.toile,
            menu: &self.menu,
            etat: Etat {
                plan_exterieur_demo: montrer,
                ..e
            },
            partie,
            taille: (largeur, hauteur),
        };
        let photo = match &self.essai {
            Some(essai) => self.choisir_photo(essai, scene)?,
            None => Photo::Aucune,
        };
        let voulue = !matches!(photo, Photo::Aucune);
        let (cible, capturer) = match sortie {
            Sortie::HorsEcran { capturer } => {
                moteur.hors_ecran(largeur, hauteur)?;
                (Cible::HorsEcran, capturer)
            }
            Sortie::Fenetre(cible) => (cible, false),
        };
        let mut capture = moteur.rendre(&image, Some(&mut tableau), &cible, capturer || voulue)?;
        // Le menu règle la langue de tous les textes du jeu.
        self.reglages.borrow_mut().langue = borner(e.langue, 0, 2);
        if let (Some(essai), Some(c)) = (&self.essai, &mut capture) {
            essai.enregistrer(photo, c);
        }
        self.images.set(images + 1);
        Ok(capture)
    }
}

/// Menu et instruments, peints sur leur toile à un pixel par point.
struct Peintre<'a> {
    toile: &'a RefCell<Toile>,
    menu: &'a RefCell<Menu>,
    etat: Etat,
    partie: &'a Partie,
    taille: (f64, f64),
}
impl Tableau for Peintre<'_> {
    fn peindre(
        &mut self,
        gpu: &Appareil,
        largeur: i32,
        hauteur: i32,
    ) -> Result<Retained<Texture>, String> {
        let toile = &mut *self.toile.borrow_mut();
        let texture = toile.ouvrir(gpu, largeur, hauteur, 1., false)?.retain();
        if let Some(ctx) = toile.contexte() {
            let (w, h) = self.taille;
            self.menu
                .borrow_mut()
                .dessiner(ctx, w, h, &self.etat, self.partie);
        }
        if envoyer(&texture, toile.octets()) {
            Ok(texture)
        } else {
            Err("Envoi du tableau impossible".into())
        }
    }
}
