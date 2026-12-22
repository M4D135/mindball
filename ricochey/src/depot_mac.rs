//! Sauvegardes du Mac (Sauvegarde.mm). Les fichiers passent par Foundation,
//! comme dans l'original : c'est elle qui fixe les octets du plist, les
//! remplacements atomiques et les droits.
use crate::{
    depot::{
        Lecture, SCORES, Suite, VOYAGE_V1, VOYAGE_V2, VOYAGE_V3, archive, renouvelable, suite_mac,
    },
    progression::Progression,
    reglages::Reglages,
    reprise::{Point, Reprise},
};
use objc2::{
    rc::{Retained, autoreleasepool},
    runtime::{AnyClass, AnyObject},
};
use objc2_foundation::{
    NSData, NSDataReadingOptions, NSDataWritingOptions, NSDictionary, NSFileManager, NSFileSize,
    NSNumber, NSPropertyListFormat, NSPropertyListMutabilityOptions, NSPropertyListSerialization,
    NSString, ns_string,
};
use std::{
    ffi::{CStr, OsStr, c_char},
    fs::{self, File, OpenOptions},
    io::ErrorKind,
    os::{
        fd::AsRawFd,
        unix::{
            ffi::OsStrExt,
            fs::{MetadataExt, OpenOptionsExt},
        },
    },
    path::{Path, PathBuf},
    ptr,
};

const O_DIRECTORY: i32 = 0x0010_0000;
const TAILLE_MAX: usize = 16384;
unsafe extern "C" {
    // File::sync_all demande F_FULLFSYNC, l'original un simple fsync.
    safe fn fsync(fd: i32) -> i32;
    #[link_name = "OBJC_CLASS_$_NSConstantIntegerNumber"]
    static CLASSE_CONSTANTE: AnyClass;
}

// Le littéral @1 que clang place dans le binaire. Il ne se confond pas, dans
// le plist, avec un NSNumber créé pendant l'exécution : avec numberWithInt,
// « Version » et une difficulté de 1 partageraient le même objet et le
// fichier perdrait quatre octets.
#[repr(C)]
struct NombreConstant {
    classe: *const AnyClass,
    genre: *const c_char,
    valeur: i64,
}
// SAFETY : objet immuable, sans compteur de références.
unsafe impl Sync for NombreConstant {}
static UN: NombreConstant = NombreConstant {
    classe: &raw const CLASSE_CONSTANTE,
    genre: c"i".as_ptr(),
    valeur: 1,
};
fn un() -> &'static NSNumber {
    // SAFETY : disposition fixée par clang depuis macOS 11.
    unsafe { &*(&raw const UN).cast() }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Options {
    pub son: bool,
    pub musique: bool,
    pub confort: bool,
    pub palette: bool,
    pub grand_hud: bool,
    pub portrait: bool,
    pub plein_ecran: bool,
    pub difficulte: i32,
    pub croisiere_rapide: bool,
}
impl Default for Options {
    fn default() -> Self {
        Self {
            son: true,
            musique: true,
            confort: false,
            palette: false,
            grand_hud: false,
            portrait: false,
            plein_ecran: false,
            difficulte: 1,
            croisiere_rapide: false,
        }
    }
}

/// Un fichier présent mais illisible. Il n'est jamais remplacé.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Illisible;

/// Profil.plist et, dans le même dossier, les scores et les Voyages.
#[derive(Clone, Debug, Default)]
pub struct Profil {
    chemin: String,
    pub progression: Progression,
    pub records_ferro: Progression,
    pub options: Options,
    interdit: bool,
    records_interdits: bool,
}

// Verrou sur le dossier lui-même : aucune entrée à créer ni à supprimer.
struct Verrou(File);
impl Verrou {
    fn prendre(dossier: &Path) -> Option<Self> {
        let f = OpenOptions::new()
            .read(true)
            .custom_flags(O_DIRECTORY)
            .open(dossier)
            .ok()?;
        f.try_lock().ok()?;
        Some(Self(f))
    }
    fn vider(&self) -> bool {
        fsync(self.0.as_raw_fd()) == 0
    }
}

// Représentation du système de fichiers. NSString lève une exception pour
// une chaîne vide, d'où le contrôle.
fn chemin(nom: &NSString) -> PathBuf {
    if nom.length() == 0 {
        return PathBuf::new();
    }
    // SAFETY : la chaîne C vit au moins jusqu'à la fin du pool courant.
    let c = unsafe { CStr::from_ptr(nom.fileSystemRepresentation().as_ptr()) };
    OsStr::from_bytes(c.to_bytes()).into()
}
fn existe(nom: &NSString) -> bool {
    NSFileManager::defaultManager().fileExistsAtPath(nom)
}
// Taille de l'entrée elle-même : celle du lien pour un lien symbolique.
fn taille(nom: &NSString) -> Option<u64> {
    let attributs = NSFileManager::defaultManager()
        .attributesOfItemAtPath_error(nom)
        .ok()?;
    // SAFETY : constante de Foundation, toujours initialisée.
    let n = attributs.objectForKey(unsafe { NSFileSize })?;
    Some(n.downcast_ref::<NSNumber>()?.unsignedLongLongValue())
}
fn octets(nom: &NSString) -> Option<Vec<u8>> {
    NSData::dataWithContentsOfFile_options_error(nom, NSDataReadingOptions(0))
        .ok()
        .map(|d| d.to_vec())
}
fn creer_dossier(nom: &NSString) -> bool {
    // SAFETY : aucun attribut n'est fourni.
    unsafe {
        NSFileManager::defaultManager()
            .createDirectoryAtPath_withIntermediateDirectories_attributes_error(nom, true, None)
    }
    .is_ok()
}
fn ecrire(nom: &NSString, octets: &[u8], options: NSDataWritingOptions) -> bool {
    NSData::with_bytes(octets)
        .writeToFile_options_error(nom, options)
        .is_ok()
}
fn lire_reprise(nom: &NSString, bareme: i32) -> Result<Option<Reprise>, Illisible> {
    if !existe(nom) {
        return Ok(None);
    }
    if taille(nom).is_none_or(|n| n > 120) {
        return Err(Illisible);
    }
    octets(nom)
        .and_then(|o| Reprise::decoder(std::str::from_utf8(&o).ok()?))
        .filter(|r| r.bareme == bareme)
        .map(Some)
        .ok_or(Illisible)
}
fn nombre(d: &NSDictionary, cle: &NSString) -> Option<isize> {
    Some(
        d.objectForKey(cle)?
            .downcast_ref::<NSNumber>()?
            .integerValue(),
    )
}
fn dictionnaire<const N: usize>(
    paires: [(&NSString, &AnyObject); N],
) -> Retained<NSDictionary<NSString, AnyObject>> {
    NSDictionary::from_slices(&paires.map(|p| p.0), &paires.map(|p| p.1))
}

impl Profil {
    /// `chemin` est celui du plist. Un chemin vide ne lit et n'écrit rien.
    pub fn new(chemin: String) -> Self {
        Self {
            chemin,
            ..Default::default()
        }
    }
    pub fn destination(&self) -> &str {
        &self.chemin
    }
    /// Le profil n'a pas pu être lu : il ne sera plus écrit.
    pub fn corrompu(&self) -> bool {
        self.interdit
    }
    fn nom(&self) -> Option<Retained<NSString>> {
        (!self.chemin.is_empty()).then(|| NSString::from_str(&self.chemin))
    }
    fn voisin(&self, fichier: &str) -> Option<Retained<NSString>> {
        Some(
            self.nom()?
                .stringByDeletingLastPathComponent()
                .stringByAppendingPathComponent(&NSString::from_str(fichier)),
        )
    }

    /// L'absence de sauvegarde est normale. Faux si le fichier est illisible.
    pub fn lire(&mut self, reglages: &mut Reglages) -> bool {
        autoreleasepool(|_| {
            let Some(nom) = self.nom().filter(|n| existe(n)) else {
                return true;
            };
            let Some(options) = self.lire_plist(&nom, reglages) else {
                self.interdit = true;
                return false;
            };
            self.options = options;
            true
        })
    }
    fn lire_plist(&mut self, nom: &NSString, reglages: &mut Reglages) -> Option<Options> {
        let octets =
            NSData::dataWithContentsOfFile_options_error(nom, NSDataReadingOptions(0)).ok()?;
        if octets.length() > TAILLE_MAX {
            return None;
        }
        // SAFETY : le format lu n'est pas demandé.
        let plist = unsafe {
            NSPropertyListSerialization::propertyListWithData_options_format_error(
                &octets,
                NSPropertyListMutabilityOptions(0),
                ptr::null_mut(),
            )
        }
        .ok()?;
        let d = plist.downcast_ref::<NSDictionary>()?;
        if nombre(d, ns_string!("Version"))? != 1 {
            return None;
        }
        let texte = d.objectForKey(ns_string!("Progression"))?;
        let texte = texte.downcast_ref::<NSString>()?.UTF8String();
        let options = d.objectForKey(ns_string!("Options"))?;
        let options = options.downcast_ref::<NSDictionary>()?;
        if texte.is_null() {
            return None;
        }
        // SAFETY : chaîne C non nulle, valable jusqu'à la fin du pool. Comme
        // dans l'original, un caractère nul arrête la lecture.
        let texte = unsafe { CStr::from_ptr(texte) };
        if !self.progression.decoder(texte.to_bytes(), reglages) {
            return None;
        }
        // La conversion en int de l'original ne garde que les 32 bits bas.
        let lire = |cle, defaut| nombre(options, cle).map_or(defaut, |n| n as i32);
        Some(Options {
            son: lire(ns_string!("Son"), 1) != 0,
            musique: lire(ns_string!("Musique"), 1) != 0,
            confort: lire(ns_string!("Confort"), 0) != 0,
            palette: lire(ns_string!("Palette"), 0) != 0,
            grand_hud: lire(ns_string!("GrandHUD"), 0) != 0,
            portrait: lire(ns_string!("Portrait"), 0) != 0,
            plein_ecran: lire(ns_string!("PleinEcran"), 0) != 0,
            difficulte: lire(ns_string!("Difficulte"), 1).clamp(0, 2),
            croisiere_rapide: lire(ns_string!("CroisiereRapide"), 0) == 1,
        })
    }
    pub fn sauver(&self, reglages: &Reglages) -> bool {
        if self.interdit {
            return false;
        }
        autoreleasepool(|_| {
            let Some(nom) = self.nom() else {
                return false;
            };
            if !creer_dossier(&nom.stringByDeletingLastPathComponent()) {
                return false;
            }
            let o = &self.options;
            let b = |v| NSNumber::numberWithBool(v);
            let options = dictionnaire([
                (ns_string!("Son"), &b(o.son)),
                (ns_string!("Musique"), &b(o.musique)),
                (ns_string!("Confort"), &b(o.confort)),
                (ns_string!("Palette"), &b(o.palette)),
                (ns_string!("GrandHUD"), &b(o.grand_hud)),
                (ns_string!("Portrait"), &b(o.portrait)),
                (ns_string!("PleinEcran"), &b(o.plein_ecran)),
                (
                    ns_string!("Difficulte"),
                    &NSNumber::numberWithInt(o.difficulte),
                ),
                (ns_string!("CroisiereRapide"), &b(o.croisiere_rapide)),
            ]);
            let texte = NSString::from_str(&self.progression.encoder(reglages));
            let plist = dictionnaire([
                (ns_string!("Version"), un()),
                (ns_string!("Progression"), &texte),
                (ns_string!("Options"), &options),
            ]);
            // SAFETY : nombres, chaînes et dictionnaires seulement.
            unsafe {
                NSPropertyListSerialization::dataWithPropertyList_format_options_error(
                    &plist,
                    NSPropertyListFormat::BinaryFormat_v1_0,
                    0,
                )
            }
            .is_ok_and(|d| {
                d.writeToFile_options_error(&nom, NSDataWritingOptions::Atomic)
                    .is_ok()
            })
        })
    }

    /// Records du barème FERRO, dans un fichier à part : une ancienne version
    /// du jeu ouvre toujours son profil sans les convertir ni les perdre.
    pub fn lire_records(&mut self) -> bool {
        if self.records_interdits {
            return false;
        }
        autoreleasepool(|_| {
            let Some(nom) = self.voisin(SCORES).filter(|n| existe(n)) else {
                return true;
            };
            let lu = taille(&nom)
                .filter(|&n| n <= TAILLE_MAX as u64)
                .and_then(|_| octets(&nom))
                .is_some_and(|o| {
                    o.strip_prefix(b"FERRO2\n").is_some_and(|texte| {
                        // Sans segment de réglages, ceux du profil restent.
                        !o.contains(&0)
                            && !texte.windows(5).any(|m| m == b"|SET:")
                            && self.records_ferro.decoder(texte, &mut Reglages::default())
                    })
                });
            self.records_interdits = !lu;
            lu
        })
    }
    pub fn sauver_records(&self) -> bool {
        if self.interdit || self.records_interdits {
            return false;
        }
        autoreleasepool(|_| {
            self.voisin(SCORES).is_some_and(|nom| {
                creer_dossier(&nom.stringByDeletingLastPathComponent())
                    && ecrire(
                        &nom,
                        format!("FERRO2\n{}", self.records_ferro.encoder_records()).as_bytes(),
                        NSDataWritingOptions::Atomic,
                    )
            })
        })
    }

    fn nom_voyage(&self, bareme: i32) -> Option<Retained<NSString>> {
        self.voisin(if bareme == 2 { VOYAGE_V2 } else { VOYAGE_V1 })
    }
    /// Le V2 l'emporte sur le V1. S'il est illisible, le V1 n'est pas lu.
    pub fn lire_voyage(&self) -> Result<Option<Reprise>, Illisible> {
        autoreleasepool(|_| {
            for bareme in [2, 1] {
                let Some(nom) = self.nom_voyage(bareme) else {
                    continue;
                };
                if let Some(r) = lire_reprise(&nom, bareme)? {
                    return Ok(Some(r));
                }
            }
            Ok(None)
        })
    }
    pub fn sauver_voyage(&self, r: &Reprise) -> bool {
        autoreleasepool(|_| {
            self.nom_voyage(r.bareme).is_some_and(|nom| {
                lire_reprise(&nom, r.bareme).is_ok()
                    && creer_dossier(&nom.stringByDeletingLastPathComponent())
                    && r.encoder()
                        .is_some_and(|s| ecrire(&nom, s.as_bytes(), NSDataWritingOptions::Atomic))
            })
        })
    }

    /// Voyage avec capsules.
    pub fn lire_v3(&self) -> Lecture {
        autoreleasepool(|_| {
            self.voisin(VOYAGE_V3)
                .map_or(Lecture::INVALIDE, |nom| lire_v3(&nom))
        })
    }
    pub fn sauver_v3(&self, p: &Point) -> bool {
        autoreleasepool(|_| {
            let (Some(nom), Some(octets)) = (self.voisin(VOYAGE_V3), p.encoder()) else {
                return false;
            };
            let dossier = nom.stringByDeletingLastPathComponent();
            if !creer_dossier(&dossier) {
                return false;
            }
            let Some(_verrou) = Verrou::prendre(&chemin(&dossier)) else {
                return false;
            };
            let options = match suite_mac(&lire_v3(&nom), p) {
                Suite::Refuser => return false,
                Suite::Garder => return true,
                Suite::Creer => NSDataWritingOptions::WithoutOverwriting,
                Suite::Remplacer => NSDataWritingOptions::Atomic,
            };
            ecrire(&nom, octets.as_bytes(), options)
        })
    }
    /// Archive la partie terminée, puis pose le départ de la suivante. Une
    /// panne laisse soit les deux liens vers l'ancienne partie, soit
    /// l'archive et le nouveau départ.
    pub fn renouveler_v3(&self, termine: &Point, neuf: &Point) -> bool {
        if !renouvelable(termine, neuf) {
            return false;
        }
        autoreleasepool(|_| {
            let (Some(nom), Some(octets)) = (self.voisin(VOYAGE_V3), neuf.encoder()) else {
                return false;
            };
            let dossier = nom.stringByDeletingLastPathComponent();
            let Some(verrou) = Verrou::prendre(&chemin(&dossier)) else {
                return false;
            };
            if lire_v3(&nom).point.as_ref() != Some(termine) {
                return false;
            }
            let archive = dossier
                .stringByAppendingPathComponent(&NSString::from_str(&archive(termine.graine)));
            // L'entrée d'archive précède le remplacement sur le disque.
            archiver(&chemin(&nom), &chemin(&archive))
                && verrou.vider()
                && ecrire(&nom, octets.as_bytes(), NSDataWritingOptions::Atomic)
        })
    }
}
fn lire_v3(nom: &NSString) -> Lecture {
    match fs::symlink_metadata(chemin(nom)) {
        Err(e) if e.kind() == ErrorKind::NotFound => Lecture::ABSENTE,
        Ok(m) if m.is_file() && (1..=180).contains(&m.len()) => {
            octets(nom).map_or(Lecture::INVALIDE, |o| Lecture::decoder(&o))
        }
        _ => Lecture::INVALIDE,
    }
}
// Un lien dur conserve les octets exacts et ne remplace jamais une archive.
// Celle d'un essai interrompu ne sert que si elle est encore le même fichier.
fn archiver(source: &Path, cible: &Path) -> bool {
    match fs::hard_link(source, cible) {
        Ok(()) => true,
        Err(e) if e.kind() == ErrorKind::AlreadyExists => {
            fs::symlink_metadata(source).is_ok_and(|a| {
                fs::symlink_metadata(cible)
                    .is_ok_and(|b| b.is_file() && (a.dev(), a.ino()) == (b.dev(), b.ino()))
            })
        }
        Err(_) => false,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{modes::Mode, route_voyage::EtatV3};
    struct Dossier(PathBuf);
    impl Dossier {
        fn neuf(nom: &str) -> Self {
            let d = std::env::temp_dir().join(format!("ricochey-{nom}-{}", std::process::id()));
            fs::create_dir(&d).unwrap();
            Self(d)
        }
        fn profil(&self) -> Profil {
            Profil::new(self.0.join("neuf/Profil.plist").to_str().unwrap().into())
        }
    }
    impl Drop for Dossier {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }
    #[test]
    fn profil_relu_puis_protege() {
        let d = Dossier::neuf("profil");
        let mut r = Reglages {
            effets: 0.37,
            ..Default::default()
        };
        let mut p = d.profil();
        assert!(p.lire(&mut r) && p.lire_records());
        p.progression.terminer_stage(Mode::EPISODE_1, 5, 4200);
        p.records_ferro.terminer_partie(Mode::INFINI, 55);
        p.options.difficulte = 2;
        assert!(p.sauver(&r) && p.sauver_records());
        let (mut q, mut lus) = (d.profil(), Reglages::default());
        assert!(q.lire(&mut lus) && q.lire_records());
        assert_eq!((lus, q.options), (r, p.options));
        assert_eq!(
            (&q.progression, &q.records_ferro),
            (&p.progression, &p.records_ferro)
        );
        fs::write(p.destination(), "incomplet").unwrap();
        assert!(!q.lire(&mut lus) && q.corrompu() && !q.sauver(&lus));
        assert_eq!(fs::read(p.destination()).unwrap(), b"incomplet");
    }
    #[test]
    fn voyage_termine_archive_sans_ecraser() {
        let d = Dossier::neuf("voyage");
        let p = d.profil();
        let depart = Point::nouvelle(true, false, 7).unwrap();
        let neuf = Point {
            graine: 8,
            ..depart
        };
        let mut fin = depart;
        fin.reprise.section = 160;
        assert!(p.sauver_v3(&depart) && !p.sauver_v3(&neuf) && p.sauver_v3(&fin));
        let archive = d.0.join("neuf").join(archive(7));
        fs::write(&archive, fin.encoder().unwrap()).unwrap();
        assert!(!p.renouveler_v3(&fin, &neuf));
        fs::remove_file(&archive).unwrap();
        assert!(p.renouveler_v3(&fin, &neuf));
        assert_eq!(
            fs::read_to_string(&archive).unwrap(),
            fin.encoder().unwrap()
        );
        assert_eq!(
            (p.lire_v3().etat, p.lire_v3().point),
            (EtatV3::Actif, Some(neuf))
        );
    }
}
