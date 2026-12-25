//! Fil de synthèse : il fabrique les voix et les mesures que la sortie lira.
//!
//! Chaque place, voix ou mesure, a un seul propriétaire à la fois. Le fil de
//! synthèse la remplit quand son drapeau est baissé, lève le drapeau, et n'y
//! touche plus avant que la sortie ne l'ait baissé.
use super::mixeur::{MESURES, Mixeur, Partage, VOIX, accord_de};
use super::partitions::{Morceau, PARTITIONS, synthese};
use super::timbre;
use crate::bruitages::{self, Espace};
use crate::nombres::{borner, lerp_std};
use crate::sequenceur;
use std::collections::VecDeque;
use std::f32::consts::PI;
use std::sync::Arc;
use std::sync::atomic::Ordering::{Acquire, Release, SeqCst};
use std::time::Duration;

/// Fréquence du mélange. Les impacts sont synthétisés plus bas.
pub const FREQUENCE: i32 = 48_000;

/// Son prêt à lire, jamais modifié après sa publication.
pub(super) struct Voix {
    pub pcm: Vec<i16>,
    /// Échantillons du son par trame de sortie.
    pub pas: f64,
    pub stereo: bool,
    pub generation: u32,
    pub retrait: f32,
}
/// Une mesure du fond et les trois partitions de même durée.
pub(super) struct Mesure {
    pub pcm: Vec<i16>,
    pub partitions: [Vec<i16>; PARTITIONS],
}
/// Son remis à la sortie, avec le rang de sa place.
pub(super) enum Publication {
    Voix(usize, Arc<Voix>),
    Mesure(usize, Arc<Mesure>),
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub(super) enum Ordre {
    Effet {
        espace: Espace,
        son: u8,
        force: f32,
        retrait: f32,
        graine: u32,
    },
    Jingle {
        signal: u8,
        graine: u32,
    },
    Spatial {
        pan: f32,
        vitesse: f32,
        force: f32,
        graine: u32,
    },
}
#[derive(Clone, Copy, Debug, PartialEq)]
pub(super) struct Commande {
    pub ordre: Ordre,
    pub generation: u32,
}

/// File des ordres du jeu, sous le verrou du fil de synthèse.
#[derive(Default)]
pub(super) struct File {
    pub ordres: VecDeque<Commande>,
    pub fin: bool,
    /// Sondes des captures hors sortie, voir `Mixeur::retenir`.
    retenu: bool,
    sondes: u64,
    repos: u64,
}

impl Mixeur {
    pub(super) fn envoyer(&self, ordre: Ordre) {
        if !self.en_marche() || self.gain_effets.lire(SeqCst) == 0. {
            return;
        }
        let generation = self.generation.load(SeqCst);
        {
            let mut file = self.file();
            if file.ordres.len() >= VOIX {
                file.ordres.pop_front();
            }
            file.ordres.push_back(Commande { ordre, generation });
        }
        self.reveil.notify_one();
    }
    /// Oublie les ordres en attente et fait taire les voix déjà publiées.
    pub(super) fn purger(&self) {
        self.generation.fetch_add(1, SeqCst);
        self.file().ordres.clear();
    }

    /// Suspend le fil de synthèse, ordres et mesures, ou le relance. Avec
    /// `attendre_repos`, une capture hors sortie impose ainsi l'ordre entre
    /// les fils, qui sinon dépend de la machine.
    pub fn retenir(&self, oui: bool) {
        self.file().retenu = oui;
        self.reveil.notify_one();
    }
    /// Rend la main quand le fil de synthèse n'a plus rien à faire, ou qu'il
    /// est retenu ou arrêté.
    pub fn attendre_repos(&self) {
        if !self.en_marche() {
            return;
        }
        let mut file = self.file();
        file.sondes += 1;
        let cible = file.sondes;
        self.reveil.notify_one();
        while file.repos < cible && !file.fin {
            file = self.calme.wait(file).unwrap_or_else(|e| e.into_inner());
        }
    }
}

/// Corps du fil de synthèse, jusqu'à l'arrêt du mixeur.
pub(super) fn synthetiser(mix: &Partage) {
    // Dernière référence de chaque son publié : sa mémoire se libère ici, au
    // remplacement, jamais sur le fil de sortie.
    let mut voix: [Option<Arc<Voix>>; VOIX] = Default::default();
    let mut mesures: [Option<Arc<Mesure>>; MESURES] = Default::default();
    let mut prochaine = 0i32;
    loop {
        let place = prochaine as usize % MESURES;
        let pret = &mix.mesures_pretes[place];
        let commande = {
            let mut file = mix.file();
            let repu = pret.load(SeqCst) || mix.gain_musique.lire(SeqCst) == 0.;
            if file.retenu || (repu && file.ordres.is_empty()) {
                file.repos = file.sondes;
                mix.calme.notify_all();
                let attente = Duration::from_millis(100);
                let oisif = |f: &mut File| {
                    !f.fin && f.repos == f.sondes && (f.retenu || f.ordres.is_empty())
                };
                file = match mix.reveil.wait_timeout_while(file, attente, oisif) {
                    Ok((file, _)) => file,
                    Err(e) => e.into_inner().0,
                };
            }
            if file.fin {
                file.repos = file.sondes;
                mix.calme.notify_all();
                return;
            }
            if file.retenu {
                continue;
            }
            file.ordres.pop_front()
        };
        if let Some(commande) = commande {
            produire(mix, &commande, &mut voix);
        } else if !pret.load(Acquire) && mix.gain_musique.lire(SeqCst) > 0. {
            // Le fond est fixe : l'action ne choisit jamais une grille plusieurs
            // mesures à l'avance, elle répond dans la mesure jouée.
            let mesure = Arc::new(composer(prochaine, mix.synthe_musique.lire(SeqCst)));
            mesures[place] = Some(Arc::clone(&mesure));
            if mix
                .envoi
                .try_send(Publication::Mesure(place, mesure))
                .is_ok()
            {
                pret.store(true, Release);
            }
            prochaine = prochaine.wrapping_add(1);
        }
    }
}

fn composer(mesure: i32, volume: f32) -> Mesure {
    let graine = 0x52C0_7E1Fu32.wrapping_add((mesure >> 3) as u32);
    let pcm = sequenceur::mesure(graine, mesure, 1, true, volume);
    let trames = pcm.len() / 2;
    let accord = accord_de(mesure);
    let entier = |x: f32| (borner(x, -1., 1.) * 32767.) as i16;
    let partitions = Morceau::PARTITIONS.map(|morceau| {
        let mut partition = vec![0; pcm.len()];
        for (i, trame) in partition.chunks_exact_mut(2).enumerate() {
            let v = synthese(morceau, mesure, i as i32, trames as i32, FREQUENCE, &accord);
            trame[0] = entier(v[0]);
            trame[1] = entier(v[1]);
        }
        partition
    });
    Mesure { pcm, partitions }
}

/// Fabrique le son d'un ordre dans la première voix libre. En surcharge,
/// l'ordre est perdu : les impacts en cours gardent leur queue de
/// réverbération.
fn produire(mix: &Partage, c: &Commande, voix: &mut [Option<Arc<Voix>>; VOIX]) {
    if c.generation != mix.generation.load(SeqCst) {
        return;
    }
    let fin_de_partie = matches!(
        c.ordre,
        Ordre::Effet {
            son: timbre::FIN_DE_PARTIE,
            ..
        }
    );
    for (k, pret) in mix.voix_pretes.iter().enumerate() {
        if k == VOIX - 1 && !fin_de_partie {
            return;
        }
        if pret.load(Acquire) {
            continue;
        }
        let mesure = mix.lecture.load(SeqCst);
        let son = Arc::new(match c.ordre {
            Ordre::Effet {
                espace,
                son,
                force,
                retrait,
                graine,
            } => Voix {
                pcm: bruitages::onde(
                    espace,
                    son,
                    graine,
                    force,
                    mesure,
                    mix.synthe_effets.lire(SeqCst),
                ),
                pas: f64::from(bruitages::CADENCE) / f64::from(FREQUENCE),
                stereo: false,
                generation: c.generation,
                retrait,
            },
            Ordre::Jingle { signal, graine } => Voix {
                pcm: sequenceur::ponctuation(
                    signal,
                    graine,
                    true,
                    Some(mesure),
                    mix.synthe_musique.lire(SeqCst),
                ),
                pas: 1.,
                stereo: true,
                generation: c.generation,
                retrait: 0.,
            },
            Ordre::Spatial {
                pan,
                vitesse,
                force,
                graine,
            } => Voix {
                pcm: passage_spatial(pan, vitesse, force, graine),
                pas: 1.,
                stereo: true,
                generation: c.generation,
                retrait: 0.,
            },
        });
        voix[k] = Some(Arc::clone(&son));
        if mix.envoi.try_send(Publication::Voix(k, son)).is_ok() {
            pret.store(true, Release);
        }
        return;
    }
}

/// Passage spatialisé, stéréo 48 kHz : grave centré, souffle passe-bande
/// panoramiqué avec glissement de fréquence.
fn passage_spatial(pan: f32, vitesse: f32, force: f32, graine: u32) -> Vec<i16> {
    let duree = (FREQUENCE as f32 * 0.24) as i32;
    let pan = borner(pan, -0.85, 0.85);
    let gain_g = (0.5 * (1. - pan)).sqrt();
    let gain_d = (0.5 * (1. + pan)).sqrt();
    let f_depart = 340. + 420. * borner(vitesse, 0., 1.);
    let f_fin = f_depart * 0.56;
    let mut s = if graine != 0 { graine } else { 0x51a7 };
    let mut bp1 = 0.;
    let mut bp2 = 0.;
    let mut phase_sub = 0.;
    let mut pcm = vec![0; (duree * 2) as usize];
    for i in 0..duree {
        let u = i as f32 / duree as f32;
        let env = (PI * u).sin() * (-u * 1.4).exp();
        let f = lerp_std(f_depart, f_fin, u);
        let c = borner(2. * (PI * f / FREQUENCE as f32).sin(), 0.01, 0.45);
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        let bruit = s as i32 as f32 * (1. / 2147483648.);
        bp1 += c * (bruit - bp1 - 0.35 * bp2);
        bp2 += c * bp1;
        phase_sub += 2. * PI * (115. - 38. * u) / FREQUENCE as f32;
        let grave = 0.14 * phase_sub.sin() * env * force;
        let souffle = 0.52 * bp1 * env * force;
        pcm[(2 * i) as usize] = (borner(grave + souffle * gain_g, -0.95, 0.95) * 32767.) as i16;
        pcm[(2 * i + 1) as usize] = (borner(grave + souffle * gain_d, -0.95, 0.95) * 32767.) as i16;
    }
    pcm
}

/// Lecture de la file par les bancs.
#[cfg(any(test, feature = "essais"))]
pub(super) mod essais {
    use super::*;

    /// Un ordre en attente, avec les champs de l'original pour les deux genres.
    #[derive(Clone, Copy, Debug, PartialEq)]
    pub struct OrdreReleve {
        pub effet: bool,
        pub spatial: bool,
        pub pan: f32,
        pub vitesse: f32,
        pub espace: Espace,
        pub son: u8,
        pub signal: u8,
        pub force: f32,
        pub retrait: f32,
        pub graine: u32,
        pub generation: u32,
    }
    impl Mixeur {
        /// Change de génération sans vider la file, comme une purge qui passe
        /// quand le fil de synthèse a déjà pris l'ordre.
        pub fn perimer(&self) {
            self.generation.fetch_add(1, SeqCst);
        }
        pub fn ordres(&self) -> Vec<OrdreReleve> {
            let neutre = OrdreReleve {
                effet: false,
                spatial: false,
                pan: 0.,
                vitesse: 0.,
                espace: Espace {
                    proche: 0.025,
                    lointain: 0.085,
                    humide: 0.28,
                    queue: 0.45,
                },
                son: timbre::LANCEMENT,
                signal: sequenceur::genre::CLIC,
                force: 1.,
                retrait: 0.,
                graine: 0,
                generation: 0,
            };
            let releve = |c: &Commande| match c.ordre {
                Ordre::Effet {
                    espace,
                    son,
                    force,
                    retrait,
                    graine,
                } => OrdreReleve {
                    effet: true,
                    espace,
                    son,
                    force,
                    retrait,
                    graine,
                    generation: c.generation,
                    ..neutre
                },
                Ordre::Jingle { signal, graine } => OrdreReleve {
                    signal,
                    graine,
                    generation: c.generation,
                    ..neutre
                },
                Ordre::Spatial {
                    pan,
                    vitesse,
                    force,
                    graine,
                } => OrdreReleve {
                    spatial: true,
                    pan,
                    vitesse,
                    force,
                    graine,
                    generation: c.generation,
                    ..neutre
                },
            };
            self.file().ordres.iter().map(releve).collect()
        }
    }
}
