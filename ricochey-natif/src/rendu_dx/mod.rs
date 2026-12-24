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
#[cfg(any(test, feature = "essais"))]
pub mod faux;
pub mod identite;
pub mod refraction;
pub mod surfaces;
pub mod tri;

use camera_demo as windemo;
use d3d::*;
use ferro_rendu::V4;
use refraction::Refraction;
use ricochey::decors::{self, Plateforme, Sommet, cockpit, navette, prisme, relief, transe};
use ricochey::effets::{Effets, relief_capsule};
use ricochey::maillage;
use ricochey::nombres::{max_std, min_std};
use ricochey::realisation;
use ricochey::ressources::maillages::TRIANGLE;
use ricochey::scene::{Camera, Dessin, Forme, PorteActive, Pose, Scene, Surface};
use ricochey::types::GenreBonus;
use std::collections::BTreeMap;
use std::fs::File;
use std::io::{Read, Write};
use std::path::{Path, PathBuf};
use surfaces::Surfaces;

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
/// Vision d'une capsule dans le volume du couloir (112 octets).
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct TranseVolume {
    /// Dose, âge, motif et nombre de sas.
    pub dose: V4,
    /// Profondeur des sas les plus proches de l'œil.
    pub sas: [f32; 16],
    pub reglages: V4,
    pub glyphes: V4,
}
const _: () = assert!(size_of::<TranseVolume>() == 112);

/// `std::lower_bound` de libc++ sur des paires, y compris devant des NaN.
fn borne_inferieure(repere: &[(f32, f32)], valeur: (f32, f32)) -> usize {
    let avant = |a: (f32, f32), b: (f32, f32)| a.0 < b.0 || (!(b.0 < a.0) && a.1 < b.1);
    let (mut premier, mut longueur) = (0, repere.len());
    while longueur != 0 {
        let moitie = longueur / 2;
        if avant(repere[premier + moitie], valeur) {
            premier += moitie + 1;
            longueur -= moitie + 1;
        } else {
            longueur = moitie;
        }
    }
    premier
}
/// Constantes du volume pour l'image `plan` : nulles sans dose.
pub fn volume_capsule(
    plan: &Scene,
    effets: &Effets,
    confort: bool,
    teinte: bool,
    forte: bool,
    vert_dub: bool,
) -> TranseVolume {
    let mut volume = TranseVolume::default();
    let dose = effets.dose_capsule(confort);
    if dose <= 0.001 {
        return volume;
    }
    // Les seize sas les plus proches de l'œil, du plus près au plus loin.
    let mut repere = [(0f32, 0f32); 16];
    let mut compte = 0;
    for o in plan.objets.iter().filter(|o| o.porte >= 0) {
        let z = o.pose.centre.0[2];
        let valeur = ((z - plan.vue.oeil.0[2]).abs(), z);
        let rang = borne_inferieure(&repere[..compte], valeur);
        if rang == repere.len() {
            continue;
        }
        let fin = if compte == repere.len() {
            compte - 1
        } else {
            compte += 1;
            compte - 1
        };
        repere.copy_within(rang..fin, rang + 1);
        repere[rang] = valeur;
    }
    for (sas, r) in volume.sas.iter_mut().zip(&repere[..compte]) {
        *sas = r.1;
    }
    let genre = effets.capsule_son;
    let variante = if !vert_dub && genre == GenreBonus::Ganja {
        0
    } else {
        relief_capsule(genre, true) as i32
    };
    let motif = effets.motif as i32 + if teinte { 0 } else { 4 } + variante;
    volume.dose = V4([
        dose,
        effets.duree_vision * (1. - effets.arcade),
        motif as f32,
        compte as f32,
    ]);
    volume.reglages.0[0] = if forte { 1. } else { 0. };
    volume
}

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
fn octets_pose(p: &Pose) -> Vec<u8> {
    let [[a, b], [c, d]] = p.ouvertures;
    octets_v4(&[
        p.centre, p.taille, p.angles, p.teinte, p.matiere, a, b, c, d,
    ])
}
fn octets_camera(c: &Camera) -> Vec<u8> {
    octets_v4(&[c.projection, c.monde, c.ambiance, c.neon, c.oeil])
}
fn octets_geometrie(p: &PoseGeometrie) -> Vec<u8> {
    octets_v4(&[p.centre, p.taille, p.commande])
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
        if w == 0 || h == 0 || (image.len() as u64) < u64::from(w) * u64::from(h) * 4 {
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

    pub fn triangles_vaisseau_demo(&self) -> u32 {
        self.triangles_navette
    }
    pub fn nez_vaisseau_demo(&self) -> f32 {
        self.avant_navette
    }
    /// Un seul essai : un échec reste acquis.
    fn preparer_navette(&mut self) -> bool {
        if self.navette_essaye {
            return self.navette[navette::Matiere::Verriere as usize]
                .buffer
                .is_some();
        }
        self.navette_essaye = true;
        let lots = navette::maillage();
        let mut total = 0;
        for lot in &lots {
            if lot.is_empty() || lot.len() % 3 != 0 {
                return false;
            }
            total += lot.len() / 3;
            for v in lot {
                self.avant_navette = max_std(self.avant_navette, v.p.0[2]);
            }
        }
        if total < 1550 || total > navette::BUDGET_TRIANGLES {
            return false;
        }
        let mut resultat: [Maillage<D>; navette::NOMBRE] = Default::default();
        for (maille, lot) in resultat.iter_mut().zip(&lots) {
            match self.charger_sommets(lot) {
                Ok(m) => *maille = m,
                Err(_) => return false,
            }
        }
        self.navette = resultat;
        self.triangles_navette = total as u32;
        true
    }
    /// Un seul essai : un échec reste acquis.
    fn initialiser_camera_demo(&mut self) -> bool {
        if self.camera_demo_essaye {
            return self.vertex_demo.is_some()
                && self.pixel_demo.is_some()
                && self.constante_demo.is_some();
        }
        self.camera_demo_essaye = true;
        self.programmes_demo().is_ok()
    }
    fn programmes_demo(&mut self) -> Resultat<()> {
        let d3d = self.d3d.clone();
        let code = self.compiler("tunnelDemo", "vs_5_0", &OPTION_DEMO)?;
        self.vertex_demo = None;
        self.vertex_demo = Some(verifier(
            d3d.create_vertex_shader(self.gpu()?, &code),
            "Sommet caméra Démo QA",
        )?);
        let surface = self.compiler("surfaceDemo", "ps_5_0", &OPTION_DEMO)?;
        self.pixel_demo = None;
        self.pixel_demo = Some(verifier(
            d3d.create_pixel_shader(self.gpu()?, &surface),
            "Matière navette Démo",
        )?);
        let b = DescTampon {
            octets: size_of::<windemo::Base>() as u32,
            usage: D3D11_USAGE_DEFAULT,
            liaisons: D3D11_BIND_CONSTANT_BUFFER,
        };
        self.constante_demo = None;
        self.constante_demo = Some(verifier(
            d3d.create_buffer(self.gpu()?, &b, None),
            "Base caméra Démo QA",
        )?);
        Ok(())
    }
    /// Charge la navette et les programmes de la vue extérieure, avant la
    /// première coupe.
    pub fn preparer_exterieur_demo(&mut self) -> bool {
        self.preparer_navette() && self.initialiser_camera_demo()
    }
    /// Plan extérieur de la démonstration, navette à la profondeur `z`. Faux :
    /// rien n'est dessiné et l'appelant garde la vue du cockpit. Comme sous
    /// Metal, un plan extérieur n'a ni miroir ni optique axiale.
    pub fn rendre_exterieur_demo(
        &mut self,
        plan: &Scene,
        p: &realisation::Plan,
        z: f32,
        cockpit: bool,
        presenter: bool,
    ) -> Resultat<bool> {
        let (projection, monde) = (plan.vue.projection.0, plan.vue.monde.0);
        if !p.exterieur()
            || !z.is_finite()
            || plan.vue.ambiance.0[3] > 0.5
            || !realisation::format(projection[0].into(), projection[1].into())
            || !realisation::navette_cadree(p, z.into(), projection[0] / projection[1], monde[1])
            || !self.preparer_exterieur_demo()
            || z + self.avant_navette + 30. >= monde[2]
        {
            return Ok(false);
        }
        let oeil = windemo::Point {
            x: p.oeil.x,
            y: p.oeil.y,
            z: p.oeil.z,
        };
        let demi = windemo::Point {
            x: monde[0],
            y: monde[1],
            z: 0.,
        };
        let orientation = windemo::orienter(
            oeil, p.lacet, p.tangage, p.focale, demi, true, true, false, true,
        );
        if !windemo::active(&orientation.base) {
            return Ok(false);
        }
        let image = Image {
            miroir: false,
            cockpit,
            presenter,
            ..Default::default()
        };
        let exterieur = Exterieur {
            camera: Some(&orientation),
            navette_z: Some(z),
        };
        self.rendre_vue(plan, &image, exterieur)?;
        Ok(true)
    }
    /// Sonde d'atelier : la scène vue par `plan`, sans miroir ni tableau de
    /// bord. Faux : l'appelant reprend son rendu du cockpit.
    pub fn rendre_camera_demo(&mut self, scene: &Scene, plan: &windemo::Plan) -> Resultat<bool> {
        if !windemo::active(&plan.base)
            || scene.vue.ambiance.0[3] > 0.5
            || !self.initialiser_camera_demo()
        {
            return Ok(false);
        }
        let image = Image {
            miroir: false,
            presenter: false,
            ..Default::default()
        };
        self.rendre_vue(
            scene,
            &image,
            Exterieur {
                camera: Some(plan),
                navette_z: None,
            },
        )?;
        Ok(true)
    }

    /// Dessine l'image `plan`. Sans effet avant le premier
    /// [`Moteur::dimensionner`] réussi.
    pub fn rendre(&mut self, plan: &Scene, image: &Image<'_>) -> Resultat<()> {
        self.rendre_vue(plan, image, Exterieur::default())
    }
    fn rendre_vue(&mut self, plan: &Scene, image: &Image<'_>, ext: Exterieur<'_>) -> Resultat<()> {
        if self.cible.is_none() {
            return Ok(());
        }
        self.arches_visible = 0;
        self.veines_visibles = 0;
        self.traits_oeil_visibles = 0;
        let d3d = self.d3d.clone();
        let d = &d3d;
        {
            let c = self.commandes()?;
            d.ps_set_shader_resources(c, 3, &[None; 3]);
            d.rs_set_state(c, self.raster.as_ref());
            d.ia_set_input_layout(c, self.disposition.as_ref());
            d.ia_set_primitive_topology(c, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            d.vs_set_shader(c, self.vertex.as_ref());
            d.ps_set_shader(c, self.pixel.as_ref());
            let cb: [Option<&D::Tampon>; 7] = std::array::from_fn(|i| self.constantes[i].as_ref());
            d.vs_set_constant_buffers(c, 0, &cb);
            d.ps_set_constant_buffers(c, 0, &cb);
            d.ps_set_constant_buffers(c, 7, &[self.constantes[7].as_ref()]);
            self.constante(7, &octets_v4(&vision(&image.vision)))?;
            self.constante(6, &octets_volume(&image.volume))?;
            if let Some(camera) = ext.camera {
                let mut vue = plan.vue;
                vue.oeil = V4([camera.oeil.x, camera.oeil.y, camera.oeil.z, 0.]);
                if camera.focale > 0. {
                    vue.projection.0[2] = camera.focale;
                }
                let base = [camera.base.droite, camera.base.verticale, camera.base.avant];
                if let Some(tampon) = &self.constante_demo {
                    d.update_buffer(c, tampon, &octets_v4(&base));
                }
                d.vs_set_constant_buffers(c, 8, &[self.constante_demo.as_ref()]);
                d.vs_set_shader(c, self.vertex_demo.as_ref());
                d.ps_set_shader(c, self.pixel_demo.as_ref());
                self.constante(1, &octets_camera(&vue))?;
            } else {
                self.constante(1, &octets_camera(&plan.vue))?;
            }
            self.constante(2, &octets_reflet(&plan.reflet))?;
            self.constante(4, &octets_contacts(&plan.contacts_sol))?;
        }
        let cartes0 = self.charger_surface(plan.textures[0])?;
        let cartes1 = if plan.reflet.sections.0[1] > 0.5 {
            self.charger_surface(plan.textures[1])?
        } else {
            cartes0.clone()
        };
        let c = self.commandes()?;
        d.ps_set_samplers(
            c,
            0,
            &[
                self.repete.as_ref(),
                self.equirect.as_ref(),
                self.bord.as_ref(),
            ],
        );
        d.ps_set_shader_resources(c, 2, &[self.environnement.as_ref()]);
        let mut trace = Trace {
            plan,
            image,
            ext,
            cartes: [cartes0, cartes1],
            secteur_charge: -1,
        };
        if image.miroir {
            self.passe(&mut trace, true)?;
            let c = self.commandes()?;
            d.generate_mips(c, self.reflet_hdr.source.as_ref());
            d.ps_set_shader_resources(c, 3, &[self.reflet_hdr.source.as_ref()]);
        }
        self.passe(&mut trace, false)?;
        let c = self.commandes()?;
        d.ia_set_input_layout(c, None);
        d.vs_set_shader(c, self.plein_ecran.as_ref());
        d.om_set_blend_state(c, self.melanges[0].as_ref(), u32::MAX);
        d.om_set_depth_stencil_state(c, None, 0);
        d.om_set_render_targets(c, &[self.halo_hdr.couleur.as_ref()], None);
        self.cadre(self.halo_hdr.w, self.halo_hdr.h)?;
        d.ps_set_shader_resources(c, 4, &[self.scene_hdr.source.as_ref()]);
        d.ps_set_shader(c, self.halo_pixel.as_ref());
        d.draw(c, 3, 0);
        d.om_set_render_targets(c, &[self.cible.as_ref()], None);
        self.cadre(self.largeur, self.hauteur)?;
        d.ps_set_shader_resources(c, 5, &[self.halo_hdr.source.as_ref()]);
        d.ps_set_shader(c, self.etalonnage_pixel.as_ref());
        d.draw(c, 3, 0);
        d.ps_set_shader_resources(c, 3, &[None; 3]);
        if image.cockpit && self.cockpit_vue.is_some() {
            d.ps_set_shader_resources(c, 6, &[self.cockpit_vue.as_ref()]);
            d.ps_set_shader(c, self.cockpit_pixel.as_ref());
            d.draw(c, 3, 0);
            d.ps_set_shader_resources(c, 6, &[None]);
        }
        if let (Some(chaine), true) = (&self.chaine, image.presenter) {
            verifier(d.present(chaine, 1, 0), "Présentation DXGI")?;
        }
        Ok(())
    }
    fn constante(&self, rang: usize, donnees: &[u8]) -> Resultat<()> {
        if let Some(tampon) = &self.constantes[rang] {
            self.d3d.update_buffer(self.commandes()?, tampon, donnees);
        }
        Ok(())
    }
    fn cadre(&self, w: u32, h: u32) -> Resultat<()> {
        let v = Cadre {
            largeur: w as f32,
            hauteur: h as f32,
            loin: 1.,
            ..Default::default()
        };
        self.d3d.rs_set_viewports(self.commandes()?, &[v]);
        Ok(())
    }
    fn etats(&self, profondeur: usize, melange: usize) -> Resultat<()> {
        let c = self.commandes()?;
        self.d3d
            .om_set_depth_stencil_state(c, self.profondeur_etats[profondeur].as_ref(), 0);
        self.d3d
            .om_set_blend_state(c, self.melanges[melange].as_ref(), u32::MAX);
        Ok(())
    }
    /// Pose, géométrie, tampon de sommets et dessin d'un maillage.
    fn emettre(&self, m: &Maillage<D>, pose: &PoseGeometrie) -> Resultat<()> {
        self.constante(3, &octets_geometrie(pose))?;
        let c = self.commandes()?;
        self.d3d
            .ia_set_vertex_buffers(c, m.buffer.as_ref(), m.pas, 0);
        self.d3d.draw(c, m.sommets, 0);
        Ok(())
    }
    /// Un maillage hors de la liste des objets, posé tel quel.
    fn emettre_pose(&self, m: &Maillage<D>, p: &Pose) -> Resultat<()> {
        self.constante(0, &octets_pose(p))?;
        self.emettre(
            m,
            &PoseGeometrie {
                centre: p.centre,
                taille: p.taille,
                ..Default::default()
            },
        )
    }
    fn dessiner_navette(&self, k: usize, z: f32) -> Resultat<()> {
        let m = &navette::MATERIAUX[k];
        let p = Pose {
            centre: V4([0., 0., z, 21.]),
            taille: V4([1., 1., 1., 0.]),
            teinte: V4(m.couleur),
            matiere: V4([m.rugosite, m.metal, m.emission, k as f32]),
            ..Default::default()
        };
        self.emettre_pose(&self.navette[k], &p)
    }
    /// Un objet de la scène : sa porte est maillée au besoin, une paroi est
    /// découpée là où une onde ou la vision d'une capsule la déforment.
    fn dessin(&mut self, t: &mut Trace<'_, D>, o: &Dessin) -> Resultat<()> {
        let Trace { plan, image, .. } = *t;
        let Ok(forme) = usize::try_from(o.forme.rang(Plateforme::Windows)) else {
            return Ok(());
        };
        let cle = if o.porte >= 0 {
            let Some(porte) = plan.portes.get(o.porte as usize) else {
                return Ok(());
            };
            if !self
                .portes_actives
                .get(&porte.cle)
                .is_some_and(|p| p.identique(porte))
            {
                let trous: Vec<_> = porte.trous.iter().map(|h| h.percage()).collect();
                let sommets =
                    maillage::maillage(porte.largeur, porte.hauteur, porte.epaisseur, &trous);
                let sommets: Vec<f32> = sommets
                    .iter()
                    .flat_map(|s| [s.p, s.n, s.t])
                    .flatten()
                    .collect();
                self.portes_actives
                    .entry(porte.cle)
                    .or_insert_with(|| Porte {
                        maille: Maillage::default(),
                        description: None,
                    });
                let maille =
                    self.charger(&octets(&sommets), size_of::<maillage::Sommet>() as u32)?;
                if let Some(p) = self.portes_actives.get_mut(&porte.cle) {
                    p.maille = maille;
                    p.description = Some(porte.clone());
                }
            }
            Some(porte.cle)
        } else {
            None
        };
        let g = match cle {
            Some(cle) => match self.portes_actives.get(&cle) {
                Some(p) => &p.maille,
                None => return Ok(()),
            },
            None => &self.formes[forme],
        };
        if g.sommets == 0 {
            return Ok(());
        }
        if t.secteur_charge != o.secteur {
            t.secteur_charge = o.secteur;
            let cartes = &t.cartes[usize::from(o.secteur != 0)];
            let maps = [cartes[0].as_ref(), cartes[1].as_ref()];
            self.d3d
                .ps_set_shader_resources(self.commandes()?, 0, &maps);
        }
        self.constante(0, &octets_pose(&o.pose))?;
        let (centre, taille, monde) = (o.pose.centre, o.pose.taille, plan.vue.monde);
        let ([cx, cy, cz, cw], [tx, ty, tz, _]) = (centre.0, taille.0);
        let paroi = o.forme == Forme::Bloc && entier(cw) <= Surface::Sol as i32;
        if image.volume.dose.0[0] > 0.001 && paroi && tz > 180. {
            let face = if tx <= 5. && (cx.abs() - monde.0[0]).abs() < 8. {
                if cx < 0. { -1 } else { 1 }
            } else if ty <= 5. && (cy.abs() - monde.0[1]).abs() < 8. {
                if cy < 0. { -2 } else { 2 }
            } else {
                0
            };
            if face != 0 {
                let commande = V4([face as f32, 0., 0., 0.]);
                return self.emettre(
                    &self.peau_capsule,
                    &PoseGeometrie {
                        centre,
                        taille,
                        commande,
                    },
                );
            }
        }
        if image.relief && paroi {
            let mut face = 0;
            let mut zone = relief::Intervalle::default();
            for onde in [plan.reflet.onde, plan.reflet.onde_bis] {
                let f = relief::face(centre, taille, monde, onde);
                if f == 0 {
                    continue;
                }
                let z = relief::zone(centre, taille, f, onde);
                if face != 0 {
                    zone.debut = min_std(zone.debut, z.debut);
                    zone.fin = max_std(zone.fin, z.fin);
                } else {
                    zone = z;
                    face = f;
                }
            }
            if face != 0 && zone.fin - zone.debut > 0.01 {
                let tranche = |a: f32, b: f32, courbe: bool| -> Resultat<()> {
                    if b - a <= 0.01 {
                        return Ok(());
                    }
                    let commande = V4([if courbe { face as f32 } else { 0. }, 0., 0., 0.]);
                    let mut p = PoseGeometrie {
                        centre,
                        taille,
                        commande,
                    };
                    p.centre.0[2] = (a + b) * 0.5;
                    p.taille.0[2] = b - a;
                    self.emettre(if courbe { &self.grille_onde } else { g }, &p)
                };
                let demi = tz * 0.5;
                tranche(cz - demi, zone.debut, false)?;
                tranche(zone.debut, zone.fin, true)?;
                return tranche(zone.fin, cz + demi, false);
            }
        }
        self.emettre(
            g,
            &PoseGeometrie {
                centre,
                taille,
                ..Default::default()
            },
        )
    }
    /// Une passe : le miroir du sol, ou la scène.
    fn passe(&mut self, t: &mut Trace<'_, D>, miroir: bool) -> Resultat<()> {
        let Trace {
            plan, image, ext, ..
        } = *t;
        let d3d = self.d3d.clone();
        let (largeur, hauteur) = (self.largeur as f32, self.hauteur as f32);
        let monde = plan.vue.monde.0;
        let volume = &image.volume;
        let [dose, _, motif, sas] = volume.dose.0;
        {
            let c = self.commandes()?;
            let hdr = if miroir {
                &self.reflet_hdr
            } else {
                &self.scene_hdr
            };
            let z = if miroir {
                self.reflet_hdr.profondeur.as_ref()
            } else {
                self.profondeur.as_ref()
            };
            d3d.om_set_render_targets(c, &[hdr.couleur.as_ref()], z);
            self.cadre(hdr.w, hdr.h)?;
            let fond = if miroir {
                [0.013, 0.018, 0.032, 1.]
            } else {
                [0.002, 0.003, 0.008, 1.]
            };
            d3d.clear_render_target_view(c, hdr.couleur.as_ref(), fond);
            d3d.clear_depth_stencil_view(c, z, D3D11_CLEAR_DEPTH, 1., 0);
            let reflet = image.miroir && !miroir;
            let reglages = Passe {
                miroir: V4([
                    if miroir { 1. } else { 0. },
                    monde[1] - 3.5,
                    if reflet { largeur } else { 0. },
                    if reflet { hauteur } else { 0. },
                ]),
                composition: V4([0., 0., largeur, hauteur]),
                impact: self.impact,
                eclat: self.eclat,
            };
            let passe = [
                reglages.miroir,
                reglages.composition,
                reglages.impact,
                reglages.eclat,
            ];
            self.constante(5, &octets_v4(&passe))?;
        }
        self.etats(0, 0)?;
        let mut fondus: Vec<&Dessin> = Vec::new();
        for o in &plan.objets {
            let mat = entier(o.pose.centre.0[3]);
            let sol = mat == Surface::Sol as i32 || mat == Surface::Cadre as i32;
            if mat == Surface::Verre as i32 || mat == Surface::Fissure as i32 || (miroir && sol) {
                continue;
            }
            if o.pose.teinte.0[3] < 1. {
                fondus.push(o);
                continue;
            }
            self.dessin(t, o)?;
        }
        if let (false, Some(z)) = (miroir, ext.navette_z) {
            for k in 0..navette::Matiere::Verriere as usize {
                self.dessiner_navette(k, z)?;
            }
        }
        // Une seule pièce près de l'œil, hors du miroir et hors de la scène
        // physique.
        if !miroir && image.ferrures {
            let mut p = cockpit::montage(&plan.vue, plan.vue.ambiance.0[3] > 0.5);
            p.matiere.0[3] = if image.eclairage_cockpit { 1. } else { 0. };
            self.emettre_pose(&self.ferrures_cockpit, &p)?;
        }
        if !miroir && dose > 0.001 && motif >= 8. && motif < 16. {
            self.etats(2, 2)?;
            for o in plan.objets.iter().filter(|o| o.porte >= 0) {
                let Some(porte) = plan.portes.get(o.porte as usize) else {
                    continue;
                };
                let p = transe::montage(&o.pose, &porte.trous, &plan.vue, dose);
                if p.teinte.0[3] <= 0.001 {
                    continue;
                }
                let rond = porte.trous.first().is_some_and(|h| h.forme == "round");
                self.emettre_pose(&self.arches_conte[usize::from(rond)], &p)?;
                self.arches_visible += 1;
            }
        }
        if !miroir && !image.oeil.is_empty() {
            self.etats(2, 2)?;
            for p in image.oeil {
                self.dessin(
                    t,
                    &Dessin {
                        pose: *p,
                        forme: Forme::Bloc,
                        secteur: 0,
                        porte: -1,
                    },
                )?;
                self.traits_oeil_visibles += 1;
            }
        }
        tri::trier(&mut fondus, |a, b| a.pose.centre.0[2] > b.pose.centre.0[2]);
        for o in fondus {
            // Prépasse de profondeur : une seule surface transparente par pixel.
            self.etats(0, 1)?;
            self.dessin(t, o)?;
            self.etats(1, 2)?;
            self.dessin(t, o)?;
        }
        if !miroir {
            self.etats(2, 2)?;
            if dose > 0.001 && motif >= 32. && motif < 40. {
                let oeil = plan.vue.oeil.0[2];
                let distance = 720f32;
                let repere = ((oeil + 350.) / distance).floor() * distance;
                for i in 0..prisme::LIMITE / 2 {
                    let z = repere + (i + 1) as f32 * distance;
                    let proche = |s: &&f32| (z - **s).abs() < 205.;
                    if volume
                        .sas
                        .iter()
                        .take(usize::try_from(entier(sas)).unwrap_or(0))
                        .any(|s| proche(&s))
                    {
                        continue;
                    }
                    for cote in [-1f32, 1.] {
                        let x = cote * monde[0];
                        let paroi = plan.objets.iter().any(|o| {
                            let ([cx, _, cz, cw], [tx, _, tz, _]) =
                                (o.pose.centre.0, o.pose.taille.0);
                            entier(cw) == Surface::Paroi as i32
                                && tx <= 5.
                                && (cx - x).abs() < 8.
                                && (cz - z).abs() < tz * 0.5
                        });
                        if !paroi {
                            continue;
                        }
                        let h = 0.24 + 0.19 * (z * 0.008 + cote).sin();
                        let p = prisme::montage(z, cote, h, &plan.vue, dose);
                        if p.teinte.0[3] <= 0.001 {
                            continue;
                        }
                        self.emettre_pose(&self.veines_fractales, &p)?;
                        self.veines_visibles += 1;
                    }
                }
            }
            for o in &plan.objets {
                let mat = entier(o.pose.centre.0[3]);
                if mat == Surface::Verre as i32 || mat == Surface::Fissure as i32 {
                    self.dessin(t, o)?;
                }
                // Dans la boucle, comme l'original : la verrière est dessinée
                // une fois par objet de la scène.
                if let Some(z) = ext.navette_z {
                    self.dessiner_navette(navette::Matiere::Verriere as usize, z)?;
                }
            }
        }
        d3d.om_set_render_targets(self.commandes()?, &[], None);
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
                bgra.reserve(largeur * hauteur * 4);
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

/// Ce qu'une image garde d'un objet à l'autre.
struct Trace<'a, D: Direct3d> {
    plan: &'a Scene,
    image: &'a Image<'a>,
    ext: Exterieur<'a>,
    /// Cartes des deux secteurs, et secteur dont elles sont en place.
    cartes: [Cartes<D>; 2],
    secteur_charge: i32,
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
fn vision(r: &Refraction) -> Vec<V4> {
    [r.profil, r.signature]
        .into_iter()
        .chain(r.billes)
        .chain(r.cadres)
        .chain(r.sas)
        .collect()
}
fn octets_volume(v: &TranseVolume) -> Vec<u8> {
    let mut o = octets_v4(&[v.dose]);
    o.extend(octets(&v.sas));
    o.extend(octets_v4(&[v.reglages, v.glyphes]));
    o
}
fn octets_reflet(r: &ricochey::scene::Reflet) -> Vec<u8> {
    let v: Vec<V4> = r
        .tint
        .into_iter()
        .chain(r.mat)
        .chain(r.neon)
        .chain([
            r.sections,
            r.raquette,
            r.glow,
            r.atmosphere,
            r.arcade,
            r.chroma,
            r.optique,
        ])
        .chain([r.onde, r.onde_bis, r.rythme])
        .collect();
    octets_v4(&v)
}
fn octets_contacts(c: &ricochey::scene::ContactsSol) -> Vec<u8> {
    let v: Vec<V4> = c
        .empreintes
        .into_iter()
        .chain(c.parametres)
        .chain([c.compteur, c.appuis, c.poids_appuis])
        .collect();
    octets_v4(&v)
}
