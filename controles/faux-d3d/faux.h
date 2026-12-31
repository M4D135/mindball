// Faux Direct3D 11, DXGI, WIC et COM du banc du moteur Windows : juste ce que
// lisent windows/Direct3D.hpp, windows/Surfaces.hpp et identifierDXGI de
// windows/RenduVirages.hpp. Rien n'est dessiné : chaque appel est écrit dans le
// flux du banc, avec ses arguments et ce qu'il rend. Les objets COM ont un
// numéro, donné dans l'ordre des créations ; leurs disparitions sont notées
// avant l'appel suivant, triées. ricochey-natif/src/rendu_dx/faux.rs écrit le
// même flux. abi-d3d.cpp vérifie les nombres et les structures contre MinGW.
//
// LONG a 32 bits comme sous Windows, pas la taille du long de macOS.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#define WINAPI
#define FALSE 0
#define TRUE 1
using BOOL = int;
using INT = int;
using UINT = unsigned;
using UINT8 = uint8_t;
using FLOAT = float;
using LONG = int32_t;
using BYTE = uint8_t;
using WORD = uint16_t;
using DWORD = uint32_t;
using ULONG = uint32_t;
using SIZE_T = size_t;
using WCHAR = wchar_t;
using LPCSTR = const char*;
using HRESULT = int32_t;
using HMODULE = void*;
struct HWND__ { int inutile; };
using HWND = HWND__*;
// Un chemin de std::filesystem : wchar_t sous Windows, char ici.
using FAUX_CHEMIN = const std::filesystem::path::value_type*;

#define S_OK ((HRESULT)0)
#define S_FALSE ((HRESULT)1)
#define E_FAIL ((HRESULT)0x80004005)
#define E_NOINTERFACE ((HRESULT)0x80004002)
#define RPC_E_CHANGED_MODE ((HRESULT)0x80010106)
#define DXGI_ERROR_UNSUPPORTED ((HRESULT)0x887A0004)
#define SUCCEEDED(hr) (((HRESULT)(hr)) >= 0)
#define FAILED(hr) (((HRESULT)(hr)) < 0)
#define GENERIC_READ 0x80000000u
#define CP_UTF8 65001u
#define BI_RGB 0

#pragma pack(push, 2)
struct BITMAPFILEHEADER { WORD bfType; DWORD bfSize; WORD bfReserved1, bfReserved2; DWORD bfOffBits; };
#pragma pack(pop)
struct BITMAPINFOHEADER {
    DWORD biSize; LONG biWidth, biHeight; WORD biPlanes, biBitCount; DWORD biCompression, biSizeImage;
    LONG biXPelsPerMeter, biYPelsPerMeter; DWORD biClrUsed, biClrImportant;
};
struct LUID { DWORD LowPart; LONG HighPart; };
struct GUID { int faux; };
using REFCLSID = const GUID&;
inline constexpr GUID CLSID_WICImagingFactory{1}, GUID_WICPixelFormat32bppRGBA{2};
using REFWICPixelFormatGUID = const GUID&;

enum D3D_DRIVER_TYPE { D3D_DRIVER_TYPE_UNKNOWN, D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_REFERENCE, D3D_DRIVER_TYPE_NULL,
    D3D_DRIVER_TYPE_SOFTWARE, D3D_DRIVER_TYPE_WARP };
enum D3D_FEATURE_LEVEL { D3D_FEATURE_LEVEL_11_0 = 0xb000 };
#define D3D11_SDK_VERSION 7
enum DXGI_FORMAT { DXGI_FORMAT_UNKNOWN = 0, DXGI_FORMAT_R32G32B32A32_FLOAT = 2, DXGI_FORMAT_R16G16B16A16_FLOAT = 10,
    DXGI_FORMAT_R8G8B8A8_UNORM = 28, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB = 29, DXGI_FORMAT_D32_FLOAT = 40,
    DXGI_FORMAT_B8G8R8A8_UNORM_SRGB = 91 };
using DXGI_USAGE = UINT;
#define DXGI_USAGE_RENDER_TARGET_OUTPUT 0x20u
enum DXGI_SWAP_EFFECT { DXGI_SWAP_EFFECT_DISCARD, DXGI_SWAP_EFFECT_SEQUENTIAL, DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL = 3,
    DXGI_SWAP_EFFECT_FLIP_DISCARD = 4 };
enum DXGI_ADAPTER_FLAG { DXGI_ADAPTER_FLAG_NONE, DXGI_ADAPTER_FLAG_REMOTE, DXGI_ADAPTER_FLAG_SOFTWARE };
enum D3D11_USAGE { D3D11_USAGE_DEFAULT, D3D11_USAGE_IMMUTABLE, D3D11_USAGE_DYNAMIC, D3D11_USAGE_STAGING };
enum D3D11_BIND_FLAG { D3D11_BIND_VERTEX_BUFFER = 1, D3D11_BIND_CONSTANT_BUFFER = 4, D3D11_BIND_SHADER_RESOURCE = 8,
    D3D11_BIND_RENDER_TARGET = 0x20, D3D11_BIND_DEPTH_STENCIL = 0x40 };
enum D3D11_CPU_ACCESS_FLAG { D3D11_CPU_ACCESS_READ = 0x20000 };
enum D3D11_RESOURCE_MISC_FLAG { D3D11_RESOURCE_MISC_GENERATE_MIPS = 1 };
enum D3D11_FILL_MODE { D3D11_FILL_WIREFRAME = 2, D3D11_FILL_SOLID = 3 };
enum D3D11_CULL_MODE { D3D11_CULL_NONE = 1, D3D11_CULL_FRONT, D3D11_CULL_BACK };
enum D3D11_DEPTH_WRITE_MASK { D3D11_DEPTH_WRITE_MASK_ZERO, D3D11_DEPTH_WRITE_MASK_ALL };
enum D3D11_COMPARISON_FUNC { D3D11_COMPARISON_NEVER = 1, D3D11_COMPARISON_LESS, D3D11_COMPARISON_EQUAL,
    D3D11_COMPARISON_LESS_EQUAL };
enum D3D11_STENCIL_OP { D3D11_STENCIL_OP_KEEP = 1 };
enum D3D11_BLEND { D3D11_BLEND_ZERO = 1, D3D11_BLEND_ONE, D3D11_BLEND_SRC_COLOR, D3D11_BLEND_INV_SRC_COLOR,
    D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA };
enum D3D11_BLEND_OP { D3D11_BLEND_OP_ADD = 1 };
enum D3D11_COLOR_WRITE_ENABLE { D3D11_COLOR_WRITE_ENABLE_ALL = 15 };
enum D3D11_INPUT_CLASSIFICATION { D3D11_INPUT_PER_VERTEX_DATA, D3D11_INPUT_PER_INSTANCE_DATA };
enum D3D11_FILTER { D3D11_FILTER_MIN_MAG_MIP_LINEAR = 0x15, D3D11_FILTER_ANISOTROPIC = 0x55 };
enum D3D11_TEXTURE_ADDRESS_MODE { D3D11_TEXTURE_ADDRESS_WRAP = 1, D3D11_TEXTURE_ADDRESS_MIRROR, D3D11_TEXTURE_ADDRESS_CLAMP };
enum D3D11_PRIMITIVE_TOPOLOGY { D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST = 4 };
enum D3D11_RTV_DIMENSION { D3D11_RTV_DIMENSION_TEXTURE2D = 4 };
enum D3D11_CLEAR_FLAG { D3D11_CLEAR_DEPTH = 1, D3D11_CLEAR_STENCIL = 2 };
enum D3D11_MAP { D3D11_MAP_READ = 1 };
#define D3D11_FLOAT32_MAX 3.402823466e+38f
#define D3DCOMPILE_ENABLE_STRICTNESS (1 << 11)
#define D3DCOMPILE_OPTIMIZATION_LEVEL3 (1 << 15)
enum COINIT { COINIT_MULTITHREADED = 0 };
enum CLSCTX { CLSCTX_INPROC_SERVER = 1 };
enum WICDecodeOptions { WICDecodeMetadataCacheOnDemand, WICDecodeMetadataCacheOnLoad };
enum WICBitmapInterpolationMode { WICBitmapInterpolationModeNearestNeighbor, WICBitmapInterpolationModeLinear,
    WICBitmapInterpolationModeCubic, WICBitmapInterpolationModeFant };
enum WICBitmapDitherType { WICBitmapDitherTypeNone };
enum WICBitmapPaletteType { WICBitmapPaletteTypeCustom };

struct DXGI_RATIONAL { UINT Numerator, Denominator; };
struct DXGI_MODE_DESC { UINT Width, Height; DXGI_RATIONAL RefreshRate; DXGI_FORMAT Format; UINT ScanlineOrdering, Scaling; };
struct DXGI_SAMPLE_DESC { UINT Count, Quality; };
struct DXGI_SWAP_CHAIN_DESC {
    DXGI_MODE_DESC BufferDesc; DXGI_SAMPLE_DESC SampleDesc; DXGI_USAGE BufferUsage; UINT BufferCount; HWND OutputWindow;
    BOOL Windowed; DXGI_SWAP_EFFECT SwapEffect; UINT Flags;
};
struct DXGI_ADAPTER_DESC1 {
    WCHAR Description[128]; UINT VendorId, DeviceId, SubSysId, Revision;
    SIZE_T DedicatedVideoMemory, DedicatedSystemMemory, SharedSystemMemory; LUID AdapterLuid; UINT Flags;
};
struct D3D_SHADER_MACRO { LPCSTR Name, Definition; };
struct D3D11_TEXTURE2D_DESC {
    UINT Width, Height, MipLevels, ArraySize; DXGI_FORMAT Format; DXGI_SAMPLE_DESC SampleDesc; D3D11_USAGE Usage;
    UINT BindFlags, CPUAccessFlags, MiscFlags;
};
struct D3D11_BUFFER_DESC { UINT ByteWidth; D3D11_USAGE Usage; UINT BindFlags, CPUAccessFlags, MiscFlags, StructureByteStride; };
struct D3D11_SUBRESOURCE_DATA { const void* pSysMem; UINT SysMemPitch, SysMemSlicePitch; };
struct D3D11_INPUT_ELEMENT_DESC {
    LPCSTR SemanticName; UINT SemanticIndex; DXGI_FORMAT Format; UINT InputSlot, AlignedByteOffset;
    D3D11_INPUT_CLASSIFICATION InputSlotClass; UINT InstanceDataStepRate;
};
struct D3D11_RASTERIZER_DESC {
    D3D11_FILL_MODE FillMode; D3D11_CULL_MODE CullMode; BOOL FrontCounterClockwise; INT DepthBias;
    FLOAT DepthBiasClamp, SlopeScaledDepthBias; BOOL DepthClipEnable, ScissorEnable, MultisampleEnable, AntialiasedLineEnable;
};
struct D3D11_DEPTH_STENCILOP_DESC { D3D11_STENCIL_OP StencilFailOp, StencilDepthFailOp, StencilPassOp; D3D11_COMPARISON_FUNC StencilFunc; };
struct D3D11_DEPTH_STENCIL_DESC {
    BOOL DepthEnable; D3D11_DEPTH_WRITE_MASK DepthWriteMask; D3D11_COMPARISON_FUNC DepthFunc; BOOL StencilEnable;
    UINT8 StencilReadMask, StencilWriteMask; D3D11_DEPTH_STENCILOP_DESC FrontFace, BackFace;
};
struct D3D11_RENDER_TARGET_BLEND_DESC {
    BOOL BlendEnable; D3D11_BLEND SrcBlend, DestBlend; D3D11_BLEND_OP BlendOp; D3D11_BLEND SrcBlendAlpha, DestBlendAlpha;
    D3D11_BLEND_OP BlendOpAlpha; UINT8 RenderTargetWriteMask;
};
struct D3D11_BLEND_DESC { BOOL AlphaToCoverageEnable, IndependentBlendEnable; D3D11_RENDER_TARGET_BLEND_DESC RenderTarget[8]; };
struct D3D11_SAMPLER_DESC {
    D3D11_FILTER Filter; D3D11_TEXTURE_ADDRESS_MODE AddressU, AddressV, AddressW; FLOAT MipLODBias; UINT MaxAnisotropy;
    D3D11_COMPARISON_FUNC ComparisonFunc; FLOAT BorderColor[4]; FLOAT MinLOD, MaxLOD;
};
struct D3D11_TEX2D_RTV { UINT MipSlice; };
struct D3D11_RENDER_TARGET_VIEW_DESC {
    DXGI_FORMAT Format; D3D11_RTV_DIMENSION ViewDimension;
    union { D3D11_TEX2D_RTV Texture2D; UINT faux[3]; };
};
struct D3D11_SHADER_RESOURCE_VIEW_DESC;
struct D3D11_DEPTH_STENCIL_VIEW_DESC;
struct D3D11_BOX;
struct D3D11_VIEWPORT { FLOAT TopLeftX, TopLeftY, Width, Height, MinDepth, MaxDepth; };
struct D3D11_MAPPED_SUBRESOURCE { void* pData; UINT RowPitch, DepthPitch; };
struct WICRect;
struct IWICPalette;
struct ID3D11ClassLinkage;
struct ID3D11ClassInstance;
struct ID3DInclude;
struct IUnknown;

namespace fauxd3d {
// Fournie par le banc.
void octets(const void* p, size_t n);

inline void code(uint8_t x) { octets(&x, 1); }
inline void e(int64_t x) { const auto y = int32_t(x); octets(&y, sizeof y); }
// Un NaN calculé n'a ni signe ni charge fixés : les deux côtés écrivent le même.
inline void reel(float x) {
    uint32_t b; std::memcpy(&b, &x, 4);
    if ((b & 0x7fffffffu) > 0x7f800000u) b = 0x7fc00000u;
    octets(&b, 4);
}
inline void texte(const char* t) { const auto n = std::strlen(t); e(int64_t(n)); octets(t, n); }
inline void texte(const std::string& t) { e(int64_t(t.size())); octets(t.data(), t.size()); }
// Contenu d'un tampon : entier jusqu'à 512 octets, puis longueur et empreinte
// FNV-1a de 64 bits. `reels` : mots de 32 bits réels, NaN ramenés au même.
inline void donnees(const void* p, size_t n, bool reels) {
    std::vector<uint8_t> v(static_cast<const uint8_t*>(p), static_cast<const uint8_t*>(p) + n);
    if (reels) for (size_t i = 0; i + 4 <= n; i += 4) {
        uint32_t b; std::memcpy(&b, &v[i], 4);
        if ((b & 0x7fffffffu) > 0x7f800000u) { b = 0x7fc00000u; std::memcpy(&v[i], &b, 4); }
    }
    e(int64_t(n));
    if (n <= 512) { octets(v.data(), n); return; }
    uint64_t h = 0xcbf29ce484222325ull;
    for (auto o : v) h = (h ^ o) * 0x100000001b3ull;
    octets(&h, 8);
}
// Suite d'octets des fausses images : xorshift de 32 bits, six bits gardés.
struct Suite {
    uint32_t x;
    explicit Suite(uint32_t graine) : x(graine | 1u) {}
    uint8_t suivant() { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return uint8_t(x >> 24) & 0x3fu; }
};
inline uint32_t empreinte(const std::string& t) {
    uint32_t h = 0x811c9dc5u;
    for (unsigned char c : t) h = (h ^ c) * 0x01000193u;
    return h;
}
inline std::string feuille(FAUX_CHEMIN chemin) { return std::filesystem::path(chemin).filename().string(); }

struct Adaptateur {
    std::wstring nom = L"Faux adaptateur";
    UINT vendeur = 0x10de, modele = 0x1c82, flags = 0;
    DWORD luidBas = 0x1234; LONG luidHaut = 0;
};
// Ce que décide le scénario.
struct Reglages {
    long panne = 0;                  // rang de l'appel faillible qui échoue, 0 pour aucun
    HRESULT codePanne = E_FAIL;
    bool sansMateriel = false, sansWarp = false;
    HRESULT statutCom = S_OK;        // ce que rend CoInitializeEx
    bool messageCompilation = true;  // un échec de compilation porte un texte
    UINT niveau = 0xb000;
    UINT latence = 3;                // file DXGI avant tout réglage
    bool latenceSourde = false;      // SetMaximumFrameLatency réussit sans effet
    Adaptateur adaptateur;
};
struct Monde {
    int suivant = 1, vivants = 0, deChaine = 0;
    long appels = 0;
    uint32_t dessins = 0;
    std::vector<int> morts;
    Reglages r;
};
inline Monde monde;

// Les disparitions depuis l'appel précédent, puis le code de celui-ci.
inline void disparitions() {
    if (monde.morts.empty()) return;
    std::sort(monde.morts.begin(), monde.morts.end());
    code(0xfe); e(int64_t(monde.morts.size()));
    for (int i : monde.morts) e(i);
    monde.morts.clear();
}
inline void appel(uint8_t c) { disparitions(); code(c); }
// Résultat d'un appel faillible, écrit dans le flux.
inline HRESULT verdict(HRESULT ordinaire = S_OK) {
    ++monde.appels;
    const HRESULT hr = monde.appels == monde.r.panne ? monde.r.codePanne : ordinaire;
    e(hr);
    return hr;
}
enum Appel : uint8_t {
    CreerAppareil = 1, Compiler, CreerSommet, CreerPixel, CreerDisposition, CreerRaster, CreerTampon, CreerEtatProfondeur,
    CreerMelange, CreerFiltre, CreerTexture, CreerVueCible, CreerVueSource, CreerVueProfondeur,
    MettreAJour = 20, GenererMips, Cibles, SourcesPixel, Raster, Disposition, Topologie, ProgrammeSommet, ProgrammePixel,
    ConstantesSommet, ConstantesPixel, Filtres, EtatProfondeur, Melange, Sommets, Dessiner, Cadres, EffacerCible,
    EffacerProfondeur, Copier, Lire, FinLecture,
    Redimensionner = 50, TamponChaine, Presenter, DecrireTexture,
    Interroger = 60, LimiterLatence, LireLatence, AdaptateurDe, DecrireAdaptateur, Niveau,
    OuvrirCom = 70, FermerCom, CreerCodec, Decoder, Image, Taille, CreerEchelle, Reduire, CreerConvertisseur, Convertir,
    CopierPixels,
};
enum Iid { IidTexture = 1, IidDxgi, IidDxgi1, IidAdaptateur, IidAdaptateur1, IidCodec };

struct Objet {
    int id = 0;
    long refs = 1;
    bool deChaine = false;
    virtual ~Objet() = default;
    ULONG AddRef() { return ULONG(++refs); }
    ULONG Release() {
        if (--refs) return ULONG(refs);
        monde.morts.push_back(id); --monde.vivants;
        if (deChaine) --monde.deChaine;
        delete this;
        return 0;
    }
    virtual HRESULT QueryInterface(int iid, void** sortie) {
        appel(Interroger); e(id); e(iid);
        *sortie = nullptr;
        return verdict(E_NOINTERFACE);
    }
};
template <class T> T* naitre(bool deChaine = false) {
    auto* o = new T;
    o->id = monde.suivant++; o->deChaine = deChaine;
    ++monde.vivants;
    if (deChaine) ++monde.deChaine;
    e(o->id);
    return o;
}
inline int numero(const Objet* o) { return o ? o->id : 0; }
template <class T> void numeros(UINT n, T* const* objets) {
    e(n);
    for (UINT i = 0; i < n; ++i) e(numero(objets ? objets[i] : nullptr));
}
}

namespace Microsoft::WRL {
template <class T> class ComPtr;
namespace Details {
template <class P> struct ComPtrRef {
    P* p;
    using T = typename P::InterfaceType;
    operator T**() const { return p->ReleaseAndGetAddressOf(); }
    operator void**() const { return reinterpret_cast<void**>(p->ReleaseAndGetAddressOf()); }
    operator P*() const { return p; }
    T* operator*() const { return p->Get(); }
};
}
template <class T> class ComPtr {
    T* p = nullptr;
    void liberer() { if (auto* q = std::exchange(p, nullptr)) q->Release(); }
public:
    using InterfaceType = T;
    ComPtr() = default;
    ComPtr(std::nullptr_t) {}
    template <class U, class = std::enable_if_t<std::is_convertible_v<U*, T*>>> ComPtr(U* q) : p(q) { if (p) p->AddRef(); }
    ComPtr(const ComPtr& o) : p(o.p) { if (p) p->AddRef(); }
    template <class U, class = std::enable_if_t<std::is_convertible_v<U*, T*>>> ComPtr(const ComPtr<U>& o) : p(o.Get()) {
        if (p) p->AddRef();
    }
    ComPtr(ComPtr&& o) noexcept : p(std::exchange(o.p, nullptr)) {}
    ~ComPtr() { liberer(); }
    ComPtr& operator=(std::nullptr_t) { liberer(); return *this; }
    ComPtr& operator=(const ComPtr& o) { if (p != o.p) ComPtr(o).Swap(*this); return *this; }
    template <class U> ComPtr& operator=(const ComPtr<U>& o) { ComPtr(o).Swap(*this); return *this; }
    ComPtr& operator=(ComPtr&& o) noexcept { ComPtr(std::move(o)).Swap(*this); return *this; }
    void Swap(ComPtr& o) { std::swap(p, o.p); }
    T* Get() const { return p; }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
    Details::ComPtrRef<ComPtr<T>> operator&() { return {this}; }
    T** GetAddressOf() { return &p; }
    T** ReleaseAndGetAddressOf() { liberer(); return &p; }
    void Reset() { liberer(); }
    void Attach(T* q) { liberer(); p = q; }
    template <class U> HRESULT As(Details::ComPtrRef<ComPtr<U>> r) const { return p->QueryInterface(U::iid, r); }
};
}
namespace fauxd3d {
template <class T> int iidDe(Microsoft::WRL::Details::ComPtrRef<Microsoft::WRL::ComPtr<T>>) { return T::iid; }
template <class T> void** videDe(Microsoft::WRL::Details::ComPtrRef<Microsoft::WRL::ComPtr<T>> r) { return r; }
}
#define IID_PPV_ARGS(pp) fauxd3d::iidDe(pp), fauxd3d::videDe(pp)

// --- Objets ---------------------------------------------------------------
struct ID3DBlob : fauxd3d::Objet {
    std::string contenu;
    void* GetBufferPointer() { return contenu.data(); }
    SIZE_T GetBufferSize() { return contenu.size(); }
};
// Le code d'un faux programme : une marque et le numéro de son objet.
namespace fauxd3d {
inline int numeroCode(const void* p, SIZE_T n) {
    int id = 0;
    if (n != 8 || std::memcmp(p, "FAUX", 4)) std::abort();
    std::memcpy(&id, static_cast<const char*>(p) + 4, 4);
    return id;
}
}
struct ID3D11Resource : fauxd3d::Objet { UINT octets = 0; };
struct ID3D11Buffer : ID3D11Resource {};
struct ID3D11Texture2D : ID3D11Resource {
    static constexpr int iid = fauxd3d::IidTexture;
    D3D11_TEXTURE2D_DESC desc{};
    uint32_t graine = 0;
    std::vector<uint8_t> pixels;
    void GetDesc(D3D11_TEXTURE2D_DESC* d) { fauxd3d::appel(fauxd3d::DecrireTexture); fauxd3d::e(id); *d = desc; }
};
struct ID3D11RenderTargetView : fauxd3d::Objet {};
struct ID3D11DepthStencilView : fauxd3d::Objet {};
struct ID3D11ShaderResourceView : fauxd3d::Objet {};
struct ID3D11VertexShader : fauxd3d::Objet {};
struct ID3D11PixelShader : fauxd3d::Objet {};
struct ID3D11InputLayout : fauxd3d::Objet {};
struct ID3D11RasterizerState : fauxd3d::Objet {};
struct ID3D11DepthStencilState : fauxd3d::Objet {};
struct ID3D11BlendState : fauxd3d::Objet {};
struct ID3D11SamplerState : fauxd3d::Objet {};

struct IDXGIAdapter1 : fauxd3d::Objet {
    static constexpr int iid = fauxd3d::IidAdaptateur1;
    HRESULT GetDesc1(DXGI_ADAPTER_DESC1* d) {
        using namespace fauxd3d;
        appel(DecrireAdaptateur); e(id);
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        const auto& a = monde.r.adaptateur;
        *d = {};
        for (size_t i = 0; i < a.nom.size() && i < 127; ++i) d->Description[i] = a.nom[i];
        d->VendorId = a.vendeur; d->DeviceId = a.modele; d->Flags = a.flags;
        d->AdapterLuid = {a.luidBas, a.luidHaut};
        return S_OK;
    }
};
struct IDXGIAdapter : fauxd3d::Objet {
    static constexpr int iid = fauxd3d::IidAdaptateur;
    HRESULT QueryInterface(int i, void** sortie) override {
        using namespace fauxd3d;
        if (i != IidAdaptateur1) return Objet::QueryInterface(i, sortie);
        appel(Interroger); e(id); e(i);
        *sortie = nullptr;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *sortie = naitre<IDXGIAdapter1>();
        return S_OK;
    }
};
struct IDXGIDevice : fauxd3d::Objet {
    static constexpr int iid = fauxd3d::IidDxgi;
    HRESULT GetAdapter(IDXGIAdapter** sortie) {
        using namespace fauxd3d;
        appel(AdaptateurDe); e(id);
        *sortie = nullptr;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *sortie = naitre<IDXGIAdapter>();
        return S_OK;
    }
};
// La file appartient à l'appareil : ses interfaces DXGI la partagent.
struct IDXGIDevice1 : IDXGIDevice {
    static constexpr int iid = fauxd3d::IidDxgi1;
    UINT* file = nullptr;
    HRESULT SetMaximumFrameLatency(UINT n) {
        using namespace fauxd3d;
        appel(LimiterLatence); e(id); e(n);
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        if (!monde.r.latenceSourde) *file = n;
        return S_OK;
    }
    HRESULT GetMaximumFrameLatency(UINT* n) {
        using namespace fauxd3d;
        appel(LireLatence); e(id);
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *n = *file; e(*n);
        return S_OK;
    }
};

struct ID3D11Device : fauxd3d::Objet {
    UINT file = fauxd3d::monde.r.latence;
    HRESULT QueryInterface(int i, void** sortie) override {
        using namespace fauxd3d;
        if (i != IidDxgi && i != IidDxgi1) return Objet::QueryInterface(i, sortie);
        appel(Interroger); e(id); e(i);
        *sortie = nullptr;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        // Les interfaces vivent moins longtemps que l'appareil dans l'original.
        if (i == IidDxgi1) { auto* d = naitre<IDXGIDevice1>(); d->file = &file; *sortie = d; }
        else *sortie = static_cast<IDXGIDevice*>(naitre<IDXGIDevice>());
        return S_OK;
    }
    D3D_FEATURE_LEVEL GetFeatureLevel() {
        fauxd3d::appel(fauxd3d::Niveau); fauxd3d::e(id);
        return D3D_FEATURE_LEVEL(fauxd3d::monde.r.niveau);
    }
    template <class T> HRESULT programme(fauxd3d::Appel a, const void* p, SIZE_T n, ID3D11ClassLinkage* lien, T** sortie) {
        using namespace fauxd3d;
        appel(a); e(numeroCode(p, n)); e(lien != nullptr);
        *sortie = nullptr;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *sortie = naitre<T>();
        return S_OK;
    }
    HRESULT CreateVertexShader(const void* p, SIZE_T n, ID3D11ClassLinkage* lien, ID3D11VertexShader** sortie) {
        return programme(fauxd3d::CreerSommet, p, n, lien, sortie);
    }
    HRESULT CreatePixelShader(const void* p, SIZE_T n, ID3D11ClassLinkage* lien, ID3D11PixelShader** sortie) {
        return programme(fauxd3d::CreerPixel, p, n, lien, sortie);
    }
    HRESULT CreateInputLayout(const D3D11_INPUT_ELEMENT_DESC* d, UINT n, const void* p, SIZE_T taille, ID3D11InputLayout** sortie) {
        using namespace fauxd3d;
        appel(CreerDisposition); e(n);
        for (UINT i = 0; i < n; ++i) {
            texte(d[i].SemanticName); e(d[i].SemanticIndex); e(d[i].Format); e(d[i].InputSlot); e(d[i].AlignedByteOffset);
            e(d[i].InputSlotClass); e(d[i].InstanceDataStepRate);
        }
        e(numeroCode(p, taille));
        *sortie = nullptr;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *sortie = naitre<ID3D11InputLayout>();
        return S_OK;
    }
    HRESULT CreateRasterizerState(const D3D11_RASTERIZER_DESC* d, ID3D11RasterizerState** sortie) {
        using namespace fauxd3d;
        appel(CreerRaster); e(d->FillMode); e(d->CullMode); e(d->FrontCounterClockwise); e(d->DepthBias);
        reel(d->DepthBiasClamp); reel(d->SlopeScaledDepthBias); e(d->DepthClipEnable); e(d->ScissorEnable);
        e(d->MultisampleEnable); e(d->AntialiasedLineEnable);
        *sortie = nullptr;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *sortie = naitre<ID3D11RasterizerState>();
        return S_OK;
    }
    HRESULT CreateBuffer(const D3D11_BUFFER_DESC* d, const D3D11_SUBRESOURCE_DATA* initial, ID3D11Buffer** sortie) {
        using namespace fauxd3d;
        appel(CreerTampon); e(d->ByteWidth); e(d->Usage); e(d->BindFlags); e(d->CPUAccessFlags); e(d->MiscFlags);
        e(d->StructureByteStride); e(initial != nullptr);
        if (initial) { donnees(initial->pSysMem, d->ByteWidth, true); e(initial->SysMemPitch); e(initial->SysMemSlicePitch); }
        *sortie = nullptr;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *sortie = naitre<ID3D11Buffer>();
        (*sortie)->octets = d->ByteWidth;
        return S_OK;
    }
    HRESULT CreateDepthStencilState(const D3D11_DEPTH_STENCIL_DESC* d, ID3D11DepthStencilState** sortie) {
        using namespace fauxd3d;
        appel(CreerEtatProfondeur); e(d->DepthEnable); e(d->DepthWriteMask); e(d->DepthFunc); e(d->StencilEnable);
        e(d->StencilReadMask); e(d->StencilWriteMask);
        for (const auto* f : {&d->FrontFace, &d->BackFace}) {
            e(f->StencilFailOp); e(f->StencilDepthFailOp); e(f->StencilPassOp); e(f->StencilFunc);
        }
        *sortie = nullptr;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *sortie = naitre<ID3D11DepthStencilState>();
        return S_OK;
    }
    HRESULT CreateBlendState(const D3D11_BLEND_DESC* d, ID3D11BlendState** sortie) {
        using namespace fauxd3d;
        appel(CreerMelange); e(d->AlphaToCoverageEnable); e(d->IndependentBlendEnable);
        for (const auto& r : d->RenderTarget) {
            e(r.BlendEnable); e(r.SrcBlend); e(r.DestBlend); e(r.BlendOp); e(r.SrcBlendAlpha); e(r.DestBlendAlpha);
            e(r.BlendOpAlpha); e(r.RenderTargetWriteMask);
        }
        *sortie = nullptr;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *sortie = naitre<ID3D11BlendState>();
        return S_OK;
    }
    HRESULT CreateSamplerState(const D3D11_SAMPLER_DESC* d, ID3D11SamplerState** sortie) {
        using namespace fauxd3d;
        appel(CreerFiltre); e(d->Filter); e(d->AddressU); e(d->AddressV); e(d->AddressW); reel(d->MipLODBias);
        e(d->MaxAnisotropy); e(d->ComparisonFunc);
        for (float c : d->BorderColor) reel(c);
        reel(d->MinLOD); reel(d->MaxLOD);
        *sortie = nullptr;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *sortie = naitre<ID3D11SamplerState>();
        return S_OK;
    }
    HRESULT CreateTexture2D(const D3D11_TEXTURE2D_DESC* d, const D3D11_SUBRESOURCE_DATA* initial, ID3D11Texture2D** sortie) {
        using namespace fauxd3d;
        appel(CreerTexture); e(d->Width); e(d->Height); e(d->MipLevels); e(d->ArraySize); e(d->Format);
        e(d->SampleDesc.Count); e(d->SampleDesc.Quality); e(d->Usage); e(d->BindFlags); e(d->CPUAccessFlags);
        e(d->MiscFlags); e(initial != nullptr);
        *sortie = nullptr;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *sortie = naitre<ID3D11Texture2D>();
        (*sortie)->desc = *d;
        return S_OK;
    }
    template <class T> HRESULT vue(fauxd3d::Appel a, ID3D11Resource* r, bool decrite, T** sortie) {
        using namespace fauxd3d;
        e(decrite);
        *sortie = nullptr;
        (void)a;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *sortie = naitre<T>(r && r->deChaine);
        return S_OK;
    }
    HRESULT CreateRenderTargetView(ID3D11Resource* r, const D3D11_RENDER_TARGET_VIEW_DESC* d, ID3D11RenderTargetView** sortie) {
        using namespace fauxd3d;
        appel(CreerVueCible); e(numero(r));
        if (d) { e(d->Format); e(d->ViewDimension); e(d->Texture2D.MipSlice); }
        return vue(CreerVueCible, r, d != nullptr, sortie);
    }
    HRESULT CreateShaderResourceView(ID3D11Resource* r, const D3D11_SHADER_RESOURCE_VIEW_DESC* d, ID3D11ShaderResourceView** sortie) {
        fauxd3d::appel(fauxd3d::CreerVueSource); fauxd3d::e(fauxd3d::numero(r));
        return vue(fauxd3d::CreerVueSource, r, d != nullptr, sortie);
    }
    HRESULT CreateDepthStencilView(ID3D11Resource* r, const D3D11_DEPTH_STENCIL_VIEW_DESC* d, ID3D11DepthStencilView** sortie) {
        fauxd3d::appel(fauxd3d::CreerVueProfondeur); fauxd3d::e(fauxd3d::numero(r));
        return vue(fauxd3d::CreerVueProfondeur, r, d != nullptr, sortie);
    }
};

struct ID3D11DeviceContext : fauxd3d::Objet {
    void UpdateSubresource(ID3D11Resource* r, UINT sous, const D3D11_BOX* boite, const void* p, UINT pas, UINT tranche) {
        using namespace fauxd3d;
        appel(MettreAJour); e(numero(r)); e(sous); e(boite != nullptr);
        // Un tampon se lit en entier ; une texture, ligne par ligne.
        if (auto* t = dynamic_cast<ID3D11Texture2D*>(r)) donnees(p, size_t(pas) * t->desc.Height, false);
        else donnees(p, r->octets, true);
        e(pas); e(tranche);
    }
    void GenerateMips(ID3D11ShaderResourceView* v) { fauxd3d::appel(fauxd3d::GenererMips); fauxd3d::e(fauxd3d::numero(v)); }
    void OMSetRenderTargets(UINT n, ID3D11RenderTargetView* const* c, ID3D11DepthStencilView* z) {
        fauxd3d::appel(fauxd3d::Cibles); fauxd3d::numeros(n, c); fauxd3d::e(fauxd3d::numero(z));
    }
    void PSSetShaderResources(UINT debut, UINT n, ID3D11ShaderResourceView* const* v) {
        fauxd3d::appel(fauxd3d::SourcesPixel); fauxd3d::e(debut); fauxd3d::numeros(n, v);
    }
    void RSSetState(ID3D11RasterizerState* s) { fauxd3d::appel(fauxd3d::Raster); fauxd3d::e(fauxd3d::numero(s)); }
    void IASetInputLayout(ID3D11InputLayout* s) { fauxd3d::appel(fauxd3d::Disposition); fauxd3d::e(fauxd3d::numero(s)); }
    void IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY t) { fauxd3d::appel(fauxd3d::Topologie); fauxd3d::e(t); }
    void VSSetShader(ID3D11VertexShader* s, ID3D11ClassInstance* const* c, UINT n) {
        fauxd3d::appel(fauxd3d::ProgrammeSommet); fauxd3d::e(fauxd3d::numero(s)); fauxd3d::e(c != nullptr); fauxd3d::e(n);
    }
    void PSSetShader(ID3D11PixelShader* s, ID3D11ClassInstance* const* c, UINT n) {
        fauxd3d::appel(fauxd3d::ProgrammePixel); fauxd3d::e(fauxd3d::numero(s)); fauxd3d::e(c != nullptr); fauxd3d::e(n);
    }
    void VSSetConstantBuffers(UINT debut, UINT n, ID3D11Buffer* const* b) {
        fauxd3d::appel(fauxd3d::ConstantesSommet); fauxd3d::e(debut); fauxd3d::numeros(n, b);
    }
    void PSSetConstantBuffers(UINT debut, UINT n, ID3D11Buffer* const* b) {
        fauxd3d::appel(fauxd3d::ConstantesPixel); fauxd3d::e(debut); fauxd3d::numeros(n, b);
    }
    void PSSetSamplers(UINT debut, UINT n, ID3D11SamplerState* const* s) {
        fauxd3d::appel(fauxd3d::Filtres); fauxd3d::e(debut); fauxd3d::numeros(n, s);
    }
    void OMSetDepthStencilState(ID3D11DepthStencilState* s, UINT reference) {
        fauxd3d::appel(fauxd3d::EtatProfondeur); fauxd3d::e(fauxd3d::numero(s)); fauxd3d::e(reference);
    }
    void OMSetBlendState(ID3D11BlendState* s, const FLOAT* facteur, UINT masque) {
        fauxd3d::appel(fauxd3d::Melange); fauxd3d::e(fauxd3d::numero(s)); fauxd3d::e(facteur != nullptr); fauxd3d::e(masque);
    }
    void IASetVertexBuffers(UINT debut, UINT n, ID3D11Buffer* const* b, const UINT* pas, const UINT* positions) {
        using namespace fauxd3d;
        appel(Sommets); e(debut); numeros(n, b);
        for (UINT i = 0; i < n; ++i) { e(pas[i]); e(positions[i]); }
    }
    void Draw(UINT n, UINT debut) {
        fauxd3d::appel(fauxd3d::Dessiner); fauxd3d::e(n); fauxd3d::e(debut);
        ++fauxd3d::monde.dessins;
    }
    void RSSetViewports(UINT n, const D3D11_VIEWPORT* v) {
        using namespace fauxd3d;
        appel(Cadres); e(n);
        for (UINT i = 0; i < n; ++i)
            for (float x : {v[i].TopLeftX, v[i].TopLeftY, v[i].Width, v[i].Height, v[i].MinDepth, v[i].MaxDepth}) reel(x);
    }
    void ClearRenderTargetView(ID3D11RenderTargetView* v, const FLOAT* c) {
        using namespace fauxd3d;
        appel(EffacerCible); e(numero(v));
        for (int i = 0; i < 4; ++i) reel(c[i]);
    }
    void ClearDepthStencilView(ID3D11DepthStencilView* v, UINT flags, FLOAT z, UINT8 gabarit) {
        using namespace fauxd3d;
        appel(EffacerProfondeur); e(numero(v)); e(flags); reel(z); e(gabarit);
    }
    // L'image copiée dépend du nombre de dessins faits jusque-là.
    void CopyResource(ID3D11Resource* vers, ID3D11Resource* de) {
        using namespace fauxd3d;
        appel(Copier); e(numero(vers)); e(numero(de));
        if (auto* t = dynamic_cast<ID3D11Texture2D*>(vers)) t->graine = monde.dessins;
    }
    HRESULT Map(ID3D11Resource* r, UINT sous, D3D11_MAP mode, UINT flags, D3D11_MAPPED_SUBRESOURCE* m) {
        using namespace fauxd3d;
        appel(Lire); e(numero(r)); e(sous); e(mode); e(flags);
        *m = {};
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        auto* t = dynamic_cast<ID3D11Texture2D*>(r);
        if (!t) std::abort();
        const UINT w = t->desc.Width, h = t->desc.Height, pas = ((w * 4 + 15) & ~15u) + 16;
        t->pixels.assign(size_t(pas) * h, 0);
        Suite suite(t->graine * 2654435761u + w * 40503u + h);
        for (UINT y = 0; y < h; ++y)
            for (UINT x = 0; x < w * 4; ++x) t->pixels[size_t(y) * pas + x] = suite.suivant();
        m->pData = t->pixels.data(); m->RowPitch = pas;
        return S_OK;
    }
    void Unmap(ID3D11Resource* r, UINT sous) { fauxd3d::appel(fauxd3d::FinLecture); fauxd3d::e(fauxd3d::numero(r)); fauxd3d::e(sous); }
};

struct IDXGISwapChain : fauxd3d::Objet {
    UINT w = 0, h = 0;
    // Windows refuse de changer la taille tant qu'un tampon ou une vue vit :
    // le flux en porte le nombre.
    HRESULT ResizeBuffers(UINT n, UINT largeur, UINT hauteur, DXGI_FORMAT format, UINT flags) {
        using namespace fauxd3d;
        appel(Redimensionner); e(id); e(n); e(largeur); e(hauteur); e(format); e(flags); e(monde.deChaine);
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        w = largeur; h = hauteur;
        return S_OK;
    }
    HRESULT GetBuffer(UINT rang, int iid, void** sortie) {
        using namespace fauxd3d;
        appel(TamponChaine); e(id); e(rang); e(iid);
        *sortie = nullptr;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        auto* t = naitre<ID3D11Texture2D>(true);
        t->desc = {w, h, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET, 0, 0};
        *sortie = t;
        return S_OK;
    }
    HRESULT Present(UINT intervalle, UINT flags) {
        using namespace fauxd3d;
        appel(Presenter); e(id); e(intervalle); e(flags);
        return verdict();
    }
};

// --- Création de l'appareil et compilation --------------------------------
namespace fauxd3d {
inline HRESULT appareil(bool adaptateur, D3D_DRIVER_TYPE type, bool module, UINT flags, const D3D_FEATURE_LEVEL* niveaux, UINT n,
                        UINT sdk, const DXGI_SWAP_CHAIN_DESC* d, IDXGISwapChain** chaine, ID3D11Device** gpu,
                        bool niveauDemande, ID3D11DeviceContext** commandes) {
    appel(CreerAppareil); e(adaptateur); e(type); e(module); e(flags); e(n);
    for (UINT i = 0; i < n; ++i) e(niveaux[i]);
    e(sdk); e(niveauDemande); e(d != nullptr);
    if (d) {
        const auto& b = d->BufferDesc;
        e(b.Width); e(b.Height); e(b.RefreshRate.Numerator); e(b.RefreshRate.Denominator); e(b.Format);
        e(b.ScanlineOrdering); e(b.Scaling); e(d->SampleDesc.Count); e(d->SampleDesc.Quality); e(d->BufferUsage);
        e(d->BufferCount); e(d->OutputWindow != nullptr); e(d->Windowed); e(d->SwapEffect); e(d->Flags);
    }
    *gpu = nullptr; *commandes = nullptr;
    if (chaine) *chaine = nullptr;
    const bool absent = type == D3D_DRIVER_TYPE_HARDWARE ? monde.r.sansMateriel : monde.r.sansWarp;
    if (const auto hr = verdict(absent ? DXGI_ERROR_UNSUPPORTED : S_OK); FAILED(hr)) return hr;
    *gpu = naitre<ID3D11Device>(); *commandes = naitre<ID3D11DeviceContext>();
    if (chaine) *chaine = naitre<IDXGISwapChain>();
    return S_OK;
}
}
inline HRESULT D3D11CreateDevice(IDXGIAdapter* a, D3D_DRIVER_TYPE type, HMODULE m, UINT flags, const D3D_FEATURE_LEVEL* niveaux,
                                 UINT n, UINT sdk, ID3D11Device** gpu, D3D_FEATURE_LEVEL* niveau, ID3D11DeviceContext** commandes) {
    return fauxd3d::appareil(a != nullptr, type, m != nullptr, flags, niveaux, n, sdk, nullptr, nullptr, gpu, niveau != nullptr, commandes);
}
inline HRESULT D3D11CreateDeviceAndSwapChain(IDXGIAdapter* a, D3D_DRIVER_TYPE type, HMODULE m, UINT flags,
                                             const D3D_FEATURE_LEVEL* niveaux, UINT n, UINT sdk, const DXGI_SWAP_CHAIN_DESC* d,
                                             IDXGISwapChain** chaine, ID3D11Device** gpu, D3D_FEATURE_LEVEL* niveau,
                                             ID3D11DeviceContext** commandes) {
    return fauxd3d::appareil(a != nullptr, type, m != nullptr, flags, niveaux, n, sdk, d, chaine, gpu, niveau != nullptr, commandes);
}
// La source vient d'un fichier dans l'original et de ferro-nuanceurs dans le
// portage : seul le nom du fichier est comparé.
inline HRESULT D3DCompileFromFile(FAUX_CHEMIN fichier, const D3D_SHADER_MACRO* options, ID3DInclude* inclusions, LPCSTR entree,
                                  LPCSTR profil, UINT flags1, UINT flags2, ID3DBlob** code, ID3DBlob** message) {
    using namespace fauxd3d;
    appel(Compiler); texte(feuille(fichier));
    int n = 0;
    while (options && options[n].Name) ++n;
    e(n);
    for (int i = 0; i < n; ++i) { texte(options[i].Name); texte(options[i].Definition); }
    e(inclusions != nullptr); texte(entree); texte(profil); e(flags1); e(flags2);
    *code = nullptr;
    if (message) *message = nullptr;
    if (const auto hr = verdict(); FAILED(hr)) {
        e(monde.r.messageCompilation);
        if (monde.r.messageCompilation && message) {
            *message = naitre<ID3DBlob>();
            (*message)->contenu = std::string("faux fxc : ") + entree + " refuse";
        }
        return hr;
    }
    *code = naitre<ID3DBlob>();
    (*code)->contenu.assign("FAUX", 4);
    (*code)->contenu.append(reinterpret_cast<const char*>(&(*code)->id), 4);
    return S_OK;
}

// --- COM et WIC -----------------------------------------------------------
inline HRESULT CoInitializeEx(void* reserve, DWORD modele) {
    using namespace fauxd3d;
    appel(OuvrirCom); e(reserve != nullptr); e(modele);
    return verdict(monde.r.statutCom);
}
inline void CoUninitialize() { fauxd3d::appel(fauxd3d::FermerCom); }

struct IWICBitmapSource : fauxd3d::Objet {
    UINT w = 0, h = 0;
    uint32_t graine = 0;
    HRESULT GetSize(UINT* largeur, UINT* hauteur) {
        using namespace fauxd3d;
        appel(Taille); e(id);
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *largeur = w; *hauteur = h; e(w); e(h);
        return S_OK;
    }
    HRESULT CopyPixels(const WICRect* zone, UINT pas, UINT taille, BYTE* sortie) {
        using namespace fauxd3d;
        appel(CopierPixels); e(id); e(zone != nullptr); e(pas); e(taille);
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        Suite suite(graine ^ (w * 65537u + h));
        for (UINT i = 0; i < taille; ++i) sortie[i] = suite.suivant();
        return S_OK;
    }
};
struct IWICBitmapFrameDecode : IWICBitmapSource {};
struct IWICBitmapScaler : IWICBitmapSource {
    HRESULT Initialize(IWICBitmapSource* source, UINT largeur, UINT hauteur, WICBitmapInterpolationMode mode) {
        using namespace fauxd3d;
        appel(Reduire); e(id); e(numero(source)); e(largeur); e(hauteur); e(mode);
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        w = largeur; h = hauteur; graine = source->graine;
        return S_OK;
    }
};
struct IWICFormatConverter : IWICBitmapSource {
    HRESULT Initialize(IWICBitmapSource* source, REFWICPixelFormatGUID format, WICBitmapDitherType trame, IWICPalette* palette,
                       double seuil, WICBitmapPaletteType genre) {
        using namespace fauxd3d;
        appel(Convertir); e(id); e(numero(source)); e(format.faux); e(trame); e(palette != nullptr); e(int64_t(seuil)); e(genre);
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        w = source->w; h = source->h; graine = source->graine;
        return S_OK;
    }
};
struct IWICBitmapDecoder : fauxd3d::Objet {
    UINT w = 0, h = 0;
    uint32_t graine = 0;
    HRESULT GetFrame(UINT rang, IWICBitmapFrameDecode** sortie) {
        using namespace fauxd3d;
        appel(Image); e(id); e(rang);
        *sortie = nullptr;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *sortie = naitre<IWICBitmapFrameDecode>();
        (*sortie)->w = w; (*sortie)->h = h; (*sortie)->graine = graine;
        return S_OK;
    }
};
struct IWICImagingFactory : fauxd3d::Objet {
    static constexpr int iid = fauxd3d::IidCodec;
    // Seul l'en-tête du PNG est lu : la taille est la vraie, les pixels sont faux.
    HRESULT CreateDecoderFromFilename(FAUX_CHEMIN fichier, const GUID* editeur, DWORD acces, WICDecodeOptions options,
                                      IWICBitmapDecoder** sortie) {
        using namespace fauxd3d;
        appel(Decoder); e(id); texte(feuille(fichier)); e(editeur != nullptr); e(acces); e(options);
        *sortie = nullptr;
        unsigned char t[24]{};
        std::ifstream f(fichier, std::ios::binary);
        const bool lisible = bool(f.read(reinterpret_cast<char*>(t), 24));
        if (const auto hr = verdict(lisible ? S_OK : HRESULT(0x80070002)); FAILED(hr)) return hr;
        *sortie = naitre<IWICBitmapDecoder>();
        const auto mot = [&](int i) { return UINT(t[i]) << 24 | UINT(t[i + 1]) << 16 | UINT(t[i + 2]) << 8 | UINT(t[i + 3]); };
        (*sortie)->w = mot(16); (*sortie)->h = mot(20); (*sortie)->graine = empreinte(feuille(fichier));
        return S_OK;
    }
    template <class T> HRESULT outil(fauxd3d::Appel a, T** sortie) {
        using namespace fauxd3d;
        appel(a); e(id);
        *sortie = nullptr;
        if (const auto hr = verdict(); FAILED(hr)) return hr;
        *sortie = naitre<T>();
        return S_OK;
    }
    HRESULT CreateBitmapScaler(IWICBitmapScaler** sortie) { return outil(fauxd3d::CreerEchelle, sortie); }
    HRESULT CreateFormatConverter(IWICFormatConverter** sortie) { return outil(fauxd3d::CreerConvertisseur, sortie); }
};
inline HRESULT CoCreateInstance(REFCLSID classe, IUnknown* externe, DWORD contexte, int iid, void** sortie) {
    using namespace fauxd3d;
    appel(CreerCodec); e(classe.faux); e(externe != nullptr); e(contexte); e(iid);
    *sortie = nullptr;
    if (const auto hr = verdict(); FAILED(hr)) return hr;
    *sortie = naitre<IWICImagingFactory>();
    return S_OK;
}

// Points de code vers UTF-8, zéro final compris, comme l'appel de l'original.
inline int WideCharToMultiByte(UINT page, DWORD flags, const WCHAR* source, int n, char* sortie, int place, const char*, BOOL*) {
    if (page != CP_UTF8 || flags || n != -1) std::abort();
    std::string t;
    for (; *source; ++source) {
        const auto c = uint32_t(*source);
        if (c < 0x80) t += char(c);
        else if (c < 0x800) { t += char(0xc0 | c >> 6); t += char(0x80 | (c & 0x3f)); }
        else if (c < 0x10000) { t += char(0xe0 | c >> 12); t += char(0x80 | (c >> 6 & 0x3f)); t += char(0x80 | (c & 0x3f)); }
        else { t += char(0xf0 | c >> 18); t += char(0x80 | (c >> 12 & 0x3f)); t += char(0x80 | (c >> 6 & 0x3f)); t += char(0x80 | (c & 0x3f)); }
    }
    if (int(t.size()) + 1 > place) return 0;
    std::memcpy(sortie, t.c_str(), t.size() + 1);
    return int(t.size()) + 1;
}
