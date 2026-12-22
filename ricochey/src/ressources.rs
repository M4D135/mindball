//! Préparation des ressources calculées, pour les paquets Mac et Windows.
//!
//! Reprend `moteur/{Masques.cpp,maillages.py,environnement.py}`, la partie
//! ressources de `construire.sh`, `windows/ressources.py` et l’outil WIC
//! `windows/PreparerSurfaces.cpp`. Les nuanceurs viennent de `ferro-nuanceurs`.
use std::{
    collections::BTreeSet,
    fs,
    io::{self, Write},
    path::{Path, PathBuf},
    process::{Command, Stdio},
    sync::atomic::{AtomicUsize, Ordering},
    time::Instant,
};

pub mod demi;
pub mod environnement;
mod image;
mod json;
pub mod maillages;

pub use image::masque;
use image::{Entete, Image};

/// Côté des surfaces livrées, en pixels.
pub const COTE: u32 = 512;
/// Matériaux × (couleur, relief).
const SURFACES: usize = 40;

type Resultat<T = ()> = Result<T, String>;

trait Contexte<T> {
    fn sur(self, chemin: &Path) -> Resultat<T>;
}
impl<T> Contexte<T> for io::Result<T> {
    fn sur(self, chemin: &Path) -> Resultat<T> {
        self.map_err(|e| format!("{}: {e}", chemin.display()))
    }
}

fn nom(chemin: &Path) -> Resultat<&str> {
    chemin
        .file_name()
        .and_then(|n| n.to_str())
        .ok_or_else(|| format!("{}: nom illisible", chemin.display()))
}

/// Contenu seul, sans les droits de la source.
fn copier(source: &Path, dest: &Path) -> Resultat {
    let octets = fs::read(source).sur(source)?;
    fs::write(dest, octets).sur(dest)
}

/// Fichiers dont le nom finit par l’un des suffixes, triés par chemin.
fn trouver(dossier: &Path, suffixes: &[&str]) -> Resultat<Vec<PathBuf>> {
    let mut fichiers = Vec::new();
    for entree in fs::read_dir(dossier).sur(dossier)? {
        let entree = entree.sur(dossier)?;
        let chemin = entree.path();
        let genre = entree.file_type().sur(&chemin)?;
        if genre.is_dir() {
            fichiers.extend(trouver(&chemin, suffixes)?);
        } else if genre.is_file()
            && nom(&chemin).is_ok_and(|n| suffixes.iter().any(|s| n.ends_with(s)))
        {
            fichiers.push(chemin);
        }
    }
    fichiers.sort();
    Ok(fichiers)
}

/// Applique `f` à chaque élément sur quatre fils au plus, résultats dans l’ordre.
fn ensemble<T: Sync, R: Send>(
    liste: &[T],
    f: impl Fn(&T) -> Resultat<R> + Sync,
) -> Resultat<Vec<R>> {
    let suivant = AtomicUsize::new(0);
    let fils = std::thread::available_parallelism().map_or(1, |n| n.get().min(4));
    let mut resultats = std::thread::scope(|s| {
        let equipe: Vec<_> = (0..fils)
            .map(|_| {
                s.spawn(|| {
                    let mut faits = Vec::new();
                    loop {
                        let i = suivant.fetch_add(1, Ordering::Relaxed);
                        let Some(element) = liste.get(i) else {
                            return faits;
                        };
                        faits.push((i, f(element)));
                    }
                })
            })
            .collect();
        let mut tous = Vec::new();
        for fil in equipe {
            tous.extend(fil.join().map_err(|_| "Fil de préparation interrompu")?);
        }
        Ok::<_, String>(tous)
    })?;
    resultats.sort_by_key(|(i, _)| *i);
    resultats.into_iter().map(|(_, r)| r).collect()
}

/// Les douze maillages, avec le même compte rendu que l’original.
pub fn maillages(origine: &Path, dest: &Path, journal: &mut impl Write) -> Resultat {
    fs::create_dir_all(dest).sur(dest)?;
    for forme in maillages::NOMS {
        let source = origine.join(format!("SM_Ricochey{forme}.glb"));
        let sommets = maillages::exporter(&fs::read(&source).sur(&source)?)
            .ok_or_else(|| format!("{}: GLB hors contrat", source.display()))?;
        let sortie = dest.join(format!("{forme}.sommets"));
        fs::write(&sortie, &sommets).sur(&sortie)?;
        writeln!(
            journal,
            "SM_Ricochey{forme} : {} triangles source",
            sommets.len() / maillages::TRIANGLE
        )
        .sur(&sortie)?;
    }
    Ok(())
}

pub fn environnement(sortie: &Path, journal: &mut impl Write) -> Resultat {
    let (octets, sommet) = environnement::panorama()?;
    fs::write(sortie, octets).sur(sortie)?;
    writeln!(
        journal,
        "Environnement procédural Ricochey : {} × {}, radiance maximale {sommet:.2}.",
        environnement::LARGEUR,
        environnement::HAUTEUR
    )
    .sur(sortie)
}

/// Un masque ORME. Une source illisible se comporte comme un fichier vide.
pub fn fichier_masque(source: &Path, dest: &Path) -> Resultat {
    let rgba = masque(&fs::read(source).unwrap_or_default(), COTE)?;
    fs::write(dest, rgba).map_err(|_| "Écriture ORME".into())
}

/// Vrai si `dest` n’est pas vide et date d’après toutes ses sources.
fn a_jour(dest: &Path, sources: &[&Path]) -> bool {
    let date = |p: &Path| fs::metadata(p).and_then(|m| Ok((m.len(), m.modified()?)));
    let Ok((taille, faite)) = date(dest) else {
        return false;
    };
    taille > 0
        && sources
            .iter()
            .all(|s| date(s).is_ok_and(|(_, source)| faite > source))
}

/// Dossier `Contents/Resources` du paquet Mac. `ferro` est `source/ferro`.
///
/// La réduction des couleurs et reliefs reste celle de `sips`, l’outil du
/// système employé par l’original.
pub fn preparer_mac(ferro: &Path, sortie: &Path, journal: &mut impl Write) -> Resultat {
    let surfaces = ferro.join("heritage/ressources/Surfaces");
    let textures = sortie.join("Surfaces");
    fs::create_dir_all(&textures).sur(&textures)?;
    for fichier in ["Ricochey.icns", "Pont-R01.jpg"] {
        copier(
            &ferro.join("ressources").join(fichier),
            &sortie.join(fichier),
        )?;
    }
    // Aucun titre ancien ne doit rester quand le dossier existait déjà.
    for ancien in ["ricochey_title_wide.png", "ricochey_title_portrait.png"] {
        let ancien = sortie.join(ancien);
        if ancien.symlink_metadata().is_ok() {
            fs::remove_file(&ancien).sur(&ancien)?;
        }
    }
    ensemble(&trouver(&surfaces, &["_BC.png", "_N.png"])?, |image| {
        let dest = textures.join(nom(image)?);
        if a_jour(&dest, &[image]) {
            return Ok(());
        }
        let etat = Command::new("sips")
            .args(["-Z", "512"])
            .arg(image)
            .arg("--out")
            .arg(&dest)
            .stdout(Stdio::null())
            .status()
            .sur(Path::new("sips"))?;
        if etat.success() {
            Ok(())
        } else {
            Err(format!("{}: échec de sips", image.display()))
        }
    })?;
    // L’outil tient ici le rôle de Masques.cpp : plus récent, il refait tout.
    let outil = std::env::current_exe().map_err(|e| e.to_string())?;
    ensemble(&trouver(&surfaces, &["_ORME.png"])?, |image| {
        let nom = nom(image)?;
        let base = nom.strip_suffix(".png").unwrap_or(nom);
        let dest = textures.join(format!("{base}.rgba"));
        if a_jour(&dest, &[image, &outil]) {
            return Ok(());
        }
        fichier_masque(image, &dest).map_err(|e| format!("{}: {e}", image.display()))
    })?;
    maillages(
        &ferro.join("heritage/ressources/Maillages"),
        &sortie.join("Maillages"),
        journal,
    )?;
    environnement(&sortie.join("Neons.rgba16f"), journal)
}

/// Pixels RGBA rendus par WIC pour une surface du jeu.
///
/// La réduction Fant de 4096 à 512 est une moyenne 8 × 8 arrondie au plus
/// proche, vérifiée sur les 40 surfaces du paquet C1. Les autres rapports n’ont
/// pas de référence et sont refusés.
fn surface_wic(png: &[u8]) -> Resultat<(u32, u32, Vec<u8>)> {
    let e = Entete::lire(png)?;
    let (w, h) = (e.largeur, e.hauteur);
    if w == 0 || h == 0 || w > 4096 || h > 4096 {
        return Err("Dimensions PNG hors contrat".into());
    }
    let canaux = match e.format {
        [8, 2, 0, 0, 0] => 3,
        [8, 6, 0, 0, 0] => 4,
        _ => return Err("Le PNG doit être RGB8 ou RGBA8 non entrelacé".into()),
    };
    let facteur = match (w, h, canaux) {
        (4096, 4096, 3) => 8,
        _ if w.max(h) <= COTE => 1,
        _ => return Err(format!("Réduction WIC sans référence : {w} × {h}")),
    };
    let pixels = Image::decoder(png, &e, canaux)?.reduire(facteur);
    let rgba = if canaux == 4 {
        pixels
    } else {
        pixels
            .chunks_exact(3)
            .flat_map(|p| [p[0], p[1], p[2], 255])
            .collect()
    };
    Ok((w / facteur as u32, h / facteur as u32, rgba))
}

fn encoder(w: u32, h: u32, rgba: &[u8]) -> Resultat<Vec<u8>> {
    let mut sortie = Vec::new();
    let mut png = png::Encoder::new(&mut sortie, w, h);
    png.set_color(png::ColorType::Rgba);
    png.set_depth(png::BitDepth::Eight);
    png.set_source_srgb(png::SrgbRenderingIntent::Perceptual);
    png.write_header()
        .and_then(|mut image| {
            image.write_image_data(rgba)?;
            image.finish()
        })
        .map_err(|e| e.to_string())?;
    Ok(sortie)
}

/// Prépare des surfaces comme `PreparerSurfaces.exe` et renvoie leurs tailles.
/// Chaque PNG écrit est relu et comparé pixel par pixel.
fn reduire_surfaces(
    fichiers: &[PathBuf],
    sortie: &Path,
    recu: &mut impl Write,
) -> Resultat<Vec<(u32, u32)>> {
    fs::create_dir(sortie).map_err(|_| "Exiger un dossier neuf")?;
    let faits = ensemble(fichiers, |fichier| {
        let ms = |t: Instant| t.elapsed().as_secs_f64() * 1000.;
        let nom = nom(fichier)?;
        let erreur = |e| format!("{}: {e}", fichier.display());
        let debut = Instant::now();
        let image = surface_wic(&fs::read(fichier).sur(fichier)?).map_err(erreur)?;
        let avant = ms(debut);
        let dest = sortie.join(nom);
        fs::write(&dest, encoder(image.0, image.1, &image.2)?).sur(&dest)?;
        let debut = Instant::now();
        let relue = surface_wic(&fs::read(&dest).sur(&dest)?).map_err(erreur)?;
        let apres = ms(debut);
        if relue != image {
            return Err(format!("Pixels différents {nom}"));
        }
        let (w, h, _) = image;
        Ok((
            w,
            h,
            format!("{nom} {w} {h} {avant:.4} {apres:.4} identique"),
        ))
    })?;
    for (_, _, ligne) in &faits {
        writeln!(recu, "{ligne}").sur(sortie)?;
    }
    if !faits.is_empty() {
        writeln!(recu, "OK {} images RGBA identiques", faits.len()).sur(sortie)?;
    }
    Ok(faits.into_iter().map(|(w, h, _)| (w, h)).collect())
}

/// `PreparerSurfaces.exe entree sortie` : nombre d’images préparées.
pub fn preparer_surfaces(entree: &Path, sortie: &Path, recu: &mut impl Write) -> Resultat<usize> {
    let mut fichiers = trouver(entree, &["_BC.png", "_N.png"])?;
    fichiers.retain(|f| f.parent() == Some(entree));
    Ok(reduire_surfaces(&fichiers, sortie, recu)?.len())
}

/// Dossier de travail, supprimé dans tous les cas.
struct Temporaire(PathBuf);
impl Temporaire {
    fn nouveau(parent: &Path) -> Resultat<Self> {
        for essai in 0..1000 {
            let chemin = parent.join(format!(".ressources-{}-{essai}", std::process::id()));
            match fs::create_dir(&chemin) {
                Ok(()) => return Ok(Self(chemin)),
                Err(e) if e.kind() == io::ErrorKind::AlreadyExists => {}
                Err(e) => return Err(e).sur(&chemin),
            }
        }
        Err(format!(
            "{}: dossier temporaire impossible",
            parent.display()
        ))
    }
}
impl Drop for Temporaire {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

/// Dossier `Ressources` du paquet Windows.
///
/// Sans `recu`, les surfaces d’origine sont copiées telles quelles, comme dans
/// `windows/construire.sh`. Avec `recu`, celles du paquet C1 sont réduites et le
/// chemin reçoit le journal des relectures.
pub fn preparer_windows(
    ferro: &Path,
    sortie: &Path,
    recu: Option<&Path>,
    journal: &mut impl Write,
) -> Resultat {
    let racine = ferro.join("heritage/ressources");
    maillages(
        &racine.join("Maillages"),
        &sortie.join("Maillages"),
        journal,
    )?;
    environnement(&sortie.join("Neons.rgba16f"), journal)?;
    let textures = sortie.join("Surfaces");
    fs::create_dir_all(&textures).sur(&textures)?;
    let sources = trouver(&racine.join("Surfaces"), &["_BC.png", "_N.png"])?;
    if let Some(recu) = recu {
        let noms = sources
            .iter()
            .map(|f| nom(f))
            .collect::<Resultat<BTreeSet<_>>>()?;
        if sources.len() != SURFACES || noms.len() != SURFACES {
            return Err("40 surfaces distinctes attendues".into());
        }
        let parent = match recu.parent() {
            Some(p) if !p.as_os_str().is_empty() => p,
            _ => Path::new("."),
        };
        let temporaire = Temporaire::nouveau(parent)?;
        let prepares = temporaire.0.join("prepares");
        let mut lignes = fs::File::create(recu).sur(recu)?;
        let tailles = reduire_surfaces(&sources, &prepares, &mut lignes)?;
        for (source, taille) in sources.iter().zip(tailles) {
            if taille != (COTE, COTE) {
                return Err(format!("Surface WIC hors 512 × 512 : {}", nom(source)?));
            }
        }
        // Rien n’est livré avant la validation des quarante surfaces.
        for nom in noms {
            copier(&prepares.join(nom), &textures.join(nom))?;
        }
        writeln!(journal, "40 surfaces WIC 512 × 512 vérifiées et copiées").sur(sortie)?;
    } else {
        for fichier in &sources {
            copier(fichier, &textures.join(nom(fichier)?))?;
        }
    }
    copier(
        &ferro.join("ressources/Pont-R01.jpg"),
        &sortie.join("Pont-R01.jpg"),
    )
}

#[cfg(test)]
mod essais {
    use super::*;
    #[test]
    fn surface_relue_a_l_identique() {
        let rgba: Vec<u8> = (0..6 * 5 * 4).map(|i| (i * 37 % 256) as u8).collect();
        let png = encoder(6, 5, &rgba).unwrap();
        assert_eq!(surface_wic(&png), Ok((6, 5, rgba)));
    }
    #[test]
    fn dimensions_sans_reference_refusees() {
        let png = encoder(1024, 1024, &vec![9; 1024 * 1024 * 4]).unwrap();
        assert!(surface_wic(&png).is_err());
        assert_eq!(masque(&png, COTE), Ok(vec![9; 512 * 512 * 4]));
        assert!(masque(&png[..44], COTE).is_err());
        assert!(masque(&png, 1000).is_err());
    }
    #[test]
    fn panorama_borne() {
        let (octets, sommet) = environnement::panorama().unwrap();
        assert_eq!(octets.len(), 8 + 1024 * 512 * 8);
        assert!((2. ..=4.5).contains(&sommet));
    }
    #[test]
    fn glb_casse_sans_panique() {
        for glb in [&b""[..], b"glTF", b"glTF\x02\0\0\0\x0c\0\0\0"] {
            assert_eq!(maillages::exporter(glb), None);
        }
    }
}
