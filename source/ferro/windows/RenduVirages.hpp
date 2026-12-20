#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <cstring>
#include <cstddef>
#ifdef TEXT
#undef TEXT
#endif
#include "DefiVolumeRecette.hpp"

namespace renduvirages {
using Microsoft::WRL::ComPtr;
using namespace volumecouloir;
constexpr UINT W=640,H=414;
struct Vert { float x,y,z; unsigned material; };
struct Constants { float origin[4], right[4], down[4], front[4]; };
void ok(HRESULT hr,const char* msg){if(FAILED(hr))throw std::runtime_error(std::string(msg)+" HRESULT="+std::to_string(hr));}
void require(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
constexpr char shader[]=R"(
cbuffer Camera : register(b0) { float4 o; float4 r; float4 d; float4 f; };
struct O { float4 p : SV_Position; nointerpolation uint material : TEXCOORD0; };
O vs(float3 p:POSITION,uint material:MATERIAL) {
    O outv;
    float3 v=p-o.xyz;
    float z=dot(v,f.xyz);
    outv.p=float4(dot(v,r.xyz)*2.1*414./640.,-dot(v,d.xyz)*2.1,z-8.,z);
    outv.material=material;
    return outv;
}
float4 ps(O i):SV_Target {
    if(i.material==1)return float4(43./255.,77./255.,107./255.,1);
    if(i.material==2)return float4(122./255.,59./255.,66./255.,1);
    if(i.material==3)return float4(0,1,1,1);
    return float4(1,1,0,1);
}
)";
enum class Sortie { CaptureWARP, DirectWARP, Materiel, TextureWARP, TextureMateriel };
constexpr bool textureQA(Sortie s){return s==Sortie::TextureWARP||s==Sortie::TextureMateriel;}
constexpr bool presentation(Sortie s){return s==Sortie::DirectWARP||s==Sortie::Materiel;}
constexpr bool surMateriel(Sortie s){return s==Sortie::Materiel||s==Sortie::TextureMateriel;}
constexpr bool refuseMateriel(UINT flags,UINT vendeur,UINT modele){
    return (flags&(DXGI_ADAPTER_FLAG_SOFTWARE|DXGI_ADAPTER_FLAG_REMOTE))!=0 ||
           (vendeur==0x1414&&modele==0x008c);
}
static_assert(refuseMateriel(DXGI_ADAPTER_FLAG_SOFTWARE,0,0));
static_assert(refuseMateriel(DXGI_ADAPTER_FLAG_REMOTE,0,0));
static_assert(refuseMateriel(0,0x1414,0x008c));
static_assert(!refuseMateriel(0,0x10de,1));
#ifdef RICOCHEY_VIRAGES_LOCAL
// Utiliser le périphérique ayant réellement servi à rendre l'image.
// Le premier adaptateur énuméré et le type demandé ne suffisent pas.
struct IdentiteDXGI {
    ComPtr<IDXGIAdapter1> adaptateur;
    std::string ligne;
    bool refus;
};
inline IdentiteDXGI identifierDXGI(ID3D11Device* device,bool demandeMateriel){
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIAdapter> base;
    ComPtr<IDXGIAdapter1> adaptateur;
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
struct GPU {
    const Sortie sortie;
    unsigned lectures=0;
    ComPtr<IDXGIAdapter1> adaptateur;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<ID3D11Texture2D> target, staging, depth;
    ComPtr<ID3D11RenderTargetView> view;
    ComPtr<ID3D11DepthStencilView> depthView;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11Buffer> constants;
    ComPtr<ID3D11RasterizerState> raster;
    explicit GPU(Sortie mode=Sortie::CaptureWARP):sortie(mode){
#ifdef RICOCHEY_VIRAGES_LOCAL
        const auto departGPU=virageslocal::Horloge::now();
#endif
        const D3D_FEATURE_LEVEL level=D3D_FEATURE_LEVEL_11_0;
        const bool materiel=surMateriel(sortie);
        const auto pilote=materiel?D3D_DRIVER_TYPE_HARDWARE:D3D_DRIVER_TYPE_WARP;
        const char* type=materiel?"HARDWARE":"WARP";
        D3D_FEATURE_LEVEL obtenu{};
        const auto hr=D3D11CreateDevice(nullptr,pilote,nullptr,0,&level,1,D3D11_SDK_VERSION,&device,&obtenu,&ctx);
#ifdef RICOCHEY_VIRAGES_LOCAL
        std::printf("VIRAGES pilote=D3D_DRIVER_TYPE_%s creation=0x%08X repli=non\n",type,unsigned(hr));
        std::fflush(stdout);
#endif
        ok(hr,materiel?"D3D11 HARDWARE indisponible, aucun repli WARP":"D3D11 WARP");
#ifdef RICOCHEY_VIRAGES_LOCAL
        const auto identite=identifierDXGI(device.Get(),materiel);
        adaptateur=identite.adaptateur;
        std::puts(identite.ligne.c_str());
        std::fflush(stdout);
        require(!identite.refus,"Adaptateur logiciel ou distant refuse, aucun repli WARP");
#endif
        auto compile=[](const char* entry,const char* profile){
            ComPtr<ID3DBlob> code,errors;
            const auto hr=D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,entry,profile,D3DCOMPILE_ENABLE_STRICTNESS,0,&code,&errors);
            if(FAILED(hr)&&errors)std::cerr.write(static_cast<const char*>(errors->GetBufferPointer()),errors->GetBufferSize());
            ok(hr,entry);return code;
        };
#ifdef RICOCHEY_VIRAGES_LOCAL
        const auto departShaders=virageslocal::Horloge::now();
#endif
        auto v=compile("vs","vs_5_0"),p=compile("ps","ps_5_0");
        ok(device->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vs),"VS");
        ok(device->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&ps),"PS");
#ifdef RICOCHEY_VIRAGES_LOCAL
        const double dureeShaders=virageslocal::ms(departShaders);
#endif
        const D3D11_INPUT_ELEMENT_DESC elements[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"MATERIAL",0,DXGI_FORMAT_R32_UINT,0,UINT(offsetof(Vert,material)),D3D11_INPUT_PER_VERTEX_DATA,0}
        };
        ok(device->CreateInputLayout(elements,2,v->GetBufferPointer(),v->GetBufferSize(),&layout),"layout");
        D3D11_TEXTURE2D_DESC t{W,H,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET,0,0};
        if(!presentation(sortie)){
            ok(device->CreateTexture2D(&t,nullptr,&target),"RT");
            ok(device->CreateRenderTargetView(target.Get(),nullptr,&view),"RTV");
        }
        t.Usage=D3D11_USAGE_DEFAULT;t.BindFlags=D3D11_BIND_DEPTH_STENCIL;t.CPUAccessFlags=0;t.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;
        ok(device->CreateTexture2D(&t,nullptr,&depth),"depth");
        ok(device->CreateDepthStencilView(depth.Get(),nullptr,&depthView),"DSV");
        D3D11_BUFFER_DESC b{};b.ByteWidth=sizeof(Constants);b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        ok(device->CreateBuffer(&b,nullptr,&constants),"camera buffer");
        D3D11_RASTERIZER_DESC rs{};rs.FillMode=D3D11_FILL_SOLID;rs.CullMode=D3D11_CULL_NONE;rs.DepthClipEnable=TRUE;
        ok(device->CreateRasterizerState(&rs,&raster),"rasterizer");
#ifdef RICOCHEY_VIRAGES_LOCAL
        if(virageslocal::mesures())std::printf("PROFIL %s shaders %.6f device_buffers %.6f\n",type,
            dureeShaders,virageslocal::ms(departGPU)-dureeShaders);
#endif
    }
    void dessiner(const std::vector<Vert>& vertices,const Repere& camera,ID3D11RenderTargetView* destination){
        Constants c{};const Point fields[]={camera.origine,camera.x,camera.y,avant(camera)};
        float* dest[]={c.origin,c.right,c.down,c.front};
        for(int i=0;i<4;++i){const auto f=versGPU(fields[i]);std::copy(f.begin(),f.end(),dest[i]);}
        ctx->UpdateSubresource(constants.Get(),0,nullptr,&c,0,0);
        D3D11_BUFFER_DESC info{};
        info.ByteWidth=UINT(vertices.size()*sizeof(Vert));info.BindFlags=D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA data{};data.pSysMem=vertices.data();
        ComPtr<ID3D11Buffer> vb;
        ok(device->CreateBuffer(&info,&data,&vb),"vertices");
        const float noir[]={0,0,0,1};
        ctx->ClearRenderTargetView(destination,noir);ctx->ClearDepthStencilView(depthView.Get(),D3D11_CLEAR_DEPTH,1.,0);
        ctx->OMSetRenderTargets(1,&destination,depthView.Get());
        ctx->RSSetState(raster.Get());
        const D3D11_VIEWPORT viewport{0,0,float(W),float(H),0,1};ctx->RSSetViewports(1,&viewport);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->IASetInputLayout(layout.Get());
        UINT stride=sizeof(Vert),offset=0;
        ctx->IASetVertexBuffers(0,1,vb.GetAddressOf(),&stride,&offset);
        ctx->VSSetShader(vs.Get(),nullptr,0);ctx->VSSetConstantBuffers(0,1,constants.GetAddressOf());
        ctx->PSSetShader(ps.Get(),nullptr,0);ctx->Draw(UINT(vertices.size()),0);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
    }
#ifdef RICOCHEY_VIRAGES_LOCAL
    // Terminer les commandes du lot sans mapper une image ou créer de surface DXGI.
    void terminerTexture(){
        require(textureQA(sortie),"Attente hors recette texture");
        D3D11_QUERY_DESC desc{D3D11_QUERY_EVENT,0};
        ComPtr<ID3D11Query> fin;
        ok(device->CreateQuery(&desc,&fin),"Barriere D3D11");
        ctx->End(fin.Get());
        ctx->Flush();
        const auto debut=GetTickCount64();
        BOOL termine=FALSE;
        for(;;){
            const auto hr=ctx->GetData(fin.Get(),&termine,sizeof(termine),D3D11_ASYNC_GETDATA_DONOTFLUSH);
            ok(hr,"Fin D3D11");
            if(hr==S_OK&&termine)break;
            require(GetTickCount64()-debut<15000,"Delai de fin D3D11");
            Sleep(1);
        }
        ok(device->GetDeviceRemovedReason(),"Peripherique D3D11 retire");
    }
#endif
    std::vector<unsigned char> frame(const std::vector<Vert>& vertices,const Repere& camera){
        require(sortie==Sortie::CaptureWARP,"Lecture hors capture");
        dessiner(vertices,camera,view.Get());
        return lire(target.Get());
    }
    std::vector<unsigned char> lire(ID3D11Texture2D* source){
        if(!staging){
            D3D11_TEXTURE2D_DESC t{W,H,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_STAGING,0,D3D11_CPU_ACCESS_READ,0};
            ok(device->CreateTexture2D(&t,nullptr,&staging),"staging QA");
        }
        ++lectures;
        ctx->CopyResource(staging.Get(),source);
        D3D11_MAPPED_SUBRESOURCE m{};ok(ctx->Map(staging.Get(),0,D3D11_MAP_READ,0,&m),"readback");
        std::vector<unsigned char> rgb(W*H*3);
        for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x)
            std::memcpy(&rgb[(y*W+x)*3],static_cast<const unsigned char*>(m.pData)+y*m.RowPitch+x*4,3);
        ctx->Unmap(staging.Get(),0);return rgb;
    }
};
void vertex(std::vector<Vert>& a,Point p,unsigned m){
    const auto f=versGPU(p);a.push_back({f[0],f[1],f[2],m});
}
void pad(std::vector<Vert>& a,Repere r){
    constexpr double w=challenger::largeurRaquette;
    auto quad=[&](double l,double t,double rgt,double b){
        const Point c[]={r.placer(l,t),r.placer(rgt,t),r.placer(rgt,b),r.placer(l,b)};
        for(int i:{0,1,2,0,2,3})vertex(a,c[i],3);
    };
    quad(-w,-w,w,-w+6);quad(-w,w-6,w,w);quad(-w,-w+6,-w+6,w-6);quad(w-6,-w+6,w,w-6);
}
void sphere(std::vector<Vert>& a,Point c){
    auto at=[&](int lat,int lon){
        const double p=std::numbers::pi*(lat/12.-.5),q=2*std::numbers::pi*lon/24.;
        return c+Point{cos(p)*cos(q),sin(p),cos(p)*sin(q)}*challenger::R;
    };
    for(int i=0;i<12;++i)for(int j=0;j<24;++j){
        for(const auto p:{at(i,j),at(i,j+1),at(i+1,j+1),at(i,j),at(i+1,j+1),at(i+1,j)})vertex(a,p,4);
    }
}
}
