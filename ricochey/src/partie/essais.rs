//! Outils d'atelier de l'original (`RICOCHEY_QA`) et accès des bancs à l'état
//! privé. Absents du jeu livré.
use super::decor::{COMPTEE, Traversee};
use super::navigation::{self, Obstruction};
use super::{Partie, graines};
use crate::simulation::{Etat, Evenement, Simulation};
use crate::types::{Bonus, Section, V};
use crate::{loot, vitrine};

/// État privé d'une partie, en lecture seule.
pub struct Releve<'a> {
    pub simulation: &'a Simulation,
    pub indice: usize,
    pub sections: &'a [Section],
    /// Masques de portes et d'obstacles, vies puis casses.
    pub ici: Masques<'a>,
    pub apercu: Masques<'a>,
    pub indice_apercu: i32,
    pub choc_coque_tick: i64,
    pub ouverture_boss_tick: i64,
    pub ouverture_arcade: i64,
    pub sortie_arcade: bool,
    pub charge_expiree: bool,
    pub charge_prise_archive: bool,
    pub balises_rangees: bool,
    pub pose_forcee: bool,
    pub voyage_long: bool,
    pub ancres: [i32; 7],
    pub graine_infini: u64,
    pub position_infini: u64,
    pub difficulte_infini: i32,
    pub loot_en_vol: bool,
    pub vitrine_demo: bool,
    pub largeur_vitrine: i32,
}
pub struct Masques<'a> {
    pub portes: &'a [u8],
    pub obstacles: &'a [u8],
    pub vies: &'a [i32],
    pub casses: &'a [bool],
}
impl<'a> From<&'a Traversee> for Masques<'a> {
    fn from(t: &'a Traversee) -> Self {
        Self {
            portes: &t.portes,
            obstacles: &t.obstacles,
            vies: &t.vies,
            casses: &t.casses,
        }
    }
}
/// Réglages du passage d'une bille, pour [`Partie::champ_libre`].
#[derive(Clone, Copy)]
pub struct Passage {
    pub collee: bool,
    pub debut: f64,
    pub fin: f64,
    pub stricte: bool,
}

/// Origine des graines d'Infini, avant tout départ du processus.
pub fn fixer_graines(origine: u64) -> bool {
    graines::fixer(origine)
}

/// Placements des captures et des essais de l'original.
impl Partie {
    /// Parcours éditorial de la Démo sans capsules de décor.
    pub fn demarrer_presentation_temoin(&mut self) -> bool {
        self.presentation(false)
    }
    /// Le même, avec ses capsules prises en vol.
    pub fn demarrer_presentation_mise_en_scene(&mut self) -> bool {
        self.presentation(true)
    }
    fn presentation(&mut self, capsules: bool) -> bool {
        self.deriver(0x90b8_742c_f3ae_619d, 0, 1, true);
        self.journal = true;
        self.croisiere_rapide(false);
        if let Some(s) = self.decor.pack.section_mut(self.decor.indice) {
            for (genre, z) in [("shield", 1220.), ("realite-bleue", 1870.), ("x2", 2650.)] {
                s.bonus.push(Bonus {
                    id: format!("demo-ramassage-{genre}").into(),
                    genre: genre.into(),
                    z,
                    ..Bonus::default()
                });
            }
        }
        if capsules {
            self.loot_en_vol = true;
            self.vitrine_demo = true;
            let demi = self.decor.demi;
            self.largeur_vitrine = if demi.y == 260. { demi.x as i32 } else { 0 };
            for (i, s) in (self.position_infini..).zip(&mut self.decor.pack.sections) {
                loot::placer(s, self.graine_infini, i);
                vitrine::ajouter(s, i as i32, self.largeur_vitrine);
            }
        }
        self.reprendre_traversees();
        true
    }
    pub fn coller_bille(&mut self) {
        let e = &mut self.simulation.etat;
        e.ball_stuck = true;
        e.advance_was_held = true;
        e.stuck_hold_time = 0.;
    }
    /// Porte déjà comptée au score.
    pub fn validation_sas(&self, i: i32, apercu: bool) -> bool {
        let t = if apercu {
            &self.decor.apercu
        } else {
            &self.decor.ici
        };
        let masque = usize::try_from(i).ok().and_then(|i| t.portes.get(i));
        masque.is_some_and(|m| m & COMPTEE != 0)
    }
    pub fn boost_visuel(&mut self, gain: f32) {
        self.boost = crate::nombres::borner(gain, 0., 1.);
    }
    pub fn poser_section(&mut self, section: Section) {
        self.remplacer_section(section);
        self.reprendre_traversees();
        self.pose_forcee = false;
    }
    pub fn poser_suivante(&mut self, section: Section) -> bool {
        let place = self.decor.prochaine();
        let Some(s) = place.and_then(|i| self.decor.pack.section_mut(i)) else {
            return false;
        };
        *s = section;
        self.preparer_apercu(false);
        true
    }
    pub fn approche_raquette(&mut self, bille: V, raquette: V, profondeur: f32, vitesse: f32) {
        self.simulation
            .essai_raquette(bille.into(), raquette.into(), profondeur, vitesse);
        self.pose_forcee = false;
        self.reprendre_traversees();
    }
    pub fn poser(&mut self, distance: f64, bille: f32, score: i32, temps: f32, garder: bool) {
        self.simulation.essai(distance, bille, score, temps);
        self.pose_forcee = true;
        if !garder {
            self.reprendre_traversees();
        }
    }
    pub(super) fn journaliser(&self, i: usize, contact: f64, raquette: bool) {
        let demande = std::env::var_os("RICOCHEY_QA_JOURNAL_LOOT").is_some();
        if !self.journal || !self.pris(i as i32) || !demande {
            return;
        }
        let (e, b) = (self.etat(), &self.section().bonus[i]);
        println!(
            "DÉMO CAPSULE : t{}, secteur {}, {} {}, XYZ {:.3} {:.3} {:.3}, contact {contact:.5} source={}.",
            e.tick,
            e.stage + 1,
            b.id,
            b.genre,
            b.x,
            b.y,
            b.z,
            if raquette { "raquette" } else { "bille" }
        );
    }
}

/// Accès des bancs, sans équivalent dans l'original.
impl Partie {
    pub fn releve(&self) -> Releve<'_> {
        Releve {
            simulation: &self.simulation,
            indice: self.decor.indice,
            sections: &self.decor.pack.sections,
            ici: (&self.decor.ici).into(),
            apercu: (&self.decor.apercu).into(),
            indice_apercu: self.decor.indice_apercu,
            choc_coque_tick: self.choc_coque_tick,
            ouverture_boss_tick: self.ouverture_boss_tick,
            ouverture_arcade: self.ouverture_arcade,
            sortie_arcade: self.sortie_arcade,
            charge_expiree: self.charge_expiree,
            charge_prise_archive: self.charge_prise_archive,
            balises_rangees: self.balises_rangees,
            pose_forcee: self.pose_forcee,
            voyage_long: self.voyage_long,
            ancres: self.ancres,
            graine_infini: self.graine_infini,
            position_infini: self.position_infini,
            difficulte_infini: self.difficulte_infini,
            loot_en_vol: self.loot_en_vol,
            vitrine_demo: self.vitrine_demo,
            largeur_vitrine: self.largeur_vitrine,
        }
    }
    pub fn etat_mut(&mut self) -> &mut Etat {
        &mut self.simulation.etat
    }
    /// Événements du pas, pour en poser que la simulation n'émet pas seuls.
    pub fn evenements_mut(&mut self) -> &mut Vec<Evenement> {
        &mut self.simulation.evenements
    }
    pub fn dater_choc(&mut self, tick: i64) {
        self.choc_coque_tick = tick;
    }
    pub fn resituer_bille(&mut self) {
        self.reprendre_traversees();
    }
    /// Change la section jouée sans revoir les masques de l'ancienne.
    pub fn remplacer_section(&mut self, section: Section) {
        if let Some(s) = self.decor.pack.section_mut(self.decor.indice) {
            *s = section;
        }
    }
    pub fn oublier_sections(&mut self) {
        self.decor.pack.sections.clear();
    }
    pub fn casser(&mut self, i: usize, apercu: bool) {
        let t = if apercu {
            &mut self.decor.apercu
        } else {
            &mut self.decor.ici
        };
        if let Some(c) = t.casses.get_mut(i) {
            *c = true;
        }
    }
    pub fn vider_vies(&mut self, i: usize) {
        if let Some(v) = self.decor.ici.vies.get_mut(i) {
            *v = 0;
        }
    }
    pub fn prochaine_section(&self) -> i32 {
        self.decor.prochaine().map_or(-1, |i| i as i32)
    }
    pub fn capsules_en_vol(&self, i: usize) -> bool {
        self.section_a_capsules(i)
    }
    /// Abscisse atteinte, axe retenu et obstacle rencontré.
    pub fn naviguer(
        &self,
        trajet: (f64, f64),
        marge: f32,
        axe: V,
        t: f32,
        detour: bool,
    ) -> (f64, V, Option<Obstruction>) {
        let r = self.decor.naviguer(trajet, marge, axe, t, detour);
        (r.libre, r.axe, r.solide)
    }
    pub fn champ_libre(&self, (a, z0): (V, f64), (b, z1): (V, f64), p: Passage) -> bool {
        let trajet = navigation::Trajet {
            collee: p.collee,
            debut: p.debut,
            fin: p.fin,
            stricte: p.stricte,
            ..navigation::Trajet::new(a, z0, b, z1)
        };
        self.decor.champ_libre(self.etat().tick, trajet)
    }
    /// Événement de plus au dernier pas : le banc du son essaie ceux que la
    /// simulation n'émet pas.
    pub fn ajouter_evenement(&mut self, e: crate::simulation::Evenement) {
        self.simulation.evenements.push(e);
    }
    pub fn ajouter_contact(&mut self, c: super::ContactVisuel) {
        self.contacts.push(c);
    }
}
