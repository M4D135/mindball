#pragma once
#include <d3d11.h>
#include <wrl/client.h>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace renduvirages {
constexpr bool refuseMateriel(UINT flags,UINT vendeur,UINT modele){
    return (flags&(DXGI_ADAPTER_FLAG_SOFTWARE|DXGI_ADAPTER_FLAG_REMOTE))!=0 ||
           (vendeur==0x1414&&modele==0x008c);
}
static_assert(refuseMateriel(DXGI_ADAPTER_FLAG_SOFTWARE,0,0));
static_assert(refuseMateriel(DXGI_ADAPTER_FLAG_REMOTE,0,0));
static_assert(refuseMateriel(0,0x1414,0x008c));
static_assert(!refuseMateriel(0,0x10de,1));
#if defined(RICOCHEY_VIRAGES_LOCAL) || defined(RICOCHEY_VOYAGE_DIRECT)
// Utiliser le périphérique ayant réellement servi à rendre l'image.
// Le premier adaptateur énuméré et le type demandé ne suffisent pas.
struct IdentiteDXGI {
    Microsoft::WRL::ComPtr<IDXGIAdapter1> adaptateur;
    std::string ligne;
    bool refus;
};
inline IdentiteDXGI identifierDXGI(ID3D11Device* device,bool demandeMateriel){
    Microsoft::WRL::ComPtr<IDXGIDevice> dxgi;
    Microsoft::WRL::ComPtr<IDXGIAdapter> base;
    Microsoft::WRL::ComPtr<IDXGIAdapter1> adaptateur;
    const auto ok=[](HRESULT hr,const char* msg){
        if(FAILED(hr))throw std::runtime_error(std::string(msg)+" HRESULT="+std::to_string(hr));
    };
    const auto require=[](bool b,const char* msg){if(!b)throw std::runtime_error(msg);};
    ok(device->QueryInterface(IID_PPV_ARGS(&dxgi)),"IDXGIDevice");
    ok(dxgi->GetAdapter(&base),"GetAdapter");
    ok(base.As(&adaptateur),"IDXGIAdapter1");
    DXGI_ADAPTER_DESC1 desc{};
    ok(adaptateur->GetDesc1(&desc),"GetDesc1");
    char nom[512]{},ligne[768]{};
    require(WideCharToMultiByte(CP_UTF8,0,desc.Description,-1,nom,sizeof(nom),nullptr,nullptr)>1,"Nom DXGI");
    const bool refus=demandeMateriel&&refuseMateriel(desc.Flags,desc.VendorId,desc.DeviceId);
    const int n=std::snprintf(ligne,sizeof(ligne),
        "DXGI vendeur=%04X modele=%04X flags=%X luid=%08X:%08X niveau=%04X refus=%u nom=%s",
        desc.VendorId,desc.DeviceId,desc.Flags,unsigned(desc.AdapterLuid.HighPart),unsigned(desc.AdapterLuid.LowPart),
        unsigned(device->GetFeatureLevel()),unsigned(refus),nom);
    require(n>0&&size_t(n)<sizeof(ligne),"Ligne DXGI incomplete");
    return {adaptateur,ligne,refus};
}
#endif
}
