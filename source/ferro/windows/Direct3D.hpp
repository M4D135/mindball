#pragma once
// Le moteur portable a ses propres conventions TEXTE UTF-8. Les API
// Win32 ci-dessous sont toujours appelées par leurs noms explicites W.
#undef UNICODE
#undef _UNICODE
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#undef TEXT
#undef interface
#include "../Maillages.hpp"
#include "../Portes.hpp"
#include <filesystem>
#include <fstream>
#include <map>
#include <system_error>

using Microsoft::WRL::ComPtr;
namespace win {
inline void verifier(HRESULT r,const char* operation){
    if(FAILED(r))throw std::system_error(static_cast<int>(r),std::system_category(),operation);
}
struct Maillage {
    ComPtr<ID3D11Buffer> buffer;
    UINT sommets=0, pas=0;
};
struct Porte {
    Maillage maille;
    scene::PorteActive description;
    bool identique(const scene::PorteActive& t) const {
        const auto& d=description;
        if(!maille.buffer || t.largeur!=d.largeur || t.hauteur!=d.hauteur ||
            t.epaisseur!=d.epaisseur || t.trous.Num()!=d.trous.Num())return false;
        for(int i=0;i<t.trous.Num();++i){
            const auto &a=t.trous[i],&b=d.trous[i];
            if(a.X!=b.X||a.Y!=b.Y||a.Width!=b.Width||a.Height!=b.Height||
                a.Shape!=b.Shape||a.Rotation!=b.Rotation)return false;
        }
        return true;
    }
};
class Moteur {
    ComPtr<ID3D11Device> gpu;
    ComPtr<ID3D11DeviceContext> commandes;
    ComPtr<IDXGISwapChain> chaine;
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11RenderTargetView> cible;
    ComPtr<ID3D11DepthStencilView> profondeur;
    ComPtr<ID3D11VertexShader> vertex;
    ComPtr<ID3D11PixelShader> pixel;
    ComPtr<ID3D11InputLayout> disposition;
    ComPtr<ID3D11RasterizerState> raster;
    std::array<ComPtr<ID3D11Buffer>,3> constantes;
    std::array<ComPtr<ID3D11DepthStencilState>,3> profondeurEtats;
    std::array<ComPtr<ID3D11BlendState>,3> melanges;
    std::array<Maillage,scene::Nombre> formes;
    std::map<int,Porte> portesActives;
    bool logiciel=false;
    UINT largeur=0, hauteur=0;
    template<class T> Maillage charger(const std::vector<T>& data){
        if(data.empty())return {};
        Maillage g{};
        D3D11_BUFFER_DESC d{};
        d.ByteWidth=static_cast<UINT>(data.size()*sizeof(T));
        d.Usage=D3D11_USAGE_IMMUTABLE;d.BindFlags=D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA init{data.data(),0,0};
        verifier(gpu->CreateBuffer(&d,&init,&g.buffer),"Maillage FERRO Direct3D");
        g.sommets=static_cast<UINT>(data.size());g.pas=sizeof(T);
        return g;
    }
    static ComPtr<ID3DBlob> compiler(const std::filesystem::path& hlsl,const char* entree,const char* profil){
        ComPtr<ID3DBlob> code,msg;
        const auto hr=D3DCompileFromFile(hlsl.c_str(),nullptr,nullptr,entree,profil,
                                        D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&msg);
        if(FAILED(hr)&&msg)throw std::runtime_error(std::string(static_cast<char*>(msg->GetBufferPointer()),msg->GetBufferSize()));
        verifier(hr,"Compilation HLSL FERRO");
        return code;
    }
public:
    Moteur(HWND fenetre,bool warp,const std::filesystem::path& ressources){
        const auto initialiser=[&](D3D_DRIVER_TYPE type){
            constexpr D3D_FEATURE_LEVEL niveau[]={D3D_FEATURE_LEVEL_11_0};
            if(!fenetre)
                return D3D11CreateDevice(nullptr,type,nullptr,0,niveau,1,D3D11_SDK_VERSION,
                                         gpu.ReleaseAndGetAddressOf(),nullptr,commandes.ReleaseAndGetAddressOf());
            DXGI_SWAP_CHAIN_DESC d{};
            d.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
            d.SampleDesc.Count=1;d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
            d.BufferCount=2;d.OutputWindow=fenetre;d.Windowed=TRUE;d.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
            return D3D11CreateDeviceAndSwapChain(nullptr,type,nullptr,0,niveau,1,D3D11_SDK_VERSION,&d,
                chaine.ReleaseAndGetAddressOf(),gpu.ReleaseAndGetAddressOf(),nullptr,commandes.ReleaseAndGetAddressOf());
        };
        auto hr=warp?E_FAIL:initialiser(D3D_DRIVER_TYPE_HARDWARE);
        if(FAILED(hr)){logiciel=true;hr=initialiser(D3D_DRIVER_TYPE_WARP);}
        verifier(hr,"Initialisation du moteur Direct3D 11");
        auto chemin=ressources/L"Jeu.hlsl";
        auto v=compiler(chemin,"tunnel","vs_5_0"),p=compiler(chemin,"surface","ps_5_0");
        verifier(gpu->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vertex),"Création du sommet HLSL");
        verifier(gpu->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&pixel),"Création de la surface HLSL");
        const D3D11_INPUT_ELEMENT_DESC format[]={{"POSITION",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,16,D3D11_INPUT_PER_VERTEX_DATA,0}};
        verifier(gpu->CreateInputLayout(format,2,v->GetBufferPointer(),v->GetBufferSize(),&disposition),"Format des sommets");
        D3D11_RASTERIZER_DESC d{};
        d.FillMode=D3D11_FILL_SOLID;d.CullMode=D3D11_CULL_NONE;d.DepthClipEnable=TRUE;
        verifier(gpu->CreateRasterizerState(&d,&raster),"Rasterizer D3D11");
        const UINT tailles[]={sizeof(scene::Pose),sizeof(scene::Camera),sizeof(scene::Reflet)};
        for(unsigned i=0;i<3;++i){
            D3D11_BUFFER_DESC b{};
            b.ByteWidth=tailles[i];b.Usage=D3D11_USAGE_DEFAULT;b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
            verifier(gpu->CreateBuffer(&b,nullptr,&constantes[i]),"Constantes de rendu");
            D3D11_DEPTH_STENCIL_DESC depth{};
            depth.DepthEnable=TRUE;depth.DepthWriteMask=i?D3D11_DEPTH_WRITE_MASK_ZERO:D3D11_DEPTH_WRITE_MASK_ALL;
            depth.DepthFunc=i==1?D3D11_COMPARISON_EQUAL:D3D11_COMPARISON_LESS_EQUAL;
            verifier(gpu->CreateDepthStencilState(&depth,&profondeurEtats[i]),"État de profondeur");
            D3D11_BLEND_DESC blend{};
            auto& rt=blend.RenderTarget[0];
            rt.RenderTargetWriteMask=i==1?0:D3D11_COLOR_WRITE_ENABLE_ALL;
            rt.BlendEnable=i==2;rt.SrcBlend=rt.SrcBlendAlpha=D3D11_BLEND_ONE;
            rt.DestBlend=rt.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;rt.BlendOp=rt.BlendOpAlpha=D3D11_BLEND_OP_ADD;
            verifier(gpu->CreateBlendState(&blend,&melanges[i]),"État de transparence");
        }
        const wchar_t* noms[]={L"Ball",nullptr,L"Cylinder",L"Cone",L"Pyramid",L"Brick",L"MagnetBody",L"MagnetTips",
            L"Bumper",L"PickupLife",L"PickupShield",L"PickupX2",L"PickupGeneric",nullptr,nullptr};
        static_assert(std::size(noms)==scene::Nombre);
        for(int i=0;i<scene::Nombre;++i){
            if(!noms[i])continue;
            std::ifstream f(ressources/L"Maillages"/(std::wstring(noms[i])+L".sommets"),std::ios::binary|std::ios::ate);
            auto n=f.tellg();
            if(n<=0||n>32*1024*1024||n%(3*sizeof(Sommet)))throw std::runtime_error("Ressource de maillage invalide");
            std::vector<Sommet> data(static_cast<size_t>(n)/sizeof(Sommet));
            f.seekg(0);
            if(!f.read(reinterpret_cast<char*>(data.data()),n))throw std::runtime_error("Lecture de maillage incomplète");
            formes[i]=charger(data);
        }
        formes[scene::Bloc]=charger(cube());
        formes[scene::Capsule]=charger(pilule(true));
        formes[scene::Comprime]=charger(pilule(false));
    }
    bool warp() const {return logiciel;}
    void dimensionner(UINT w,UINT h){
        if(!w||!h||(w==largeur&&h==hauteur))return;
        commandes->OMSetRenderTargets(0,nullptr,nullptr);cible.Reset();profondeur.Reset();texture.Reset();
        D3D11_TEXTURE2D_DESC t{};
        t.Width=w;t.Height=h;t.MipLevels=1;t.ArraySize=1;t.SampleDesc.Count=1;t.Usage=D3D11_USAGE_DEFAULT;
        // La vue sRGB sur une texture UNORM typée n'est permise que
        // pour le tampon DXGI : la cible d'essai doit être sRGB dès sa création.
        t.Format=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;t.BindFlags=D3D11_BIND_RENDER_TARGET;
        if(chaine){
            verifier(chaine->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0),"Redimensionnement DXGI");
            verifier(chaine->GetBuffer(0,IID_PPV_ARGS(&texture)),"Image de la fenêtre DXGI");
        }else verifier(gpu->CreateTexture2D(&t,nullptr,&texture),"Image hors écran");
        D3D11_RENDER_TARGET_VIEW_DESC v{};
        v.Format=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;v.ViewDimension=D3D11_RTV_DIMENSION_TEXTURE2D;
        verifier(gpu->CreateRenderTargetView(texture.Get(),&v,&cible),"Cible couleur");
        t.Format=DXGI_FORMAT_D32_FLOAT;t.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        ComPtr<ID3D11Texture2D> z;
        verifier(gpu->CreateTexture2D(&t,nullptr,&z),"Tampon profondeur");
        verifier(gpu->CreateDepthStencilView(z.Get(),nullptr,&profondeur),"Vue profondeur");
        largeur=w;hauteur=h;
    }
    void rendre(const scene::Scene& plan){
        if(!cible)return;
        ID3D11RenderTargetView* target=cible.Get();
        commandes->OMSetRenderTargets(1,&target,profondeur.Get());
        constexpr float fond[]={.002f,.003f,.008f,1};
        commandes->ClearRenderTargetView(target,fond);commandes->ClearDepthStencilView(profondeur.Get(),D3D11_CLEAR_DEPTH,1,0);
        const D3D11_VIEWPORT v{0,0,float(largeur),float(hauteur),0,1};
        commandes->RSSetViewports(1,&v);commandes->RSSetState(raster.Get());
        commandes->IASetInputLayout(disposition.Get());commandes->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        commandes->VSSetShader(vertex.Get(),nullptr,0); commandes->PSSetShader(pixel.Get(),nullptr,0);
        ID3D11Buffer* cb[]={constantes[0].Get(),constantes[1].Get(),constantes[2].Get()};
        commandes->VSSetConstantBuffers(0,3,cb);commandes->PSSetConstantBuffers(0,3,cb);
        commandes->UpdateSubresource(cb[1],0,nullptr,&plan.vue,0,0);
        commandes->UpdateSubresource(cb[2],0,nullptr,&plan.reflet,0,0);
        std::vector<const scene::Dessin*> fondus;
        const auto etats=[&](int depth,int blend){
            commandes->OMSetDepthStencilState(profondeurEtats[depth].Get(),0);
            commandes->OMSetBlendState(melanges[blend].Get(),nullptr,~0u);
        };
        const auto dessin=[&](const scene::Dessin& o){
            const Maillage* g=&formes[o.forme];
            if(o.porte>=0){
                const auto& t=plan.portes[o.porte];
                auto& p=portesActives[t.cle];
                if(!p.identique(t)){
                    p.maille=charger(portes::maillage(t.largeur,t.hauteur,t.epaisseur,t.trous));p.description=t;
                }
                g=&p.maille;
            }
            if(!g->sommets)return;
            commandes->UpdateSubresource(cb[0],0,nullptr,&o.pose,0,0);
            ID3D11Buffer* b=g->buffer.Get();UINT zero=0;
            commandes->IASetVertexBuffers(0,1,&b,&g->pas,&zero);
            commandes->Draw(g->sommets,0);
        };
        etats(0,0);
        for(const auto& o:plan.objets){
            const int mat=int(o.pose.centre.w);
            if(mat==scene::Verre||mat==scene::Fissure)continue;
            if(o.pose.teinte.w<1){fondus.push_back(&o);continue;}
            dessin(o);
        }
        std::sort(fondus.begin(),fondus.end(),[](auto a,auto b){return a->pose.centre.z>b->pose.centre.z;});
        for(const auto* o:fondus){
            etats(0,1);dessin(*o); // Prépass profondeur : une seule surface transparente par pixel.
            etats(1,2);dessin(*o);
        }
        etats(2,2);
        for(const auto& o:plan.objets){
            const int mat=int(o.pose.centre.w);
            if(mat==scene::Verre||mat==scene::Fissure)dessin(o);
        }
        if(chaine)verifier(chaine->Present(1,0),"Présentation DXGI");
    }
    // Vérifie par lecture des vrais pixels, au lieu de déclarer le succès à
    // partir de la seule construction de l'appareil Direct3D.
    unsigned couleurs() {
        D3D11_TEXTURE2D_DESC d{};texture->GetDesc(&d);
        d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> lecture;
        verifier(gpu->CreateTexture2D(&d,nullptr,&lecture),"Tampon de lecture");
        commandes->CopyResource(lecture.Get(),texture.Get());
        D3D11_MAPPED_SUBRESOURCE m{};
        verifier(commandes->Map(lecture.Get(),0,D3D11_MAP_READ,0,&m),"Lecture Direct3D");
        const auto* image=static_cast<const unsigned char*>(m.pData);
        unsigned dif=0;
        for(UINT y=0;y<hauteur;++y)for(UINT x=0;x<largeur;++x){
            const auto* p=image+y*m.RowPitch+x*4;
            if(p[0]>35||p[1]>36||p[2]>42)++dif;
        }
        commandes->Unmap(lecture.Get(),0);
        return dif;
    }
};
}
