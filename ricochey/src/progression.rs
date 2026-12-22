//! Profil et scores : records des épisodes, de l'infini et du défi du jour.
//! Texte compact v1 de Progression.inc. Les réglages du menu Options y sont
//! embarqués ; le C++ les garde dans des statiques, ils passent ici en paramètre.

pub const STAGES: usize = 50;
pub const SENSIBILITE_MIN: f32 = 0.25;
pub const SENSIBILITE_MAX: f32 = 2.;

/// Numéro de `ERicocheyRunMode`, de même forme que dans le catalogue des modes.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash)]
pub struct Mode(pub u8);
impl Mode {
    pub const EPISODE_1: Self = Self(0);
    pub const EPISODE_2: Self = Self(1);
    pub const EPISODE_3: Self = Self(2);
    pub const INFINI: Self = Self(3);
    pub const DEFI: Self = Self(4);
}
fn numero(mode: Mode) -> Option<usize> {
    (mode.0 < 3).then_some(usize::from(mode.0))
}

/// `FRicocheyUserSettings`.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Reglages {
    pub musique: f32,
    pub effets: f32,
    pub sensibilite: f32,
    /// 0 français, 1 anglais, 2 espagnol.
    pub langue: i32,
}
impl Default for Reglages {
    fn default() -> Self {
        Self {
            musique: 1.,
            effets: 1.,
            sensibilite: 1.,
            langue: 0,
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
struct Episode {
    termines: i32,
    meilleur: i32,
    stages: [i32; STAGES],
}
impl Default for Episode {
    fn default() -> Self {
        Self {
            termines: 0,
            meilleur: 0,
            stages: [0; STAGES],
        }
    }
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Progression {
    episodes: [Episode; 3],
    infini: i32,
    defi: i32,
}

// FMath::RoundToInt sur un float : l'ajout de 0,5 se fait en double.
fn arrondi(x: f32) -> i32 {
    (f64::from(x) + 0.5).floor() as i32
}

// Chiffres seulement, dix au plus, borné à i32. Les zéros de tête passent.
fn entier(mot: &[u8]) -> Option<i32> {
    if mot.is_empty() || mot.len() > 10 || !mot.iter().all(u8::is_ascii_digit) {
        return None;
    }
    let n = mot.iter().fold(0_i64, |n, c| n * 10 + i64::from(c - b'0'));
    i32::try_from(n).ok()
}
fn entiers<const N: usize>(liste: &[u8]) -> Option<[i32; N]> {
    let mut sortie = [0; N];
    let mut mots = liste.split(|&c| c == b',');
    for n in &mut sortie {
        *n = entier(mots.next()?)?;
    }
    mots.next().is_none().then_some(sortie)
}
fn episode(segment: &[u8], numero: u8) -> Option<Episode> {
    let nombres: [i32; STAGES + 2] =
        entiers(segment.strip_prefix(&[b'E', b'1' + numero, b':'])?)?;
    let mut e = Episode {
        termines: nombres[0],
        meilleur: nombres[1],
        ..Default::default()
    };
    e.stages.copy_from_slice(&nombres[2..]);
    (e.termines <= STAGES as i32).then_some(e)
}

impl Progression {
    /// Les réglages ne sont volontairement pas touchés.
    pub fn effacer(&mut self) {
        *self = Self::default();
    }
    pub fn stages_termines(&self, mode: Mode) -> i32 {
        numero(mode).map_or(0, |e| self.episodes[e].termines)
    }
    pub fn meilleur(&self, mode: Mode) -> i32 {
        match mode {
            Mode::INFINI => self.infini,
            Mode::DEFI => self.defi,
            _ => numero(mode).map_or(0, |e| self.episodes[e].meilleur),
        }
    }
    pub fn meilleur_stage(&self, mode: Mode, stage: i32) -> i32 {
        numero(mode).map_or(0, |e| self.episodes[e].stages[borner(stage)])
    }
    pub fn total_termines(&self) -> i32 {
        self.episodes.iter().map(|e| e.termines).sum()
    }
    /// Vrai si un record de stage ou d'épisode est battu.
    pub fn terminer_stage(&mut self, mode: Mode, stage: i32, score: i32) -> bool {
        let Some(e) = numero(mode) else {
            return self.terminer_partie(mode, score);
        };
        let score = score.max(0);
        let stage = borner(stage);
        let e = &mut self.episodes[e];
        let avance = battre(&mut e.termines, stage as i32 + 1);
        let record = battre(&mut e.stages[stage], score);
        battre(&mut e.meilleur, score) || record || avance
    }
    pub fn terminer_partie(&mut self, mode: Mode, score: i32) -> bool {
        let record = match mode {
            Mode::INFINI => &mut self.infini,
            Mode::DEFI => &mut self.defi,
            // Un mode hors catalogue ne garde aucun score.
            _ => match numero(mode) {
                Some(e) => &mut self.episodes[e].meilleur,
                None => return false,
            },
        };
        battre(record, score.max(0))
    }

    /// Les records seuls, sans le segment des réglages.
    pub fn encoder_records(&self) -> String {
        let mut s = String::from("v1");
        for (i, e) in self.episodes.iter().enumerate() {
            s += &format!("|E{}:{},{}", i + 1, e.termines, e.meilleur);
            for score in e.stages {
                s += &format!(",{score}");
            }
        }
        s + &format!("|INF:{}|DAY:{}", self.infini, self.defi)
    }
    pub fn encoder(&self, r: &Reglages) -> String {
        self.encoder_records()
            + &format!(
                "|SET:{},{},{},{}",
                arrondi(r.musique * 100.).clamp(0, 100),
                arrondi(r.effets * 100.).clamp(0, 100),
                arrondi(r.sensibilite * 100.).clamp(
                    arrondi(SENSIBILITE_MIN * 100.),
                    arrondi(SENSIBILITE_MAX * 100.)
                ),
                r.langue.clamp(0, 2)
            )
    }
    /// Un texte refusé ne change ni les records ni les réglages. Une
    /// sauvegarde sans segment SET garde les réglages courants ; un réglage
    /// hors bornes est ramené dans ses bornes au lieu d'être refusé.
    pub fn decoder(&mut self, texte: &[u8], reglages: &mut Reglages) -> bool {
        let Some((p, r)) = Self::analyser(texte) else {
            return false;
        };
        *self = p;
        if let Some([musique, effets, sensibilite, langue]) = r {
            *reglages = Reglages {
                musique: musique.clamp(0, 100) as f32 / 100.,
                effets: effets.clamp(0, 100) as f32 / 100.,
                sensibilite: (sensibilite as f32 / 100.).clamp(SENSIBILITE_MIN, SENSIBILITE_MAX),
                langue: langue.clamp(0, 2),
            };
        }
        true
    }
    fn analyser(texte: &[u8]) -> Option<(Self, Option<[i32; 4]>)> {
        let segments: Vec<_> = texte.split(|&c| c == b'|').collect();
        let (&[version, e1, e2, e3, infini, defi], reglages) = segments.split_first_chunk()?;
        if version != b"v1" {
            return None;
        }
        let p = Self {
            episodes: [episode(e1, 0)?, episode(e2, 1)?, episode(e3, 2)?],
            infini: entier(infini.strip_prefix(b"INF:")?)?,
            defi: entier(defi.strip_prefix(b"DAY:")?)?,
        };
        match reglages {
            [] => Some((p, None)),
            [r] => Some((p, Some(entiers(r.strip_prefix(b"SET:")?)?))),
            _ => None,
        }
    }
}
fn borner(stage: i32) -> usize {
    stage.clamp(0, STAGES as i32 - 1) as usize
}
fn battre(record: &mut i32, valeur: i32) -> bool {
    let battu = valeur > *record;
    if battu {
        *record = valeur;
    }
    battu
}

/// Stage proposé au retour dans un épisode (Profil.hpp).
pub fn stage_reprise(p: &Progression, mode: Mode) -> i32 {
    p.stages_termines(mode).clamp(0, STAGES as i32 - 1)
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn records_et_reglages() {
        let mut p = Progression::default();
        assert!(p.terminer_stage(Mode::EPISODE_1, 5, 4200));
        assert!(p.terminer_stage(Mode::EPISODE_1, 0, 120));
        assert!(!p.terminer_stage(Mode::EPISODE_1, 5, 100));
        assert!(p.terminer_stage(Mode::EPISODE_2, 900, -4));
        assert!(p.terminer_stage(Mode::INFINI, 3, 900));
        assert_eq!(stage_reprise(&p, Mode::EPISODE_1), 6);
        assert_eq!(stage_reprise(&p, Mode::EPISODE_2), 49);
        assert_eq!(p.total_termines(), 56);
        let r = Reglages {
            musique: 0.72,
            effets: 0.37,
            sensibilite: 1.55,
            langue: 2,
        };
        let (mut q, mut lus) = (Progression::default(), Reglages::default());
        assert!(q.decoder(p.encoder(&r).as_bytes(), &mut lus));
        assert_eq!((&q, lus), (&p, r));
        // Une ancienne sauvegarde sans SET conserve les réglages courants.
        assert!(q.decoder(p.encoder_records().as_bytes(), &mut lus));
        assert_eq!(lus, r);
    }
    #[test]
    fn refus_sans_effet() {
        let mut p = Progression::default();
        p.terminer_partie(Mode::DEFI, 7);
        let s = p.encoder(&Reglages::default());
        for mal in [
            String::new(),
            "v1|E1:incorrect".into(),
            s.replace("v1", "v2"),
            s.replace("E1:0,", "E1:51,"),
            s.replace("INF:0", "INF:+1"),
            s.replace("DAY:7", "DAY:2147483648"),
            s.replace("DAY:7", "DAY:00000000007"),
            s.replace(",0|E2", "|E2"),
            format!("{s}|"),
            format!("{s},1"),
        ] {
            let (mut q, mut r) = (p.clone(), Reglages::default());
            assert!(!q.decoder(mal.as_bytes(), &mut r), "{mal}");
            assert_eq!((q, r), (p.clone(), Reglages::default()));
        }
        let (mut q, mut r) = (p.clone(), Reglages::default());
        assert!(q.decoder(
            s.replace("SET:100,100,100,0", "SET:900,0,1,9").as_bytes(),
            &mut r
        ));
        assert_eq!(
            (r.musique, r.effets, r.sensibilite, r.langue),
            (1., 0., 0.25, 2)
        );
    }
}
