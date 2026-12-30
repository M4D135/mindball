//! Démarrage et état des sept salles d'arcade.
use super::Partie;
use crate::modes::Mode;
impl Partie {
    pub fn demarrer_arcade(&mut self) -> bool {
        self.nettoyer_arcade();
        self.decor.pack = ferro_arcade::salles::arcade();
        self.decor.infini = false;
        self.decor.indice = 0;
        self.salle_arcade = true;
        self.polarite = 0;
        self.charge_prise_archive = false;
        self.balises_rangees = false;
        self.choc_coque_tick = 0;
        self.ouverture_boss_tick = 0;
        self.ancres = [0, 1, 2, 3, 4, 5, 6];
        self.voyage_long = false;
        self.pose_forcee = false;
        self.regler_difficulte(1);
        self.lancer(b"RICOCHEY-ARCADE-EFFACEMENT-6", Mode::EPISODE_1, 0);
        true
    }
    pub fn arcade(&self) -> bool {
        self.salle_arcade
    }
    /// Plateau d'adresse : la raquette ne peut pas dépasser les cibles
    /// encore fermées.
    pub fn avance_suspendue(&self) -> bool {
        self.salle_arcade && !self.sortie_arcade && self.etat().travel >= 1570.
    }
    /// Porte du sas grande ouverte.
    pub fn sortie_arcade(&self) -> bool {
        self.salle_arcade && self.sortie_arcade
    }
    /// Panneaux du sas déjà brisés ; tous le sont une fois le sas quitté.
    pub fn cibles_arcade(&self) -> i32 {
        if !self.salle_arcade {
            0
        } else if self.decor.indice > 0 {
            6
        } else {
            (0..6).filter(|i| self.casse(*i)).count() as i32
        }
    }
    /// Capsule de l'essaim dépassée sans être prise.
    pub fn charge_expiree(&self) -> bool {
        self.salle_arcade && self.decor.indice as i32 >= self.ancres[2] && self.charge_expiree
    }
    pub fn charge_prise(&self) -> bool {
        self.salle_arcade
            && if self.ancre_ici(2) {
                self.simulation.est_pris(0)
            } else {
                self.decor.indice as i32 > self.ancres[2] && self.charge_prise_archive
            }
    }
}
