//! Le vrai Direct3D 11, avec DXGI, WIC et COM : chaque méthode du trait est
//! l'appel Windows du même nom, sans rien d'autre. Seul endroit du moteur où
//! l'on parle au système.
//!
//! Ce fichier n'a été que compilé pour Windows depuis un Mac : son exécution
//! attend l'essai WARP de `controles/essai-warp-rendu-dx.sh`.
use super::d3d::{self, *};
use std::ffi::{CString, c_void};
use std::mem::ManuallyDrop;
use std::os::windows::ffi::OsStrExt;
use std::path::Path;
use windows::Win32::Foundation::{BOOL, GENERIC_ACCESS_RIGHTS, HMODULE, HWND};
use windows::Win32::Graphics::Direct3D::Fxc::D3DCompile;
use windows::Win32::Graphics::Direct3D::{
    D3D_DRIVER_TYPE, D3D_FEATURE_LEVEL, D3D_PRIMITIVE_TOPOLOGY, D3D_SHADER_MACRO, ID3DBlob,
};
use windows::Win32::Graphics::Direct3D11 as w;
use windows::Win32::Graphics::Dxgi as g;
use windows::Win32::Graphics::Dxgi::Common as c;
use windows::Win32::Graphics::Imaging as wic;
use windows::Win32::System::Com;
use windows::core::{Interface, PCSTR, PCWSTR};

// Les nombres du trait sont ceux de Windows.
const _: () = {
    use windows::Win32::Graphics::Direct3D as d;
    assert!(D3D_DRIVER_TYPE_HARDWARE as i32 == d::D3D_DRIVER_TYPE_HARDWARE.0);
    assert!(D3D_DRIVER_TYPE_WARP as i32 == d::D3D_DRIVER_TYPE_WARP.0);
    assert!(D3D_FEATURE_LEVEL_11_0 as i32 == d::D3D_FEATURE_LEVEL_11_0.0);
    assert!(D3D11_SDK_VERSION == w::D3D11_SDK_VERSION);
    assert!(
        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST as i32 == d::D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST.0
    );
    assert!(DXGI_FORMAT_UNKNOWN as i32 == c::DXGI_FORMAT_UNKNOWN.0);
    assert!(DXGI_FORMAT_R32G32B32A32_FLOAT as i32 == c::DXGI_FORMAT_R32G32B32A32_FLOAT.0);
    assert!(DXGI_FORMAT_R16G16B16A16_FLOAT as i32 == c::DXGI_FORMAT_R16G16B16A16_FLOAT.0);
    assert!(DXGI_FORMAT_R8G8B8A8_UNORM as i32 == c::DXGI_FORMAT_R8G8B8A8_UNORM.0);
    assert!(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB as i32 == c::DXGI_FORMAT_R8G8B8A8_UNORM_SRGB.0);
    assert!(DXGI_FORMAT_D32_FLOAT as i32 == c::DXGI_FORMAT_D32_FLOAT.0);
    assert!(DXGI_FORMAT_B8G8R8A8_UNORM_SRGB as i32 == c::DXGI_FORMAT_B8G8R8A8_UNORM_SRGB.0);
    assert!(DXGI_USAGE_RENDER_TARGET_OUTPUT == g::DXGI_USAGE_RENDER_TARGET_OUTPUT.0);
    assert!(DXGI_SWAP_EFFECT_FLIP_DISCARD as i32 == g::DXGI_SWAP_EFFECT_FLIP_DISCARD.0);
    assert!(DXGI_ADAPTER_FLAG_REMOTE as i32 == g::DXGI_ADAPTER_FLAG_REMOTE.0);
    assert!(DXGI_ADAPTER_FLAG_SOFTWARE as i32 == g::DXGI_ADAPTER_FLAG_SOFTWARE.0);
    assert!(D3D11_USAGE_DEFAULT as i32 == w::D3D11_USAGE_DEFAULT.0);
    assert!(D3D11_USAGE_IMMUTABLE as i32 == w::D3D11_USAGE_IMMUTABLE.0);
    assert!(D3D11_USAGE_STAGING as i32 == w::D3D11_USAGE_STAGING.0);
    assert!(D3D11_BIND_VERTEX_BUFFER as i32 == w::D3D11_BIND_VERTEX_BUFFER.0);
    assert!(D3D11_BIND_CONSTANT_BUFFER as i32 == w::D3D11_BIND_CONSTANT_BUFFER.0);
    assert!(D3D11_BIND_SHADER_RESOURCE as i32 == w::D3D11_BIND_SHADER_RESOURCE.0);
    assert!(D3D11_BIND_RENDER_TARGET as i32 == w::D3D11_BIND_RENDER_TARGET.0);
    assert!(D3D11_BIND_DEPTH_STENCIL as i32 == w::D3D11_BIND_DEPTH_STENCIL.0);
    assert!(D3D11_CPU_ACCESS_READ as i32 == w::D3D11_CPU_ACCESS_READ.0);
    assert!(D3D11_RESOURCE_MISC_GENERATE_MIPS as i32 == w::D3D11_RESOURCE_MISC_GENERATE_MIPS.0);
    assert!(D3D11_FILL_SOLID as i32 == w::D3D11_FILL_SOLID.0);
    assert!(D3D11_CULL_NONE as i32 == w::D3D11_CULL_NONE.0);
    assert!(D3D11_DEPTH_WRITE_MASK_ZERO as i32 == w::D3D11_DEPTH_WRITE_MASK_ZERO.0);
    assert!(D3D11_DEPTH_WRITE_MASK_ALL as i32 == w::D3D11_DEPTH_WRITE_MASK_ALL.0);
    assert!(D3D11_COMPARISON_NEVER as i32 == w::D3D11_COMPARISON_NEVER.0);
    assert!(D3D11_COMPARISON_EQUAL as i32 == w::D3D11_COMPARISON_EQUAL.0);
    assert!(D3D11_COMPARISON_LESS_EQUAL as i32 == w::D3D11_COMPARISON_LESS_EQUAL.0);
    assert!(D3D11_BLEND_ONE as i32 == w::D3D11_BLEND_ONE.0);
    assert!(D3D11_BLEND_INV_SRC_ALPHA as i32 == w::D3D11_BLEND_INV_SRC_ALPHA.0);
    assert!(D3D11_BLEND_OP_ADD as i32 == w::D3D11_BLEND_OP_ADD.0);
    assert!(D3D11_COLOR_WRITE_ENABLE_ALL as i32 == w::D3D11_COLOR_WRITE_ENABLE_ALL.0);
    assert!(D3D11_INPUT_PER_VERTEX_DATA as i32 == w::D3D11_INPUT_PER_VERTEX_DATA.0);
    assert!(D3D11_FILTER_MIN_MAG_MIP_LINEAR as i32 == w::D3D11_FILTER_MIN_MAG_MIP_LINEAR.0);
    assert!(D3D11_FILTER_ANISOTROPIC as i32 == w::D3D11_FILTER_ANISOTROPIC.0);
    assert!(D3D11_TEXTURE_ADDRESS_WRAP as i32 == w::D3D11_TEXTURE_ADDRESS_WRAP.0);
    assert!(D3D11_TEXTURE_ADDRESS_CLAMP as i32 == w::D3D11_TEXTURE_ADDRESS_CLAMP.0);
    assert!(D3D11_FLOAT32_MAX == w::D3D11_FLOAT32_MAX);
    assert!(D3D11_RTV_DIMENSION_TEXTURE2D as i32 == w::D3D11_RTV_DIMENSION_TEXTURE2D.0);
    assert!(D3D11_CLEAR_DEPTH == w::D3D11_CLEAR_DEPTH.0);
    assert!(D3D11_MAP_READ as i32 == w::D3D11_MAP_READ.0);
    assert!(COINIT_MULTITHREADED as i32 == Com::COINIT_MULTITHREADED.0);
    assert!(CLSCTX_INPROC_SERVER == Com::CLSCTX_INPROC_SERVER.0);
    assert!(GENERIC_READ == windows::Win32::Foundation::GENERIC_READ.0);
    assert!(WIC_DECODE_METADATA_CACHE_ON_DEMAND as i32 == wic::WICDecodeMetadataCacheOnDemand.0);
    assert!(WIC_BITMAP_INTERPOLATION_MODE_FANT as i32 == wic::WICBitmapInterpolationModeFant.0);
    assert!(WIC_BITMAP_DITHER_TYPE_NONE as i32 == wic::WICBitmapDitherTypeNone.0);
    assert!(WIC_BITMAP_PALETTE_TYPE_CUSTOM as i32 == wic::WICBitmapPaletteTypeCustom.0);
    assert!(d3d::E_FAIL == windows::Win32::Foundation::E_FAIL.0);
    assert!(d3d::E_NOINTERFACE == windows::Win32::Foundation::E_NOINTERFACE.0);
    assert!(d3d::RPC_E_CHANGED_MODE == windows::Win32::Foundation::RPC_E_CHANGED_MODE.0);
    assert!(d3d::DXGI_ERROR_UNSUPPORTED == g::DXGI_ERROR_UNSUPPORTED.0);
    assert!(size_of::<Option<w::ID3D11Buffer>>() == size_of::<*mut c_void>());
};
// D3DCOMPILE_* : absents des constantes typées de la crate à cette version.
const _: () = {
    use windows::Win32::Graphics::Direct3D::Fxc as f;
    assert!(D3DCOMPILE_ENABLE_STRICTNESS == f::D3DCOMPILE_ENABLE_STRICTNESS);
    assert!(D3DCOMPILE_OPTIMIZATION_LEVEL3 == f::D3DCOMPILE_OPTIMIZATION_LEVEL3);
};

/// Tampon et sa taille : `UpdateSubresource` le lit en entier.
pub struct Tampon {
    brut: w::ID3D11Buffer,
    octets: u32,
}
/// Texture et ses dimensions, pour borner les lectures et les écritures.
pub struct Texture {
    brut: w::ID3D11Texture2D,
    largeur: u32,
    hauteur: u32,
}
/// `IDXGIDevice` ou `IDXGIDevice1`.
pub enum Dxgi {
    Base(g::IDXGIDevice),
    Un(g::IDXGIDevice1),
}

fn code<T>(r: windows::core::Result<T>) -> Result<T, Hresult> {
    r.map_err(|e| e.code().0)
}
/// Ce que la création a écrit, ou l'échec si elle n'a rien écrit.
fn cree<T>(r: windows::core::Result<()>, objet: Option<T>) -> Result<T, Hresult> {
    code(r)?;
    objet.ok_or(E_FAIL)
}
fn chaine(t: &str) -> CString {
    // Un zéro dans un nom l'arrête là, comme en C.
    CString::new(t.split('\0').next().unwrap_or_default()).unwrap_or_default()
}
fn nom(s: &CString) -> PCSTR {
    PCSTR(s.as_ptr().cast())
}
/// Interfaces empruntées, dans la forme que demande la crate. Elles ne sont
/// ni comptées ni libérées : celui qui les prête les garde pendant l'appel.
fn pretees<T: Interface>(objets: &[Option<&T>]) -> Vec<ManuallyDrop<Option<T>>> {
    objets
        .iter()
        // SAFETY: une interface COM est un pointeur ; la copie n'est jamais
        // lâchée, donc jamais libérée.
        .map(|o| ManuallyDrop::new(o.map(|t| unsafe { std::mem::transmute_copy(t) })))
        .collect()
}
fn tranche<T: Interface>(v: &[ManuallyDrop<Option<T>>]) -> &[Option<T>] {
    // SAFETY: ManuallyDrop est transparent : même disposition que son contenu.
    unsafe { std::slice::from_raw_parts(v.as_ptr().cast(), v.len()) }
}
fn contenu(b: &ID3DBlob) -> &[u8] {
    // SAFETY: le blob garde ses octets tant qu'il vit.
    unsafe {
        let n = b.GetBufferSize();
        if n == 0 {
            return &[];
        }
        std::slice::from_raw_parts(b.GetBufferPointer().cast(), n)
    }
}
fn description(d: &DescTexture) -> w::D3D11_TEXTURE2D_DESC {
    w::D3D11_TEXTURE2D_DESC {
        Width: d.largeur,
        Height: d.hauteur,
        MipLevels: d.niveaux,
        ArraySize: d.tranches,
        Format: c::DXGI_FORMAT(d.format as i32),
        SampleDesc: c::DXGI_SAMPLE_DESC {
            Count: d.echantillons,
            Quality: d.qualite,
        },
        Usage: w::D3D11_USAGE(d.usage as i32),
        BindFlags: d.liaisons,
        CPUAccessFlags: d.acces,
        MiscFlags: d.divers,
    }
}

/// Direct3D 11, DXGI, WIC et COM de Windows.
#[derive(Clone, Copy, Debug, Default)]
pub struct Direct3dWindows;

// Chaque bloc `unsafe` est un appel de Windows sur des interfaces que le
// système a lui-même rendues. Les pointeurs passés désignent des valeurs
// locales ou des tranches vivantes pendant l'appel, de la taille annoncée.
impl Direct3d for Direct3dWindows {
    type Gpu = w::ID3D11Device;
    type Commandes = w::ID3D11DeviceContext;
    type Chaine = g::IDXGISwapChain;
    type Code = ID3DBlob;
    type Sommet = w::ID3D11VertexShader;
    type Pixel = w::ID3D11PixelShader;
    type Disposition = w::ID3D11InputLayout;
    type Raster = w::ID3D11RasterizerState;
    type Tampon = Tampon;
    type EtatProfondeur = w::ID3D11DepthStencilState;
    type Melange = w::ID3D11BlendState;
    type Filtre = w::ID3D11SamplerState;
    type Texture = Texture;
    type VueCible = w::ID3D11RenderTargetView;
    type VueSource = w::ID3D11ShaderResourceView;
    type VueProfondeur = w::ID3D11DepthStencilView;
    type Dxgi = Dxgi;
    type Adaptateur = g::IDXGIAdapter;
    type Adaptateur1 = g::IDXGIAdapter1;
    type Codec = wic::IWICImagingFactory;
    type Decodeur = wic::IWICBitmapDecoder;
    type Image = wic::IWICBitmapFrameDecode;
    type Echelle = wic::IWICBitmapScaler;
    type Convertisseur = wic::IWICFormatConverter;

    fn creer_appareil(
        &self,
        pilote: u32,
        niveaux: &[u32],
        chaine: Option<&DescChaine>,
    ) -> Result<Appareil<Self>, Hresult> {
        let niveaux: Vec<_> = niveaux
            .iter()
            .map(|n| D3D_FEATURE_LEVEL(*n as i32))
            .collect();
        let (pilote, aucun) = (
            D3D_DRIVER_TYPE(pilote as i32),
            w::D3D11_CREATE_DEVICE_FLAG(0),
        );
        let (mut gpu, mut commandes, mut echange) = (None, None, None);
        let r = match chaine {
            None => unsafe {
                w::D3D11CreateDevice(
                    None,
                    pilote,
                    HMODULE::default(),
                    aucun,
                    Some(&niveaux),
                    D3D11_SDK_VERSION,
                    Some(&mut gpu),
                    None,
                    Some(&mut commandes),
                )
            },
            Some(d) => {
                let d = g::DXGI_SWAP_CHAIN_DESC {
                    BufferDesc: c::DXGI_MODE_DESC {
                        Format: c::DXGI_FORMAT(d.format as i32),
                        ..Default::default()
                    },
                    SampleDesc: c::DXGI_SAMPLE_DESC {
                        Count: d.echantillons,
                        Quality: 0,
                    },
                    BufferUsage: g::DXGI_USAGE(d.usage),
                    BufferCount: d.tampons,
                    OutputWindow: HWND(d.fenetre),
                    Windowed: BOOL::from(d.fenetree),
                    SwapEffect: g::DXGI_SWAP_EFFECT(d.echange as i32),
                    Flags: 0,
                };
                unsafe {
                    w::D3D11CreateDeviceAndSwapChain(
                        None,
                        pilote,
                        HMODULE::default(),
                        aucun,
                        Some(&niveaux),
                        D3D11_SDK_VERSION,
                        Some(&d),
                        Some(&mut echange),
                        Some(&mut gpu),
                        None,
                        Some(&mut commandes),
                    )
                }
            }
        };
        code(r)?;
        let (Some(gpu), Some(commandes)) = (gpu, commandes) else {
            return Err(E_FAIL);
        };
        if chaine.is_some() && echange.is_none() {
            return Err(E_FAIL);
        }
        Ok(Appareil {
            gpu,
            commandes,
            chaine: echange,
        })
    }
    fn compiler(
        &self,
        source: &str,
        fichier: &str,
        options: &[(&str, &str)],
        entree: &str,
        profil: &str,
        drapeaux: u32,
    ) -> Result<ID3DBlob, EchecCompilation> {
        let textes: Vec<(CString, CString)> = options
            .iter()
            .map(|(n, v)| (chaine(n), chaine(v)))
            .collect();
        let mut macros: Vec<D3D_SHADER_MACRO> = textes
            .iter()
            .map(|(n, v)| D3D_SHADER_MACRO {
                Name: nom(n),
                Definition: nom(v),
            })
            .collect();
        macros.push(D3D_SHADER_MACRO::default());
        let (fichier, entree, profil) = (chaine(fichier), chaine(entree), chaine(profil));
        let (mut code, mut message) = (None, None);
        // La liste des options se termine par un élément nul ; sans option,
        // l'original passe un pointeur nul.
        let r = unsafe {
            D3DCompile(
                source.as_ptr().cast(),
                source.len(),
                nom(&fichier),
                (!options.is_empty()).then_some(macros.as_ptr()),
                None,
                nom(&entree),
                nom(&profil),
                drapeaux,
                0,
                &mut code,
                Some(&mut message),
            )
        };
        match (r, code) {
            (Ok(()), Some(code)) => Ok(code),
            (r, _) => Err(EchecCompilation {
                code: r.err().map_or(E_FAIL, |e| e.code().0),
                message: message.as_ref().map(|m| contenu(m).to_vec()),
            }),
        }
    }
    fn create_vertex_shader(
        &self,
        gpu: &Self::Gpu,
        code: &ID3DBlob,
    ) -> Result<Self::Sommet, Hresult> {
        let mut s = None;
        cree(
            unsafe { gpu.CreateVertexShader(contenu(code), None, Some(&mut s)) },
            s,
        )
    }
    fn create_pixel_shader(
        &self,
        gpu: &Self::Gpu,
        code: &ID3DBlob,
    ) -> Result<Self::Pixel, Hresult> {
        let mut s = None;
        cree(
            unsafe { gpu.CreatePixelShader(contenu(code), None, Some(&mut s)) },
            s,
        )
    }
    fn create_input_layout(
        &self,
        gpu: &Self::Gpu,
        elements: &[Element],
        code: &ID3DBlob,
    ) -> Result<Self::Disposition, Hresult> {
        let noms: Vec<CString> = elements.iter().map(|e| chaine(e.semantique)).collect();
        let format: Vec<_> = elements
            .iter()
            .zip(&noms)
            .map(|(e, n)| w::D3D11_INPUT_ELEMENT_DESC {
                SemanticName: nom(n),
                SemanticIndex: e.rang,
                Format: c::DXGI_FORMAT(e.format as i32),
                InputSlot: e.entree,
                AlignedByteOffset: e.position,
                InputSlotClass: w::D3D11_INPUT_CLASSIFICATION(e.classe as i32),
                InstanceDataStepRate: e.pas,
            })
            .collect();
        let mut s = None;
        cree(
            unsafe { gpu.CreateInputLayout(&format, contenu(code), Some(&mut s)) },
            s,
        )
    }
    fn create_rasterizer_state(
        &self,
        gpu: &Self::Gpu,
        d: &DescRaster,
    ) -> Result<Self::Raster, Hresult> {
        let d = w::D3D11_RASTERIZER_DESC {
            FillMode: w::D3D11_FILL_MODE(d.remplissage as i32),
            CullMode: w::D3D11_CULL_MODE(d.rejet as i32),
            DepthClipEnable: BOOL::from(d.decoupe_profondeur),
            ..Default::default()
        };
        let mut s = None;
        cree(unsafe { gpu.CreateRasterizerState(&d, Some(&mut s)) }, s)
    }
    fn create_buffer(
        &self,
        gpu: &Self::Gpu,
        d: &DescTampon,
        initial: Option<&[u8]>,
    ) -> Result<Tampon, Hresult> {
        if initial.is_some_and(|p| p.len() < d.octets as usize) {
            return Err(E_FAIL);
        }
        let desc = w::D3D11_BUFFER_DESC {
            ByteWidth: d.octets,
            Usage: w::D3D11_USAGE(d.usage as i32),
            BindFlags: d.liaisons,
            ..Default::default()
        };
        let initial = initial.map(|p| w::D3D11_SUBRESOURCE_DATA {
            pSysMem: p.as_ptr().cast(),
            ..Default::default()
        });
        let mut s = None;
        let r = unsafe {
            gpu.CreateBuffer(
                &desc,
                initial.as_ref().map(std::ptr::from_ref),
                Some(&mut s),
            )
        };
        Ok(Tampon {
            brut: cree(r, s)?,
            octets: d.octets,
        })
    }
    fn create_depth_stencil_state(
        &self,
        gpu: &Self::Gpu,
        d: &DescProfondeur,
    ) -> Result<Self::EtatProfondeur, Hresult> {
        let d = w::D3D11_DEPTH_STENCIL_DESC {
            DepthEnable: BOOL::from(d.active),
            DepthWriteMask: w::D3D11_DEPTH_WRITE_MASK(d.ecriture as i32),
            DepthFunc: w::D3D11_COMPARISON_FUNC(d.comparaison as i32),
            ..Default::default()
        };
        let mut s = None;
        cree(unsafe { gpu.CreateDepthStencilState(&d, Some(&mut s)) }, s)
    }
    fn create_blend_state(
        &self,
        gpu: &Self::Gpu,
        d: &DescMelange,
    ) -> Result<Self::Melange, Hresult> {
        let mut desc = w::D3D11_BLEND_DESC::default();
        desc.RenderTarget[0] = w::D3D11_RENDER_TARGET_BLEND_DESC {
            BlendEnable: BOOL::from(d.actif),
            SrcBlend: w::D3D11_BLEND(d.source as i32),
            DestBlend: w::D3D11_BLEND(d.destination as i32),
            BlendOp: w::D3D11_BLEND_OP(d.operation as i32),
            SrcBlendAlpha: w::D3D11_BLEND(d.source_alpha as i32),
            DestBlendAlpha: w::D3D11_BLEND(d.destination_alpha as i32),
            BlendOpAlpha: w::D3D11_BLEND_OP(d.operation_alpha as i32),
            RenderTargetWriteMask: d.masque,
        };
        let mut s = None;
        cree(unsafe { gpu.CreateBlendState(&desc, Some(&mut s)) }, s)
    }
    fn create_sampler_state(
        &self,
        gpu: &Self::Gpu,
        d: &DescFiltre,
    ) -> Result<Self::Filtre, Hresult> {
        let d = w::D3D11_SAMPLER_DESC {
            Filter: w::D3D11_FILTER(d.filtre as i32),
            AddressU: w::D3D11_TEXTURE_ADDRESS_MODE(d.u as i32),
            AddressV: w::D3D11_TEXTURE_ADDRESS_MODE(d.v as i32),
            AddressW: w::D3D11_TEXTURE_ADDRESS_MODE(d.w as i32),
            MaxAnisotropy: d.anisotropie,
            ComparisonFunc: w::D3D11_COMPARISON_FUNC(d.comparaison as i32),
            MaxLOD: d.niveau_max,
            ..Default::default()
        };
        let mut s = None;
        cree(unsafe { gpu.CreateSamplerState(&d, Some(&mut s)) }, s)
    }
    fn create_texture_2d(&self, gpu: &Self::Gpu, d: &DescTexture) -> Result<Texture, Hresult> {
        let mut s = None;
        let r = unsafe { gpu.CreateTexture2D(&description(d), None, Some(&mut s)) };
        Ok(Texture {
            brut: cree(r, s)?,
            largeur: d.largeur,
            hauteur: d.hauteur,
        })
    }
    fn create_render_target_view(
        &self,
        gpu: &Self::Gpu,
        texture: &Texture,
        d: Option<&DescVueCible>,
    ) -> Result<Self::VueCible, Hresult> {
        // Le niveau 0 de la texture : le reste de la description est nul.
        let d = d.map(|d| w::D3D11_RENDER_TARGET_VIEW_DESC {
            Format: c::DXGI_FORMAT(d.format as i32),
            ViewDimension: w::D3D11_RTV_DIMENSION(d.dimension as i32),
            ..Default::default()
        });
        let mut s = None;
        let r = unsafe {
            gpu.CreateRenderTargetView(
                &texture.brut,
                d.as_ref().map(std::ptr::from_ref),
                Some(&mut s),
            )
        };
        cree(r, s)
    }
    fn create_shader_resource_view(
        &self,
        gpu: &Self::Gpu,
        texture: &Texture,
    ) -> Result<Self::VueSource, Hresult> {
        let mut s = None;
        cree(
            unsafe { gpu.CreateShaderResourceView(&texture.brut, None, Some(&mut s)) },
            s,
        )
    }
    fn create_depth_stencil_view(
        &self,
        gpu: &Self::Gpu,
        texture: &Texture,
    ) -> Result<Self::VueProfondeur, Hresult> {
        let mut s = None;
        cree(
            unsafe { gpu.CreateDepthStencilView(&texture.brut, None, Some(&mut s)) },
            s,
        )
    }
    fn get_feature_level(&self, gpu: &Self::Gpu) -> u32 {
        unsafe { gpu.GetFeatureLevel() }.0 as u32
    }

    fn update_buffer(&self, ctx: &Self::Commandes, tampon: &Tampon, donnees: &[u8]) {
        if donnees.len() < tampon.octets as usize {
            return;
        }
        unsafe { ctx.UpdateSubresource(&tampon.brut, 0, None, donnees.as_ptr().cast(), 0, 0) }
    }
    fn update_texture(&self, ctx: &Self::Commandes, texture: &Texture, donnees: &[u8], pas: u32) {
        if (donnees.len() as u64) < u64::from(pas) * u64::from(texture.hauteur) {
            return;
        }
        unsafe { ctx.UpdateSubresource(&texture.brut, 0, None, donnees.as_ptr().cast(), pas, 0) }
    }
    fn generate_mips(&self, ctx: &Self::Commandes, vue: Option<&Self::VueSource>) {
        unsafe { ctx.GenerateMips(vue) }
    }
    fn om_set_render_targets(
        &self,
        ctx: &Self::Commandes,
        cibles: &[Option<&Self::VueCible>],
        profondeur: Option<&Self::VueProfondeur>,
    ) {
        let v = pretees(cibles);
        unsafe { ctx.OMSetRenderTargets((!v.is_empty()).then_some(tranche(&v)), profondeur) }
    }
    fn ps_set_shader_resources(
        &self,
        ctx: &Self::Commandes,
        debut: u32,
        vues: &[Option<&Self::VueSource>],
    ) {
        let v = pretees(vues);
        unsafe { ctx.PSSetShaderResources(debut, Some(tranche(&v))) }
    }
    fn rs_set_state(&self, ctx: &Self::Commandes, etat: Option<&Self::Raster>) {
        unsafe { ctx.RSSetState(etat) }
    }
    fn ia_set_input_layout(&self, ctx: &Self::Commandes, d: Option<&Self::Disposition>) {
        unsafe { ctx.IASetInputLayout(d) }
    }
    fn ia_set_primitive_topology(&self, ctx: &Self::Commandes, topologie: u32) {
        unsafe { ctx.IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY(topologie as i32)) }
    }
    fn vs_set_shader(&self, ctx: &Self::Commandes, programme: Option<&Self::Sommet>) {
        unsafe { ctx.VSSetShader(programme, None) }
    }
    fn ps_set_shader(&self, ctx: &Self::Commandes, programme: Option<&Self::Pixel>) {
        unsafe { ctx.PSSetShader(programme, None) }
    }
    fn vs_set_constant_buffers(
        &self,
        ctx: &Self::Commandes,
        debut: u32,
        tampons: &[Option<&Tampon>],
    ) {
        let bruts: Vec<_> = tampons.iter().map(|t| t.map(|t| &t.brut)).collect();
        let v = pretees(&bruts);
        unsafe { ctx.VSSetConstantBuffers(debut, Some(tranche(&v))) }
    }
    fn ps_set_constant_buffers(
        &self,
        ctx: &Self::Commandes,
        debut: u32,
        tampons: &[Option<&Tampon>],
    ) {
        let bruts: Vec<_> = tampons.iter().map(|t| t.map(|t| &t.brut)).collect();
        let v = pretees(&bruts);
        unsafe { ctx.PSSetConstantBuffers(debut, Some(tranche(&v))) }
    }
    fn ps_set_samplers(
        &self,
        ctx: &Self::Commandes,
        debut: u32,
        filtres: &[Option<&Self::Filtre>],
    ) {
        let v = pretees(filtres);
        unsafe { ctx.PSSetSamplers(debut, Some(tranche(&v))) }
    }
    fn om_set_depth_stencil_state(
        &self,
        ctx: &Self::Commandes,
        etat: Option<&Self::EtatProfondeur>,
        reference: u32,
    ) {
        unsafe { ctx.OMSetDepthStencilState(etat, reference) }
    }
    fn om_set_blend_state(&self, ctx: &Self::Commandes, etat: Option<&Self::Melange>, masque: u32) {
        unsafe { ctx.OMSetBlendState(etat, None, masque) }
    }
    fn ia_set_vertex_buffers(
        &self,
        ctx: &Self::Commandes,
        tampon: Option<&Tampon>,
        pas: u32,
        position: u32,
    ) {
        let v = pretees(&[tampon.map(|t| &t.brut)]);
        unsafe {
            ctx.IASetVertexBuffers(
                0,
                1,
                Some(tranche(&v).as_ptr()),
                Some(&pas),
                Some(&position),
            )
        }
    }
    fn draw(&self, ctx: &Self::Commandes, sommets: u32, debut: u32) {
        unsafe { ctx.Draw(sommets, debut) }
    }
    fn rs_set_viewports(&self, ctx: &Self::Commandes, cadres: &[Cadre]) {
        let v: Vec<_> = cadres
            .iter()
            .map(|v| w::D3D11_VIEWPORT {
                TopLeftX: v.x,
                TopLeftY: v.y,
                Width: v.largeur,
                Height: v.hauteur,
                MinDepth: v.proche,
                MaxDepth: v.loin,
            })
            .collect();
        unsafe { ctx.RSSetViewports(Some(&v)) }
    }
    fn clear_render_target_view(
        &self,
        ctx: &Self::Commandes,
        vue: Option<&Self::VueCible>,
        couleur: [f32; 4],
    ) {
        unsafe { ctx.ClearRenderTargetView(vue, &couleur) }
    }
    fn clear_depth_stencil_view(
        &self,
        ctx: &Self::Commandes,
        vue: Option<&Self::VueProfondeur>,
        drapeaux: u32,
        profondeur: f32,
        gabarit: u8,
    ) {
        unsafe { ctx.ClearDepthStencilView(vue, drapeaux, profondeur, gabarit) }
    }
    fn copy_resource(&self, ctx: &Self::Commandes, vers: &Texture, de: &Texture) {
        unsafe { ctx.CopyResource(&vers.brut, &de.brut) }
    }
    fn map(
        &self,
        ctx: &Self::Commandes,
        texture: &Texture,
        mode: u32,
        lire: &mut dyn FnMut(&[u8], u32),
    ) -> Result<(), Hresult> {
        let mut m = w::D3D11_MAPPED_SUBRESOURCE::default();
        code(unsafe { ctx.Map(&texture.brut, 0, w::D3D11_MAP(mode as i32), 0, Some(&mut m)) })?;
        // Quatre octets par point : la dernière ligne s'arrête à sa largeur.
        let lignes = texture.hauteur as usize;
        let dernier = texture.largeur as usize * 4;
        if !m.pData.is_null() && lignes > 0 && m.RowPitch as usize >= dernier {
            let n = m.RowPitch as usize * (lignes - 1) + dernier;
            // SAFETY: Direct3D tient ces octets jusqu'à Unmap.
            lire(
                unsafe { std::slice::from_raw_parts(m.pData.cast(), n) },
                m.RowPitch,
            );
        } else {
            lire(&[], m.RowPitch);
        }
        unsafe { ctx.Unmap(&texture.brut, 0) };
        Ok(())
    }
    fn get_desc(&self, texture: &Texture) -> DescTexture {
        let mut d = w::D3D11_TEXTURE2D_DESC::default();
        unsafe { texture.brut.GetDesc(&mut d) };
        DescTexture {
            largeur: d.Width,
            hauteur: d.Height,
            niveaux: d.MipLevels,
            tranches: d.ArraySize,
            format: d.Format.0 as u32,
            echantillons: d.SampleDesc.Count,
            qualite: d.SampleDesc.Quality,
            usage: d.Usage.0 as u32,
            liaisons: d.BindFlags,
            acces: d.CPUAccessFlags,
            divers: d.MiscFlags,
        }
    }

    fn resize_buffers(
        &self,
        chaine: &Self::Chaine,
        largeur: u32,
        hauteur: u32,
    ) -> Result<(), Hresult> {
        code(unsafe { chaine.ResizeBuffers(0, largeur, hauteur, c::DXGI_FORMAT_UNKNOWN, 0) })
    }
    fn get_buffer(&self, chaine: &Self::Chaine, rang: u32) -> Result<Texture, Hresult> {
        let brut: w::ID3D11Texture2D = code(unsafe { chaine.GetBuffer(rang) })?;
        // Les dimensions bornent la relecture ; l'original ne les demande pas.
        let mut d = w::D3D11_TEXTURE2D_DESC::default();
        unsafe { brut.GetDesc(&mut d) };
        Ok(Texture {
            brut,
            largeur: d.Width,
            hauteur: d.Height,
        })
    }
    fn present(
        &self,
        chaine: &Self::Chaine,
        intervalle: u32,
        drapeaux: u32,
    ) -> Result<(), Hresult> {
        let hr = unsafe { chaine.Present(intervalle, drapeaux) }.0;
        if echoue(hr) { Err(hr) } else { Ok(()) }
    }

    fn dxgi(&self, gpu: &Self::Gpu, interface: InterfaceDxgi) -> Result<Dxgi, Hresult> {
        match interface {
            InterfaceDxgi::Base => code(gpu.cast()).map(Dxgi::Base),
            InterfaceDxgi::Un => code(gpu.cast()).map(Dxgi::Un),
        }
    }
    fn set_maximum_frame_latency(&self, dxgi: &Dxgi, images: u32) -> Result<(), Hresult> {
        match dxgi {
            Dxgi::Un(d) => code(unsafe { d.SetMaximumFrameLatency(images) }),
            Dxgi::Base(_) => Err(E_NOINTERFACE),
        }
    }
    fn get_maximum_frame_latency(&self, dxgi: &Dxgi) -> Result<u32, Hresult> {
        match dxgi {
            Dxgi::Un(d) => code(unsafe { d.GetMaximumFrameLatency() }),
            Dxgi::Base(_) => Err(E_NOINTERFACE),
        }
    }
    fn get_adapter(&self, dxgi: &Dxgi) -> Result<g::IDXGIAdapter, Hresult> {
        code(match dxgi {
            Dxgi::Base(d) => unsafe { d.GetAdapter() },
            Dxgi::Un(d) => unsafe { d.GetAdapter() },
        })
    }
    fn adaptateur1(&self, a: &g::IDXGIAdapter) -> Result<g::IDXGIAdapter1, Hresult> {
        code(a.cast())
    }
    fn get_desc1(&self, a: &g::IDXGIAdapter1) -> Result<DescAdaptateur, Hresult> {
        let mut d = g::DXGI_ADAPTER_DESC1::default();
        code(unsafe { a.GetDesc1(&mut d) })?;
        Ok(DescAdaptateur {
            description: d.Description,
            vendeur: d.VendorId,
            modele: d.DeviceId,
            luid_bas: d.AdapterLuid.LowPart,
            luid_haut: d.AdapterLuid.HighPart,
            flags: d.Flags,
        })
    }

    fn co_initialize_ex(&self, modele: u32) -> Hresult {
        unsafe { Com::CoInitializeEx(None, Com::COINIT(modele as i32)) }.0
    }
    fn co_uninitialize(&self) {
        unsafe { Com::CoUninitialize() }
    }
    fn creer_codec(&self) -> Result<Self::Codec, Hresult> {
        code(unsafe {
            Com::CoCreateInstance(
                &wic::CLSID_WICImagingFactory,
                None,
                Com::CLSCTX_INPROC_SERVER,
            )
        })
    }
    fn create_decoder_from_filename(
        &self,
        codec: &Self::Codec,
        fichier: &Path,
        acces: u32,
        options: u32,
    ) -> Result<Self::Decodeur, Hresult> {
        let chemin: Vec<u16> = fichier.as_os_str().encode_wide().chain([0]).collect();
        code(unsafe {
            codec.CreateDecoderFromFilename(
                PCWSTR(chemin.as_ptr()),
                None,
                GENERIC_ACCESS_RIGHTS(acces),
                wic::WICDecodeOptions(options as i32),
            )
        })
    }
    fn get_frame(&self, decodeur: &Self::Decodeur, rang: u32) -> Result<Self::Image, Hresult> {
        code(unsafe { decodeur.GetFrame(rang) })
    }
    fn get_size(&self, image: &Self::Image) -> Result<(u32, u32), Hresult> {
        let (mut l, mut h) = (0, 0);
        code(unsafe { image.GetSize(&mut l, &mut h) })?;
        Ok((l, h))
    }
    fn create_bitmap_scaler(&self, codec: &Self::Codec) -> Result<Self::Echelle, Hresult> {
        code(unsafe { codec.CreateBitmapScaler() })
    }
    fn initialiser_echelle(
        &self,
        echelle: &Self::Echelle,
        source: &Self::Image,
        largeur: u32,
        hauteur: u32,
        mode: u32,
    ) -> Result<(), Hresult> {
        let mode = wic::WICBitmapInterpolationMode(mode as i32);
        code(unsafe { echelle.Initialize(source, largeur, hauteur, mode) })
    }
    fn create_format_converter(&self, codec: &Self::Codec) -> Result<Self::Convertisseur, Hresult> {
        code(unsafe { codec.CreateFormatConverter() })
    }
    fn initialiser_convertisseur(
        &self,
        convertisseur: &Self::Convertisseur,
        source: SourceWic<'_, Self>,
        trame: u32,
        palette: u32,
    ) -> Result<(), Hresult> {
        let format = &wic::GUID_WICPixelFormat32bppRGBA;
        let trame = wic::WICBitmapDitherType(trame as i32);
        let palette = wic::WICBitmapPaletteType(palette as i32);
        code(match source {
            SourceWic::Image(s) => unsafe {
                convertisseur.Initialize(s, format, trame, None, 0., palette)
            },
            SourceWic::Echelle(s) => unsafe {
                convertisseur.Initialize(s, format, trame, None, 0., palette)
            },
        })
    }
    fn copy_pixels(
        &self,
        convertisseur: &Self::Convertisseur,
        pas: u32,
        sortie: &mut [u8],
    ) -> Result<(), Hresult> {
        code(unsafe { convertisseur.CopyPixels(std::ptr::null(), pas, sortie) })
    }
}
