//! Mélange des voix et de la musique, sur le fil de sortie.
//!
//! Le fil de synthèse publie chaque son une fois pour toutes ; la sortie le lit
//! puis le rend en baissant son drapeau. Elle ne prend aucun verrou et ne
//! réserve ni ne libère de mémoire : la dernière référence d'un son reste au
//! fil de synthèse.
use super::couches_voyage::jouer as jouer_couches;
use super::partitions::{Morceau, cap};
use super::producteur::{self, FREQUENCE, File, Mesure, Publication, Voix};
use crate::bruitages::{Ton, ton};
use crate::mirage::{Filtre, Parametres, Stereo, interpoler, ricochey_limiteur, ricochey_mirage};
use crate::musique::{
    Basses, Dub, Plan, Transport, ricochey_accent, ricochey_basses, ricochey_choisir, ricochey_dub,
    ricochey_lisse as lisse, ricochey_mesure, ricochey_musique, ricochey_subdivision,
};
use crate::nombres::{borner, max_std};
use crate::sortie::Source;
use std::ops::Deref;
use std::sync::atomic::Ordering::{Acquire, Relaxed, Release, SeqCst};
use std::sync::atomic::{AtomicBool, AtomicI32, AtomicU32, AtomicU64};
use std::sync::mpsc::{Receiver, SyncSender, sync_channel};
use std::sync::{Arc, Condvar, Mutex, MutexGuard, PoisonError};
use std::thread::JoinHandle;

/// Douze voix ordinaires et une place réservée à la fin de partie.
pub(super) const VOIX: usize = 13;
/// La mesure jouée et deux d'avance.
pub(super) const MESURES: usize = crate::sequenceur::AVANCE as usize + 1;
/// Arrangement Dub demandé, et coupure immédiate en mode confort.
pub(super) const DUB_GANJA: u32 = 1 << 24;
pub(super) const DUB_CONFORT: u32 = 1 << 25;

/// `f32` partagé entre les fils.
pub(super) struct Reel(AtomicU32);
impl Reel {
    fn new(x: f32) -> Self {
        Self(AtomicU32::new(x.to_bits()))
    }
    pub(super) fn lire(&self, ordre: std::sync::atomic::Ordering) -> f32 {
        f32::from_bits(self.0.load(ordre))
    }
    pub(super) fn ecrire(&self, x: f32, ordre: std::sync::atomic::Ordering) {
        self.0.store(x.to_bits(), ordre);
    }
    pub(super) fn echanger(&self, x: f32) -> f32 {
        f32::from_bits(self.0.swap(x.to_bits(), SeqCst))
    }
}

/// Transition de couches datée, pour les essais. La demande est datée au
/// premier bloc qui la reçoit, la transition à la croche jouée.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TransitionVoyage {
    pub demande: u64,
    pub echantillon: u64,
    pub depart: u32,
    pub arrivee: u32,
    pub mesure: i32,
    pub index: i32,
    pub longueur: i32,
}

/// Ce que la musique a réellement joué, pour les contrôles d'atelier.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct MesuresVoyage {
    pub ponts: u32,
    /// Un bit par cap entendu.
    pub caps: u32,
    pub accents: u32,
    /// Un bit par geste accentué.
    pub gestes: u32,
    /// Un bit par morceau entendu.
    pub morceaux: u32,
}

/// État commun aux trois fils, interne au module. Chaque champ garde l'ordre
/// mémoire de l'original.
pub struct Partage {
    pub(super) lecture: AtomicI32,
    pub(super) intensite: AtomicI32,
    pub(super) cap: AtomicI32,
    pub(super) gestes: AtomicU32,
    pub(super) elan: Reel,
    pub(super) surcouche: AtomicI32,
    /// Phases du temps et de la mesure, publiées ensemble.
    pub(super) phase_jouee: AtomicU64,
    pub(super) gain_effets: Reel,
    pub(super) gain_musique: Reel,
    /// Volumes du joueur dans le synthé lui-même, voir `Son::reglages`.
    pub(super) synthe_effets: Reel,
    pub(super) synthe_musique: Reel,
    /// Spectre, dose et arrangement, publiés ensemble.
    pub(super) filtre: AtomicU32,
    pub(super) generation: AtomicU32,
    pub(super) voix_pretes: [AtomicBool; VOIX],
    pub(super) mesures_pretes: [AtomicBool; MESURES],
    ponts: AtomicU32,
    caps: AtomicU32,
    accents: AtomicU32,
    gestes_joues: AtomicU32,
    morceaux: AtomicU32,
    pub(super) impacts_directs: AtomicU32,
    pub(super) passages_spatiaux: AtomicU32,
    pub(super) couches_demandees: AtomicU32,
    pub(super) journal_actif: AtomicBool,
    pub(super) journal_pertes: AtomicU32,
    pub(super) departs: AtomicU32,
    pub(super) file: Mutex<File>,
    pub(super) reveil: Condvar,
    pub(super) calme: Condvar,
    pub(super) envoi: SyncSender<Publication>,
}
impl Partage {
    pub(super) fn file(&self) -> MutexGuard<'_, File> {
        self.file.lock().unwrap_or_else(PoisonError::into_inner)
    }
}

struct VoixLue {
    son: Arc<Voix>,
    position: f64,
    /// Retrait de la musique encore à transmettre au mélange.
    retrait: f32,
}
struct MesureLue {
    son: Arc<Mesure>,
    position: f64,
}

/// État du fil de sortie. Il survit aux fermetures : seul le démarrage décide
/// de ce qui repart de zéro, et l'écho du mirage n'en fait pas partie.
pub struct Lecteur {
    arrivees: Receiver<Publication>,
    voix: [Option<VoixLue>; VOIX],
    mesures: [Option<MesureLue>; MESURES],
    transport: Transport,
    basses: Basses,
    plan: Plan,
    accord: [f32; 4],
    passage: i32,
    division: i32,
    elan_lisse: f32,
    niveau_fond: f32,
    accent: i32,
    /// Musique en retrait sous les jingles, de 0 à 1.
    retrait: f32,
    /// Couches réellement jouées, à la croche.
    couches_jouees: u32,
    journal: [Option<TransitionVoyage>; 128],
    journal_debut: u32,
    journal_fin: u32,
    journal_trames: u64,
    journal_demande: u64,
    journal_cible: u32,
    mirage: Filtre,
    historique: Box<[Stereo; 65536]>,
    dub: Dub,
}
impl Lecteur {
    fn new(arrivees: Receiver<Publication>) -> Self {
        let silence = Stereo::default();
        let historique = match vec![silence; 65536].into_boxed_slice().try_into() {
            Ok(historique) => historique,
            Err(_) => Box::new([silence; 65536]),
        };
        Self {
            arrivees,
            voix: Default::default(),
            mesures: Default::default(),
            transport: Transport::default(),
            basses: Basses::default(),
            plan: Plan::default(),
            accord: [0.; 4],
            passage: -1,
            division: -1,
            elan_lisse: 0.,
            niveau_fond: 0.85,
            accent: 0,
            retrait: 0.,
            couches_jouees: 0,
            journal: [None; 128],
            journal_debut: 0,
            journal_fin: 0,
            journal_trames: 0,
            journal_demande: 0,
            journal_cible: 0,
            mirage: Filtre::default(),
            historique,
            dub: Dub::default(),
        }
    }
    /// Range les sons publiés depuis le dernier passage.
    pub(super) fn recevoir(&mut self) {
        while let Ok(publication) = self.arrivees.try_recv() {
            match publication {
                Publication::Voix(k, son) => {
                    if let Some(place) = self.voix.get_mut(k) {
                        let retrait = son.retrait;
                        *place = Some(VoixLue {
                            son,
                            position: 0.,
                            retrait,
                        });
                    }
                }
                // Une mesure vide ne serait jamais lue : le mélange compte sur
                // sa première trame.
                Publication::Mesure(k, son) if son.pcm.len() >= 2 => {
                    if let Some(place) = self.mesures.get_mut(k) {
                        *place = Some(MesureLue { son, position: 0. });
                    }
                }
                Publication::Mesure(..) => {}
            }
        }
    }
}

/// Accord de la mesure, autour de 540 Hz.
pub(super) fn accord_de(mesure: i32) -> [f32; 4] {
    [Ton::Fondamentale, Ton::Tierce, Ton::Quinte, Ton::Neuvieme].map(|t| ton(mesure, t, 540.))
}
/// Part du premier plan cédée au Dub (`DubGanja::poids`).
fn poids(dub: &Dub) -> f32 {
    lisse(dub.gain)
}

/// Le mixeur : source de la sortie audio et propriétaire du fil de synthèse.
pub struct Mixeur {
    partage: Arc<Partage>,
    fil: Mutex<Option<JoinHandle<()>>>,
}
impl Deref for Mixeur {
    type Target = Partage;
    fn deref(&self) -> &Partage {
        &self.partage
    }
}
impl Drop for Mixeur {
    fn drop(&mut self) {
        self.arreter();
    }
}

impl Mixeur {
    /// Un mixeur à l'arrêt et le lecteur à confier à la sortie.
    pub fn nouveau() -> (Arc<Self>, Lecteur) {
        let (envoi, arrivees) = sync_channel(VOIX + MESURES);
        let partage = Partage {
            lecture: AtomicI32::new(0),
            intensite: AtomicI32::new(0),
            cap: AtomicI32::new(cap::SILENCE),
            gestes: AtomicU32::new(0),
            elan: Reel::new(0.),
            surcouche: AtomicI32::new(cap::SILENCE),
            phase_jouee: AtomicU64::new(0),
            gain_effets: Reel::new(1.),
            gain_musique: Reel::new(1.),
            synthe_effets: Reel::new(1.),
            synthe_musique: Reel::new(1.),
            filtre: AtomicU32::new(0),
            generation: AtomicU32::new(0),
            voix_pretes: Default::default(),
            mesures_pretes: Default::default(),
            ponts: AtomicU32::new(0),
            caps: AtomicU32::new(0),
            accents: AtomicU32::new(0),
            gestes_joues: AtomicU32::new(0),
            morceaux: AtomicU32::new(0),
            impacts_directs: AtomicU32::new(0),
            passages_spatiaux: AtomicU32::new(0),
            couches_demandees: AtomicU32::new(0),
            journal_actif: AtomicBool::new(true),
            journal_pertes: AtomicU32::new(0),
            departs: AtomicU32::new(0),
            file: Mutex::new(File::default()),
            reveil: Condvar::new(),
            calme: Condvar::new(),
            envoi,
        };
        let mixeur = Self {
            partage: Arc::new(partage),
            fil: Mutex::new(None),
        };
        (Arc::new(mixeur), Lecteur::new(arrivees))
    }
    fn fil(&self) -> MutexGuard<'_, Option<JoinHandle<()>>> {
        self.fil.lock().unwrap_or_else(PoisonError::into_inner)
    }
    /// Le fil de synthèse tourne : les ordres du jeu sont acceptés.
    pub fn en_marche(&self) -> bool {
        self.fil().is_some()
    }
    pub fn mesures_voyage(&self) -> MesuresVoyage {
        MesuresVoyage {
            ponts: self.ponts.load(Relaxed),
            caps: self.caps.load(Relaxed),
            accents: self.accents.load(Relaxed),
            gestes: self.gestes_joues.load(Relaxed),
            morceaux: self.morceaux.load(Relaxed),
        }
    }
    /// Une voix au moins attend ou se joue.
    pub fn voix_prete(&self) -> bool {
        self.voix_pretes.iter().any(|p| p.load(Acquire))
    }
    /// Assez de musique fabriquée pour un bloc de cette taille. Sonde des
    /// captures hors sortie, jamais appelée par le fil de sortie.
    pub fn musique_prete(&self, l: &mut Lecteur, trames: i32) -> bool {
        l.recevoir();
        let i = self.lecture.load(SeqCst) as usize;
        let prete = |k: usize| self.mesures_pretes[k % MESURES].load(Acquire);
        let trames_de = |t: &MesureLue| (t.son.pcm.len() / 2) as i32;
        let Some(t) = l.mesures[i % MESURES].as_ref().filter(|_| prete(i)) else {
            return false;
        };
        let reste = trames_de(t) - t.position as i32;
        if reste >= trames {
            return true;
        }
        let suivante = l.mesures[i.wrapping_add(1) % MESURES].as_ref();
        prete(i.wrapping_add(1)) && suivante.is_some_and(|s| trames_de(s) >= trames - reste)
    }
}

impl Source for Mixeur {
    type Lecteur = Lecteur;

    /// Sans effet si le fil de synthèse tourne déjà.
    fn demarrer(&self, l: &mut Lecteur) {
        let mut fil = self.fil();
        if fil.is_some() {
            return;
        }
        self.file().fin = false;
        self.lecture.store(0, SeqCst);
        l.transport = Transport::default();
        l.basses = Basses::default();
        l.plan = Plan::default();
        (l.passage, l.division, l.accent) = (-1, -1, 0);
        (l.elan_lisse, l.niveau_fond) = (0., 0.85);
        self.gestes.store(0, SeqCst);
        self.phase_jouee.store(0, SeqCst);
        self.surcouche.store(cap::SILENCE, SeqCst);
        self.elan.ecrire(0., SeqCst);
        self.couches_demandees.store(0, SeqCst);
        l.couches_jouees = 0;
        l.journal_debut = 0;
        l.journal_fin = 0;
        l.journal_trames = 0;
        l.journal_demande = 0;
        l.journal_cible = 0;
        self.journal_pertes.store(0, SeqCst);
        self.journal_actif.store(true, SeqCst);
        let compteurs = [&self.ponts, &self.caps, &self.accents, &self.gestes_joues];
        for compteur in compteurs.into_iter().chain([
            &self.morceaux,
            &self.impacts_directs,
            &self.passages_spatiaux,
        ]) {
            compteur.store(0, SeqCst);
        }
        l.retrait = 0.;
        l.dub = Dub::default();
        // Ni fil de synthèse ni sortie à cet instant : les sons restants se
        // libèrent ici, sur le fil du jeu.
        l.recevoir();
        l.mesures = Default::default();
        l.voix = Default::default();
        for pret in self.mesures_pretes.iter().chain(&self.voix_pretes) {
            pret.store(false, SeqCst);
        }
        self.departs.fetch_add(1, SeqCst);
        let partage = Arc::clone(&self.partage);
        // Sans fil disponible, l'original s'arrêtait net : ici, le jeu
        // continue sans son.
        *fil = std::thread::Builder::new()
            .name("synthèse".into())
            .spawn(move || producteur::synthetiser(&partage))
            .ok();
    }

    fn arreter(&self) {
        let Some(fil) = self.fil().take() else {
            return;
        };
        {
            let mut file = self.file();
            file.fin = true;
            file.ordres.clear();
        }
        self.reveil.notify_one();
        let _ = fil.join();
    }

    fn melanger(&self, l: &mut Lecteur, sortie: &mut [f32]) -> u64 {
        let mut phase = 0;
        sortie.fill(0.);
        let effets = self.gain_effets.lire(SeqCst) / 32768.;
        for k in 0..VOIX {
            if !self.voix_pretes[k].load(Acquire) {
                continue;
            }
            if l.voix[k].is_none() {
                l.recevoir();
            }
            let Some(mut t) = l.voix[k].take() else {
                continue;
            };
            if t.son.generation != self.generation.load(SeqCst) {
                drop(t);
                self.voix_pretes[k].store(false, Release);
                continue;
            }
            l.retrait = max_std(l.retrait, t.retrait);
            t.retrait = 0.;
            let pcm = &t.son.pcm[..];
            let n = if t.son.stereo {
                pcm.len() / 2
            } else {
                pcm.len()
            };
            for trame in sortie.chunks_exact_mut(2) {
                if t.position >= n as f64 {
                    break;
                }
                let p = t.position as usize;
                if t.son.stereo {
                    trame[0] += f32::from(pcm[p * 2]) * effets * 0.88;
                    trame[1] += f32::from(pcm[p * 2 + 1]) * effets * 0.88;
                } else {
                    // Le timbre des impacts, à 22 050 Hz, est rééchantillonné
                    // vers le flux à 48 kHz du séquenceur.
                    let a = f32::from(pcm[p]);
                    let b = pcm.get(p + 1).map_or(0., |b| f32::from(*b));
                    let x = (a + (t.position - p as f64) as f32 * (b - a)) * effets * 0.62;
                    trame[0] += x;
                    trame[1] += x;
                }
                t.position += t.son.pas;
            }
            if t.position >= n as f64 {
                // Le son d'abord, le drapeau ensuite : le fil de synthèse
                // tient alors la dernière référence.
                drop(t);
                self.voix_pretes[k].store(false, Release);
            } else {
                l.voix[k] = Some(t);
            }
        }
        let musique = self.gain_musique.lire(SeqCst) * 0.58 / 32768.;
        let fond = if self.intensite.load(Relaxed) == 0 {
            0.85
        } else {
            1.
        };
        let elan = self.elan.lire(Relaxed);
        if musique <= 0. {
            self.gestes.store(0, SeqCst);
            l.basses = Basses::default();
            l.dub = Dub::default();
        }
        let mut mesure = self.lecture.load(SeqCst);
        let filtre = if musique > 0. || self.gain_effets.lire(Relaxed) > 0. {
            self.filtre.load(Relaxed)
        } else {
            0
        };
        let distorsion = (filtre & 65535) as f32 * (0.45 / 65535.);
        let spectre = (filtre >> 16) & 255;
        let mut demande = self.couches_demandees.load(Relaxed);
        if !self.journal_actif.load(Relaxed) {
            demande = 0;
        }
        if demande != l.journal_cible {
            l.journal_cible = demande;
            l.journal_demande = l.journal_trames;
        }
        let debut_bloc = l.journal_trames;
        l.journal_trames += (sortie.len() / 2) as u64;
        for (i, trame) in sortie.chunks_exact_mut(2).enumerate() {
            let jeu = Stereo::new(trame[0], trame[1]);
            let (mut temps_filtre, mut periode_filtre) = (-1., 0.49);
            let place = mesure as usize % MESURES;
            let mut jouee = false;
            let mut finie = false;
            if musique > 0. && self.mesures_pretes[place].load(Acquire) {
                if l.mesures[place].is_none() {
                    l.recevoir();
                }
                if let Some(t) = l.mesures[place].as_mut() {
                    jouee = true;
                    l.niveau_fond += (fond - l.niveau_fond) * 0.00072;
                    l.elan_lisse += (elan - l.elan_lisse) * 0.00053;
                    let gain = musique * l.niveau_fond * (1. - 0.45 * l.retrait);
                    let pcm = &t.son.pcm[..];
                    let index = t.position as i32;
                    let p = index as usize * 2;
                    let trames_mesure = (pcm.len() / 2) as i32;
                    if distorsion > 0. {
                        temps_filtre = (index * 4 % trames_mesure) as f32 / trames_mesure as f32;
                        periode_filtre = trames_mesure as f32 / (4 * FREQUENCE) as f32;
                    }
                    if l.passage != mesure {
                        l.passage = mesure;
                        l.division = -1;
                        let combat = self.surcouche.load(Relaxed);
                        let demande = if combat != cap::SILENCE {
                            combat
                        } else {
                            self.cap.load(Relaxed)
                        };
                        l.plan = ricochey_mesure(&mut l.transport, demande);
                        if l.plan.pont {
                            self.ponts.fetch_add(1, Relaxed);
                        }
                        self.caps
                            .fetch_or(1u32.wrapping_shl(l.plan.arrivee as u32), Relaxed);
                        self.morceaux
                            .fetch_or(Morceau::du_cap(l.plan.arrivee).bit(), Relaxed);
                        l.accord = accord_de(mesure);
                    }
                    let ancienne = Morceau::du_cap(l.plan.depart).piste();
                    let nouvelle = Morceau::du_cap(l.plan.arrivee).piste();
                    let pont = if ancienne != nouvelle {
                        lisse(index as f32 / (trames_mesure - 1) as f32)
                    } else {
                        0.
                    };
                    let partition = |piste: Option<usize>, canal: usize| {
                        let fond = f32::from(pcm[p + canal]);
                        piste.map_or(fond, |k| {
                            f32::from(t.son.partitions[k][p + canal]) * 0.98 + fond * 0.19
                        })
                    };
                    let dub = ricochey_dub(
                        &mut l.dub,
                        index,
                        trames_mesure,
                        FREQUENCE,
                        &l.accord,
                        filtre & DUB_GANJA != 0,
                        filtre & DUB_CONFORT != 0,
                    );
                    let fond_dub = 1. - 0.54 * poids(&l.dub);
                    let mut signal = 0.;
                    for (canal, x) in trame.iter_mut().enumerate() {
                        let avant = partition(ancienne, canal);
                        let echantillon = if pont > 0. {
                            interpoler(avant, partition(nouvelle, canal), pont)
                        } else {
                            avant
                        };
                        *x += gain * echantillon * fond_dub;
                        signal += echantillon;
                    }
                    let grille = ricochey_subdivision(index, trames_mesure);
                    // Changement à la croche sur le transport qui alimente
                    // réellement le PCM. Le retrait du mode coupe tout apport
                    // dès le premier bloc.
                    if l.couches_jouees != demande
                        && (demande == 0 || (grille.local == 0 && grille.index % 2 == 0))
                    {
                        if l.journal_fin.wrapping_sub(l.journal_debut) >= 128 {
                            self.journal_pertes.fetch_add(1, Relaxed);
                        } else {
                            l.journal[(l.journal_fin % 128) as usize] = Some(TransitionVoyage {
                                demande: l.journal_demande,
                                echantillon: debut_bloc + i as u64,
                                depart: l.couches_jouees,
                                arrivee: demande,
                                mesure,
                                index,
                                longueur: trames_mesure,
                            });
                            l.journal_fin = l.journal_fin.wrapping_add(1);
                        }
                        l.couches_jouees = demande;
                    }
                    if l.division != grille.index {
                        l.division = grille.index;
                        l.accent = ricochey_choisir(self.gestes.swap(0, Relaxed));
                        if l.accent != 0 {
                            self.accents.fetch_add(1, Relaxed);
                            self.gestes_joues
                                .fetch_or(1u32.wrapping_shl(l.accent as u32), Relaxed);
                        }
                    }
                    let accompagnement = ricochey_musique(
                        l.plan,
                        index,
                        trames_mesure,
                        FREQUENCE,
                        &l.accord,
                        l.elan_lisse,
                    ) * (1. - 0.45 * poids(&l.dub));
                    let ponctuation = ricochey_accent(l.accent, grille, FREQUENCE, &l.accord);
                    let ajustement = 0.88 * gain * 32768.;
                    trame[0] += (accompagnement * 0.92 + ponctuation) * ajustement;
                    trame[1] += (accompagnement + ponctuation * 0.91) * ajustement;
                    trame[0] += dub.gauche * ajustement;
                    trame[1] += dub.droite * ajustement;
                    // Mesure du bus musical avant volume général. Le grave des
                    // voix réellement mélangées suit lui aussi le retrait
                    // pendant le Dub.
                    let mut joue =
                        signal * (0.5 / 32768.) * fond_dub + 0.44 * (dub.gauche + dub.droite);
                    if l.couches_jouees != 0 {
                        let v = jouer_couches(
                            l.couches_jouees,
                            mesure,
                            index,
                            trames_mesure,
                            grille,
                            &l.accord,
                        );
                        let accompagnement_dub = 1. - 0.45 * poids(&l.dub);
                        let gauche = v.gauche * accompagnement_dub;
                        let droite = v.droite * accompagnement_dub;
                        trame[0] += gauche * ajustement;
                        trame[1] += droite * ajustement;
                        joue += 0.44 * (gauche + droite);
                    }
                    let energie = ricochey_basses(&mut l.basses, joue);
                    // Phase sur seize bits par champ, au dernier échantillon
                    // calculé. La sortie la publie une fois le bloc joué.
                    let (index, total) = (index as u64, trames_mesure as u64);
                    let sous_mesure = index * 65536 / total;
                    let sous_temps = (index * 4 % total) * 65536 / total;
                    let basses = (borner(energie, 0., 1.) * 255. + 0.5) as u64;
                    phase = basses << 40
                        | (l.couches_jouees as u64) << 33
                        | 1 << 32
                        | sous_mesure << 16
                        | sous_temps;
                    t.position += 1.;
                    finie = t.position >= (pcm.len() / 2) as f64;
                }
            }
            if finie {
                l.mesures[place] = None;
                self.mesures_pretes[place].store(false, Release);
                mesure = mesure.wrapping_add(1);
                self.lecture.store(mesure, SeqCst);
            }
            if !jouee {
                phase = 0;
            }
            l.retrait = max_std(0., l.retrait - 1. / (0.6 * FREQUENCE as f32));
            // Échos croisés et réfractions stéréo, puis le même limiteur de
            // sortie que le signal sec.
            let humide = ricochey_mirage(
                &mut l.mirage,
                &mut l.historique,
                Parametres {
                    sec: Stereo::new(trame[0], trame[1]),
                    jeu,
                    intention: distorsion,
                    hz: FREQUENCE,
                    texture: spectre,
                    tempo: temps_filtre,
                    periode: periode_filtre,
                    renforce: 1,
                },
            );
            trame[0] = ricochey_limiteur(humide.gauche);
            trame[1] = ricochey_limiteur(humide.droite);
        }
        phase
    }

    fn publier_phase_jouee(&self, marqueur: u64) {
        self.phase_jouee.store(marqueur, Relaxed);
    }
}

/// Lecture de l'état du fil de sortie par les bancs.
#[cfg(any(test, feature = "essais"))]
pub(super) mod essais {
    use super::*;

    pub struct VoixRelevee<'a> {
        pub pcm: &'a [i16],
        pub canaux: i32,
        pub pas: f64,
        pub generation: u32,
        pub position: f64,
        pub retrait: f32,
    }
    pub struct MesureRelevee<'a> {
        pub pcm: &'a [i16],
        pub partitions: [&'a [i16]; 3],
        pub position: f64,
    }
    pub struct Sortie<'a> {
        pub voix: [Option<VoixRelevee<'a>>; VOIX],
        pub mesures: [Option<MesureRelevee<'a>>; MESURES],
        pub passage: i32,
        pub division: i32,
        pub elan_lisse: f32,
        pub niveau_fond: f32,
        pub accent: i32,
        pub retrait: f32,
        pub plan: Plan,
        pub accord: [f32; 4],
        pub dub: (i32, bool, f32),
        pub couches_jouees: u32,
        pub journal_debut: u32,
        pub journal_fin: u32,
        pub journal_trames: u64,
        pub journal_demande: u64,
        pub journal_cible: u32,
    }
    impl Lecteur {
        /// Les sons publiés sont d'abord rangés, sans rien changer au mélange.
        pub fn releve(&mut self, m: &Mixeur) -> Sortie<'_> {
            self.recevoir();
            let l = &*self;
            let voix = std::array::from_fn(|k| {
                let t = l.voix[k]
                    .as_ref()
                    .filter(|_| m.voix_pretes[k].load(SeqCst))?;
                Some(VoixRelevee {
                    pcm: &t.son.pcm,
                    canaux: if t.son.stereo { 2 } else { 1 },
                    pas: t.son.pas,
                    generation: t.son.generation,
                    position: t.position,
                    retrait: t.retrait,
                })
            });
            let mesures = std::array::from_fn(|k| {
                let prete = m.mesures_pretes[k].load(SeqCst);
                let t = l.mesures[k].as_ref().filter(|_| prete)?;
                Some(MesureRelevee {
                    pcm: &t.son.pcm,
                    partitions: std::array::from_fn(|i| &t.son.partitions[i][..]),
                    position: t.position,
                })
            });
            Sortie {
                voix,
                mesures,
                passage: l.passage,
                division: l.division,
                elan_lisse: l.elan_lisse,
                niveau_fond: l.niveau_fond,
                accent: l.accent,
                retrait: l.retrait,
                plan: l.plan,
                accord: l.accord,
                dub: (l.dub.ancien, l.dub.relais, l.dub.gain),
                couches_jouees: l.couches_jouees,
                journal_debut: l.journal_debut,
                journal_fin: l.journal_fin,
                journal_trames: l.journal_trames,
                journal_demande: l.journal_demande,
                journal_cible: l.journal_cible,
            }
        }
        /// État du journal, après lecture des transitions.
        pub fn journal(&self) -> (u32, u32, u64, u64, u32) {
            (
                self.journal_debut,
                self.journal_fin,
                self.journal_trames,
                self.journal_demande,
                self.journal_cible,
            )
        }
        /// Lit la plus ancienne transition du journal, si elle est là.
        pub fn lire_transition(&mut self) -> Option<TransitionVoyage> {
            if self.journal_debut == self.journal_fin {
                return None;
            }
            let t = self.journal[(self.journal_debut % 128) as usize].take();
            self.journal_debut = self.journal_debut.wrapping_add(1);
            t
        }
    }
}
