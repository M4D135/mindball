//! Départs d'un épisode, d'Infini et de la Démo, et reprise après une défaite.
use super::{Partie, graines};
use crate::infini;
use crate::loot;
use crate::modes::Mode;
use crate::niveaux::PackNiveaux;
use crate::vitrine;

/// Graine du parcours de la Démo.
pub const GRAINE_PRESENTATION: u64 = 0x47731;
pub const SECONDES_PRESENTATION: u32 = 180;
pub const SECONDES_PRESENTATION90: u32 = 90;

impl Partie {
    /// Faux si le mode n'a aucun niveau : la partie en cours reste alors en
    /// place. Le menu décide seul des modes ouverts au joueur.
    pub fn demarrer(&mut self, mode: Mode, section: i32, difficulte: i32) -> bool {
        self.oublier_capsules();
        if mode == Mode::INFINI {
            return self.demarrer_infini(graines::nouvelle(), section, difficulte);
        }
        let episode = match mode {
            Mode::EPISODE_3 => 3,
            Mode::EPISODE_2 => 2,
            _ => 1,
        };
        let Some(pack) = PackNiveaux::charger(episode) else {
            return false;
        };
        self.decor.pack = pack;
        self.decor.infini = false;
        self.quitter_arcade();
        let derniere = self.decor.pack.nombre() as i32 - 1;
        self.decor.indice = section.clamp(0, derniere) as usize;
        self.choc_coque_tick = 0;
        self.ouverture_boss_tick = 0;
        self.regler_difficulte(difficulte);
        // Le défi du jour garde les 50 sections et change la seule graine.
        let graine: &[u8] = if mode == Mode::DEFI {
            b"RICOCHEY-DAILY"
        } else {
            b"RICOCHEY-RUN"
        };
        self.lancer(graine, mode, self.decor.indice as i32);
        true
    }

    /// Dérive sans fin depuis la section `premiere` d'une graine donnée.
    pub fn demarrer_infini(&mut self, graine: u64, premiere: i32, difficulte: i32) -> bool {
        self.deriver(graine, premiere, difficulte, false)
    }
    pub(super) fn deriver(
        &mut self,
        graine: u64,
        premiere: i32,
        difficulte: i32,
        presentation: bool,
    ) -> bool {
        self.oublier_capsules();
        self.presentation90 = false;
        self.loot_en_vol = !presentation;
        self.graine_infini = graine;
        self.position_infini = premiere.clamp(0, 1_000_000_000) as u64;
        self.difficulte_infini = difficulte;
        // Deux places fixes : la section préparée devient la section jouée
        // sans copie, puis l'autre place reçoit la suite.
        self.decor.pack = PackNiveaux {
            titre: "Dérive".into(),
            sections: (0..2)
                .map(|i| self.secteur_infini(self.position_infini + i))
                .collect(),
        };
        self.decor.infini = true;
        self.decor.indice = 0;
        self.quitter_arcade();
        self.pose_forcee = false;
        self.regler_difficulte(difficulte);
        let nom = format!("DERIVE-{graine}");
        self.lancer(nom.as_bytes(), Mode::INFINI, self.position_infini as i32);
        true
    }
    /// Section d'Infini avec ses capsules, prête à prendre une place.
    pub(super) fn secteur_infini(&self, index: u64) -> crate::types::Section {
        let mut s = infini::secteur(index, self.graine_infini, self.plateforme);
        if self.vitrine_demo {
            loot::placer(&mut s, self.graine_infini, index);
            vitrine::ajouter(&mut s, index as i32, self.largeur_vitrine);
        } else if self.loot_en_vol {
            loot::placer_infini(&mut s, self.graine_infini, index);
        }
        s
    }

    /// Démo publique : même moteur, parcours fixe et aucun profil touché.
    pub fn demarrer_presentation(&mut self, difficulte: i32, rapide: bool) -> bool {
        self.ferro = true;
        self.demarrer_infini(GRAINE_PRESENTATION, 0, difficulte);
        self.croisiere_rapide(rapide);
        #[cfg(any(test, feature = "essais"))]
        {
            self.journal = true;
        }
        true
    }

    /// Démo de 90 secondes : Infini et cloison, sans altérer Voyage ni Infini.
    pub fn demarrer_presentation90(&mut self, difficulte: i32, rapide: bool) -> bool {
        self.ferro = true;
        if !self.demarrer_infini(crate::demo_cronus::GRAINE, 0, difficulte) {
            return false;
        }
        self.presentation90 = true;
        if let Some(s) = self.decor.pack.section_mut(0) {
            s.theme.baie_spatiale = true;
        }
        if let Some(s) = self.decor.pack.section_mut(1) {
            *s = crate::demo_cronus::secteur_cloison();
        }
        // L'aperçu préparé pour l'ancienne section 1 ne convient plus.
        self.preparer_apercu(false);
        self.croisiere_rapide(rapide);
        #[cfg(any(test, feature = "essais"))]
        {
            self.journal = true;
        }
        true
    }

    /// Recommence après une défaite ou une fin de parcours. Un épisode reprend
    /// la même section et garde son horloge et son tirage ; Infini repart sur
    /// une nouvelle graine.
    pub fn rejouer(&mut self) {
        if self.salle_arcade {
            if self.voyage_long {
                let chapitre = if self.victoire {
                    0
                } else {
                    self.chapitre(self.decor.indice as i32)
                };
                self.demarrer_voyage(chapitre, self.polarite);
            } else {
                self.demarrer_arcade();
            }
            return;
        }
        if self.decor.infini {
            self.demarrer_infini(graines::nouvelle(), 0, self.difficulte_infini);
            return;
        }
        if self.victoire || self.decor.pack.section(self.decor.indice).is_none() {
            return;
        }
        self.simulation.evenements.clear();
        self.contacts.clear();
        self.simulation.section(self.decor.indice as i32, false);
        self.oublier_impacts();
        self.pose_forcee = false;
        self.reprendre_traversees();
    }

    fn oublier_capsules(&mut self) {
        #[cfg(any(test, feature = "essais"))]
        {
            self.journal = false;
        }
        self.point_voyage_loot = None;
        self.loot_en_vol = false;
        self.vitrine_demo = false;
    }
    fn quitter_arcade(&mut self) {
        self.salle_arcade = false;
        self.sortie_arcade = false;
        self.charge_expiree = false;
        self.ouverture_arcade = 0;
    }
    pub(super) fn oublier_impacts(&mut self) {
        self.porte_touchee = -1;
        self.obstacle_touche = -1;
    }
    pub(super) fn regler_difficulte(&mut self, difficulte: i32) {
        self.simulation.difficulte = difficulte.clamp(0, 2);
    }
    /// Fin commune à tous les départs, une fois les sections en place.
    pub(super) fn lancer(&mut self, graine: &[u8], mode: Mode, numero: i32) {
        self.boost = 0.;
        self.victoire = false;
        self.oublier_impacts();
        self.contacts.clear();
        self.simulation.reinitialiser(graine, mode.0, self.ferro);
        self.simulation.dimensions(self.decor.demi.into());
        self.simulation.section(numero, false);
        self.reprendre_traversees();
    }
    pub(super) fn nettoyer_arcade(&mut self) {
        self.oublier_capsules();
        self.quitter_arcade();
    }
}
