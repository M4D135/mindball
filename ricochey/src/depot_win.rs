//! Sauvegardes sous Windows : les appels Win32 de `depot::win32`.
use crate::depot::win32::{self, Information};
use std::{
    ffi::{OsStr, OsString},
    os::windows::ffi::{OsStrExt, OsStringExt},
    path::{Path, PathBuf},
};
use windows::{
    Win32::{
        Foundation::{CloseHandle, ERROR_SUCCESS, HANDLE},
        Storage::FileSystem::{
            BY_HANDLE_FILE_INFORMATION, CreateFileW, CreateHardLinkW, DeleteFileW,
            FILE_CREATION_DISPOSITION, FILE_FLAGS_AND_ATTRIBUTES, FILE_SHARE_MODE,
            FlushFileBuffers, GetFileInformationByHandle, MOVE_FILE_FLAGS, MoveFileExW, ReadFile,
            WriteFile,
        },
        System::{
            Com::CoTaskMemFree,
            Registry::{
                HKEY, HKEY_CURRENT_USER, REG_OPTION_NON_VOLATILE, REG_ROUTINE_FLAGS, REG_SAM_FLAGS,
                REG_VALUE_TYPE, RegCloseKey, RegCreateKeyExW, RegGetValueW, RegSetValueExW,
            },
            SystemInformation::GetTickCount64,
            Threading::{CreateMutexW, GetCurrentProcessId, ReleaseMutex, WaitForSingleObject},
        },
        UI::Shell::{FOLDERID_LocalAppData, KF_FLAG_DEFAULT, SHGetKnownFolderPath},
    },
    core::{Error, PCWSTR},
};

#[derive(Clone, Copy, Debug, Default)]
pub struct Systeme;
pub type RepriseLocale = win32::RepriseLocale<Systeme>;
pub type DepotVoyageV3 = win32::DepotVoyageV3<Systeme>;

fn large(texte: impl AsRef<OsStr>) -> Vec<u16> {
    texte.as_ref().encode_wide().chain([0]).collect()
}
fn code(e: Error) -> u32 {
    e.code().0 as u32 & 0xffff
}
// SAFETY, pour tout le module : les chaînes larges sont terminées par zéro et
// vivent pendant l'appel, les poignées viennent d'un appel réussi.
impl win32::Systeme for Systeme {
    // Une HANDLE n'est pas Send ; les clés du registre passent par le même type.
    type Poignee = isize;
    fn ouvrir(
        &self,
        chemin: &Path,
        acces: u32,
        partage: u32,
        creation: u32,
        attributs: u32,
    ) -> Result<isize, u32> {
        let nom = large(chemin);
        unsafe {
            CreateFileW(
                PCWSTR(nom.as_ptr()),
                acces,
                FILE_SHARE_MODE(partage),
                None,
                FILE_CREATION_DISPOSITION(creation),
                FILE_FLAGS_AND_ATTRIBUTES(attributs),
                HANDLE::default(),
            )
        }
        .map(|h| h.0)
        .map_err(code)
    }
    fn fermer(&self, h: isize) {
        let _ = unsafe { CloseHandle(HANDLE(h)) };
    }
    fn information(&self, h: isize) -> Option<Information> {
        let mut i = BY_HANDLE_FILE_INFORMATION::default();
        unsafe { GetFileInformationByHandle(HANDLE(h), &mut i) }.ok()?;
        Some(Information {
            attributs: i.dwFileAttributes,
            volume: i.dwVolumeSerialNumber,
            taille_haute: i.nFileSizeHigh,
            taille_basse: i.nFileSizeLow,
            index_haut: i.nFileIndexHigh,
            index_bas: i.nFileIndexLow,
        })
    }
    fn lire(&self, h: isize, octets: &mut [u8]) -> Option<u32> {
        let mut n = 0;
        unsafe { ReadFile(HANDLE(h), Some(octets), Some(&mut n), None) }.ok()?;
        Some(n)
    }
    fn ecrire(&self, h: isize, octets: &[u8]) -> Option<u32> {
        let mut n = 0;
        unsafe { WriteFile(HANDLE(h), Some(octets), Some(&mut n), None) }.ok()?;
        Some(n)
    }
    fn vider(&self, h: isize) -> bool {
        unsafe { FlushFileBuffers(HANDLE(h)) }.is_ok()
    }
    fn deplacer(&self, de: &Path, vers: &Path, options: u32) -> bool {
        let (de, vers) = (large(de), large(vers));
        unsafe {
            MoveFileExW(
                PCWSTR(de.as_ptr()),
                PCWSTR(vers.as_ptr()),
                MOVE_FILE_FLAGS(options),
            )
        }
        .is_ok()
    }
    fn supprimer(&self, chemin: &Path) {
        let nom = large(chemin);
        let _ = unsafe { DeleteFileW(PCWSTR(nom.as_ptr())) };
    }
    fn lier(&self, lien: &Path, existant: &Path) -> Result<(), u32> {
        let (lien, existant) = (large(lien), large(existant));
        unsafe { CreateHardLinkW(PCWSTR(lien.as_ptr()), PCWSTR(existant.as_ptr()), None) }
            .map_err(code)
    }
    fn creer_verrou(&self, nom: &str) -> Option<isize> {
        let nom = large(nom);
        unsafe { CreateMutexW(None, false, PCWSTR(nom.as_ptr())) }
            .ok()
            .map(|h| h.0)
    }
    fn attendre(&self, h: isize, delai_ms: u32) -> u32 {
        unsafe { WaitForSingleObject(HANDLE(h), delai_ms) }.0
    }
    fn relacher(&self, h: isize) {
        let _ = unsafe { ReleaseMutex(HANDLE(h)) };
    }
    fn processus(&self) -> u32 {
        unsafe { GetCurrentProcessId() }
    }
    fn tic(&self) -> u64 {
        unsafe { GetTickCount64() }
    }
    fn donnees_locales(&self) -> Option<PathBuf> {
        let dossier = unsafe {
            SHGetKnownFolderPath(&FOLDERID_LocalAppData, KF_FLAG_DEFAULT, HANDLE::default())
        }
        .ok()?;
        if dossier.is_null() {
            return None;
        }
        // SAFETY : chaîne allouée par le Shell, copiée puis rendue une fois.
        unsafe {
            let chemin = OsString::from_wide(dossier.as_wide());
            CoTaskMemFree(Some(dossier.0.cast()));
            Some(chemin.into())
        }
    }
    fn lire_registre(&self, cle: &str, nom: &str, filtre: u32) -> Option<u32> {
        let (cle, nom) = (large(cle), large(nom));
        let (mut valeur, mut taille) = (0_u32, 4_u32);
        let resultat = unsafe {
            RegGetValueW(
                HKEY_CURRENT_USER,
                PCWSTR(cle.as_ptr()),
                PCWSTR(nom.as_ptr()),
                REG_ROUTINE_FLAGS(filtre),
                None,
                Some((&raw mut valeur).cast()),
                Some(&mut taille),
            )
        };
        (resultat == ERROR_SUCCESS).then_some(valeur)
    }
    fn creer_cle(&self, cle: &str, acces: u32) -> Option<isize> {
        let cle = large(cle);
        let mut h = HKEY::default();
        let resultat = unsafe {
            RegCreateKeyExW(
                HKEY_CURRENT_USER,
                PCWSTR(cle.as_ptr()),
                0,
                PCWSTR::null(),
                REG_OPTION_NON_VOLATILE,
                REG_SAM_FLAGS(acces),
                None,
                &mut h,
                None,
            )
        };
        (resultat == ERROR_SUCCESS).then_some(h.0)
    }
    fn ecrire_registre(&self, h: isize, nom: &str, genre: u32, valeur: u32) -> bool {
        let nom = large(nom);
        let resultat = unsafe {
            RegSetValueExW(
                HKEY(h),
                PCWSTR(nom.as_ptr()),
                0,
                REG_VALUE_TYPE(genre),
                Some(&valeur.to_ne_bytes()),
            )
        };
        resultat == ERROR_SUCCESS
    }
    fn fermer_cle(&self, h: isize) {
        let _ = unsafe { RegCloseKey(HKEY(h)) };
    }
}

// ControleDepotV3.cpp et la partie disque d'essaiReprise. À lancer sur un PC :
// cargo test ne fait que lier cet exécutable depuis le Mac.
#[cfg(test)]
mod tests {
    use super::*;
    use crate::{
        depot::win32::{FileReprise, LectureVoyage, ReprisesVoyage, destination_ferro2},
        reprise::{Point, Reprise},
        route_voyage::EtatV3,
    };
    use std::fs;
    struct Dossier(PathBuf);
    impl Dossier {
        fn neuf(nom: &str) -> Self {
            let d = std::env::temp_dir().join(format!("Ricochey-{nom}-{}", std::process::id()));
            fs::create_dir(&d).unwrap();
            Self(d)
        }
    }
    impl Drop for Dossier {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }
    #[test]
    fn capsules_concurrence_archive_et_corruption() {
        let d = Dossier::neuf("V3");
        let depot = || DepotVoyageV3::new(Systeme, d.0.clone());
        let (a, b) = (depot(), depot());
        let premier = Point::nouvelle(true, false, 0x0123_4567_89ab_cdef).unwrap();
        let neuf = Point {
            graine: 9,
            ..premier
        };
        let mut fin = premier;
        (fin.reprise.section, fin.reprise.tick, fin.reprise.vies) = (160, 150_000, 3);
        assert!(a.lire().etat == EtatV3::Absent && a.sauver(&premier, None));
        assert!(!b.sauver(&neuf, None) && a.sauver(&fin, Some(&premier)));
        assert!(!b.sauver(&fin, Some(&premier)));
        let v3 = d.0.join(crate::depot::VOYAGE_V3);
        let octets = fs::read(&v3).unwrap();
        let archive = a.archive(premier.graine);
        assert!(!a.renouveler(&fin, &neuf, false) && !archive.exists());
        fs::write(&archive, &octets).unwrap(); // mêmes octets, autre fichier
        assert!(!a.renouveler(&fin, &neuf, true) && fs::read(&v3).unwrap() == octets);
        fs::remove_file(&archive).unwrap();
        fs::hard_link(&v3, &archive).unwrap(); // panne après l'archive
        assert!(a.renouveler(&fin, &neuf, true));
        assert_eq!(fs::read(&archive).unwrap(), octets);
        assert_eq!(a.lire().point, Some(neuf));
        assert!(!b.renouveler(&fin, &premier, true));
        fs::write(&v3, "corrompu").unwrap();
        assert!(a.lire().etat == EtatV3::Invalide && !a.sauver(&premier, None));
        assert_eq!(fs::read(&v3).unwrap(), b"corrompu");
    }
    #[test]
    fn reprises_v1_et_v2() {
        let d = Dossier::neuf("reprise");
        let v1 = d.0.join("sous/Voyage-Prisme.sauve");
        let point = Reprise {
            section: 105,
            polarite: 1,
            score: 43210,
            vies: 3,
            tick: 8712,
            bouclier: true,
            bareme: 1,
        };
        let depot = RepriseLocale::new(Systeme, v1.clone(), 1);
        assert_eq!(depot.lire().statut, LectureVoyage::Absent);
        let mut file = FileReprise::ouvrir(depot.clone()).unwrap();
        assert!(file.proposer(point));
        file.fermer();
        assert!(!file.avertissement());
        assert_eq!(
            fs::read(&v1).unwrap(),
            b"RICOCHEY-PRISME/1\n105,1,43210,3,8712,1\n"
        );
        let suivant = Reprise {
            section: 106,
            ..point
        };
        assert!(depot.sauver(&suivant, Some(&point)) && !depot.sauver(&point, Some(&point)));
        let ferro = Reprise { bareme: 2, ..point };
        let mut files = ReprisesVoyage::ouvrir(&Systeme, &v1).unwrap();
        assert_eq!(files.initial().point, Some(suivant));
        assert!(files.proposer(ferro));
        files.fermer();
        let mut files = ReprisesVoyage::ouvrir(&Systeme, &v1).unwrap();
        assert_eq!(files.initial().point, Some(ferro));
        files.fermer();
        fs::write(destination_ferro2(&v1), "RICOCHEY-PRISME/1\n").unwrap();
        let files = ReprisesVoyage::ouvrir(&Systeme, &v1).unwrap();
        assert!(files.initial().protege() && files.avertissement() && !files.proposer(ferro));
        assert_eq!(depot.lire().point, Some(suivant));
    }
}
