//! Moteur Direct3D 11 du client Windows (`windows/Direct3D.hpp`).
//!
//! Le moteur ne parle à Windows que par le trait [`d3d::Direct3d`] : le même
//! code dessine sous Windows (`d3d_win`) et se compare à l'original sur Mac,
//! appel par appel, devant un faux Direct3D (`controles/comparer-rendu-dx.sh`).
//! L'ordre des appels, leurs arguments, le contenu des tampons et le moment où
//! chaque objet est libéré font partie du résultat.
//!
//! Une image : le miroir du sol à demi-taille, la scène en HDR, le halo au
//! quart, l'étalonnage vers la fenêtre, puis le tableau de bord par-dessus.
//! Les nuanceurs viennent de `ferro-nuanceurs`, sans fichier `Jeu.hlsl`.
//!
//! Après une erreur, le moteur garde l'état partiel qu'avait l'original au
//! moment de son exception.
pub mod camera_demo;
pub mod d3d;
#[cfg(windows)]
pub mod d3d_win;
mod demo;
#[cfg(any(test, feature = "essais"))]
pub mod faux;
pub mod identite;
mod image;
pub mod refraction;
pub mod surfaces;
pub mod tri;
mod volume;

use camera_demo as windemo;
use d3d::*;
use ferro_rendu::V4;
use refraction::Refraction;
use ricochey::decors::{self, Plateforme, Sommet, cockpit, navette, prisme, relief, transe};
use ricochey::maillage;
use ricochey::nombres::{max_std, min_std};
use ricochey::realisation;
use ricochey::ressources::maillages::TRIANGLE;
use ricochey::scene::{Camera, Dessin, Forme, PorteActive, Pose, Scene, Surface};
use std::collections::BTreeMap;
use std::fs::File;
use std::io::{Read, Write};
use std::path::{Path, PathBuf};
use surfaces::Surfaces;
pub use volume::{TranseVolume, volume_capsule};

/// Nombre de maillages du client Windows.
const FORMES: usize = 20;
const _: () = assert!(size_of::<Pose>() == 144 && size_of::<Camera>() == 80);
/// Jeux de textures gardés en mémoire.
const SURFACES_GARDEES: usize = 8;
const FICHIER: &str = "Jeu.hlsl";
const DRAPEAUX: u32 = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
const OPTION_DEMO: [(&str, &str); 1] = [("RICO_CAMERA_DEMO_QA", "1")];
/// Maillages lus dans `Ressources/Maillages`, au rang de leur forme.
const NOMS: [Option<&str>; FORMES] = [
    Some("Ball"),
    None,
    Some("Cylinder"),
    Some("Cone"),
    Some("Pyramid"),
    Some("Brick"),
    Some("MagnetBody"),
    Some("MagnetTips"),
    Some("Bumper"),
    Some("PickupLife"),
    Some("PickupShield"),
    Some("PickupX2"),
    Some("PickupGeneric"),
    None,
    None,
    None,
    None,
    None,
    None,
    None,
];

/// Pose d'un maillage après découpage (48 octets) : `commande.x` porte la face
/// d'une paroi que le nuanceur soulève.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct PoseGeometrie {
    pub centre: V4,
    pub taille: V4,
    pub commande: V4,
}
const _: () = assert!(size_of::<PoseGeometrie>() == 48);
/// Réglages d'une passe (64 octets).
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
struct Passe {
    miroir: V4,
    composition: V4,
    impact: V4,
    eclat: V4,
}
const _: () = assert!(size_of::<Passe>() == 64);

/// Octets d'une suite de réels, tels que les lit Direct3D.
fn octets(reels: &[f32]) -> Vec<u8> {
    reels.iter().flat_map(|x| x.to_le_bytes()).collect()
}
fn octets_v4(v: &[V4]) -> Vec<u8> {
    v.iter()
        .flat_map(|v| v.0)
        .flat_map(f32::to_le_bytes)
        .collect()
}
fn octets_sommets(m: &[Sommet]) -> Vec<u8> {
    m.iter()
        .flat_map(|s| [s.p, s.n])
        .flat_map(|v| v.0)
        .flat_map(f32::to_le_bytes)
        .collect()
}
/// `int(x)` de l'original sur le processeur du Mac : hors des entiers, que le
/// jeu n'atteint pas ici, la conversion d'origine est indéfinie.
fn entier(x: f32) -> i32 {
    x as i32
}

struct CibleHdr<D: Direct3d> {
    couleur: Option<D::VueCible>,
    source: Option<D::VueSource>,
    profondeur: Option<D::VueProfondeur>,
    w: u32,
    h: u32,
}
impl<D: Direct3d> Default for CibleHdr<D> {
    fn default() -> Self {
        Self {
            couleur: None,
            source: None,
            profondeur: None,
            w: 0,
            h: 0,
        }
    }
}
struct Maillage<D: Direct3d> {
    buffer: Option<D::Tampon>,
    sommets: u32,
    pas: u32,
}
impl<D: Direct3d> Default for Maillage<D> {
    fn default() -> Self {
        Self {
            buffer: None,
            sommets: 0,
            pas: 0,
        }
    }
}
/// Porte déjà maillée, avec la description qui a servi.
struct Porte<D: Direct3d> {
    maille: Maillage<D>,
    description: Option<PorteActive>,
}
impl<D: Direct3d> Porte<D> {
    fn identique(&self, t: &PorteActive) -> bool {
        let Some(d) = &self.description else {
            return false;
        };
        if self.maille.buffer.is_none()
            || t.largeur != d.largeur
            || t.hauteur != d.hauteur
            || t.epaisseur != d.epaisseur
            || t.trous.len() != d.trous.len()
        {
            return false;
        }
        t.trous.iter().zip(&d.trous).all(|(a, b)| {
            !(a.x != b.x
                || a.y != b.y
                || a.largeur != b.largeur
                || a.hauteur != b.hauteur
                || a.forme != b.forme
                || a.rotation != b.rotation)
        })
    }
}
type Cartes<D> = [Option<<D as Direct3d>::VueSource>; 2];
struct EntreeSurface<D: Direct3d> {
    images: Cartes<D>,
    dernier: u64,
}

/// Ce que l'original fixe à la compilation.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Reglages {
    /// `RICOCHEY_FILE_COURTE` : une seule image en file devant une fenêtre
    /// quand WARP est demandé. Absent du paquet C1 ordinaire.
    pub file_courte: bool,
}
/// Réglages d'une image, dans l'ordre des arguments de l'original.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Image<'a> {
    /// Les parois se soulèvent au passage des ondes.
    pub relief: bool,
    pub miroir: bool,
    /// Tableau de bord par-dessus l'image.
    pub cockpit: bool,
    pub presenter: bool,
    pub ferrures: bool,
    pub eclairage_cockpit: bool,
    pub volume: TranseVolume,
    /// Traits de l'œil du sas (`ricochey::scene::sas::oeil`).
    pub oeil: &'a [Pose],
    pub vision: Refraction,
}
impl Default for Image<'_> {
    fn default() -> Self {
        Self {
            relief: true,
            miroir: true,
            cockpit: false,
            presenter: true,
            ferrures: false,
            eclairage_cockpit: true,
            volume: TranseVolume::default(),
            oeil: &[],
            vision: Refraction::default(),
        }
    }
}
/// Vue extérieure en cours : caméra de la démonstration et navette.
#[derive(Clone, Copy, Default)]
struct Exterieur<'a> {
    camera: Option<&'a windemo::Plan>,
    navette_z: Option<f32>,
}

// Les champs sont dans l'ordre inverse de l'original : Rust les libère dans
// l'ordre où ils sont écrits, C++ à rebours. COM se ferme donc au même moment,
// après les textures de surface et avant le reste.
pub struct Moteur<D: Direct3d + Clone> {
    environnement: Option<D::VueSource>,
    bord: Option<D::Filtre>,
    equirect: Option<D::Filtre>,
    repete: Option<D::Filtre>,
    horloge_textures: u64,
    textures: BTreeMap<String, EntreeSurface<D>>,
    surfaces: Surfaces<D>,
    ressources: PathBuf,
    portes_actives: BTreeMap<i32, Porte<D>>,
    arches_visible: u32,
    arches_conte: [Maillage<D>; 2],
    traits_oeil_visibles: u32,
    veines_visibles: u32,
    veines_fractales: Maillage<D>,
    ferrures_cockpit: Maillage<D>,
    peau_capsule: Maillage<D>,
    grille_onde: Maillage<D>,
    formes: [Maillage<D>; FORMES],
    melanges: [Option<D::Melange>; 3],
    profondeur_etats: [Option<D::EtatProfondeur>; 3],
    constantes: [Option<D::Tampon>; 8],
    raster: Option<D::Raster>,
    disposition: Option<D::Disposition>,
    eclat: V4,
    impact: V4,
    halo_hdr: CibleHdr<D>,
    reflet_hdr: CibleHdr<D>,
    scene_hdr: CibleHdr<D>,
    plein_ecran: Option<D::Sommet>,
    cockpit_h: u32,
    cockpit_w: u32,
    cockpit_vue: Option<D::VueSource>,
    cockpit_texture: Option<D::Texture>,
    cockpit_pixel: Option<D::Pixel>,
    etalonnage_pixel: Option<D::Pixel>,
    halo_pixel: Option<D::Pixel>,
    pixel: Option<D::Pixel>,
    constante_demo: Option<D::Tampon>,
    camera_demo_essaye: bool,
    navette_essaye: bool,
    avant_navette: f32,
    triangles_navette: u32,
    navette: [Maillage<D>; navette::NOMBRE],
    pixel_demo: Option<D::Pixel>,
    vertex_demo: Option<D::Sommet>,
    vertex: Option<D::Sommet>,
    profondeur: Option<D::VueProfondeur>,
    cible: Option<D::VueCible>,
    texture: Option<D::Texture>,
    chaine: Option<D::Chaine>,
    commandes: Option<D::Commandes>,
    gpu: Option<D::Gpu>,
    logiciel: bool,
    largeur: u32,
    hauteur: u32,
    source: &'static str,
    d3d: D,
}

impl<D: Direct3d + Clone> Moteur<D> {
    /// `fenetre` est le `HWND` de la fenêtre, ou zéro pour un rendu hors
    /// écran. `warp` demande le rendu logiciel ; il sert aussi de repli quand
    /// le matériel se refuse. `racine` est le dossier `Ressources`.
    pub fn nouveau(
        d3d: D,
        fenetre: isize,
        warp: bool,
        racine: &Path,
        reglages: Reglages,
    ) -> Resultat<Self> {
        let surfaces = Surfaces::nouveau(&d3d)?;
        let mut m = Self {
            environnement: None,
            bord: None,
            equirect: None,
            repete: None,
            horloge_textures: 0,
            textures: BTreeMap::new(),
            surfaces,
            ressources: racine.to_path_buf(),
            portes_actives: BTreeMap::new(),
            arches_visible: 0,
            arches_conte: Default::default(),
            traits_oeil_visibles: 0,
            veines_visibles: 0,
            veines_fractales: Maillage::default(),
            ferrures_cockpit: Maillage::default(),
            peau_capsule: Maillage::default(),
            grille_onde: Maillage::default(),
            formes: Default::default(),
            melanges: Default::default(),
            profondeur_etats: Default::default(),
            constantes: Default::default(),
            raster: None,
            disposition: None,
            eclat: V4::default(),
            impact: V4::default(),
            halo_hdr: CibleHdr::default(),
            reflet_hdr: CibleHdr::default(),
            scene_hdr: CibleHdr::default(),
            plein_ecran: None,
            cockpit_h: 0,
            cockpit_w: 0,
            cockpit_vue: None,
            cockpit_texture: None,
            cockpit_pixel: None,
            etalonnage_pixel: None,
            halo_pixel: None,
            pixel: None,
            constante_demo: None,
            camera_demo_essaye: false,
            navette_essaye: false,
            avant_navette: 0.,
            triangles_navette: 0,
            navette: Default::default(),
            pixel_demo: None,
            vertex_demo: None,
            vertex: None,
            profondeur: None,
            cible: None,
            texture: None,
            chaine: None,
            commandes: None,
            gpu: None,
            logiciel: false,
            largeur: 0,
            hauteur: 0,
            source: ferro_nuanceurs::ricochey_dx::voyage(),
            d3d,
        };
        m.initialiser(fenetre, warp, reglages)?;
        Ok(m)
    }
    fn appareil(&mut self, pilote: u32, fenetre: isize) -> Result<(), Hresult> {
        let d = DescChaine {
            format: DXGI_FORMAT_R8G8B8A8_UNORM,
            echantillons: 1,
            usage: DXGI_USAGE_RENDER_TARGET_OUTPUT,
            tampons: 2,
            fenetre,
            fenetree: true,
            echange: DXGI_SWAP_EFFECT_FLIP_DISCARD,
        };
        // L'original vide ses trois références avant chaque essai.
        (self.chaine, self.gpu, self.commandes) = (None, None, None);
        let chaine = (fenetre != 0).then_some(&d);
        let a = self
            .d3d
            .creer_appareil(pilote, &[D3D_FEATURE_LEVEL_11_0], chaine)?;
        (self.gpu, self.commandes, self.chaine) = (Some(a.gpu), Some(a.commandes), a.chaine);
        Ok(())
    }
    /// Corps du constructeur de l'original.
    fn initialiser(&mut self, fenetre: isize, warp: bool, reglages: Reglages) -> Resultat<()> {
        let mut r = if warp {
            Err(E_FAIL)
        } else {
            self.appareil(D3D_DRIVER_TYPE_HARDWARE, fenetre)
        };
        if r.is_err() {
            self.logiciel = true;
            r = self.appareil(D3D_DRIVER_TYPE_WARP, fenetre);
        }
        verifier(r, "Initialisation du moteur Direct3D 11")?;
        // Une file courte décale une attente vers Present lors des changements
        // de format. Ne jamais la demander lors d'un repli WARP automatique.
        if reglages.file_courte && fenetre != 0 && warp && self.logiciel {
            let dxgi = verifier(
                self.d3d.dxgi(self.gpu()?, InterfaceDxgi::Un),
                "WARP : IDXGIDevice1 inaccessible",
            )?;
            verifier(
                self.d3d.set_maximum_frame_latency(&dxgi, 1),
                "WARP : limitation de la file DXGI",
            )?;
            if self.latence_warp()? != 1 {
                return execution("WARP : MaximumFrameLatency different de 1");
            }
        }
        let v = self.compiler("tunnel", "vs_5_0", &[])?;
        let p = self.compiler("surface", "ps_5_0", &[])?;
        let d3d = self.d3d.clone();
        self.vertex = Some(verifier(
            d3d.create_vertex_shader(self.gpu()?, &v),
            "Création du sommet HLSL",
        )?);
        self.pixel = Some(verifier(
            d3d.create_pixel_shader(self.gpu()?, &p),
            "Création de la surface HLSL",
        )?);
        let projection = self.compiler("plein", "vs_5_0", &[])?;
        let h = self.compiler("halo", "ps_5_0", &[])?;
        let e = self.compiler("etalonnage", "ps_5_0", &[])?;
        self.plein_ecran = Some(verifier(
            d3d.create_vertex_shader(self.gpu()?, &projection),
            "Sommet composition",
        )?);
        self.halo_pixel = Some(verifier(
            d3d.create_pixel_shader(self.gpu()?, &h),
            "Extraction halo",
        )?);
        self.etalonnage_pixel = Some(verifier(
            d3d.create_pixel_shader(self.gpu()?, &e),
            "Étalonnage HDR",
        )?);
        let surimpression = self.compiler("surimpression", "ps_5_0", &[])?;
        self.cockpit_pixel = Some(verifier(
            d3d.create_pixel_shader(self.gpu()?, &surimpression),
            "Composition cockpit",
        )?);
        let format = [("POSITION", 0), ("NORMAL", 16)].map(|(semantique, position)| Element {
            semantique,
            rang: 0,
            format: DXGI_FORMAT_R32G32B32A32_FLOAT,
            entree: 0,
            position,
            classe: D3D11_INPUT_PER_VERTEX_DATA,
            pas: 0,
        });
        self.disposition = Some(verifier(
            d3d.create_input_layout(self.gpu()?, &format, &v),
            "Format des sommets",
        )?);
        let raster = DescRaster {
            remplissage: D3D11_FILL_SOLID,
            rejet: D3D11_CULL_NONE,
            decoupe_profondeur: true,
        };
        self.raster = Some(verifier(
            d3d.create_rasterizer_state(self.gpu()?, &raster),
            "Rasterizer D3D11",
        )?);
        let tailles = [
            size_of::<Pose>(),
            size_of::<Camera>(),
            size_of::<ricochey::scene::Reflet>(),
            size_of::<PoseGeometrie>(),
            size_of::<ricochey::scene::ContactsSol>(),
            size_of::<Passe>(),
            size_of::<TranseVolume>(),
            size_of::<Refraction>(),
        ];
        for (i, taille) in tailles.into_iter().enumerate() {
            let b = DescTampon {
                octets: taille as u32,
                usage: D3D11_USAGE_DEFAULT,
                liaisons: D3D11_BIND_CONSTANT_BUFFER,
            };
            self.constantes[i] = Some(verifier(
                d3d.create_buffer(self.gpu()?, &b, None),
                "Constantes de rendu",
            )?);
            if i >= 3 {
                continue;
            }
            let profondeur = DescProfondeur {
                active: true,
                ecriture: if i != 0 {
                    D3D11_DEPTH_WRITE_MASK_ZERO
                } else {
                    D3D11_DEPTH_WRITE_MASK_ALL
                },
                comparaison: if i == 1 {
                    D3D11_COMPARISON_EQUAL
                } else {
                    D3D11_COMPARISON_LESS_EQUAL
                },
            };
            self.profondeur_etats[i] = Some(verifier(
                d3d.create_depth_stencil_state(self.gpu()?, &profondeur),
                "État de profondeur",
            )?);
            let melange = DescMelange {
                masque: if i == 1 {
                    0
                } else {
                    D3D11_COLOR_WRITE_ENABLE_ALL
                },
                actif: i == 2,
                source: D3D11_BLEND_ONE,
                source_alpha: D3D11_BLEND_ONE,
                destination: D3D11_BLEND_INV_SRC_ALPHA,
                destination_alpha: D3D11_BLEND_INV_SRC_ALPHA,
                operation: D3D11_BLEND_OP_ADD,
                operation_alpha: D3D11_BLEND_OP_ADD,
            };
            self.melanges[i] = Some(verifier(
                d3d.create_blend_state(self.gpu()?, &melange),
                "État de transparence",
            )?);
        }
        for (i, nom) in NOMS.into_iter().enumerate() {
            let Some(nom) = nom else { continue };
            let chemin = self
                .ressources
                .join("Maillages")
                .join(format!("{nom}.sommets"));
            let lu = lire_maillage(&chemin)?;
            self.formes[i] = self.charger(&lu, size_of::<Sommet>() as u32)?;
        }
        let w = Plateforme::Windows;
        let rang = |f: Forme| f.rang(w) as usize;
        self.formes[rang(Forme::Bloc)] = self.charger_sommets(&decors::cube())?;
        use decors::bonus::Silhouette as S;
        for (forme, silhouette) in [
            (Forme::Capsule, S::Gelule),
            (Forme::Comprime, S::Cachet),
            (Forme::LootPastille, S::Pastille),
            (Forme::LootFiole, S::Fiole),
            (Forme::LootCristal, S::Cristal),
        ] {
            self.formes[rang(forme)] =
                self.charger_sommets(&decors::bonus::maillage(silhouette))?;
        }
        self.formes[rang(Forme::ArbreSerre)] =
            self.charger_sommets(&decors::serre::maillage(w, false))?;
        self.formes[rang(Forme::FougereSerre)] =
            self.charger_sommets(&decors::serre::maillage(w, true))?;
        let (travers, longueur) = relief::Reglage::de(w).grille;
        self.grille_onde = self.charger_sommets(&relief::maillage(travers, longueur))?;
        self.peau_capsule =
            self.charger_sommets(&relief::maillage(relief::PEAU.0, relief::PEAU.1))?;
        self.ferrures_cockpit = self.charger_sommets(&cockpit::maillage())?;
        self.veines_fractales = self.charger_sommets(&prisme::maillage())?;
        for (i, rond) in [false, true].into_iter().enumerate() {
            self.arches_conte[i] = self.charger_sommets(&transe::maillage(rond))?;
        }
        let mut filtre = DescFiltre {
            filtre: D3D11_FILTER_ANISOTROPIC,
            u: D3D11_TEXTURE_ADDRESS_WRAP,
            v: D3D11_TEXTURE_ADDRESS_WRAP,
            w: D3D11_TEXTURE_ADDRESS_WRAP,
            anisotropie: 4,
            comparaison: D3D11_COMPARISON_NEVER,
            niveau_max: D3D11_FLOAT32_MAX,
        };
        self.repete = Some(verifier(
            d3d.create_sampler_state(self.gpu()?, &filtre),
            "Filtrage des surfaces",
        )?);
        filtre.filtre = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        filtre.v = D3D11_TEXTURE_ADDRESS_CLAMP;
        self.equirect = Some(verifier(
            d3d.create_sampler_state(self.gpu()?, &filtre),
            "Filtrage de l'environnement HDR",
        )?);
        filtre.u = D3D11_TEXTURE_ADDRESS_CLAMP;
        self.bord = Some(verifier(
            d3d.create_sampler_state(self.gpu()?, &filtre),
            "Filtrage miroir et composition",
        )?);
        self.charger_environnement()
    }
    fn gpu(&self) -> Resultat<&D::Gpu> {
        self.gpu
            .as_ref()
            .ok_or_else(|| Erreur::Execution("Appareil Direct3D absent".into()))
    }
    fn commandes(&self) -> Resultat<&D::Commandes> {
        self.commandes
            .as_ref()
            .ok_or_else(|| Erreur::Execution("Appareil Direct3D absent".into()))
    }
    fn compiler(&self, entree: &str, profil: &str, options: &[(&str, &str)]) -> Resultat<D::Code> {
        self.d3d
            .compiler(self.source, FICHIER, options, entree, profil, DRAPEAUX)
            .map_err(|e| match e.message {
                Some(texte) => Erreur::Execution(String::from_utf8_lossy(&texte).into_owned()),
                None => Erreur::Systeme(e.code, "Compilation HLSL FERRO"),
            })
    }
    fn charger(&self, donnees: &[u8], pas: u32) -> Resultat<Maillage<D>> {
        if donnees.is_empty() {
            return Ok(Maillage::default());
        }
        let d = DescTampon {
            octets: donnees.len() as u32,
            usage: D3D11_USAGE_IMMUTABLE,
            liaisons: D3D11_BIND_VERTEX_BUFFER,
        };
        let buffer = verifier(
            self.d3d.create_buffer(self.gpu()?, &d, Some(donnees)),
            "Maillage FERRO Direct3D",
        )?;
        Ok(Maillage {
            buffer: Some(buffer),
            sommets: (donnees.len() / pas as usize) as u32,
            pas,
        })
    }
    fn charger_sommets(&self, m: &[Sommet]) -> Resultat<Maillage<D>> {
        self.charger(&octets_sommets(m), size_of::<Sommet>() as u32)
    }
    fn charger_environnement(&mut self) -> Resultat<()> {
        let invalide = || Erreur::Execution("Environnement HDR invalide".into());
        let mut f = File::open(self.ressources.join("Neons.rgba16f")).map_err(|_| invalide())?;
        let mut mot = || {
            let mut t = [0; 4];
            f.read_exact(&mut t)
                .map(|()| u32::from_le_bytes(t))
                .map_err(|_| invalide())
        };
        let (w, h) = (mot()?, mot()?);
        if w == 0 || h == 0 || w > 8192 || h > 4096 {
            return Err(invalide());
        }
        let mut pcm = vec![0; w as usize * h as usize * 8];
        if f.read_exact(&mut pcm).is_err() {
            return execution("Environnement HDR incomplet");
        }
        let t = DescTexture {
            largeur: w,
            hauteur: h,
            tranches: 1,
            echantillons: 1,
            format: DXGI_FORMAT_R16G16B16A16_FLOAT,
            liaisons: D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE,
            divers: D3D11_RESOURCE_MISC_GENERATE_MIPS,
            ..Default::default()
        };
        let d3d = &self.d3d;
        let texture = verifier(
            d3d.create_texture_2d(self.gpu()?, &t),
            "Texture environnement HDR",
        )?;
        // L'original libère l'ancienne vue avant d'en demander une autre.
        self.environnement = None;
        self.environnement = Some(verifier(
            d3d.create_shader_resource_view(self.gpu()?, &texture),
            "Vue environnement HDR",
        )?);
        d3d.update_texture(self.commandes()?, &texture, &pcm, w * 8);
        d3d.generate_mips(self.commandes()?, self.environnement.as_ref());
        Ok(())
    }
    fn creer_hdr(&self, w: u32, h: u32, mip: bool, profondeur: bool) -> Resultat<CibleHdr<D>> {
        let mut cible = CibleHdr {
            w,
            h,
            ..Default::default()
        };
        let mut t = DescTexture {
            largeur: w,
            hauteur: h,
            tranches: 1,
            echantillons: 1,
            niveaux: if mip { 0 } else { 1 },
            format: DXGI_FORMAT_R16G16B16A16_FLOAT,
            liaisons: D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE,
            divers: if mip {
                D3D11_RESOURCE_MISC_GENERATE_MIPS
            } else {
                0
            },
            ..Default::default()
        };
        let (d3d, gpu) = (&self.d3d, self.gpu()?);
        let texture = verifier(d3d.create_texture_2d(gpu, &t), "Cible rendu HDR")?;
        cible.couleur = Some(verifier(
            d3d.create_render_target_view(gpu, &texture, None),
            "Vue cible HDR",
        )?);
        cible.source = Some(verifier(
            d3d.create_shader_resource_view(gpu, &texture),
            "Vue source HDR",
        )?);
        if profondeur {
            t.niveaux = 1;
            t.divers = 0;
            t.format = DXGI_FORMAT_D32_FLOAT;
            t.liaisons = D3D11_BIND_DEPTH_STENCIL;
            // La texture de couleur est lâchée avant que l'autre soit demandée.
            drop(texture);
            let z = verifier(d3d.create_texture_2d(gpu, &t), "Profondeur miroir")?;
            cible.profondeur = Some(verifier(
                d3d.create_depth_stencil_view(gpu, &z),
                "Vue profondeur miroir",
            )?);
        }
        Ok(cible)
    }
    /// Les deux cartes d'une matière : couleur et normales. Huit jeux restent
    /// en mémoire, même après de longues parties d'Infini.
    fn charger_surface(&mut self, nom: &str) -> Resultat<Cartes<D>> {
        let nom = if nom.is_empty() { "riveted_steel" } else { nom };
        if let Some(entree) = self.textures.get_mut(nom) {
            self.horloge_textures += 1;
            entree.dernier = self.horloge_textures;
            return Ok(entree.images.clone());
        }
        let dossier = self.ressources.join("Surfaces");
        let (gpu, commandes) = (self.gpu()?, self.commandes()?);
        let couleur = self.surfaces.png(
            gpu,
            commandes,
            &dossier.join(format!("T_{nom}_BC.png")),
            true,
        )?;
        let normales = self.surfaces.png(
            gpu,
            commandes,
            &dossier.join(format!("T_{nom}_N.png")),
            false,
        )?;
        if self.textures.len() >= SURFACES_GARDEES {
            // La plus anciennement servie ; la première en cas d'égalité.
            let mut ancienne: Option<(&String, u64)> = None;
            for (cle, entree) in &self.textures {
                if ancienne.is_none_or(|(_, dernier)| entree.dernier < dernier) {
                    ancienne = Some((cle, entree.dernier));
                }
            }
            if let Some(cle) = ancienne.map(|(cle, _)| cle.clone()) {
                self.textures.remove(&cle);
            }
        }
        self.horloge_textures += 1;
        let images = [Some(couleur), Some(normales)];
        // `emplace` ne remplace pas : la clé est absente, voir plus haut.
        let entree = EntreeSurface {
            images: images.clone(),
            dernier: self.horloge_textures,
        };
        self.textures.insert(nom.to_string(), entree);
        Ok(images)
    }

    /// Vrai si le rendu est logiciel, demandé ou de repli.
    pub fn warp(&self) -> bool {
        self.logiciel
    }
    pub fn arches_dessinees(&self) -> u32 {
        self.arches_visible
    }
    pub fn veines_dessinees(&self) -> u32 {
        self.veines_visibles
    }
    pub fn traits_oeil_dessines(&self) -> u32 {
        self.traits_oeil_visibles
    }
    /// Appareil qui dessine, pour [`identite::identifier_dxgi`].
    pub fn peripherique(&self) -> Option<&D::Gpu> {
        self.gpu.as_ref()
    }
    /// File d'images relue sur l'appareil : une fenêtre WARP est attendue.
    pub fn latence_warp(&self) -> Resultat<u32> {
        if !self.logiciel || self.chaine.is_none() {
            return execution("Fenetre WARP attendue");
        }
        let dxgi = verifier(
            self.d3d.dxgi(self.gpu()?, InterfaceDxgi::Un),
            "WARP : IDXGIDevice1 inaccessible",
        )?;
        verifier(
            self.d3d.get_maximum_frame_latency(&dxgi),
            "WARP : relecture de la file DXGI",
        )
    }
    /// Lumière d'impact de la prochaine image : position et teinte.
    pub fn lumiere(&mut self, p: V4, c: V4) {
        self.impact = p;
        self.eclat = c;
    }
    /// Refait les cibles à la taille de la fenêtre. Sans effet si elle est
    /// nulle ou inchangée.
    pub fn dimensionner(&mut self, w: u32, h: u32) -> Resultat<()> {
        if w == 0 || h == 0 || (w == self.largeur && h == self.hauteur) {
            return Ok(());
        }
        let d3d = self.d3d.clone();
        d3d.om_set_render_targets(self.commandes()?, &[], None);
        d3d.ps_set_shader_resources(self.commandes()?, 0, &[None; 6]);
        self.cible = None;
        self.profondeur = None;
        self.texture = None;
        let mut t = DescTexture {
            largeur: w,
            hauteur: h,
            niveaux: 1,
            tranches: 1,
            echantillons: 1,
            usage: D3D11_USAGE_DEFAULT,
            // La vue sRGB sur une texture UNORM typée n'est permise que pour
            // le tampon DXGI : la cible d'essai est sRGB dès sa création.
            format: DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,
            liaisons: D3D11_BIND_RENDER_TARGET,
            ..Default::default()
        };
        if let Some(chaine) = &self.chaine {
            verifier(d3d.resize_buffers(chaine, w, h), "Redimensionnement DXGI")?;
            self.texture = Some(verifier(
                d3d.get_buffer(chaine, 0),
                "Image de la fenêtre DXGI",
            )?);
        } else {
            self.texture = Some(verifier(
                d3d.create_texture_2d(self.gpu()?, &t),
                "Image hors écran",
            )?);
        }
        let v = DescVueCible {
            format: DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,
            dimension: D3D11_RTV_DIMENSION_TEXTURE2D,
        };
        if let Some(texture) = &self.texture {
            self.cible = Some(verifier(
                d3d.create_render_target_view(self.gpu()?, texture, Some(&v)),
                "Cible couleur",
            )?);
        }
        t.format = DXGI_FORMAT_D32_FLOAT;
        t.liaisons = D3D11_BIND_DEPTH_STENCIL;
        let z = verifier(d3d.create_texture_2d(self.gpu()?, &t), "Tampon profondeur")?;
        self.profondeur = Some(verifier(
            d3d.create_depth_stencil_view(self.gpu()?, &z),
            "Vue profondeur",
        )?);
        self.scene_hdr = self.creer_hdr(w, h, false, false)?;
        self.reflet_hdr = self.creer_hdr(max_std(1, w / 2), max_std(1, h / 2), true, true)?;
        self.halo_hdr = self.creer_hdr(max_std(1, w / 4), max_std(1, h / 4), false, false)?;
        self.largeur = w;
        self.hauteur = h;
        Ok(())
    }
    /// Image BGRA du tableau de bord, de `w` × `h` points. Sans effet si elle
    /// manque, si elle est vide ou trop courte.
    pub fn charger_cockpit(&mut self, w: u32, h: u32, image: Option<&[u8]>) -> Resultat<()> {
        let Some(image) = image else { return Ok(()) };
        if w == 0 || h == 0 || (image.len() as u128) < u128::from(w) * u128::from(h) * 4 {
            return Ok(());
        }
        let d3d = self.d3d.clone();
        if self.cockpit_texture.is_none() || w != self.cockpit_w || h != self.cockpit_h {
            let t = DescTexture {
                largeur: w,
                hauteur: h,
                tranches: 1,
                niveaux: 1,
                format: DXGI_FORMAT_B8G8R8A8_UNORM_SRGB,
                echantillons: 1,
                usage: D3D11_USAGE_DEFAULT,
                liaisons: D3D11_BIND_SHADER_RESOURCE,
                ..Default::default()
            };
            self.cockpit_texture = None;
            self.cockpit_texture = Some(verifier(
                d3d.create_texture_2d(self.gpu()?, &t),
                "Texture cockpit",
            )?);
            self.cockpit_vue = None;
            if let Some(texture) = &self.cockpit_texture {
                self.cockpit_vue = Some(verifier(
                    d3d.create_shader_resource_view(self.gpu()?, texture),
                    "Vue cockpit",
                )?);
            }
            self.cockpit_w = w;
            self.cockpit_h = h;
        }
        if let Some(texture) = &self.cockpit_texture {
            d3d.update_texture(self.commandes()?, texture, image, w.wrapping_mul(4));
        }
        Ok(())
    }

    /// Relit l'image rendue et compte ses points éclairés ; `bmp` en reçoit en
    /// plus une copie. L'original lit sans contrôle : ici, une image absente ou
    /// plus petite que la fenêtre est une erreur.
    pub fn couleurs(&self, bmp: Option<&Path>) -> Resultat<u32> {
        let Some(texture) = &self.texture else {
            return execution("Aucune image à relire");
        };
        let d3d = &self.d3d;
        let mut d = d3d.get_desc(texture);
        d.usage = D3D11_USAGE_STAGING;
        d.liaisons = 0;
        d.acces = D3D11_CPU_ACCESS_READ;
        let lecture = verifier(d3d.create_texture_2d(self.gpu()?, &d), "Tampon de lecture")?;
        d3d.copy_resource(self.commandes()?, &lecture, texture);
        let (largeur, hauteur) = (self.largeur as usize, self.hauteur as usize);
        let mut dif = Some(0);
        let mut bgra = Vec::new();
        let mut lire = |image: &[u8], pas: u32| {
            if bmp.is_some() {
                bgra.reserve(largeur.saturating_mul(hauteur).saturating_mul(4));
            }
            for y in 0..hauteur {
                for x in 0..largeur {
                    let debut = y * pas as usize + x * 4;
                    let Some(&[r, v, b, a]) = image
                        .get(debut..debut + 4)
                        .and_then(|p| <&[u8; 4]>::try_from(p).ok())
                    else {
                        dif = None;
                        return;
                    };
                    if r > 35 || v > 36 || b > 42 {
                        dif = dif.map(|n: u32| n + 1);
                    }
                    if bmp.is_some() {
                        bgra.extend([b, v, r, a]);
                    }
                }
            }
        };
        verifier(
            d3d.map(self.commandes()?, &lecture, D3D11_MAP_READ, &mut lire),
            "Lecture Direct3D",
        )?;
        let Some(dif) = dif else {
            return execution("Image plus petite que la fenêtre");
        };
        if let Some(bmp) = bmp {
            let taille = bgra.len() as u32;
            let mut entete = Vec::with_capacity(54);
            // BITMAPFILEHEADER puis BITMAPINFOHEADER, lignes de haut en bas.
            entete.extend(0x4d42u16.to_le_bytes());
            entete.extend(54u32.wrapping_add(taille).to_le_bytes());
            entete.extend([0; 4]);
            entete.extend(54u32.to_le_bytes());
            entete.extend(40u32.to_le_bytes());
            entete.extend((self.largeur as i32).to_le_bytes());
            entete.extend((self.hauteur as i32).wrapping_neg().to_le_bytes());
            entete.extend(1u16.to_le_bytes());
            entete.extend(32u16.to_le_bytes());
            entete.extend(0u32.to_le_bytes());
            entete.extend(taille.to_le_bytes());
            entete.extend([0; 16]);
            let ecrit = File::create(bmp).and_then(|mut f| {
                f.write_all(&entete)?;
                f.write_all(&bgra)
            });
            if ecrit.is_err() {
                return execution("Capture D3D illisible");
            }
        }
        Ok(dif)
    }
}

fn lire_maillage(chemin: &Path) -> Resultat<Vec<u8>> {
    let invalide = || Erreur::Execution("Ressource de maillage invalide".into());
    let mut f = File::open(chemin).map_err(|_| invalide())?;
    let n = f
        .metadata()
        .ok()
        .filter(|m| m.is_file())
        .map_or(0, |m| m.len());
    if n == 0 || n > 32 * 1024 * 1024 || n % TRIANGLE as u64 != 0 {
        return Err(invalide());
    }
    let mut data = vec![0; n as usize];
    if f.read_exact(&mut data).is_err() {
        return execution("Lecture de maillage incomplète");
    }
    Ok(data)
}

#[cfg(test)]
mod tests {
    use super::faux::Faux;
    use super::*;
    #[test]
    fn sans_ressources_tout_est_libere() {
        let faux = Faux::nouveau(Box::new(std::io::sink()));
        let absent = Path::new("/dossier/absent");
        let m = Moteur::nouveau(faux.clone(), 0, true, absent, Reglages::default());
        let attendu = Erreur::Execution("Ressource de maillage invalide".into());
        assert_eq!(m.err(), Some(attendu));
        assert_eq!(faux.vivants(), 0);
    }
    #[test]
    fn repli_logiciel_refuse() {
        let faux = Faux::nouveau(Box::new(std::io::sink()));
        faux.regler(|r| (r.sans_materiel, r.sans_warp) = (true, true));
        let m = Moteur::nouveau(faux.clone(), 1, false, Path::new("."), Reglages::default());
        let attendu = Erreur::Systeme(
            DXGI_ERROR_UNSUPPORTED,
            "Initialisation du moteur Direct3D 11",
        );
        assert_eq!(m.err(), Some(attendu));
        assert_eq!(faux.vivants(), 0);
    }
}
