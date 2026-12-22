//! RepriseVoyage.hpp, RepriseLootVol.hpp et FileVoyageV3.hpp de Voyage.
//! Le point décrit le sas d'entrée. Les effets temporaires n'y figurent pas.
use std::{
    collections::VecDeque,
    panic::{AssertUnwindSafe, catch_unwind},
    sync::{Arc, Condvar, Mutex},
    thread::{Builder, JoinHandle},
};
pub const SECTIONS: i32 = 160;
const V1: &str = "RICOCHEY-PRISME/1\n";
const V2: &str = "RICOCHEY-PRISME/2\n";
const V3: &str = "RICOCHEY-PRISME-LOOT/3\n";

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Reprise {
    pub section: i32,
    pub polarite: i32,
    pub score: i32,
    pub vies: i32,
    pub tick: i64,
    pub bouclier: bool,
    pub bareme: i32,
}
impl Default for Reprise {
    fn default() -> Self {
        Self {
            section: 0,
            polarite: 0,
            score: 0,
            vies: 5,
            tick: 0,
            bouclier: false,
            bareme: 1,
        }
    }
}

// Comme from_chars, refuser le signe +, les espaces et les suffixes.
fn champ<T: std::str::FromStr>(reste: &mut &str, sep: char) -> Option<T> {
    let (mot, fin) = reste.split_once(sep)?;
    if mot.starts_with('+') {
        return None;
    }
    *reste = fin;
    mot.parse().ok()
}
impl Reprise {
    pub fn valide(&self) -> bool {
        matches!(self.bareme, 1 | 2)
            && (0..=SECTIONS).contains(&self.section)
            && (-1..=1).contains(&self.polarite)
            && (0..=100_000_000).contains(&self.score)
            && (1..=9).contains(&self.vies)
            && (0..=1_000_000_000).contains(&self.tick)
    }
    pub fn encoder(self) -> Option<String> {
        self.valide().then(|| {
            format!(
                "{}{},{},{},{},{},{}\n",
                if self.bareme == 2 { V2 } else { V1 },
                self.section,
                self.polarite,
                self.score,
                self.vies,
                self.tick,
                u8::from(self.bouclier)
            )
        })
    }
    pub fn decoder(s: &str) -> Option<Self> {
        if s.len() > 120 {
            return None;
        }
        let (bareme, mut suite) = if let Some(r) = s.strip_prefix(V2) {
            (2, r)
        } else {
            (1, s.strip_prefix(V1)?)
        };
        let p = Self {
            section: champ(&mut suite, ',')?,
            polarite: champ(&mut suite, ',')?,
            score: champ(&mut suite, ',')?,
            vies: champ(&mut suite, ',')?,
            tick: champ(&mut suite, ',')?,
            bouclier: match champ::<i32>(&mut suite, '\n')? {
                0 => false,
                1 => true,
                _ => return None,
            },
            bareme,
        };
        (suite.is_empty() && p.valide()).then_some(p)
    }
}

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Point {
    pub reprise: Reprise,
    pub graine: u64,
    pub plan: u32,
}
impl Point {
    pub fn nouvelle(choisie: bool, existante: bool, graine: u64) -> Option<Self> {
        (choisie && !existante).then_some(Self {
            reprise: Reprise {
                bareme: 2,
                ..Default::default()
            },
            graine,
            plan: 2,
        })
    }
    pub fn encoder(self) -> Option<String> {
        if !matches!(self.plan, 1 | 2) || self.reprise.bareme != 2 {
            return None;
        }
        Some(format!(
            "{V3}{},{}\n{}",
            self.plan,
            self.graine,
            self.reprise.encoder()?
        ))
    }
    pub fn decoder(s: &str) -> Option<Self> {
        if s.len() > 180 {
            return None;
        }
        let mut suite = s.strip_prefix(V3)?;
        let plan = champ(&mut suite, ',')?;
        let graine = champ(&mut suite, '\n')?;
        if !matches!(plan, 1 | 2) || !suite.starts_with(V2) {
            return None;
        }
        Some(Self {
            reprise: Reprise::decoder(suite)?,
            graine,
            plan,
        })
    }
}

#[derive(Default)]
struct Etat {
    demandes: VecDeque<(Point, Option<Point>)>,
    fin: bool,
    echec: bool,
}
impl Etat {
    // Quand le disque échoue, la même file conserve la chaîne suspendue.
    // La tête en échec compte toujours dans la capacité, sans allocation.
    fn occupee(&self) -> bool {
        !self.echec && !self.demandes.is_empty()
    }
}
#[derive(Default)]
struct Partage {
    etat: Mutex<Etat>,
    reveil: Condvar,
    vide: Condvar,
}
pub struct File {
    partage: Arc<Partage>,
    travail: Option<JoinHandle<()>>,
}
impl File {
    pub fn ouvrir(
        mut sauver: impl FnMut(Point, Option<Point>) -> bool + Send + 'static,
    ) -> std::io::Result<Self> {
        let partage = Arc::new(Partage {
            etat: Mutex::new(Etat {
                demandes: VecDeque::with_capacity(SECTIONS as usize),
                ..Default::default()
            }),
            ..Default::default()
        });
        let file = partage.clone();
        let travail = Builder::new().name("Voyage V3".into()).spawn(move || {
            let mut etat = file.etat.lock().unwrap();
            loop {
                etat = file
                    .reveil
                    .wait_while(etat, |e| !e.fin && !e.occupee())
                    .unwrap();
                if !etat.occupee() {
                    return;
                }
                let (point, attendu) = etat.demandes[0];
                // Le dépôt travaille hors verrou. La tête reste comptée
                // dans la capacité tant que l'écriture n'est pas terminée.
                drop(etat);
                let ok = catch_unwind(AssertUnwindSafe(|| sauver(point, attendu))).unwrap_or(false);
                etat = file.etat.lock().unwrap();
                if ok {
                    etat.demandes.pop_front();
                } else {
                    etat.echec = true;
                }
                if !etat.occupee() {
                    file.vide.notify_all();
                }
            }
        })?;
        Ok(Self {
            partage,
            travail: Some(travail),
        })
    }
    pub fn proposer(&self, point: Point, attendu: Option<Point>) -> bool {
        self.ajouter(point, attendu, false)
    }
    /// Client C1. Si l'écriture s'est arrêtée, on accepte exclusivement
    /// les successeurs directs, sans réveiller le dépôt.
    pub fn proposer_en_vol(&self, point: Point, attendu: Option<Point>) -> bool {
        self.ajouter(point, attendu, true)
    }
    fn ajouter(&self, point: Point, attendu: Option<Point>, en_vol: bool) -> bool {
        let mut etat = self.partage.etat.lock().unwrap();
        if etat.fin || etat.demandes.len() >= SECTIONS as usize {
            return false;
        }
        if etat.echec {
            if !en_vol
                || etat
                    .demandes
                    .back()
                    .is_none_or(|(p, _)| Some(*p) != attendu)
            {
                return false;
            }
            etat.demandes.push_back((point, attendu));
            return true;
        }
        etat.demandes.push_back((point, attendu));
        drop(etat);
        self.partage.reveil.notify_one();
        true
    }
    pub fn retenter(&self) -> bool {
        let mut etat = self.partage.etat.lock().unwrap();
        if etat.fin || !etat.echec || etat.demandes.is_empty() {
            return false;
        }
        etat.echec = false;
        drop(etat);
        self.partage.reveil.notify_one();
        true
    }
    pub fn occupee(&self) -> bool {
        self.partage.etat.lock().unwrap().occupee()
    }
    pub fn erreur(&self) -> bool {
        self.partage.etat.lock().unwrap().echec
    }
    pub fn vider(&self) -> bool {
        let etat = self.partage.etat.lock().unwrap();
        let mut etat = self.partage.vide.wait_while(etat, |e| e.occupee()).unwrap();
        // Comme dans le client d'origine, vider acquitte et abandonne la
        // chaîne suspendue. La reprise repart alors du dernier point durable.
        etat.demandes.clear();
        !std::mem::take(&mut etat.echec)
    }
}
impl Drop for File {
    fn drop(&mut self) {
        self.partage.etat.lock().unwrap().fin = true;
        self.partage.reveil.notify_one();
        if let Some(travail) = self.travail.take() {
            let _ = travail.join();
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::mpsc::channel;
    fn point(i: i32) -> Point {
        let mut p = Point::nouvelle(true, false, u64::MAX).unwrap();
        p.reprise.section = i;
        p
    }
    #[test]
    fn formats_et_limites() {
        for section in 0..=SECTIONS {
            for plan in [1, 2] {
                let p = Point {
                    plan,
                    ..point(section)
                };
                assert_eq!(Point::decoder(&p.encoder().unwrap()), Some(p));
                for bareme in [1, 2] {
                    let r = Reprise {
                        bareme,
                        ..p.reprise
                    };
                    assert_eq!(Reprise::decoder(&r.encoder().unwrap()), Some(r));
                }
            }
        }
        let s = point(0).encoder().unwrap();
        for mal in [
            s.replace("/2", "/1"),
            s.replace("2,184", "+2,184"),
            s.replace("18446744073709551615", "18446744073709551616"),
            s.replace("0,0,0,5", "161,0,0,5"),
            s.replace(",5,", ",0,"),
            format!("{s}\n"),
        ] {
            assert!(Point::decoder(&mal).is_none());
        }
        assert!(!point(SECTIONS + 1).reprise.valide());
        assert!(Point::nouvelle(true, true, 42).is_none());
    }
    #[test]
    fn ordre_et_capacite() {
        let (entree, debut) = channel();
        let (signal, attente) = channel();
        let (tx, rx) = channel();
        let file = File::ouvrir(move |p, a| {
            if p == point(1) {
                entree.send(()).unwrap();
                attente.recv().unwrap();
            }
            tx.send((p, a)).unwrap();
            true
        })
        .unwrap();
        assert!(file.proposer(point(1), Some(point(0))));
        debut.recv().unwrap();
        for i in 2..=SECTIONS {
            assert!(file.proposer(point(i), Some(point(i - 1))));
        }
        assert!(!file.proposer(point(1), None));
        signal.send(()).unwrap();
        drop(file);
        assert!(
            rx.iter()
                .eq((1..=SECTIONS).map(|i| (point(i), Some(point(i - 1)))))
        );
    }
    #[test]
    fn panne_annule_la_suite() {
        let (signal, attente) = channel();
        let (tx, rx) = channel();
        let file = File::ouvrir(move |p, _| {
            tx.send(p).unwrap();
            if p == point(1) {
                attente.recv().unwrap();
                return false;
            }
            true
        })
        .unwrap();
        assert!(file.proposer(point(1), None));
        assert!(file.proposer(point(2), Some(point(1))));
        signal.send(()).unwrap();
        assert!(!file.vider());
        assert!(!file.erreur());
        assert!(file.proposer(point(3), None));
        assert!(file.vider());
        drop(file);
        assert!(rx.iter().eq([point(1), point(3)]));
    }
    fn attendre_panne(file: &File) {
        let e = file.partage.etat.lock().unwrap();
        let (e, attente) = file
            .partage
            .vide
            .wait_timeout_while(e, std::time::Duration::from_secs(5), |e| !e.echec)
            .unwrap();
        assert!(!attente.timed_out() && e.echec && !e.occupee());
    }
    #[test]
    fn reessai_c1_avec_et_sans_conflit() {
        for concurrent in [false, true] {
            let disque = Arc::new(Mutex::new(point(0)));
            let depot = disque.clone();
            let (signal, attente) = channel();
            let (tx, rx) = channel();
            let mut premier = true;
            let file = File::ouvrir(move |p, a| {
                tx.send((p, a)).unwrap();
                if std::mem::take(&mut premier) {
                    attente.recv().unwrap();
                    return false;
                }
                let mut dernier = depot.lock().unwrap();
                if Some(*dernier) != a {
                    return false;
                }
                *dernier = p;
                true
            })
            .unwrap();
            assert!(!file.retenter());
            for i in 1..=3 {
                assert!(file.proposer(point(i), Some(point(i - 1))));
            }
            assert!(file.occupee());
            signal.send(()).unwrap();
            attendre_panne(&file);
            assert!(!file.proposer_en_vol(point(4), Some(point(1))));
            assert!(!file.proposer_en_vol(point(4), None));
            assert!(file.proposer_en_vol(point(4), Some(point(3))));
            assert!(!file.occupee() && file.erreur());
            if concurrent {
                *disque.lock().unwrap() = point(5);
            }
            assert!(file.retenter());
            assert_eq!(file.vider(), !concurrent);
            assert!(!file.retenter());
            drop(file);
            let ordre = if concurrent {
                vec![1, 1]
            } else {
                vec![1, 1, 2, 3, 4]
            };
            assert!(
                rx.iter()
                    .eq(ordre.into_iter().map(|i| (point(i), Some(point(i - 1)))))
            );
            assert_eq!(
                *disque.lock().unwrap(),
                point(if concurrent { 5 } else { 4 })
            );
        }
    }
    #[test]
    fn capacite_suspendue_et_fermeture_sans_relance() {
        let (tx, rx) = channel();
        let file = File::ouvrir(move |p, _| {
            tx.send(p).unwrap();
            false
        })
        .unwrap();
        assert!(file.proposer(point(1), None));
        attendre_panne(&file);
        for i in 2..=SECTIONS {
            assert!(file.proposer_en_vol(point(i), Some(point(i - 1))));
        }
        assert!(!file.proposer_en_vol(point(0), Some(point(SECTIONS))));
        drop(file);
        assert!(rx.iter().eq([point(1)]));
    }
}

// Contrat de transition pour les hôtes Voyage. Les données de sauvegarde
// restent dans un tampon de taille fixe et ne traversent jamais un allocateur.
mod liaison {
    use super::*;
    fn ecrire(contenu: Option<String>, sortie: &mut [u8; 180]) -> usize {
        let Some(s) = contenu else {
            return 0;
        };
        sortie[..s.len()].copy_from_slice(s.as_bytes());
        s.len()
    }
    fn lire(entree: &[u8; 180], taille: usize) -> Option<&str> {
        std::str::from_utf8(entree.get(..taille)?).ok()
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_reprise_encoder(p: &Reprise, s: &mut [u8; 180]) -> usize {
        ecrire(p.encoder(), s)
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_reprise_decoder(s: &[u8; 180], n: usize, p: &mut Reprise) -> bool {
        let Some(r) = lire(s, n).and_then(Reprise::decoder) else {
            return false;
        };
        *p = r;
        true
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_point_encoder(p: &Point, s: &mut [u8; 180]) -> usize {
        ecrire(p.encoder(), s)
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_point_decoder(s: &[u8; 180], n: usize, p: &mut Point) -> bool {
        let Some(r) = lire(s, n).and_then(Point::decoder) else {
            return false;
        };
        *p = r;
        true
    }
    type Sauver = extern "C" fn(usize, &Point, Option<&Point>) -> bool;
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_file_ouvrir(contexte: usize, appel: Sauver) -> *mut File {
        match File::ouvrir(move |point, attendu| appel(contexte, &point, attendu.as_ref())) {
            Ok(f) => Box::into_raw(Box::new(f)),
            Err(_) => std::ptr::null_mut(),
        }
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_file_proposer(file: &File, p: &Point, a: Option<&Point>) -> bool {
        file.proposer(*p, a.copied())
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_file_proposer_en_vol(file: &File, p: &Point, a: Option<&Point>) -> bool {
        file.proposer_en_vol(*p, a.copied())
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_file_retenter(file: &File) -> bool {
        file.retenter()
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_file_occupee(file: &File) -> bool {
        file.occupee()
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_file_vider(file: &File) -> bool {
        file.vider()
    }
    #[unsafe(no_mangle)]
    extern "C" fn ricochey_file_erreur(file: &File) -> bool {
        file.erreur()
    }
    #[unsafe(no_mangle)]
    unsafe extern "C" fn ricochey_file_fermer(file: *mut File) {
        // L'unique propriétaire C++ ferme la file avant de libérer le dépôt.
        if !file.is_null() {
            unsafe { drop(Box::from_raw(file)) };
        }
    }
}
