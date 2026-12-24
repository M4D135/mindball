//! Les appels Direct3D 11, DXGI, WIC et COM du moteur, un par fonction de
//! Windows et avec ses arguments d'origine.
//!
//! Le moteur ne connaît que ce trait : sous Windows il mène au système
//! (`d3d_win`), sur Mac à un faux qui note chaque appel (`faux`), comparé à
//! l'original par `controles/comparer-rendu-dx.sh`. Les nombres sont ceux des
//! en-têtes de Windows ; `d3d_win` les confronte à la crate `windows`.
//!
//! Un objet rendu par ces fonctions est une référence COM : le lâcher la
//! libère, le copier en prend une de plus.
use std::path::Path;

/// `HRESULT`.
pub type Hresult = i32;
pub const S_OK: Hresult = 0;
pub const E_FAIL: Hresult = 0x8000_4005_u32 as i32;
pub const E_NOINTERFACE: Hresult = 0x8000_4002_u32 as i32;
pub const RPC_E_CHANGED_MODE: Hresult = 0x8001_0106_u32 as i32;
pub const DXGI_ERROR_UNSUPPORTED: Hresult = 0x887a_0004_u32 as i32;
/// `FAILED(hr)`.
pub const fn echoue(hr: Hresult) -> bool {
    hr < 0
}

pub const D3D_DRIVER_TYPE_HARDWARE: u32 = 1;
pub const D3D_DRIVER_TYPE_WARP: u32 = 5;
pub const D3D_FEATURE_LEVEL_11_0: u32 = 0xb000;
pub const D3D11_SDK_VERSION: u32 = 7;
pub const DXGI_FORMAT_UNKNOWN: u32 = 0;
pub const DXGI_FORMAT_R32G32B32A32_FLOAT: u32 = 2;
pub const DXGI_FORMAT_R16G16B16A16_FLOAT: u32 = 10;
pub const DXGI_FORMAT_R8G8B8A8_UNORM: u32 = 28;
pub const DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: u32 = 29;
pub const DXGI_FORMAT_D32_FLOAT: u32 = 40;
pub const DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: u32 = 91;
pub const DXGI_USAGE_RENDER_TARGET_OUTPUT: u32 = 0x20;
pub const DXGI_SWAP_EFFECT_FLIP_DISCARD: u32 = 4;
pub const DXGI_ADAPTER_FLAG_REMOTE: u32 = 1;
pub const DXGI_ADAPTER_FLAG_SOFTWARE: u32 = 2;
pub const D3D11_USAGE_DEFAULT: u32 = 0;
pub const D3D11_USAGE_IMMUTABLE: u32 = 1;
pub const D3D11_USAGE_STAGING: u32 = 3;
pub const D3D11_BIND_VERTEX_BUFFER: u32 = 1;
pub const D3D11_BIND_CONSTANT_BUFFER: u32 = 4;
pub const D3D11_BIND_SHADER_RESOURCE: u32 = 8;
pub const D3D11_BIND_RENDER_TARGET: u32 = 0x20;
pub const D3D11_BIND_DEPTH_STENCIL: u32 = 0x40;
pub const D3D11_CPU_ACCESS_READ: u32 = 0x20000;
pub const D3D11_RESOURCE_MISC_GENERATE_MIPS: u32 = 1;
pub const D3D11_FILL_SOLID: u32 = 3;
pub const D3D11_CULL_NONE: u32 = 1;
pub const D3D11_DEPTH_WRITE_MASK_ZERO: u32 = 0;
pub const D3D11_DEPTH_WRITE_MASK_ALL: u32 = 1;
pub const D3D11_COMPARISON_NEVER: u32 = 1;
pub const D3D11_COMPARISON_EQUAL: u32 = 3;
pub const D3D11_COMPARISON_LESS_EQUAL: u32 = 4;
pub const D3D11_BLEND_ONE: u32 = 2;
pub const D3D11_BLEND_INV_SRC_ALPHA: u32 = 6;
pub const D3D11_BLEND_OP_ADD: u32 = 1;
pub const D3D11_COLOR_WRITE_ENABLE_ALL: u8 = 15;
pub const D3D11_INPUT_PER_VERTEX_DATA: u32 = 0;
pub const D3D11_FILTER_MIN_MAG_MIP_LINEAR: u32 = 0x15;
pub const D3D11_FILTER_ANISOTROPIC: u32 = 0x55;
pub const D3D11_TEXTURE_ADDRESS_WRAP: u32 = 1;
pub const D3D11_TEXTURE_ADDRESS_CLAMP: u32 = 3;
pub const D3D11_FLOAT32_MAX: f32 = 3.402_823_466e38;
pub const D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST: u32 = 4;
pub const D3D11_RTV_DIMENSION_TEXTURE2D: u32 = 4;
pub const D3D11_CLEAR_DEPTH: u32 = 1;
pub const D3D11_MAP_READ: u32 = 1;
pub const D3DCOMPILE_ENABLE_STRICTNESS: u32 = 1 << 11;
pub const D3DCOMPILE_OPTIMIZATION_LEVEL3: u32 = 1 << 15;
pub const COINIT_MULTITHREADED: u32 = 0;
pub const CLSCTX_INPROC_SERVER: u32 = 1;
pub const GENERIC_READ: u32 = 0x8000_0000;
pub const WIC_DECODE_METADATA_CACHE_ON_DEMAND: u32 = 0;
pub const WIC_BITMAP_INTERPOLATION_MODE_FANT: u32 = 3;
pub const WIC_BITMAP_DITHER_TYPE_NONE: u32 = 0;
pub const WIC_BITMAP_PALETTE_TYPE_CUSTOM: u32 = 0;

/// `DXGI_SWAP_CHAIN_DESC` ; les champs absents restent à zéro.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct DescChaine {
    pub format: u32,
    pub echantillons: u32,
    pub usage: u32,
    pub tampons: u32,
    /// `HWND`.
    pub fenetre: isize,
    pub fenetree: bool,
    pub echange: u32,
}
/// `D3D11_TEXTURE2D_DESC`, sans donnée initiale.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct DescTexture {
    pub largeur: u32,
    pub hauteur: u32,
    pub niveaux: u32,
    pub tranches: u32,
    pub format: u32,
    pub echantillons: u32,
    pub qualite: u32,
    pub usage: u32,
    pub liaisons: u32,
    pub acces: u32,
    pub divers: u32,
}
/// `D3D11_BUFFER_DESC` ; la taille est celle du contenu.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct DescTampon {
    pub octets: u32,
    pub usage: u32,
    pub liaisons: u32,
}
/// `D3D11_INPUT_ELEMENT_DESC`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Element {
    pub semantique: &'static str,
    pub rang: u32,
    pub format: u32,
    pub entree: u32,
    pub position: u32,
    pub classe: u32,
    pub pas: u32,
}
/// `D3D11_RASTERIZER_DESC` ; les champs absents restent à zéro.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct DescRaster {
    pub remplissage: u32,
    pub rejet: u32,
    pub decoupe_profondeur: bool,
}
/// `D3D11_DEPTH_STENCIL_DESC` ; le gabarit reste à zéro.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct DescProfondeur {
    pub active: bool,
    pub ecriture: u32,
    pub comparaison: u32,
}
/// `D3D11_BLEND_DESC` : la première cible, les sept autres à zéro.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct DescMelange {
    pub actif: bool,
    pub source: u32,
    pub destination: u32,
    pub operation: u32,
    pub source_alpha: u32,
    pub destination_alpha: u32,
    pub operation_alpha: u32,
    pub masque: u8,
}
/// `D3D11_SAMPLER_DESC` ; biais, bordure et niveau minimal restent à zéro.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct DescFiltre {
    pub filtre: u32,
    pub u: u32,
    pub v: u32,
    pub w: u32,
    pub anisotropie: u32,
    pub comparaison: u32,
    pub niveau_max: f32,
}
/// `D3D11_RENDER_TARGET_VIEW_DESC` d'une texture à deux dimensions.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct DescVueCible {
    pub format: u32,
    pub dimension: u32,
}
/// `D3D11_VIEWPORT`.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Cadre {
    pub x: f32,
    pub y: f32,
    pub largeur: f32,
    pub hauteur: f32,
    pub proche: f32,
    pub loin: f32,
}
/// Les champs de `DXGI_ADAPTER_DESC1` que lit le jeu.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DescAdaptateur {
    /// UTF-16, terminé par un zéro.
    pub description: [u16; 128],
    pub vendeur: u32,
    pub modele: u32,
    pub luid_bas: u32,
    pub luid_haut: i32,
    pub flags: u32,
}
/// `IDXGIDevice` ou `IDXGIDevice1`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum InterfaceDxgi {
    Base,
    Un,
}
/// Échec de `D3DCompile`, avec le texte du compilateur s'il en a rendu un.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct EchecCompilation {
    pub code: Hresult,
    pub message: Option<Vec<u8>>,
}
/// Ce que rendent `D3D11CreateDevice` et `D3D11CreateDeviceAndSwapChain`.
pub struct Appareil<D: Direct3d + ?Sized> {
    pub gpu: D::Gpu,
    pub commandes: D::Commandes,
    pub chaine: Option<D::Chaine>,
}
/// `IWICBitmapSource` passé à un outil de WIC.
pub enum SourceWic<'a, D: Direct3d + ?Sized> {
    Image(&'a D::Image),
    Echelle(&'a D::Echelle),
}

pub trait Direct3d {
    /// `ID3D11Device`.
    type Gpu;
    /// `ID3D11DeviceContext`.
    type Commandes;
    /// `IDXGISwapChain`.
    type Chaine;
    /// `ID3DBlob` d'un programme compilé.
    type Code;
    /// `ID3D11VertexShader`.
    type Sommet;
    /// `ID3D11PixelShader`.
    type Pixel;
    /// `ID3D11InputLayout`.
    type Disposition;
    /// `ID3D11RasterizerState`.
    type Raster;
    /// `ID3D11Buffer`.
    type Tampon;
    /// `ID3D11DepthStencilState`.
    type EtatProfondeur;
    /// `ID3D11BlendState`.
    type Melange;
    /// `ID3D11SamplerState`.
    type Filtre;
    /// `ID3D11Texture2D`.
    type Texture;
    /// `ID3D11RenderTargetView`.
    type VueCible;
    /// `ID3D11ShaderResourceView`.
    type VueSource: Clone;
    /// `ID3D11DepthStencilView`.
    type VueProfondeur;
    /// `IDXGIDevice` ou `IDXGIDevice1`.
    type Dxgi;
    /// `IDXGIAdapter`.
    type Adaptateur;
    /// `IDXGIAdapter1`.
    type Adaptateur1;
    /// `IWICImagingFactory`.
    type Codec;
    /// `IWICBitmapDecoder`.
    type Decodeur;
    /// `IWICBitmapFrameDecode`.
    type Image;
    /// `IWICBitmapScaler`.
    type Echelle;
    /// `IWICFormatConverter`.
    type Convertisseur;

    /// `D3D11CreateDevice`, ou `D3D11CreateDeviceAndSwapChain` avec `chaine`.
    fn creer_appareil(
        &self,
        pilote: u32,
        niveaux: &[u32],
        chaine: Option<&DescChaine>,
    ) -> Result<Appareil<Self>, Hresult>;
    /// `D3DCompile` de `source`, nommée `fichier` dans les messages.
    fn compiler(
        &self,
        source: &str,
        fichier: &str,
        options: &[(&str, &str)],
        entree: &str,
        profil: &str,
        drapeaux: u32,
    ) -> Result<Self::Code, EchecCompilation>;
    fn create_vertex_shader(
        &self,
        gpu: &Self::Gpu,
        code: &Self::Code,
    ) -> Result<Self::Sommet, Hresult>;
    fn create_pixel_shader(
        &self,
        gpu: &Self::Gpu,
        code: &Self::Code,
    ) -> Result<Self::Pixel, Hresult>;
    fn create_input_layout(
        &self,
        gpu: &Self::Gpu,
        elements: &[Element],
        code: &Self::Code,
    ) -> Result<Self::Disposition, Hresult>;
    fn create_rasterizer_state(
        &self,
        gpu: &Self::Gpu,
        d: &DescRaster,
    ) -> Result<Self::Raster, Hresult>;
    /// `initial` a `d.octets` octets.
    fn create_buffer(
        &self,
        gpu: &Self::Gpu,
        d: &DescTampon,
        initial: Option<&[u8]>,
    ) -> Result<Self::Tampon, Hresult>;
    fn create_depth_stencil_state(
        &self,
        gpu: &Self::Gpu,
        d: &DescProfondeur,
    ) -> Result<Self::EtatProfondeur, Hresult>;
    fn create_blend_state(
        &self,
        gpu: &Self::Gpu,
        d: &DescMelange,
    ) -> Result<Self::Melange, Hresult>;
    fn create_sampler_state(
        &self,
        gpu: &Self::Gpu,
        d: &DescFiltre,
    ) -> Result<Self::Filtre, Hresult>;
    fn create_texture_2d(&self, gpu: &Self::Gpu, d: &DescTexture)
    -> Result<Self::Texture, Hresult>;
    fn create_render_target_view(
        &self,
        gpu: &Self::Gpu,
        texture: &Self::Texture,
        d: Option<&DescVueCible>,
    ) -> Result<Self::VueCible, Hresult>;
    fn create_shader_resource_view(
        &self,
        gpu: &Self::Gpu,
        texture: &Self::Texture,
    ) -> Result<Self::VueSource, Hresult>;
    fn create_depth_stencil_view(
        &self,
        gpu: &Self::Gpu,
        texture: &Self::Texture,
    ) -> Result<Self::VueProfondeur, Hresult>;
    fn get_feature_level(&self, gpu: &Self::Gpu) -> u32;

    /// `UpdateSubresource` d'un tampon entier.
    fn update_buffer(&self, c: &Self::Commandes, tampon: &Self::Tampon, donnees: &[u8]);
    /// `UpdateSubresource` du premier niveau d'une texture, `pas` octets par
    /// ligne.
    fn update_texture(
        &self,
        c: &Self::Commandes,
        texture: &Self::Texture,
        donnees: &[u8],
        pas: u32,
    );
    fn generate_mips(&self, c: &Self::Commandes, vue: Option<&Self::VueSource>);
    fn om_set_render_targets(
        &self,
        c: &Self::Commandes,
        cibles: &[Option<&Self::VueCible>],
        profondeur: Option<&Self::VueProfondeur>,
    );
    fn ps_set_shader_resources(
        &self,
        c: &Self::Commandes,
        debut: u32,
        vues: &[Option<&Self::VueSource>],
    );
    fn rs_set_state(&self, c: &Self::Commandes, etat: Option<&Self::Raster>);
    fn ia_set_input_layout(&self, c: &Self::Commandes, d: Option<&Self::Disposition>);
    fn ia_set_primitive_topology(&self, c: &Self::Commandes, topologie: u32);
    fn vs_set_shader(&self, c: &Self::Commandes, programme: Option<&Self::Sommet>);
    fn ps_set_shader(&self, c: &Self::Commandes, programme: Option<&Self::Pixel>);
    fn vs_set_constant_buffers(
        &self,
        c: &Self::Commandes,
        debut: u32,
        tampons: &[Option<&Self::Tampon>],
    );
    fn ps_set_constant_buffers(
        &self,
        c: &Self::Commandes,
        debut: u32,
        tampons: &[Option<&Self::Tampon>],
    );
    fn ps_set_samplers(&self, c: &Self::Commandes, debut: u32, filtres: &[Option<&Self::Filtre>]);
    fn om_set_depth_stencil_state(
        &self,
        c: &Self::Commandes,
        etat: Option<&Self::EtatProfondeur>,
        reference: u32,
    );
    /// Sans facteur de mélange.
    fn om_set_blend_state(&self, c: &Self::Commandes, etat: Option<&Self::Melange>, masque: u32);
    /// Un seul tampon, à l'entrée 0.
    fn ia_set_vertex_buffers(
        &self,
        c: &Self::Commandes,
        tampon: Option<&Self::Tampon>,
        pas: u32,
        position: u32,
    );
    fn draw(&self, c: &Self::Commandes, sommets: u32, debut: u32);
    fn rs_set_viewports(&self, c: &Self::Commandes, cadres: &[Cadre]);
    fn clear_render_target_view(
        &self,
        c: &Self::Commandes,
        vue: Option<&Self::VueCible>,
        couleur: [f32; 4],
    );
    fn clear_depth_stencil_view(
        &self,
        c: &Self::Commandes,
        vue: Option<&Self::VueProfondeur>,
        drapeaux: u32,
        profondeur: f32,
        gabarit: u8,
    );
    fn copy_resource(&self, c: &Self::Commandes, vers: &Self::Texture, de: &Self::Texture);
    /// `Map`, lecture par `lire`, puis `Unmap`. `lire` reçoit les lignes de
    /// l'image, espacées de `pas` octets ; la dernière peut être plus courte.
    fn map(
        &self,
        c: &Self::Commandes,
        texture: &Self::Texture,
        mode: u32,
        lire: &mut dyn FnMut(&[u8], u32),
    ) -> Result<(), Hresult>;
    fn get_desc(&self, texture: &Self::Texture) -> DescTexture;

    /// `ResizeBuffers` avec la taille seule : nombre, format et drapeaux à zéro.
    fn resize_buffers(
        &self,
        chaine: &Self::Chaine,
        largeur: u32,
        hauteur: u32,
    ) -> Result<(), Hresult>;
    fn get_buffer(&self, chaine: &Self::Chaine, rang: u32) -> Result<Self::Texture, Hresult>;
    fn present(&self, chaine: &Self::Chaine, intervalle: u32, drapeaux: u32)
    -> Result<(), Hresult>;

    /// `QueryInterface` de l'appareil.
    fn dxgi(&self, gpu: &Self::Gpu, interface: InterfaceDxgi) -> Result<Self::Dxgi, Hresult>;
    fn set_maximum_frame_latency(&self, dxgi: &Self::Dxgi, images: u32) -> Result<(), Hresult>;
    fn get_maximum_frame_latency(&self, dxgi: &Self::Dxgi) -> Result<u32, Hresult>;
    fn get_adapter(&self, dxgi: &Self::Dxgi) -> Result<Self::Adaptateur, Hresult>;
    /// `QueryInterface` vers `IDXGIAdapter1`.
    fn adaptateur1(&self, a: &Self::Adaptateur) -> Result<Self::Adaptateur1, Hresult>;
    fn get_desc1(&self, a: &Self::Adaptateur1) -> Result<DescAdaptateur, Hresult>;

    /// Rend le `HRESULT` tel quel : `S_FALSE` et `RPC_E_CHANGED_MODE` comptent.
    fn co_initialize_ex(&self, modele: u32) -> Hresult;
    fn co_uninitialize(&self);
    /// `CoCreateInstance` de `CLSID_WICImagingFactory`.
    fn creer_codec(&self) -> Result<Self::Codec, Hresult>;
    fn create_decoder_from_filename(
        &self,
        codec: &Self::Codec,
        fichier: &Path,
        acces: u32,
        options: u32,
    ) -> Result<Self::Decodeur, Hresult>;
    fn get_frame(&self, decodeur: &Self::Decodeur, rang: u32) -> Result<Self::Image, Hresult>;
    fn get_size(&self, image: &Self::Image) -> Result<(u32, u32), Hresult>;
    fn create_bitmap_scaler(&self, codec: &Self::Codec) -> Result<Self::Echelle, Hresult>;
    fn initialiser_echelle(
        &self,
        echelle: &Self::Echelle,
        source: &Self::Image,
        largeur: u32,
        hauteur: u32,
        mode: u32,
    ) -> Result<(), Hresult>;
    fn create_format_converter(&self, codec: &Self::Codec) -> Result<Self::Convertisseur, Hresult>;
    /// Vers `GUID_WICPixelFormat32bppRGBA`, sans palette ni seuil.
    fn initialiser_convertisseur(
        &self,
        convertisseur: &Self::Convertisseur,
        source: SourceWic<'_, Self>,
        trame: u32,
        palette: u32,
    ) -> Result<(), Hresult>;
    /// `CopyPixels` de l'image entière dans `sortie`, `pas` octets par ligne.
    fn copy_pixels(
        &self,
        convertisseur: &Self::Convertisseur,
        pas: u32,
        sortie: &mut [u8],
    ) -> Result<(), Hresult>;
}

/// Erreur du moteur, sous les deux formes que lance l'original.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Erreur {
    /// `std::system_error` : le `HRESULT` et l'opération en cours.
    Systeme(Hresult, &'static str),
    /// `std::runtime_error`.
    Execution(String),
}
impl std::fmt::Display for Erreur {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            Self::Systeme(code, operation) => {
                write!(f, "{operation} (HRESULT {:#010x})", *code as u32)
            }
            Self::Execution(texte) => f.write_str(texte),
        }
    }
}
impl std::error::Error for Erreur {}
pub type Resultat<T> = Result<T, Erreur>;

/// `win::verifier` : un échec de Windows devient une erreur du moteur.
pub fn verifier<T>(r: Result<T, Hresult>, operation: &'static str) -> Resultat<T> {
    r.map_err(|code| Erreur::Systeme(code, operation))
}
pub(crate) fn execution<T>(texte: &str) -> Resultat<T> {
    Err(Erreur::Execution(texte.into()))
}
