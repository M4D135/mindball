//! Mixeur, voix et réactions au jeu (`Son.cpp`, `Son.hpp`).
//!
//! Trois fils se partagent le son. Le jeu décrit ce qui arrive ([`Son`]), le
//! fil de synthèse fabrique voix et mesures, la sortie les mélange
//! ([`Mixeur`], [`Lecteur`]). Les recettes sont celles de `bruitages` et de
//! `sequenceur`, l'horloge celle de `musique`, l'écho celui de `mirage`.
//! Preuve : `controles/comparer-mixeur-c1.sh`.
pub mod couches_voyage;
mod mixeur;
pub mod partitions;
mod producteur;
pub mod pulsation;
mod reactions;

pub use mixeur::{Lecteur, MesuresVoyage, Mixeur};
pub use producteur::FREQUENCE;
pub use reactions::passage_boss;

use crate::musique::{Transmission, ricochey_intention as intention};
use crate::nombres::borner;
use crate::reglages::Reglages;
use crate::sortie::Source;
use crate::types::GenreBonus;
use partitions::{cap, intention_infini};
use reactions::Lieu;
use std::sync::Arc;
use std::sync::atomic::Ordering::{Relaxed, SeqCst};

/// Sons de `bruitages::onde`, dans l'ordre d'`ERicocheyImpactSound`.
mod timbre {
    pub const PAROI_X: u8 = 0;
    pub const PAROI_Y: u8 = 1;
    pub const FOND: u8 = 2;
    pub const RAQUETTE: u8 = 3;
    pub const PORTE: u8 = 4;
    pub const OBSTACLE: u8 = 5;
    pub const CASSE: u8 = 6;
    pub const ELECTRIQUE: u8 = 7;
    pub const FRANCHI: u8 = 8;
    pub const LANCEMENT: u8 = 9;
    pub const PARFAIT: u8 = 10;
    pub const NIVEAU: u8 = 12;
    pub const PERDU: u8 = 13;
    pub const FIN_DE_PARTIE: u8 = 14;
    pub const VERRE_FELE: u8 = 16;
}

/// Textures du mirage, dans l'ordre de `Spectre`.
mod spectre {
    pub const VERRE: u32 = 0;
    pub const ETIREMENT: u32 = 1;
    pub const REPLI: u32 = 2;
    pub const TRAINE: u32 = 3;
    pub const PRISME: u32 = 4;
    pub const JUMEAU: u32 = 5;
    pub const REALITE_ROUGE: u32 = 6;
    pub const REALITE_BLEUE: u32 = 7;
    pub const BRUME: u32 = 8;
    pub const SILLAGE: u32 = 9;
    pub const TROIS_ECHOS: u32 = 10;
    pub const EXPANSION: u32 = 11;
}

/// `Ganja` désigne une variante explicite du vrai bonus Lent, jamais tous les
/// Lents.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Variante {
    #[default]
    Classique,
    Ganja,
}

/// Phase du dernier bloc réellement joué, pas de la mesure préparée.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct PhaseMusicale {
    pub temps: f32,
    pub mesure: f32,
    pub basses: f32,
    pub audible: bool,
    pub couches: u32,
}

/// Le son du jeu, vu du fil du jeu. Une panne de la sortie laisse le jeu
/// utilisable.
pub struct Son {
    mix: Arc<Mixeur>,
    lieu: Lieu,
    /// Démarrages du mixeur déjà reportés dans `lieu`.
    departs: u32,
    #[cfg(any(windows, target_os = "macos"))]
    sortie: Option<crate::sortie::Sortie<Mixeur>>,
}
impl Default for Son {
    fn default() -> Self {
        Self::new()
    }
}

impl Son {
    /// Sortie fermée, volumes à 1.
    pub fn new() -> Self {
        let (mix, lecteur) = Mixeur::nouveau();
        #[cfg(any(windows, target_os = "macos"))]
        let sortie = Some(crate::sortie::Sortie::nouvelle(Arc::clone(&mix), lecteur));
        #[cfg(not(any(windows, target_os = "macos")))]
        drop(lecteur);
        Self {
            mix,
            lieu: Lieu::default(),
            departs: 0,
            #[cfg(any(windows, target_os = "macos"))]
            sortie,
        }
    }
    /// Sans périphérique : l'appelant garde le lecteur, démarre puis mélange
    /// lui-même. Pour les captures et les bancs.
    pub fn hors_sortie() -> (Self, Lecteur) {
        let (mix, lecteur) = Mixeur::nouveau();
        let son = Self {
            mix,
            lieu: Lieu::default(),
            departs: 0,
            #[cfg(any(windows, target_os = "macos"))]
            sortie: None,
        };
        (son, lecteur)
    }
    pub fn mixeur(&self) -> &Arc<Mixeur> {
        &self.mix
    }

    /// Un démarrage du mixeur fait aussi repartir l'écoute du jeu.
    fn suivre_depart(&mut self) {
        let departs = self.mix.departs.load(SeqCst);
        if departs != self.departs {
            self.departs = departs;
            self.lieu.repartir();
        }
    }
    pub fn ouvrir(&mut self) -> bool {
        #[cfg(any(windows, target_os = "macos"))]
        let ouverte = self.sortie.as_mut().is_some_and(|s| s.ouvrir());
        #[cfg(not(any(windows, target_os = "macos")))]
        let ouverte = false;
        self.suivre_depart();
        ouverte
    }
    pub fn fermer(&mut self) {
        #[cfg(any(windows, target_os = "macos"))]
        if let Some(sortie) = &mut self.sortie {
            sortie.fermer();
        }
    }
    /// Hors sortie : lance le fil de synthèse. Sans effet s'il tourne déjà.
    pub fn demarrer(&mut self, lecteur: &mut Lecteur) {
        self.mix.demarrer(lecteur);
        self.suivre_depart();
    }
    pub fn arreter(&self) {
        self.mix.arreter();
    }

    /// Gains du mélange, de 0 à 1, y compris pendant la lecture.
    pub fn volumes(&self, effets: f32, musique: f32) {
        let mix = &self.mix;
        if mix.gain_effets.echanger(borner(effets, 0., 1.)) > 0. && effets <= 0. {
            mix.purger();
        }
        mix.gain_musique.ecrire(borner(musique, 0., 1.), SeqCst);
        if musique <= 0. {
            mix.phase_jouee.store(0, SeqCst);
            mix.gestes.store(0, SeqCst);
        }
    }
    /// Volumes du joueur appliqués par le synthé lui-même, à 1 par défaut.
    ///
    /// Le client Mac les règle en plus de [`Son::volumes`] : un son fabriqué
    /// ensuite reçoit donc deux fois le volume, et les mesures déjà prêtes
    /// gardent l'ancien. Le client Windows les laisse à 1.
    pub fn reglages(&self, r: &Reglages) {
        self.mix.synthe_effets.ecrire(r.effets, SeqCst);
        self.mix.synthe_musique.ecrire(r.musique, SeqCst);
    }

    pub fn phase_musicale(&self) -> PhaseMusicale {
        if self.mix.gain_musique.lire(Relaxed) <= 0. {
            return PhaseMusicale::default();
        }
        let q = self.mix.phase_jouee.load(Relaxed);
        if q & (1 << 32) == 0 {
            return PhaseMusicale::default();
        }
        PhaseMusicale {
            temps: (q & 65535) as f32 * (1. / 65536.),
            mesure: (q >> 16 & 65535) as f32 * (1. / 65536.),
            basses: (q >> 40 & 255) as f32 * (1. / 255.),
            audible: true,
            couches: (q >> 33 & 15) as u32,
        }
    }

    /// Intensité du fond. `arcade` compte les cibles tombées, -1 hors du
    /// Voyage.
    pub fn ambiance(&self, en_jeu: bool, boost: bool, vies: i32, arcade: i32) {
        let intensite = if !en_jeu {
            0
        } else if arcade >= 0 {
            match arcade {
                4.. => 3,
                2.. => 2,
                _ => 1,
            }
        } else if vies <= 2 {
            3
        } else if boost {
            2
        } else {
            1
        };
        self.mix.intensite.store(intensite, SeqCst);
        if !en_jeu {
            self.mix.elan.ecrire(0., SeqCst);
            self.mix.surcouche.store(cap::SILENCE, SeqCst);
        }
    }

    /// Cap du Voyage. `_boost` n'agit plus : la couche rapide suit la vitesse
    /// réelle.
    #[allow(clippy::too_many_arguments)]
    pub fn voyage(
        &mut self,
        actif: bool,
        cibles: i32,
        etape: i32,
        arrivee: bool,
        _boost: bool,
        inverse: bool,
        polarite: i32,
    ) {
        let mix = &self.mix;
        if !actif {
            mix.couches_demandees.store(0, Relaxed);
            // Au menu, aucun pas d'Infini ne viendrait éteindre la phrase.
            if mix.surcouche.load(Relaxed) == cap::RELAIS_TRANSMISSION {
                mix.surcouche.store(cap::SILENCE, Relaxed);
            }
            self.lieu.transmission = Transmission::default();
        }
        let demande = if actif {
            intention(cibles, etape, arrivee, inverse, polarite)
        } else {
            intention(-1, 0, false, false, 0)
        };
        mix.cap.store(demande, SeqCst);
    }
    /// Cap d'un atelier de l'Infini.
    pub fn infini(&self, atelier: i32) {
        self.mix.couches_demandees.store(0, Relaxed);
        self.mix.cap.store(intention_infini(atelier), SeqCst);
    }

    /// Texture et dose du mirage pour le bonus en cours. `confort` coupe la
    /// variation sans attendre le prochain temps.
    pub fn filtre_bonus(
        &self,
        intensite: f32,
        capsule: GenreBonus,
        variante: Variante,
        confort: bool,
    ) {
        use GenreBonus as B;
        let ganja = capsule == B::Ganja;
        // Même filtre que Lent ; l'arrangement ne vient qu'avec la variante.
        let capsule = if ganja { B::Lent } else { capsule };
        let texture = match capsule {
            B::Brouillard => spectre::BRUME,
            B::Colle => spectre::ETIREMENT,
            B::Lent => spectre::TRAINE,
            B::Rapide => spectre::REPLI,
            B::Perce => spectre::PRISME,
            B::Jumelle => spectre::JUMEAU,
            B::Vie => spectre::SILLAGE,
            B::Multi => spectre::TROIS_ECHOS,
            B::Grande => spectre::EXPANSION,
            B::RealiteRouge => spectre::REALITE_ROUGE,
            B::RealiteBleue => spectre::REALITE_BLEUE,
            _ => spectre::VERRE,
        };
        let dose = if confort {
            0
        } else {
            (borner(intensite, 0., 0.45) * (65535. / 0.45) + 0.5) as u32
        };
        let dub = capsule == B::Lent && (ganja || variante == Variante::Ganja) && dose > 0;
        let mut filtre = texture << 16 | dose;
        if dub {
            filtre |= mixeur::DUB_GANJA;
        }
        if confort {
            filtre |= mixeur::DUB_CONFORT;
        }
        self.mix.filtre.store(filtre, Relaxed);
    }

    /// Essais d'atelier : écarte ou rend la phrase des Salles des relais.
    pub fn transmission_relais(&mut self, active: bool) {
        self.lieu.relais_permis = active;
    }
    pub fn mesures_voyage(&self) -> MesuresVoyage {
        self.mix.mesures_voyage()
    }
    /// Impacts de contacts envoyés depuis le dernier démarrage.
    pub fn impacts_directs(&self) -> u32 {
        self.mix.impacts_directs.load(Relaxed)
    }
    /// Passages spatialisés envoyés depuis le dernier démarrage.
    pub fn passages_spatiaux(&self) -> u32 {
        self.mix.passages_spatiaux.load(Relaxed)
    }
}

/// Ce que les bancs lisent de l'état, sans rien y changer.
#[cfg(any(test, feature = "essais"))]
pub mod essais {
    use super::*;
    pub use mixeur::TransitionVoyage;
    pub use mixeur::essais::{MesureRelevee, Sortie, VoixRelevee};
    pub use producteur::essais::OrdreReleve;

    pub struct Jeu {
        pub lecture: i32,
        pub intensite: i32,
        pub cap: i32,
        pub gestes: u32,
        pub elan: f32,
        pub surcouche: i32,
        pub phase_jouee: u64,
        pub gain_effets: f32,
        pub gain_musique: f32,
        pub filtre: u32,
        pub generation: u32,
        pub surface: &'static str,
        pub monde: crate::types::V,
        pub longueur: f32,
        pub tick: i64,
        pub dernier_rebond: i64,
        pub stage: i32,
        pub vies: i32,
        pub termine: bool,
        pub boss: bool,
        pub sas_voyage: bool,
        pub couches_demandees: u32,
        pub reste_capsule: i32,
    }
    impl Son {
        pub fn releve(&self) -> Jeu {
            let (m, l) = (&self.mix, &self.lieu);
            Jeu {
                lecture: m.lecture.load(SeqCst),
                intensite: m.intensite.load(SeqCst),
                cap: m.cap.load(SeqCst),
                gestes: m.gestes.load(SeqCst),
                elan: m.elan.lire(SeqCst),
                surcouche: m.surcouche.load(SeqCst),
                phase_jouee: m.phase_jouee.load(SeqCst),
                gain_effets: m.gain_effets.lire(SeqCst),
                gain_musique: m.gain_musique.lire(SeqCst),
                filtre: m.filtre.load(SeqCst),
                generation: m.generation.load(SeqCst),
                surface: l.surface.nom,
                monde: l.monde,
                longueur: l.longueur,
                tick: l.tick,
                dernier_rebond: l.dernier_rebond,
                stage: l.stage,
                vies: l.vies,
                termine: l.termine,
                boss: l.boss,
                sas_voyage: l.sas_voyage,
                couches_demandees: m.couches_demandees.load(SeqCst),
                reste_capsule: l.reste_capsule,
            }
        }
        /// Journal des transitions désactivé : la demande passe à zéro.
        pub fn couches_voyage(&self, actif: bool) {
            self.mix.journal_actif.store(actif, Relaxed);
        }
        pub fn pertes_transitions_voyage(&self) -> u32 {
            self.mix.journal_pertes.load(Relaxed)
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::sequenceur::genre;

    /// Un bloc de 256 trames, le fil de synthèse ayant fini son travail.
    fn lire(son: &Son, l: &mut Lecteur) -> f32 {
        son.mixeur().attendre_repos();
        let mut bloc = [7f32; 512];
        son.mixeur().melanger(l, &mut bloc);
        assert!(bloc.iter().all(|x| x.abs() <= 1.));
        bloc.iter().fold(0., |pic, x| x.abs().max(pic))
    }
    fn signal(son: &Son, l: &mut Lecteur) -> bool {
        (0..400).any(|_| lire(son, l) > 0.0001)
    }

    #[test]
    fn mixage_sans_sortie() {
        let (mut son, mut l) = Son::hors_sortie();
        son.lancer();
        son.volumes(1., 0.);
        son.demarrer(&mut l);
        assert_eq!(lire(&son, &mut l), 0., "silence au repos");
        son.lancer();
        assert!(signal(&son, &mut l), "son de lancement");
        son.volumes(0., 0.);
        assert_eq!(lire(&son, &mut l), 0., "coupure immédiate");
        son.volumes(1., 0.);
        assert_eq!(lire(&son, &mut l), 0., "les voix coupées restent arrêtées");
        son.volumes(0., 1.);
        assert!(signal(&son, &mut l), "musique seule");
        son.mixeur().publier_phase_jouee(1 << 32 | 0x8000_4000);
        let phase = son.phase_musicale();
        assert_eq!(
            (phase.temps, phase.mesure, phase.audible),
            (0.25, 0.5, true)
        );
        son.volumes(0., 0.);
        assert_eq!(lire(&son, &mut l), 0., "musique coupée");
        assert_eq!(son.phase_musicale(), PhaseMusicale::default());
        son.arreter();
        son.arreter();
        son.demarrer(&mut l);
        son.volumes(1., 0.);
        son.interface(genre::CLIC);
        assert!(signal(&son, &mut l), "relance de la sortie");
    }

    #[test]
    fn douze_voix_et_la_fin_de_partie() {
        let (mut son, mut l) = Son::hors_sortie();
        son.volumes(1., 0.);
        son.demarrer(&mut l);
        let mix = Arc::clone(son.mixeur());
        mix.retenir(true);
        for _ in 0..20 {
            son.lancer();
        }
        assert_eq!(mix.ordres().len(), 13, "la file oublie les plus anciens");
        mix.retenir(false);
        mix.attendre_repos();
        assert_eq!(l.releve(&mix).voix.iter().flatten().count(), 12);
        son.interface(genre::FIN_DE_PARTIE);
        mix.attendre_repos();
        let voix = l.releve(&mix).voix;
        assert!(voix[12].as_ref().is_some_and(|v| v.generation == 1));
        assert!(voix[..12].iter().flatten().all(|v| v.generation == 0));
        // Les voix d'avant la purge se taisent au mélange suivant.
        mix.melanger(&mut l, &mut [0.; 64]);
        assert_eq!(l.releve(&mix).voix.iter().flatten().count(), 1);
    }

    #[test]
    fn filtre_des_capsules() {
        let son = Son::new();
        let filtre = |dose, capsule, variante, confort| {
            son.filtre_bonus(dose, capsule, variante, confort);
            son.releve().filtre
        };
        use GenreBonus as B;
        use Variante::{Classique, Ganja};
        assert_eq!(
            filtre(0.45, B::Brouillard, Classique, false),
            8 << 16 | 65535
        );
        assert_eq!(filtre(9., B::Lent, Ganja, false), 1 << 24 | 3 << 16 | 65535);
        assert_eq!(filtre(0.2, B::Ganja, Classique, false) >> 16, 1 << 8 | 3);
        assert_eq!(filtre(0., B::Ganja, Ganja, false), 3 << 16);
        assert_eq!(filtre(0.3, B::Lent, Ganja, true), 1 << 25 | 3 << 16);
        assert_eq!(filtre(f32::NAN, B::Autre, Classique, false), 0);
        assert_eq!(filtre(-1., B::Grande, Ganja, false), 11 << 16);
    }

    #[test]
    fn caps_et_intensite() {
        let mut son = Son::new();
        let intensite = |son: &Son, en_jeu, boost, vies, arcade| {
            son.ambiance(en_jeu, boost, vies, arcade);
            son.releve().intensite
        };
        assert_eq!(intensite(&son, false, true, 1, 6), 0);
        assert_eq!(intensite(&son, true, false, 5, -1), 1);
        assert_eq!(intensite(&son, true, true, 5, -1), 2);
        assert_eq!(intensite(&son, true, true, 2, -1), 3);
        assert_eq!(intensite(&son, true, true, 1, 0), 1);
        assert_eq!(intensite(&son, true, false, 5, 3), 2);
        assert_eq!(intensite(&son, true, false, 5, 4), 3);
        son.voyage(true, 6, 0, false, false, false, 0);
        assert_eq!(son.releve().cap, 4);
        son.voyage(false, 6, 5, true, false, true, 1);
        assert_eq!(son.releve().cap, cap::SILENCE);
        son.infini(3);
        assert_eq!(son.releve().cap, cap::SALLE_RELAIS);
    }
}
