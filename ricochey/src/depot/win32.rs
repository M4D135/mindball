//! RepriseLocale.hpp, DepotVoyageV3.hpp et l'option de croisière de
//! Fenetre.cpp. Les appels Win32 passent par `Systeme` : `depot_win` les
//! branche sur Windows, les bancs du Mac sur un système d'essai qui les note.
use super::{
    Lecture, Suite, VOYAGE_V1, VOYAGE_V2, VOYAGE_V3, archive, renouvelable, suite_windows,
};
use crate::{
    reprise::{Point, Reprise},
    route_voyage::EtatV3,
};
use std::{
    io,
    path::{Path, PathBuf},
    sync::{Arc, Condvar, Mutex, MutexGuard, PoisonError},
    thread::{Builder, JoinHandle},
};

pub const GENERIC_READ: u32 = 0x8000_0000;
pub const GENERIC_WRITE: u32 = 0x4000_0000;
pub const FILE_READ_ATTRIBUTES: u32 = 0x80;
pub const FILE_SHARE_READ: u32 = 1;
pub const FILE_SHARE_WRITE: u32 = 2;
pub const FILE_SHARE_DELETE: u32 = 4;
pub const CREATE_NEW: u32 = 1;
pub const OPEN_EXISTING: u32 = 3;
pub const FILE_ATTRIBUTE_DIRECTORY: u32 = 0x10;
pub const FILE_ATTRIBUTE_NORMAL: u32 = 0x80;
pub const FILE_ATTRIBUTE_REPARSE_POINT: u32 = 0x400;
pub const FILE_FLAG_OPEN_REPARSE_POINT: u32 = 0x20_0000;
pub const MOVEFILE_REPLACE_EXISTING: u32 = 1;
pub const MOVEFILE_WRITE_THROUGH: u32 = 8;
pub const ERROR_FILE_NOT_FOUND: u32 = 2;
pub const ERROR_PATH_NOT_FOUND: u32 = 3;
pub const ERROR_FILE_EXISTS: u32 = 80;
pub const ERROR_ALREADY_EXISTS: u32 = 183;
pub const WAIT_OBJECT_0: u32 = 0;
pub const WAIT_ABANDONED: u32 = 0x80;
pub const KEY_SET_VALUE: u32 = 2;
pub const REG_DWORD: u32 = 4;
pub const RRF_RT_REG_DWORD: u32 = 0x10;

/// Clé de l'option de croisière, sous HKEY_CURRENT_USER.
pub const CLE_VITESSE: &str = "Software\\Estrasse\\Ricochey FERRO";
const CROISIERE: &str = "CroisiereRapide";
// Tous les exemplaires de la session partagent ces verrous.
const VERROU_REPRISE: &str = "Local\\Estrasse.RicocheyFERRO.RepriseVoyage.1";
const VERROU_V3: &str = "Local\\Estrasse.RicocheyFERRO.VoyageV3.1";
const PARTAGE: u32 = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;

/// Champs utiles de `BY_HANDLE_FILE_INFORMATION`.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Information {
    pub attributs: u32,
    pub volume: u32,
    pub taille_haute: u32,
    pub taille_basse: u32,
    pub index_haut: u32,
    pub index_bas: u32,
}
impl Information {
    fn regulier(&self) -> bool {
        self.attributs & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY) == 0
    }
    fn meme_fichier(&self, b: &Self) -> bool {
        (self.volume, self.index_haut, self.index_bas) == (b.volume, b.index_haut, b.index_bas)
    }
}

/// Une méthode par appel Win32, une erreur porte le code de GetLastError.
pub trait Systeme: Clone + Send + 'static {
    type Poignee: Copy;
    fn ouvrir(
        &self,
        chemin: &Path,
        acces: u32,
        partage: u32,
        creation: u32,
        attributs: u32,
    ) -> Result<Self::Poignee, u32>;
    fn fermer(&self, h: Self::Poignee);
    fn information(&self, h: Self::Poignee) -> Option<Information>;
    fn lire(&self, h: Self::Poignee, octets: &mut [u8]) -> Option<u32>;
    fn ecrire(&self, h: Self::Poignee, octets: &[u8]) -> Option<u32>;
    fn vider(&self, h: Self::Poignee) -> bool;
    fn deplacer(&self, de: &Path, vers: &Path, options: u32) -> bool;
    fn supprimer(&self, chemin: &Path);
    fn lier(&self, lien: &Path, existant: &Path) -> Result<(), u32>;
    fn creer_verrou(&self, nom: &str) -> Option<Self::Poignee>;
    fn attendre(&self, h: Self::Poignee, delai_ms: u32) -> u32;
    fn relacher(&self, h: Self::Poignee);
    fn processus(&self) -> u32;
    fn tic(&self) -> u64;
    /// %LOCALAPPDATA%, par SHGetKnownFolderPath.
    fn donnees_locales(&self) -> Option<PathBuf>;
    /// RegGetValueW sous HKEY_CURRENT_USER, limité à un REG_DWORD.
    fn lire_registre(&self, cle: &str, nom: &str, filtre: u32) -> Option<u32>;
    fn creer_cle(&self, cle: &str, acces: u32) -> Option<Self::Poignee>;
    fn ecrire_registre(&self, h: Self::Poignee, nom: &str, genre: u32, valeur: u32) -> bool;
    fn fermer_cle(&self, h: Self::Poignee);
}

struct Poignee<'a, S: Systeme>(&'a S, S::Poignee);
impl<S: Systeme> Drop for Poignee<'_, S> {
    fn drop(&mut self) {
        self.0.fermer(self.1);
    }
}
struct Verrou<'a, S: Systeme>(Poignee<'a, S>);
impl<'a, S: Systeme> Verrou<'a, S> {
    fn prendre(s: &'a S, nom: &str) -> Option<Self> {
        let h = Poignee(s, s.creer_verrou(nom)?);
        // Sans le verrou, seule la poignée se ferme.
        if !matches!(s.attendre(h.1, 3000), WAIT_OBJECT_0 | WAIT_ABANDONED) {
            return None;
        }
        Some(Self(h))
    }
}
impl<S: Systeme> Drop for Verrou<'_, S> {
    fn drop(&mut self) {
        self.0.0.relacher(self.0.1);
    }
}

// std::filesystem::create_directories refuse le chemin vide, pas create_dir_all.
fn creer_dossiers(dossier: &Path) -> bool {
    !dossier.as_os_str().is_empty() && std::fs::create_dir_all(dossier).is_ok()
}
fn absent(code: u32) -> bool {
    matches!(code, ERROR_FILE_NOT_FOUND | ERROR_PATH_NOT_FOUND)
}
/// Écrit un nouveau fichier dans le même dossier, puis remplace la cible.
/// Un fichier provisoire déjà présent fait échouer l'écriture et reste là.
fn remplacer<S: Systeme>(s: &S, cible: &Path, prefixe: &str, octets: &[u8]) -> bool {
    let Some(dossier) = cible.parent() else {
        return false;
    };
    if !creer_dossiers(dossier) {
        return false;
    }
    let provisoire = dossier.join(format!("{prefixe}{}-{}.tmp", s.processus(), s.tic()));
    let ecrit = {
        let Ok(h) = s.ouvrir(
            &provisoire,
            GENERIC_WRITE,
            0,
            CREATE_NEW,
            FILE_ATTRIBUTE_NORMAL,
        ) else {
            return false;
        };
        // La poignée se ferme avant toute suppression.
        let h = Poignee(s, h);
        s.ecrire(h.1, octets)
            .is_some_and(|n| n as usize == octets.len())
            && s.vider(h.1)
    };
    if ecrit
        && s.deplacer(
            &provisoire,
            cible,
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH,
        )
    {
        return true;
    }
    s.supprimer(&provisoire);
    false
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum LectureVoyage {
    #[default]
    Absent,
    Lisible,
    Illisible,
    Inaccessible,
}
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct EtatReprise {
    pub statut: LectureVoyage,
    pub point: Option<Reprise>,
}
impl EtatReprise {
    pub fn protege(&self) -> bool {
        matches!(
            self.statut,
            LectureVoyage::Illisible | LectureVoyage::Inaccessible
        )
    }
}
impl From<LectureVoyage> for EtatReprise {
    fn from(statut: LectureVoyage) -> Self {
        Self {
            statut,
            point: None,
        }
    }
}

/// Point de reprise V1 ou V2, selon le barème.
#[derive(Clone)]
pub struct RepriseLocale<S> {
    systeme: S,
    fichier: PathBuf,
    bareme: i32,
}
impl<S: Systeme> RepriseLocale<S> {
    pub fn new(systeme: S, fichier: PathBuf, bareme: i32) -> Self {
        Self {
            systeme,
            fichier,
            bareme,
        }
    }
    pub fn lire(&self) -> EtatReprise {
        use LectureVoyage::*;
        let s = &self.systeme;
        if self.fichier.as_os_str().is_empty() {
            return Inaccessible.into();
        }
        let h = match s.ouvrir(
            &self.fichier,
            GENERIC_READ,
            PARTAGE,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT,
        ) {
            Ok(h) => Poignee(s, h),
            Err(code) if absent(code) => return Absent.into(),
            Err(_) => return Inaccessible.into(),
        };
        let Some(info) = s.information(h.1) else {
            return Inaccessible.into();
        };
        if !info.regulier() || info.taille_haute != 0 || !(1..=120).contains(&info.taille_basse) {
            return Illisible.into();
        }
        let mut octets = [0; 121];
        let Some(n) = s.lire(h.1, &mut octets) else {
            return Inaccessible.into();
        };
        if n != info.taille_basse {
            return Illisible.into();
        }
        octets
            .get(..n as usize)
            .and_then(|o| std::str::from_utf8(o).ok())
            .and_then(Reprise::decoder)
            .filter(|r| r.bareme == self.bareme)
            .map_or(Illisible.into(), |r| EtatReprise {
                statut: Lisible,
                point: Some(r),
            })
    }
    /// Refuse d'écrire si le disque ne porte plus le point attendu.
    pub fn sauver(&self, point: &Reprise, attendu: Option<&Reprise>) -> bool {
        let Some(octets) = point.encoder() else {
            return false;
        };
        if self.fichier.as_os_str().is_empty() || point.bareme != self.bareme {
            return false;
        }
        let Some(_verrou) = Verrou::prendre(&self.systeme, VERROU_REPRISE) else {
            return false;
        };
        let precedent = self.lire();
        !precedent.protege()
            && precedent.point.as_ref() == attendu
            && remplacer(&self.systeme, &self.fichier, ".Voyage-", octets.as_bytes())
    }
}

#[derive(Default)]
struct Attente {
    prochain: Option<Reprise>,
    fin: bool,
    echec: bool,
}
#[derive(Default)]
struct Partage {
    etat: Mutex<Attente>,
    reveil: Condvar,
}
impl Partage {
    fn etat(&self) -> MutexGuard<'_, Attente> {
        self.etat.lock().unwrap_or_else(PoisonError::into_inner)
    }
}
/// Écrit les points V1 ou V2 hors du thread du jeu. Quand deux sas sont
/// franchis avant l'écriture, seul le dernier est gardé.
pub struct FileReprise {
    partage: Arc<Partage>,
    origine: EtatReprise,
    travail: Option<JoinHandle<()>>,
}
impl FileReprise {
    pub fn ouvrir<S: Systeme>(depot: RepriseLocale<S>) -> io::Result<Self> {
        let origine = depot.lire();
        let partage = Arc::new(Partage::default());
        partage.etat().echec = origine.protege();
        let file = partage.clone();
        let mut attendu = origine.point;
        let travail = Builder::new().name("Voyage".into()).spawn(move || {
            loop {
                let mut etat = file
                    .reveil
                    .wait_while(file.etat(), |e| !e.fin && e.prochain.is_none())
                    .unwrap_or_else(PoisonError::into_inner);
                // Un point déjà proposé est écrit même pendant la fermeture.
                let Some(p) = etat.prochain.take() else {
                    return;
                };
                drop(etat);
                let ok = depot.sauver(&p, attendu.as_ref());
                if ok {
                    attendu = Some(p);
                }
                file.etat().echec = !ok;
            }
        })?;
        Ok(Self {
            partage,
            origine,
            travail: Some(travail),
        })
    }
    pub fn initial(&self) -> &EtatReprise {
        &self.origine
    }
    pub fn avertissement(&self) -> bool {
        self.partage.etat().echec
    }
    pub fn proposer(&self, p: Reprise) -> bool {
        if !p.valide() || self.origine.protege() {
            return false;
        }
        {
            let mut etat = self.partage.etat();
            if etat.fin {
                return false;
            }
            etat.prochain = Some(p);
        }
        self.partage.reveil.notify_one();
        true
    }
    pub fn fermer(&mut self) {
        self.partage.etat().fin = true;
        self.partage.reveil.notify_one();
        if let Some(t) = self.travail.take() {
            let _ = t.join();
        }
    }
}
impl Drop for FileReprise {
    fn drop(&mut self) {
        self.fermer();
    }
}

/// Les deux barèmes, chacun dans son fichier. Le V2 l'emporte dès qu'il existe.
pub struct ReprisesVoyage {
    // Ordre de destruction du C++ : la file V2 se ferme la première.
    ferro: FileReprise,
    classique: FileReprise,
}
impl ReprisesVoyage {
    pub fn ouvrir<S: Systeme>(systeme: &S, destination: &Path) -> io::Result<Self> {
        let depot = |fichier, bareme| RepriseLocale::new(systeme.clone(), fichier, bareme);
        let classique = FileReprise::ouvrir(depot(destination.to_owned(), 1))?;
        let ferro = FileReprise::ouvrir(depot(destination_ferro2(destination), 2))?;
        Ok(Self { ferro, classique })
    }
    pub fn initial(&self) -> &EtatReprise {
        match self.ferro.initial().statut {
            LectureVoyage::Absent => self.classique.initial(),
            _ => self.ferro.initial(),
        }
    }
    pub fn avertissement(&self) -> bool {
        self.ferro.avertissement()
            || (self.ferro.initial().statut == LectureVoyage::Absent
                && self.classique.avertissement())
    }
    pub fn proposer(&self, p: Reprise) -> bool {
        match p.bareme {
            2 => self.ferro.proposer(p),
            1 => self.classique.proposer(p),
            _ => false,
        }
    }
    pub fn fermer(&mut self) {
        self.classique.fermer();
        self.ferro.fermer();
    }
}
pub fn destination_ferro2(classique: &Path) -> PathBuf {
    classique
        .parent()
        .map_or_else(PathBuf::new, |d| d.join(VOYAGE_V2))
}
/// Vide quand Windows ne donne pas de dossier : toute lecture est alors refusée.
pub fn destination_voyage(s: &impl Systeme) -> PathBuf {
    s.donnees_locales().map_or_else(PathBuf::new, |d| {
        d.join("Estrasse").join("Ricochey FERRO").join(VOYAGE_V1)
    })
}

/// Voyage avec capsules, dans le dossier du profil.
#[derive(Clone)]
pub struct DepotVoyageV3<S> {
    systeme: S,
    dossier: PathBuf,
}
impl<S: Systeme> DepotVoyageV3<S> {
    pub fn new(systeme: S, dossier: PathBuf) -> Self {
        Self { systeme, dossier }
    }
    fn fichier(&self) -> PathBuf {
        self.dossier.join(VOYAGE_V3)
    }
    pub fn archive(&self, graine: u64) -> PathBuf {
        self.dossier.join(archive(graine))
    }
    fn absente(&self) -> bool {
        self.dossier.as_os_str().is_empty()
    }
    pub fn lire(&self) -> Lecture {
        let s = &self.systeme;
        if self.absente() {
            return Lecture::INVALIDE;
        }
        // Sans partage en écriture, à la différence de V1 et V2.
        let h = match s.ouvrir(
            &self.fichier(),
            GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            OPEN_EXISTING,
            FILE_FLAG_OPEN_REPARSE_POINT,
        ) {
            Ok(h) => Poignee(s, h),
            Err(code) if absent(code) => return Lecture::ABSENTE,
            Err(_) => return Lecture::INVALIDE,
        };
        let Some(info) = s.information(h.1) else {
            return Lecture::INVALIDE;
        };
        if !info.regulier() || info.taille_haute != 0 || !(1..=180).contains(&info.taille_basse) {
            return Lecture::INVALIDE;
        }
        let mut octets = [0; 181];
        s.lire(h.1, &mut octets)
            .filter(|&n| n == info.taille_basse)
            .and_then(|n| octets.get(..n as usize))
            .map_or(Lecture::INVALIDE, Lecture::decoder)
    }
    pub fn sauver(&self, point: &Point, attendu: Option<&Point>) -> bool {
        let Some(octets) = point.encoder() else {
            return false;
        };
        if self.absente() {
            return false;
        }
        let Some(_verrou) = Verrou::prendre(&self.systeme, VERROU_V3) else {
            return false;
        };
        suite_windows(&self.lire(), point, attendu) != Suite::Refuser
            && self.remplacer(octets.as_bytes())
    }
    /// Archive la partie terminée, puis pose le départ de la suivante.
    pub fn renouveler(&self, attendu: &Point, neuf: &Point, confirme: bool) -> bool {
        if !confirme || self.absente() || !renouvelable(attendu, neuf) {
            return false;
        }
        let Some(octets) = neuf.encoder() else {
            return false;
        };
        let Some(_verrou) = Verrou::prendre(&self.systeme, VERROU_V3) else {
            return false;
        };
        let actuel = self.lire();
        if actuel.etat != EtatV3::Termine || actuel.point.as_ref() != Some(attendu) {
            return false;
        }
        // Un lien dur ne remplace jamais une archive. Celle d'un essai
        // interrompu ne sert que si elle est encore le même fichier.
        let (fichier, archive) = (self.fichier(), self.archive(attendu.graine));
        if let Err(code) = self.systeme.lier(&archive, &fichier)
            && (!matches!(code, ERROR_ALREADY_EXISTS | ERROR_FILE_EXISTS)
                || !self.meme(&fichier, &archive))
        {
            return false;
        }
        self.remplacer(octets.as_bytes())
    }
    fn remplacer(&self, octets: &[u8]) -> bool {
        remplacer(&self.systeme, &self.fichier(), ".Voyage3-", octets)
    }
    fn meme(&self, a: &Path, b: &Path) -> bool {
        let s = &self.systeme;
        let ouvrir = |chemin| {
            s.ouvrir(
                chemin,
                FILE_READ_ATTRIBUTES,
                PARTAGE,
                OPEN_EXISTING,
                FILE_FLAG_OPEN_REPARSE_POINT,
            )
            .map(|h| Poignee(s, h))
        };
        let (f, g) = (ouvrir(a), ouvrir(b));
        let (Ok(f), Ok(g)) = (&f, &g) else {
            return false;
        };
        let regulier = |h: &Poignee<S>| s.information(h.1).filter(Information::regulier);
        regulier(f).is_some_and(|x| regulier(g).is_some_and(|y| x.meme_fichier(&y)))
    }
}

/// Option « croisière rapide », au registre. Tant que le profil n'a pas été
/// lu, enregistrer réussit sans rien écrire.
pub struct Croisiere<S> {
    systeme: S,
    /// Les essais la remplacent par une clé temporaire.
    pub cle: String,
    pub rapide: bool,
    profil: bool,
}
impl<S: Systeme> Croisiere<S> {
    pub fn new(systeme: S) -> Self {
        Self {
            systeme,
            cle: CLE_VITESSE.into(),
            rapide: false,
            profil: false,
        }
    }
    /// Une valeur absente, d'un autre type ou différente de 1 donne la
    /// vitesse standard.
    pub fn lire(&mut self) {
        self.profil = true;
        self.rapide = self
            .systeme
            .lire_registre(&self.cle, CROISIERE, RRF_RT_REG_DWORD)
            == Some(1);
    }
    /// Écrit le choix. `rapide` ne change qu'à la demande de l'appelant.
    pub fn sauver(&self, rapide: bool) -> bool {
        if !self.profil {
            return true;
        }
        let s = &self.systeme;
        let Some(h) = s.creer_cle(&self.cle, KEY_SET_VALUE) else {
            return false;
        };
        let ok = s.ecrire_registre(h, CROISIERE, REG_DWORD, u32::from(rapide));
        s.fermer_cle(h);
        ok
    }
}
