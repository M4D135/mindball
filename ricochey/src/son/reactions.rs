//! Réactions du son au jeu : après chaque pas à 120 Hz, les impacts, les
//! jingles et ce que la musique doit savoir de l'action.
use super::couches_voyage::{CALME, CAPSULE, OBJECTIF, POUSSEE};
use super::producteur::Ordre;
use super::{Son, timbre};
use crate::bruitages::espace;
use crate::matieres::{self, Matiere};
use crate::musique::{
    Capteurs, Ecoute, Transmission, ricochey_ecoute, ricochey_relais as lire_relais,
};
use crate::nombres::{borner, combiner, max_std, min_std};
use crate::partie::{ContactVisuel, GenreContact, Partie};
use crate::sequenceur::genre as signal;
use crate::simulation::{Evenement, genre};
use crate::types::gabarit::RAYON_BILLE;
use crate::types::{Section, V};
use crate::{boss, portes};
use std::sync::atomic::Ordering::{Relaxed, SeqCst};

/// `ERicocheyPaddleCatchQuality::ClutchEdge`.
const PRISE_AU_BORD: i32 = 2;

/// Ce que le son retient de la partie d'un pas à l'autre.
pub(super) struct Lieu {
    pub surface: &'static Matiere,
    pub monde: V,
    pub longueur: f32,
    pub tick: i64,
    pub dernier_rebond: i64,
    pub stage: i32,
    pub vies: i32,
    pub termine: bool,
    reaction: Ecoute,
    pub(super) transmission: Transmission,
    /// Faux dans les essais d'atelier qui écartent la phrase des relais.
    pub(super) relais_permis: bool,
    pub boss: bool,
    pub sas_voyage: bool,
    pub reste_capsule: i32,
}
impl Default for Lieu {
    fn default() -> Self {
        Self {
            surface: matieres::resoudre("brushed_steel"),
            monde: V::new(564., 260.),
            longueur: 3400.,
            tick: -1,
            dernier_rebond: -3,
            stage: -1,
            vies: 5,
            termine: false,
            reaction: Ecoute::default(),
            transmission: Transmission::default(),
            relais_permis: true,
            boss: false,
            sas_voyage: false,
            reste_capsule: 0,
        }
    }
}
impl Lieu {
    /// Ce qu'un démarrage du mixeur remet à zéro, et rien d'autre.
    pub(super) fn repartir(&mut self) {
        self.reaction = Ecoute::default();
        self.transmission = Transmission::default();
        self.boss = false;
        self.sas_voyage = false;
        self.reste_capsule = 0;
    }
}

/// Le sas d'une rencontre laisse passer la bille en son centre.
pub fn passage_boss(section: &Section, monde: V, temps: f32) -> bool {
    if !boss::est_boss(section) {
        return false;
    }
    let trous = section.portes.first().map_or(&[][..], |p| &p.trous);
    trous.iter().any(|trou| {
        portes::admet(
            portes::ouvrir(trou.into(), temps, monde),
            V::NUL,
            RAYON_BILLE,
        )
    })
}

/// Profondeur de la chambre autour de `z`, entre les portes voisines.
fn profondeur(section: &Section, z: f64) -> f32 {
    let mut avant = max_std(0., f64::from(section.longueur) - z);
    let mut arriere = max_std(0., z);
    for porte in &section.portes {
        let porte = f64::from(porte.z);
        if porte <= z {
            arriere = min_std(arriere, z - porte);
        } else {
            avant = min_std(avant, porte - z);
        }
    }
    borner(avant + arriere, 600., 12000.) as f32
}

impl Son {
    fn jouer(&mut self, son: u8, force: f32, retrait: f32, matiere: Option<&str>) {
        let l = &self.lieu;
        let surface = matiere.map_or(l.surface, matieres::resoudre);
        self.mix.envoyer(Ordre::Effet {
            espace: espace(
                surface.reflexion_sonore,
                l.monde.into(),
                l.longueur,
                0.18,
                true,
            ),
            son,
            force,
            retrait,
            graine: combiner((l.stage as u32).wrapping_add(1), l.tick as u32),
        });
    }

    fn jouer_impact(&mut self, contact: &ContactVisuel) {
        let g = &contact.origine;
        let porte = contact.genre == GenreContact::Porte;
        let surface = matieres::effective(&g.matiere, g.secteur);
        let (son, force) = if porte {
            (timbre::PORTE, 0.94)
        } else if g.electrique {
            (timbre::ELECTRIQUE, 1.)
        } else if contact.genre == GenreContact::Casse {
            (timbre::CASSE, 0.86)
        } else {
            (timbre::OBSTACLE, 0.86)
        };
        let mix = &self.mix;
        if mix.en_marche() && mix.gain_effets.lire(SeqCst) > 0. {
            mix.impacts_directs.fetch_add(1, Relaxed);
        }
        let monde = self.lieu.monde.into();
        mix.envoyer(Ordre::Effet {
            espace: espace(
                surface.reflexion_sonore,
                monde,
                g.longueur,
                g.ouverture,
                true,
            ),
            son,
            force,
            retrait: 1.,
            graine: combiner((g.secteur as u32).wrapping_add(1), self.lieu.tick as u32),
        });
    }

    fn jouer_passage_spatial(&mut self, pan: f32, vitesse: f32) {
        let pan = borner(pan, -0.85, 0.85);
        let vitesse = borner(vitesse, 0., 1.);
        let force = 0.52 + 0.28 * vitesse;
        let graine = combiner(
            (self.lieu.stage.wrapping_add(17)) as u32,
            (self.lieu.tick.wrapping_mul(3).wrapping_add(5)) as u32,
        );
        if self.mix.en_marche() && self.mix.gain_effets.lire(SeqCst) > 0. {
            self.mix.passages_spatiaux.fetch_add(1, Relaxed);
        }
        self.mix.envoyer(Ordre::Spatial {
            pan,
            vitesse,
            force,
            graine,
        });
    }

    /// Rebond audible, au plus un toutes les 20 ms environ.
    fn rebond(&mut self, son: u8, matiere: Option<&str>, boost: bool) {
        if self.lieu.tick.wrapping_sub(self.lieu.dernier_rebond) < 3 {
            return;
        }
        self.lieu.dernier_rebond = self.lieu.tick;
        let force = if son == timbre::FRANCHI {
            0.72
        } else if boost {
            0.82
        } else {
            0.62
        };
        self.jouer(son, force, 0., matiere);
    }

    fn evenement(&mut self, e: &Evenement, boost: bool) {
        let jalon = e.combo > 0 && e.combo % 5 == 0;
        match e.genre {
            genre::PAROI => {
                let large = e.ball[0].abs() >= e.ball[1].abs();
                let son = if large {
                    timbre::PAROI_X
                } else {
                    timbre::PAROI_Y
                };
                self.rebond(son, None, boost);
            }
            genre::FOND => self.rebond(timbre::FOND, Some("chrome_panels"), boost),
            genre::PRISE => {
                self.rebond(timbre::RAQUETTE, Some("carbon_fiber"), boost);
                if e.clutch || e.aux == PRISE_AU_BORD {
                    self.jouer(timbre::PARFAIT, 1., 0., None);
                }
                if jalon {
                    self.interface(signal::SERIE);
                }
            }
            genre::PASSAGE => {
                self.rebond(timbre::FRANCHI, None, boost);
                let vitesse = borner(
                    if self.lieu.longueur < 1. {
                        0.5
                    } else {
                        0.65 + if boost { 0.35 } else { 0. }
                    },
                    0.,
                    1.,
                );
                self.jouer_passage_spatial(e.ball[0] as f32 * 0.78, vitesse);
                if jalon {
                    self.interface(signal::SERIE);
                }
            }
            genre::MANQUE | genre::TEMPS => self.interface(signal::VIE_PERDUE),
            genre::BONUS => self.interface(signal::VALIDER),
            genre::BOUCLIER => self.interface(signal::SERIE),
            // Les impacts et la victoire se lisent dans `pas`, même quand la
            // simulation ne les émet pas (bille secondaire, bonus perce).
            _ => {}
        }
    }

    /// Jingle du jeu ou des menus, voir [`crate::sequenceur::genre`].
    pub fn interface(&mut self, genre: u8) {
        match genre {
            signal::MANCHE_FINIE => self.jouer(timbre::NIVEAU, 1., 0.6, None),
            signal::FIN_DE_PARTIE => {
                self.mix.purger();
                self.jouer(timbre::FIN_DE_PARTIE, 1., 0.6, None);
            }
            signal::VIE_PERDUE => self.jouer(timbre::PERDU, 1., 1., None),
            signal::SERIE => self.jouer(timbre::PARFAIT, 1., 0.6, None),
            _ => self.mix.envoyer(Ordre::Jingle {
                signal: genre,
                graine: 0x0BAD_B0B1 ^ self.lieu.tick as u32,
            }),
        }
    }

    pub fn lancer(&mut self) {
        self.jouer(timbre::LANCEMENT, 1., 0., None);
    }

    /// À appeler après chaque pas de la partie. `reactif` faux, la musique ne
    /// répond plus aux gestes (démonstration).
    pub fn pas(&mut self, jeu: &Partie, boost: bool, reactif: bool) {
        let etat = jeu.etat();
        // Une section reprise après une défaite garde son compteur de ticks.
        let nouveau = self.lieu.tick < 0
            || etat.tick < self.lieu.tick
            || (self.lieu.termine && !jeu.perdu() && !jeu.victoire());
        if !nouveau && self.lieu.termine {
            return;
        }
        let section = jeu.section();
        let entre = nouveau || self.lieu.stage != etat.stage;
        if entre {
            self.lieu.surface = matieres::effective(&section.theme.mur, etat.stage);
            self.lieu.stage = etat.stage;
            self.lieu.dernier_rebond = -3;
            if !nouveau {
                self.interface(signal::MANCHE_FINIE);
            }
        }
        self.lieu.tick = etat.tick;
        self.lieu.monde = jeu.monde();
        self.lieu.termine = jeu.perdu() || jeu.victoire();
        let cibles = if jeu.arcade() {
            jeu.cibles_arcade()
        } else {
            -1
        };
        self.ambiance(!self.lieu.termine, boost, etat.lives, cibles);

        let est_boss = boss::est_boss(section);
        // L'ouverture réelle du verrou, jamais une échéance supposée.
        let sas = jeu.sortie_arcade();
        let mut c = Capteurs {
            actif: reactif && !jeu.perdu(),
            vitesse: etat.speed,
            initial: nouveau,
            poussee: boost,
            impact: !jeu.contacts().is_empty(),
            franchi: entre && !nouveau,
            boss: est_boss,
            noyaux: jeu.noyaux_detruits(),
            ouvert: if est_boss {
                passage_boss(section, jeu.monde(), jeu.temps())
            } else {
                !self.lieu.sas_voyage && sas && !nouveau
            },
            ..Capteurs::default()
        };
        self.lieu.sas_voyage = sas;
        if c.boss && !self.lieu.boss && entre {
            c.initial = true;
        }
        self.lieu.boss = c.boss;
        let mut passage_reel = false;
        for e in jeu.evenements() {
            passage_reel |= e.genre == genre::PASSAGE;
            c.rebond |= matches!(e.genre, genre::PAROI | genre::PRISE | genre::FOND);
            c.impact |= matches!(e.genre, genre::OBSTACLE | genre::PORTE | genre::BUMPER);
            c.capsule |= e.genre == genre::BONUS;
            c.franchi |= matches!(e.genre, genre::PASSAGE | genre::VICTOIRE);
        }
        let lecture = ricochey_ecoute(&mut self.lieu.reaction, c);
        // Voyage long et Démo 90 s : couches verticales alignées à la croche,
        // sans couper ni redémarrer la musique lors des transitions.
        let en_voyage = c.actif && (jeu.voyage_long() || jeu.presentation90()) && !jeu.victoire();
        if nouveau || !en_voyage {
            self.lieu.reste_capsule = 0;
        }
        let mut couches = 0;
        if en_voyage {
            couches = if self.lieu.reaction.poussee {
                POUSSEE
            } else {
                CALME
            };
            if (etat.stage == 0 && jeu.cibles_arcade() < 6) || (c.boss && !c.ouvert) {
                couches |= OBJECTIF;
            }
            // La prise reste mémorisée environ une mesure, même entre deux rappels.
            if c.capsule {
                self.lieu.reste_capsule = ((120 * 60 * 4) as f32 / 140. + 0.5) as i32;
            }
            if self.lieu.reste_capsule > 0 {
                couches |= CAPSULE;
                self.lieu.reste_capsule -= 1;
            }
        }
        self.mix.couches_demandees.store(couches, Relaxed);
        let mix = &self.mix;
        mix.elan.ecrire(lecture.elan, Relaxed);
        let transmission = lire_relais(
            &mut self.lieu.transmission,
            c.actif && self.lieu.relais_permis,
            section.theme.atelier_musical,
            entre,
            passage_reel || c.capsule,
            etat.tick,
        );
        let surcouche = if lecture.surcouche != 0 {
            lecture.surcouche
        } else {
            transmission
        };
        mix.surcouche.store(surcouche, Relaxed);
        if nouveau || !reactif {
            mix.gestes.store(0, Relaxed);
        }
        if lecture.gestes != 0 && mix.gain_musique.lire(Relaxed) > 0. {
            mix.gestes.fetch_or(lecture.gestes, Relaxed);
        }
        if jeu.perdu() {
            self.interface(signal::FIN_DE_PARTIE);
            return;
        }
        if nouveau || !jeu.contacts().is_empty() || !jeu.evenements().is_empty() {
            self.lieu.longueur = profondeur(section, etat.travel + f64::from(etat.ball_depth));
        }
        // Au plus un impact de sas et un d'obstacle par pas.
        let (mut sas_joue, mut obstacle_joue) = (false, false);
        for contact in jeu.contacts() {
            if contact.origine.secteur < 0 {
                continue;
            }
            let joue = if contact.genre == GenreContact::Porte {
                &mut sas_joue
            } else {
                &mut obstacle_joue
            };
            if !*joue {
                *joue = true;
                self.jouer_impact(contact);
            }
        }
        for e in jeu.evenements() {
            self.evenement(e, boost);
        }
        if !nouveau && etat.lives < self.lieu.vies {
            self.jouer(timbre::VERRE_FELE, 1., 0., Some("chrome_panels"));
        }
        self.lieu.vies = etat.lives;
        if jeu.victoire() {
            self.interface(signal::MANCHE_FINIE);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::types::Porte;

    #[test]
    fn profondeur_entre_deux_portes() {
        let porte = |z| Porte {
            z,
            ..Porte::default()
        };
        let section = Section {
            longueur: 9000.,
            portes: vec![porte(2000.), porte(5000.), porte(8000.)],
            ..Section::default()
        };
        assert_eq!(profondeur(&section, 3000.), 3000.);
        assert_eq!(profondeur(&section, 5000.), 3000.);
        assert_eq!(profondeur(&section, 8100.), 1000.);
        assert_eq!(profondeur(&section, 1900.), 2000.);
        assert_eq!(profondeur(&section, -50.), 2050.);
        assert_eq!(profondeur(&Section::default(), 40000.), 12000.);
        assert_eq!(profondeur(&Section::default(), 14400.), 12000.);
    }
    #[test]
    fn sas_d_une_section_ordinaire() {
        assert!(!passage_boss(&Section::default(), V::new(564., 260.), 3.));
        let rencontre = boss::section(0);
        assert!(boss::est_boss(&rencontre));
        assert!(!passage_boss(&rencontre, V::new(564., 260.), 3.));
    }
}
