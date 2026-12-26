//! Ressources Metal chargées au lancement, dans l'ordre du client d'origine
//! (`initAvecGPU:`) : programmes, environnement HDR, états de profondeur et
//! maillages. Les cartes de matière se chargent à la demande (`charger:`).
use super::Options;
use super::image::Chargeur;
use ferro_nuanceurs::{ricochey_composition, ricochey_jeu};
use objc2::rc::Retained;
use objc2::runtime::ProtocolObject;
use objc2_foundation::NSString;
use objc2_metal::*;
use ricochey::decors::bonus::Silhouette;
use ricochey::decors::vitrail::Famille;
use ricochey::decors::{
    self, Plateforme, arcade, atelier, bonus, cockpit, galerie, navette, prisme, relief, serre,
    transe, vitrail,
};
use ricochey::scene::Forme;
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::ptr::NonNull;

pub type Appareil = ProtocolObject<dyn MTLDevice>;
pub type File = ProtocolObject<dyn MTLCommandQueue>;
pub type Texture = ProtocolObject<dyn MTLTexture>;
pub type Memoire = ProtocolObject<dyn MTLBuffer>;
pub type Etat = ProtocolObject<dyn MTLRenderPipelineState>;
type Bibliotheque = ProtocolObject<dyn MTLLibrary>;
pub type Resultat<T> = Result<T, String>;

/// Maillage en triangles, un sommet après l'autre.
pub struct Tampon {
    pub sommets: Retained<Memoire>,
    pub nombre: usize,
}
/// Copie des sommets sur le GPU. `T` ne doit contenir que des réels, sans
/// bourrage : c'est le cas des deux sommets du jeu.
pub fn tampon<T: Copy>(gpu: &Appareil, sommets: &[T], absent: &str) -> Resultat<Tampon> {
    let premier = sommets.first().ok_or(absent)?;
    // SAFETY: le pilote copie `size_of_val(sommets)` octets initialisés avant
    // de rendre la main.
    let memoire = unsafe {
        gpu.newBufferWithBytes_length_options(
            NonNull::from(premier).cast(),
            size_of_val(sommets),
            MTLResourceOptions::StorageModeShared,
        )
    };
    Ok(Tampon {
        sommets: memoire.ok_or(absent)?,
        nombre: sommets.len(),
    })
}

/// Texture 2D ; `regler` ajuste la description avant la création.
pub fn texture(
    gpu: &Appareil,
    format: MTLPixelFormat,
    (largeur, hauteur): (usize, usize),
    niveaux: bool,
    regler: impl FnOnce(&MTLTextureDescriptor),
) -> Option<Retained<Texture>> {
    if largeur == 0 || hauteur == 0 || largeur > 16384 || hauteur > 16384 {
        return None;
    }
    // SAFETY: dimensions non nulles et dans les limites de Metal.
    let d = unsafe {
        MTLTextureDescriptor::texture2DDescriptorWithPixelFormat_width_height_mipmapped(
            format, largeur, hauteur, niveaux,
        )
    };
    regler(&d);
    gpu.newTextureWithDescriptor(&d)
}
/// Remplit le premier niveau d'une texture partagée, dans un des formats que
/// le jeu envoie ; faux si `octets` ne la couvre pas.
pub fn remplir(t: &Texture, octets: &[u8], par_ligne: usize) -> bool {
    let (largeur, hauteur) = (t.width(), t.height());
    let pixel = match t.pixelFormat() {
        MTLPixelFormat::RGBA8Unorm
        | MTLPixelFormat::BGRA8Unorm
        | MTLPixelFormat::BGRA8Unorm_sRGB => 4,
        MTLPixelFormat::RGBA16Float => 8,
        _ => return false,
    };
    if par_ligne < largeur * pixel || octets.len() < par_ligne.saturating_mul(hauteur) {
        return false;
    }
    let region = MTLRegion {
        origin: MTLOrigin { x: 0, y: 0, z: 0 },
        size: MTLSize {
            width: largeur,
            height: hauteur,
            depth: 1,
        },
    };
    // SAFETY: `octets` couvre `hauteur` lignes de `par_ligne` octets ; Metal
    // les copie pendant l'appel.
    unsafe {
        t.replaceRegion_mipmapLevel_withBytes_bytesPerRow(
            region,
            0,
            NonNull::from(octets).cast(),
            par_ligne,
        );
    }
    true
}
/// Calcule les niveaux réduits, par une commande à part.
pub fn niveaux(file: &File, t: &Texture) -> bool {
    let Some(cmd) = file.commandBuffer() else {
        return false;
    };
    let Some(enc) = cmd.blitCommandEncoder() else {
        return false;
    };
    enc.generateMipmapsForTexture(t);
    enc.endEncoding();
    cmd.commit();
    true
}

fn bibliotheque(gpu: &Appareil, source: &str) -> Resultat<Retained<Bibliotheque>> {
    gpu.newLibraryWithSource_options_error(&NSString::from_str(source), None)
        .map_err(|e| e.localizedDescription().to_string())
}
/// Programme de dessin (`programme` de `Mac.mm`). Le fragment « surface »
/// est spécialisé par matière ; -1 garde toutes les matières.
struct Recette<'a> {
    sommet: &'a str,
    fragment: &'a str,
    melange: bool,
    format: MTLPixelFormat,
    echantillons: usize,
    couleur: bool,
    matiere: i32,
}
impl Recette<'_> {
    fn creer(&self, gpu: &Appareil, lib: &Bibliotheque) -> Resultat<Retained<Etat>> {
        let d = MTLRenderPipelineDescriptor::new();
        d.setVertexFunction(
            lib.newFunctionWithName(&NSString::from_str(self.sommet))
                .as_deref(),
        );
        let nom = NSString::from_str(self.fragment);
        if self.fragment != "surface" {
            d.setFragmentFunction(lib.newFunctionWithName(&nom).as_deref());
        } else {
            let valeurs = MTLFunctionConstantValues::new();
            // SAFETY: la constante 0 du fragment est un entier de 32 bits,
            // copié pendant l'appel.
            unsafe {
                valeurs.setConstantValue_type_atIndex(
                    NonNull::from(&self.matiere).cast(),
                    MTLDataType::Int,
                    0,
                );
            }
            let fragment = lib
                .newFunctionWithName_constantValues_error(&nom, &valeurs)
                .map_err(|e| e.localizedDescription().to_string())?;
            d.setFragmentFunction(Some(&fragment));
        }
        d.setDepthAttachmentPixelFormat(MTLPixelFormat::Depth32Float);
        d.setRasterSampleCount(self.echantillons);
        // SAFETY: la première cible existe toujours.
        let c = unsafe { d.colorAttachments().objectAtIndexedSubscript(0) };
        c.setPixelFormat(self.format);
        c.setBlendingEnabled(self.melange);
        c.setWriteMask(if self.couleur {
            MTLColorWriteMask::All
        } else {
            MTLColorWriteMask::None
        });
        c.setSourceRGBBlendFactor(MTLBlendFactor::One);
        c.setDestinationRGBBlendFactor(MTLBlendFactor::OneMinusSourceAlpha);
        c.setSourceAlphaBlendFactor(MTLBlendFactor::One);
        c.setDestinationAlphaBlendFactor(MTLBlendFactor::OneMinusSourceAlpha);
        gpu.newRenderPipelineStateWithDescriptor_error(&d)
            .map_err(|e| e.localizedDescription().to_string())
    }
}

/// Programmes du tunnel pour la scène et pour le miroir, qui n'est jamais
/// anticrénelé : sans anticrénelage, les deux sont le même objet.
pub struct Paire {
    pub scene: Retained<Etat>,
    pub miroir: Retained<Etat>,
}
pub struct Programmes {
    pub echantillons: usize,
    /// Variantes par matière (paroi, sol, porte), si le GPU les accepte.
    pub matieres: Option<[Paire; 3]>,
    pub rendu: Paire,
    pub transparent: Paire,
    pub masque: Paire,
    pub tableau: Retained<Etat>,
    pub verre: Retained<Etat>,
    pub etalonnage: Retained<Etat>,
    pub halo: Retained<ProtocolObject<dyn MTLComputePipelineState>>,
}
pub struct Profondeurs {
    pub sans: Retained<ProtocolObject<dyn MTLDepthStencilState>>,
    pub verre: Retained<ProtocolObject<dyn MTLDepthStencilState>>,
    pub ecrite: Retained<ProtocolObject<dyn MTLDepthStencilState>>,
    pub egale: Retained<ProtocolObject<dyn MTLDepthStencilState>>,
}
pub struct Maillages {
    pub relief: Tampon,
    pub peau: Tampon,
    pub cristaux: Tampon,
    /// Arche du conte : ogive, puis plein cintre.
    pub arches: [Tampon; 2],
    /// Dans l'ordre des rangs de [`Forme`].
    pub formes: Vec<Tampon>,
    /// Versions densifiées des obstacles que les ondes soulèvent.
    pub peaux: Vec<Option<Tampon>>,
    pub ferrures: Tampon,
    /// Œil, pyramide, piliers et fréquence.
    pub prismes: [Tampon; 4],
    /// Lots de la navette, créés à la première présentation.
    pub navette: Option<Vec<Tampon>>,
}
impl Maillages {
    pub fn prisme(&self, f: Famille) -> Option<&Tampon> {
        self.prismes.get((f as usize).checked_sub(1)?)
    }
    /// Prépare la navette si la présentation la demande ; vrai si elle peut
    /// être montrée.
    pub fn preparer_navette(&mut self, gpu: &Appareil, demandee: bool) -> bool {
        if demandee && self.navette.is_none() {
            let lots: Resultat<Vec<Tampon>> = navette::maillage()
                .iter()
                .map(|m| tampon(gpu, m, "Navette indisponible"))
                .collect();
            self.navette = lots.ok();
        }
        self.navette.is_some()
    }
}

/// Formes du client Mac, dans l'ordre de leurs rangs.
pub const FORMES: [Forme; 25] = {
    use Forme::*;
    [
        Bille,
        Bloc,
        Cylindre,
        Cone,
        Pyramide,
        Brique,
        Aimant,
        Embouts,
        Rebond,
        Vie,
        Bouclier,
        Double,
        BonusGenerique,
        Capsule,
        Comprime,
        ArbreSerre,
        FougereSerre,
        MeduseAbyssale,
        BobineAtelier,
        MasselotteAtelier,
        BobineAtelierLoin,
        ArcadeVitrine,
        LootPastille,
        LootFiole,
        LootCristal,
    ]
};
/// Maillage d'une forme : calculé, ou lu dans les ressources du jeu, avec
/// sa version densifiée quand les ondes la soulèvent.
fn forme(gpu: &Appareil, dossier: &Path, f: Forme) -> Resultat<(Tampon, Option<Tampon>)> {
    use Forme::*;
    let absent = "Tampon de maillage indisponible";
    let calcule = match f {
        ArcadeVitrine => arcade::vitrine(),
        BobineAtelier => atelier::bobine(false),
        MasselotteAtelier => atelier::masselotte(false),
        BobineAtelierLoin => atelier::bobine(true),
        MeduseAbyssale => galerie::meduse(),
        Capsule => bonus::maillage(Silhouette::Gelule),
        Comprime => bonus::maillage(Silhouette::Cachet),
        LootPastille => bonus::maillage(Silhouette::Pastille),
        LootFiole => bonus::maillage(Silhouette::Fiole),
        LootCristal => bonus::maillage(Silhouette::Cristal),
        Bloc => decors::cube(),
        ArbreSerre => serre::maillage(Plateforme::Mac, false),
        FougereSerre => serre::maillage(Plateforme::Mac, true),
        Bille | Cylindre | Cone | Pyramide | Brique | Aimant | Embouts | Rebond | Vie
        | Bouclier | Double | BonusGenerique => {
            const NOMS: [&str; 13] = [
                "Ball",
                "",
                "Cylinder",
                "Cone",
                "Pyramid",
                "Brick",
                "MagnetBody",
                "MagnetTips",
                "Bumper",
                "PickupLife",
                "PickupShield",
                "PickupX2",
                "PickupGeneric",
            ];
            let nom = NOMS[f as usize];
            let m = std::fs::read(dossier.join("Maillages").join(format!("{nom}.sommets")))
                .unwrap_or_default();
            let sommet = size_of::<decors::Sommet>();
            if m.is_empty() || !m.len().is_multiple_of(3 * sommet) {
                return Err("Maillage Unreal absent ou incomplet".into());
            }
            let mut t = tampon(gpu, &m, absent)?;
            t.nombre = m.len() / sommet;
            let peau = if matches!(f, Brique | Cylindre | Cone | Pyramide | Rebond) {
                // SAFETY: longueur multiple de la taille du sommet, vérifiée.
                let sommets: &[decors::Sommet] =
                    unsafe { std::slice::from_raw_parts(m.as_ptr().cast(), m.len() / sommet) };
                let dense = decors::relief_solide::densifier(sommets);
                Some(tampon(gpu, &dense, "Maillage des obstacles indisponible")?)
            } else {
                None
            };
            return Ok((t, peau));
        }
    };
    Ok((tampon(gpu, &calcule, absent)?, None))
}

/// Cartes d'une matière : couleur, normale, puis occlusion, rugosité, métal
/// et émission.
pub type Cartes = [Retained<Texture>; 3];
pub struct Surfaces {
    dossier: PathBuf,
    chargeur: Chargeur,
    cartes: HashMap<String, Cartes>,
}
impl Surfaces {
    /// Côté des masques préparés avec le jeu.
    const COTE: usize = 512;
    pub fn charger(&mut self, gpu: &Appareil, file: &File, nom: &str) -> Resultat<&Cartes> {
        let nom = if nom.is_empty() { "riveted_steel" } else { nom };
        if !self.cartes.contains_key(nom) {
            let cartes = self.lire(gpu, file, nom)?;
            self.cartes.insert(nom.to_owned(), cartes);
        }
        self.cartes.get(nom).ok_or_else(|| "Texture absente".into())
    }
    fn lire(&self, gpu: &Appareil, file: &File, nom: &str) -> Resultat<Cartes> {
        let surfaces = self.dossier.join("Surfaces");
        let image = |genre: &str| {
            let fichier = format!("T_{nom}_{genre}");
            let chemin = surfaces.join(format!("{fichier}.png"));
            if !chemin.is_file() {
                return Err(format!("Texture absente : {fichier}"));
            }
            self.chargeur
                .charger(&chemin, genre == "BC")
                .ok_or(format!("Texture illisible : {fichier}"))
        };
        let couleur = image("BC")?;
        let normale = image("N")?;
        let pixels = std::fs::read(surfaces.join(format!("T_{nom}_ORME.rgba"))).unwrap_or_default();
        if pixels.len() != Self::COTE * Self::COTE * 4 {
            return Err("Masque ORME absent ou incomplet".into());
        }
        let orme = texture(
            gpu,
            MTLPixelFormat::RGBA8Unorm,
            (Self::COTE, Self::COTE),
            true,
            |d| {
                d.setStorageMode(MTLStorageMode::Shared);
                d.setUsage(MTLTextureUsage::ShaderRead);
            },
        )
        .ok_or("Texture ORME indisponible")?;
        if !remplir(&orme, &pixels, Self::COTE * 4) || !niveaux(file, &orme) {
            return Err("Texture ORME indisponible".into());
        }
        Ok([couleur, normale, orme])
    }
}

/// Environnement HDR : largeur et hauteur sur 32 bits, puis les pixels RGBA
/// en demi-précision.
fn environnement(gpu: &Appareil, file: &File, dossier: &Path) -> Resultat<Retained<Texture>> {
    let pixels = std::fs::read(dossier.join("Neons.rgba16f")).unwrap_or_default();
    let dimension = |i: usize| {
        pixels
            .get(4 * i..4 * i + 4)
            .and_then(|o| o.try_into().ok())
            .map(|o| u32::from_le_bytes(o) as usize)
    };
    let (Some(w), Some(h), true) = (dimension(0), dimension(1), pixels.len() > 8) else {
        return Err("Environnement HDR Ricochey absent".into());
    };
    if w == 0 || w > 8192 || h == 0 || h > 4096 || pixels.len() != 8 + w * h * 8 {
        return Err("Environnement HDR Ricochey invalide".into());
    }
    let t = texture(gpu, MTLPixelFormat::RGBA16Float, (w, h), true, |d| {
        d.setStorageMode(MTLStorageMode::Shared);
        d.setUsage(MTLTextureUsage::ShaderRead);
    })
    .ok_or("Texture HDR Metal indisponible")?;
    if !remplir(&t, &pixels[8..], w * 8) || !niveaux(file, &t) {
        return Err("Texture HDR Metal indisponible".into());
    }
    Ok(t)
}

pub struct Ressources {
    pub programmes: Programmes,
    pub profondeurs: Profondeurs,
    pub maillages: Maillages,
    pub lumiere: Retained<Texture>,
    pub surfaces: Surfaces,
}
impl Ressources {
    pub fn charger(gpu: &Appareil, file: &File, dossier: &Path, o: &Options) -> Resultat<Self> {
        let jeu = bibliotheque(gpu, ricochey_jeu::voyage())?;
        let echantillons = if o.anticrenelage && gpu.supportsTextureSampleCount(4) {
            4
        } else {
            1
        };
        let hdr = MTLPixelFormat::RGBA16Float;
        // Sans anticrénelage, le miroir reprend le programme de la scène.
        let paire = |melange: bool, fragment: &str, couleur: bool, matiere: i32| {
            let recette = |echantillons| Recette {
                sommet: "tunnel",
                fragment,
                melange,
                format: hdr,
                echantillons,
                couleur,
                matiere,
            };
            let scene = recette(echantillons).creer(gpu, &jeu)?;
            let miroir = if echantillons == 1 {
                scene.clone()
            } else {
                recette(1).creer(gpu, &jeu)?
            };
            Ok::<_, String>(Paire { scene, miroir })
        };
        // Les trois matières du couloir couvrent l'essentiel de l'image :
        // leurs variantes écartent les chemins des autres matières.
        let matieres = if o.variantes_matiere && gpu.supportsFamily(MTLGPUFamily::Apple7) {
            Some([
                paire(false, "surface", true, 0)?,
                paire(false, "surface", true, 1)?,
                paire(false, "surface", true, 2)?,
            ])
        } else {
            None
        };
        // L'ordre de création du client : la scène, puis le miroir.
        let simple = |melange: bool, echantillons: usize| {
            Recette {
                sommet: "tunnel",
                fragment: "surface",
                melange,
                format: hdr,
                echantillons,
                couleur: true,
                matiere: -1,
            }
            .creer(gpu, &jeu)
        };
        let rendu = simple(false, echantillons)?;
        let transparent = simple(true, echantillons)?;
        let (rendu_miroir, transparent_miroir) = if echantillons == 1 {
            (rendu.clone(), transparent.clone())
        } else {
            (simple(false, 1)?, simple(true, 1)?)
        };
        let masque = paire(false, "profondeurObstacle", false, -1)?;

        let surfaces = Surfaces {
            dossier: dossier.to_owned(),
            chargeur: Chargeur::nouveau(gpu).ok_or("Chargeur de textures indisponible")?,
            cartes: HashMap::new(),
        };
        let lumiere = environnement(gpu, file, dossier)?;

        let composition = bibliotheque(gpu, ricochey_composition::programme::SOURCE)?;
        let ecran = |fragment: &str, melange: bool| {
            Recette {
                sommet: "tableau",
                fragment,
                melange,
                format: MTLPixelFormat::BGRA8Unorm_sRGB,
                echantillons: 1,
                couleur: true,
                matiere: -1,
            }
            .creer(gpu, &composition)
        };
        let tableau = ecran("pixel", true)?;
        let verre = ecran("verrePanneau", true)?;
        let etalonnage = ecran("etalonner", false)?;
        let halo = composition
            .newFunctionWithName(&NSString::from_str("halo"))
            .ok_or("Halo absent")
            .and_then(|f| {
                gpu.newComputePipelineStateWithFunction_error(&f)
                    .map_err(|_| "Halo indisponible")
            })?;

        let d = MTLDepthStencilDescriptor::new();
        let etat = |d: &MTLDepthStencilDescriptor| {
            gpu.newDepthStencilStateWithDescriptor(d)
                .ok_or("États de profondeur indisponibles")
        };
        let sans = etat(&d)?;
        d.setDepthCompareFunction(MTLCompareFunction::Less);
        let verre_profondeur = etat(&d)?;
        d.setDepthWriteEnabled(true);
        let ecrite = etat(&d)?;
        d.setDepthCompareFunction(MTLCompareFunction::Equal);
        d.setDepthWriteEnabled(false);
        let egale = etat(&d)?;

        let (nt, nz) = relief::Reglage::de(Plateforme::Mac).grille;
        let relief_paroi = tampon(
            gpu,
            &relief::maillage(nt, nz),
            "Maillage de relief indisponible",
        )?;
        let peau = tampon(
            gpu,
            &relief::maillage(relief::PEAU.0, relief::PEAU.1),
            "Maillage de vision indisponible",
        )?;
        let cristaux = tampon(gpu, &prisme::maillage(), "Veine fractale indisponible")?;
        let arche = |rond| {
            tampon(
                gpu,
                &transe::maillage(rond),
                "Maillage du conte indisponible",
            )
        };
        let arches = [arche(false)?, arche(true)?];
        let (formes, peaux): (Vec<_>, Vec<_>) = FORMES
            .iter()
            .map(|f| forme(gpu, dossier, *f))
            .collect::<Resultat<Vec<_>>>()?
            .into_iter()
            .unzip();
        let ferrures = tampon(
            gpu,
            &cockpit::maillage(),
            "Maillage des ferrures indisponible",
        )?;
        let motif = |f| tampon(gpu, &vitrail::maillage(f), "Prismes de sas indisponibles");
        let prismes = [
            motif(Famille::Oeil)?,
            motif(Famille::Pyramide)?,
            motif(Famille::Piliers)?,
            motif(Famille::Frequence)?,
        ];
        Ok(Self {
            programmes: Programmes {
                echantillons,
                matieres,
                rendu: Paire {
                    scene: rendu,
                    miroir: rendu_miroir,
                },
                transparent: Paire {
                    scene: transparent,
                    miroir: transparent_miroir,
                },
                masque,
                tableau,
                verre,
                etalonnage,
                halo,
            },
            profondeurs: Profondeurs {
                sans,
                verre: verre_profondeur,
                ecrite,
                egale,
            },
            maillages: Maillages {
                relief: relief_paroi,
                peau,
                cristaux,
                arches,
                formes,
                peaux,
                ferrures,
                prismes,
                navette: None,
            },
            lumiere,
            surfaces,
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Les scènes désignent un maillage par le rang de sa forme.
    #[test]
    fn formes_dans_l_ordre_de_leurs_rangs() {
        for (i, f) in FORMES.iter().enumerate() {
            assert_eq!(*f as usize, i, "{f:?}");
        }
    }
}
