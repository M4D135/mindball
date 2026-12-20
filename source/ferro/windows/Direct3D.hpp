#pragma once
// Le moteur portable a ses propres conventions TEXTE UTF-8. Les API
// Win32 ci-dessous sont toujours appelées par leurs noms explicites W.
#undef UNICODE
#undef _UNICODE
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include "Surfaces.hpp"
#include "JournalGel.hpp"
#undef TEXT
#undef interface
#include "../Maillages.hpp"
#include "../Portes.hpp"
#include "../ReliefParoi.hpp"
#include "../ReliefSolide.hpp"
#include "../ReliefPorte.hpp"
#include "../CockpitMetal.hpp"
#include "../TranseConte.hpp"
#include "../PrismeFractal.hpp"
#include "../OeilSas.hpp"
#include "Refraction.hpp"
#include <filesystem>
#include <chrono>
#include <fstream>
#include <map>
#include <system_error>

using Microsoft::WRL::ComPtr;
#if (defined(RICOCHEY_QA) && RICOCHEY_QA) || (defined(RICOCHEY_DEMO_REALISATION_WIN) && RICOCHEY_DEMO_REALISATION_WIN)
#include "CameraDemo.hpp"
#include "../RealisationDemo.hpp"
#include "../NavetteR01.hpp"
#endif
namespace win {
inline void verifier(HRESULT r,const char* operation){
    if(FAILED(r))throw std::system_error(static_cast<int>(r),std::system_category(),operation);
}
struct PoseGeometrie {scene::V centre, taille, commande;};
static_assert(sizeof(PoseGeometrie)==48);
struct Passe {scene::V miroir, composition, impact, eclat;};
static_assert(sizeof(Passe)==64);
struct TranseVolume {scene::V dose;std::array<float,16> sas;scene::V reglages, glyphes;};
static_assert(sizeof(TranseVolume)==112);
inline TranseVolume volumeCapsule(const scene::Scene& plan,const fx::Effets& effets,bool confort,bool teinte=true,bool forte=true,bool vertDub=true){
    TranseVolume volume{};
    const auto dose=effets.doseCapsule(confort);
    if(dose<=.001f&&plan.reflet.pulsation.x<=.001f)return volume;
    std::array<std::pair<float,float>,16> repere{};
    size_t compte=0;
    for(const auto& o:plan.objets)if(o.porte>=0){
        const float z=o.pose.centre.z;
        const auto valeur=std::pair{std::abs(z-plan.vue.oeil.z),z};
        auto fin=repere.begin()+compte;
        auto it=std::lower_bound(repere.begin(),fin,valeur);
        if(it==repere.end())continue;
        if(fin==repere.end())--fin;
        else ++compte;
        std::move_backward(it,fin,fin+1);
        *it=valeur;
    }
    for(size_t i=0;i<compte;++i)volume.sas[i]=repere[i].second;
    using Type=ERicocheyPowerUpKind;
    const auto type=effets.capsuleSon;
    const int variante=!vertDub&&type==Type::Ganja?0:int(fx::Effets::reliefCapsule(type));
    volume.dose={dose,effets.dureeVision*(1.f-effets.arcade),float(effets.motif+(teinte?0:4)+variante),float(compte)};
    volume.reglages.x=forte?1.f:0.f;
    return volume;
}
struct CibleHDR {
    ComPtr<ID3D11RenderTargetView> couleur;
    ComPtr<ID3D11ShaderResourceView> source;
    ComPtr<ID3D11DepthStencilView> profondeur;
    UINT w=0,h=0;
};
struct Maillage {
    ComPtr<ID3D11Buffer> buffer;
    UINT sommets=0, pas=0;
};
struct Porte {
    bool dense=false;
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
#if (defined(RICOCHEY_QA) && RICOCHEY_QA) || (defined(RICOCHEY_DEMO_REALISATION_WIN) && RICOCHEY_DEMO_REALISATION_WIN)
    ComPtr<ID3D11VertexShader> vertexDemo;
    ComPtr<ID3D11PixelShader> pixelDemo;
    std::array<Maillage,navetter01::Nombre> navette;
    std::optional<float> navetteZ;
    unsigned trianglesNavette=0;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    unsigned appelsNavette=0;
#endif
    float avantNavette=0.f;
    bool navetteEssaye=false,cameraDemoEssaye=false;
    ComPtr<ID3D11Buffer> constanteDemo;
    const windemo::Plan* planCameraQA=nullptr;
    bool preparerNavette(){
        if(navetteEssaye)return bool(navette[navetter01::Verriere].buffer);
        navetteEssaye=true;
        try{
            const auto lots=navetter01::maillage<Sommet>();
            decltype(navette) resultat;
            size_t total=0;
            for(size_t k=0;k<lots.size();++k){
                if(lots[k].empty()||lots[k].size()%3)return false;
                total+=lots[k].size()/3;
                for(const auto& v:lots[k])avantNavette=std::max(avantNavette,v.p.z);
            }
            if(total<1550||total>navetter01::budgetTriangles)return false;
            for(size_t k=0;k<lots.size();++k)resultat[k]=charger(lots[k]);
            navette=std::move(resultat);
            trianglesNavette=unsigned(total);
            return true;
        }catch(const std::runtime_error&){return false;}
    }
    bool initialiserCameraDemoQA(){
        if(cameraDemoEssaye)return bool(vertexDemo&&pixelDemo&&constanteDemo);
        cameraDemoEssaye=true;
        try{
            const D3D_SHADER_MACRO options[]={{"RICO_CAMERA_DEMO_QA","1"},{nullptr,nullptr}};
            const auto code=compiler(ressources/L"Jeu.hlsl","tunnelDemo","vs_5_0",options);
            verifier(gpu->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,
                     vertexDemo.ReleaseAndGetAddressOf()),"Sommet caméra Démo QA");
            const auto surface=compiler(ressources/L"Jeu.hlsl","surfaceDemo","ps_5_0",options);
            verifier(gpu->CreatePixelShader(surface->GetBufferPointer(),surface->GetBufferSize(),nullptr,
                     pixelDemo.ReleaseAndGetAddressOf()),"Matière navette Démo");
            D3D11_BUFFER_DESC b{};b.ByteWidth=sizeof(windemo::Base);
            b.Usage=D3D11_USAGE_DEFAULT;b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
            verifier(gpu->CreateBuffer(&b,nullptr,constanteDemo.ReleaseAndGetAddressOf()),"Base caméra Démo QA");
            return true;
        }catch(const std::runtime_error&){return false;}
    }
#endif
    ComPtr<ID3D11PixelShader> pixel,haloPixel,etalonnagePixel,cockpitPixel;
    ComPtr<ID3D11Texture2D> cockpitTexture;
    ComPtr<ID3D11ShaderResourceView> cockpitVue;
    UINT cockpitW=0,cockpitH=0;
    ComPtr<ID3D11VertexShader> pleinEcran;
    CibleHDR sceneHDR,refletHDR,haloHDR;
    scene::V impact{},eclat{};
    ComPtr<ID3D11InputLayout> disposition;
    ComPtr<ID3D11RasterizerState> raster;
    std::array<ComPtr<ID3D11Buffer>,8> constantes;
    std::array<ComPtr<ID3D11DepthStencilState>,3> profondeurEtats;
    std::array<ComPtr<ID3D11BlendState>,3> melanges;
    std::array<Maillage,scene::Nombre> formes,peaux;
    Maillage grilleOnde,peauCapsule,ferruresCockpit;
    Maillage veinesFractales;
    unsigned veinesVisibles=0;
    unsigned traitsOeilVisibles=0;
    std::array<Maillage,2> archesConte;
    unsigned archesVisible=0;
    std::map<int,Porte> portesActives;
    std::filesystem::path ressources;
    Surfaces surfaces;
    using Cartes=std::array<ComPtr<ID3D11ShaderResourceView>,2>;
    struct EntreeSurface {Cartes images;uint64_t dernier=0;};
    std::map<std::string,EntreeSurface> textures;
    uint64_t horlogeTextures=0;
    ComPtr<ID3D11SamplerState> repete, equirect, bord;
    ComPtr<ID3D11ShaderResourceView> environnement;
    void chargerEnvironnement(){
        std::ifstream f(ressources/L"Neons.rgba16f",std::ios::binary);
        UINT w=0,h=0;
        if(!f.read(reinterpret_cast<char*>(&w),4)||!f.read(reinterpret_cast<char*>(&h),4)||
            !w||!h||w>8192||h>4096)throw std::runtime_error("Environnement HDR invalide");
        std::vector<uint16_t> pcm(size_t(w)*h*4);
        if(!f.read(reinterpret_cast<char*>(pcm.data()),static_cast<std::streamsize>(pcm.size()*sizeof(uint16_t))))
            throw std::runtime_error("Environnement HDR incomplet");
        D3D11_TEXTURE2D_DESC t{};
        t.Width=w;t.Height=h;t.ArraySize=1;t.SampleDesc.Count=1;t.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
        t.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        t.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
        ComPtr<ID3D11Texture2D> texture;
        verifier(gpu->CreateTexture2D(&t,nullptr,&texture),"Texture environnement HDR");
        verifier(gpu->CreateShaderResourceView(texture.Get(),nullptr,&environnement),"Vue environnement HDR");
        commandes->UpdateSubresource(texture.Get(),0,nullptr,pcm.data(),w*8,0);
        commandes->GenerateMips(environnement.Get());
    }
    CibleHDR creerHDR(UINT w,UINT h,bool mip,bool profondeur){
        CibleHDR cible;cible.w=w;cible.h=h;
        D3D11_TEXTURE2D_DESC t{};
        t.Width=w;t.Height=h;t.ArraySize=1;t.SampleDesc.Count=1;t.MipLevels=mip?0:1;
        t.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
        t.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        t.MiscFlags=mip?D3D11_RESOURCE_MISC_GENERATE_MIPS:0;
        ComPtr<ID3D11Texture2D> texture;
        verifier(gpu->CreateTexture2D(&t,nullptr,&texture),"Cible rendu HDR");
        verifier(gpu->CreateRenderTargetView(texture.Get(),nullptr,&cible.couleur),"Vue cible HDR");
        verifier(gpu->CreateShaderResourceView(texture.Get(),nullptr,&cible.source),"Vue source HDR");
        if(profondeur){
            t.MipLevels=1;t.MiscFlags=0;t.Format=DXGI_FORMAT_D32_FLOAT;t.BindFlags=D3D11_BIND_DEPTH_STENCIL;
            verifier(gpu->CreateTexture2D(&t,nullptr,texture.ReleaseAndGetAddressOf()),"Profondeur miroir");
            verifier(gpu->CreateDepthStencilView(texture.Get(),nullptr,&cible.profondeur),"Vue profondeur miroir");
        }
        return cible;
    }
    const Cartes& chargerSurface(std::string nom){
        if(nom.empty())nom="riveted_steel";
        if(const auto i=textures.find(nom);i!=textures.end()){
            i->second.dernier=++horlogeTextures;return i->second.images;
        }
        auto fichier=ressources/L"Surfaces";
        Cartes result;
        result[0]=surfaces.png(gpu.Get(),commandes.Get(),fichier/("T_"+nom+"_BC.png"),true);
        result[1]=surfaces.png(gpu.Get(),commandes.Get(),fichier/("T_"+nom+"_N.png"),false);
        // Huit jeux restent en mémoire, même après de longues parties Infini.
        // std::map préserve les références du secteur courant pendant l'ajout du suivant.
        if(textures.size()>=8)textures.erase(std::min_element(textures.begin(),textures.end(),
            [](const auto& a,const auto& b){return a.second.dernier<b.second.dernier;}));
        return textures.emplace(std::move(nom),EntreeSurface{std::move(result),++horlogeTextures}).first->second.images;
    }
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
    static ComPtr<ID3DBlob> compiler(const std::filesystem::path& hlsl,const char* entree,const char* profil,const D3D_SHADER_MACRO* options=nullptr){
        constexpr UINT mode=D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3;
        ComPtr<ID3DBlob> code,msg;
#ifdef RICOCHEY_CACHE_HLSL_C1
        // Les six programmes communs ne dépendent pas du périphérique.
        // Une seule source par fil, aucun objet GPU et aucun fichier de cache.
        using Cle=std::pair<std::string,std::string>;
        struct Cache {
            std::string source;
            std::map<Cle,ComPtr<ID3DBlob>> programmes;
        };
        static thread_local Cache cache;
        const Cle cle{entree,profil};
        bool reutilisable=false;
        // La Démo emploie d'autres macros. Conserver son chemin de compilation.
        if(!options){
            std::ifstream fichier(hlsl,std::ios::binary|std::ios::ate);
            const auto octets=static_cast<std::streamoff>(fichier.tellg());
            if(octets>0&&octets<=1024*1024){
                std::string source(static_cast<size_t>(octets),'\0');
                if(fichier.seekg(0).read(source.data(),octets)){
                    if(cache.source!=source){
                        cache.programmes.clear();
                        cache.source=std::move(source);
                    }
                    if(auto i=cache.programmes.find(cle);i!=cache.programmes.end())return i->second;
                    reutilisable=true;
                }
            }
        }
        // Compiler exactement les octets comparés. Aucun include externe.
        const auto hr=reutilisable?
            D3DCompile(cache.source.data(),cache.source.size(),"Jeu.hlsl",nullptr,nullptr,entree,profil,mode,0,&code,&msg):
            D3DCompileFromFile(hlsl.c_str(),options,nullptr,entree,profil,mode,0,&code,&msg);
#else
        const auto hr=D3DCompileFromFile(hlsl.c_str(),options,nullptr,entree,profil,mode,0,&code,&msg);
#endif
        if(FAILED(hr)&&msg)throw std::runtime_error(std::string(static_cast<char*>(msg->GetBufferPointer()),msg->GetBufferSize()));
        verifier(hr,"Compilation HLSL FERRO");
#ifdef RICOCHEY_CACHE_HLSL_C1
        if(reutilisable&&cache.programmes.size()<6)cache.programmes.emplace(cle,code);
#endif
        return code;
    }
public:
    Moteur(HWND fenetre,bool warp,const std::filesystem::path& racine):ressources(racine){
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
#ifdef RICOCHEY_FILE_COURTE
        // Une file courte décale une attente vers Present lors des changements
        // de format. Ne jamais la demander lors d'un repli WARP automatique.
        if(fenetre&&warp&&logiciel){
            ComPtr<IDXGIDevice1> dxgi;
            verifier(gpu.As(&dxgi),"WARP : IDXGIDevice1 inaccessible");
            verifier(dxgi->SetMaximumFrameLatency(1),"WARP : limitation de la file DXGI");
            if(latenceWARP()!=1)throw std::runtime_error("WARP : MaximumFrameLatency different de 1");
        }
#endif
        auto chemin=ressources/L"Jeu.hlsl";
        auto v=compiler(chemin,"tunnel","vs_5_0"),p=compiler(chemin,"surface","ps_5_0");
        verifier(gpu->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vertex),"Création du sommet HLSL");
        verifier(gpu->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&pixel),"Création de la surface HLSL");
        auto projection=compiler(chemin,"plein","vs_5_0"),h=compiler(chemin,"halo","ps_5_0"),e=compiler(chemin,"etalonnage","ps_5_0");
        verifier(gpu->CreateVertexShader(projection->GetBufferPointer(),projection->GetBufferSize(),nullptr,&pleinEcran),"Sommet composition");
        verifier(gpu->CreatePixelShader(h->GetBufferPointer(),h->GetBufferSize(),nullptr,&haloPixel),"Extraction halo");
        verifier(gpu->CreatePixelShader(e->GetBufferPointer(),e->GetBufferSize(),nullptr,&etalonnagePixel),"Étalonnage HDR");
        auto surimpression=compiler(chemin,"surimpression", "ps_5_0");
        verifier(gpu->CreatePixelShader(surimpression->GetBufferPointer(),surimpression->GetBufferSize(),nullptr,&cockpitPixel),
                 "Composition cockpit");
        const D3D11_INPUT_ELEMENT_DESC format[]={{"POSITION",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,16,D3D11_INPUT_PER_VERTEX_DATA,0}};
        verifier(gpu->CreateInputLayout(format,2,v->GetBufferPointer(),v->GetBufferSize(),&disposition),"Format des sommets");
        D3D11_RASTERIZER_DESC d{};
        d.FillMode=D3D11_FILL_SOLID;d.CullMode=D3D11_CULL_NONE;d.DepthClipEnable=TRUE;
        verifier(gpu->CreateRasterizerState(&d,&raster),"Rasterizer D3D11");
        const UINT tailles[]={sizeof(scene::Pose),sizeof(scene::Camera),sizeof(scene::Reflet),sizeof(PoseGeometrie),sizeof(scene::ContactsSol),sizeof(Passe),sizeof(TranseVolume),sizeof(Refraction)};
        for(unsigned i=0;i<std::size(tailles);++i){
            D3D11_BUFFER_DESC b{};
            b.ByteWidth=tailles[i];b.Usage=D3D11_USAGE_DEFAULT;b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
            verifier(gpu->CreateBuffer(&b,nullptr,&constantes[i]),"Constantes de rendu");
            if(i>=3)continue;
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
            L"Bumper",L"PickupLife",L"PickupShield",L"PickupX2",L"PickupGeneric",nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr};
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
            if(i==scene::Brique||i==scene::Cylindre||i==scene::Cone||i==scene::Pyramide||i==scene::Rebond)
                peaux[i]=charger(reliefsolide::densifier(data.data(),data.size()));
        }
        formes[scene::Bloc]=charger(cube());
        formes[scene::Capsule]=charger(loot::maillage<Sommet>(loot::Gelule));
        formes[scene::Comprime]=charger(loot::maillage<Sommet>(loot::Cachet));
        formes[scene::LootPastille]=charger(loot::maillage<Sommet>(loot::Pastille));
        formes[scene::LootFiole]=charger(loot::maillage<Sommet>(loot::Fiole));
        formes[scene::LootCristal]=charger(loot::maillage<Sommet>(loot::Cristal));
        formes[scene::ArbreSerre]=charger(serre::maillage<Sommet>(false));
        formes[scene::FougereSerre]=charger(serre::maillage<Sommet>(true));
        grilleOnde=charger(reliefparoi::maillage<Sommet>());
        peauCapsule=charger(reliefparoi::maillage<Sommet>(40,160));
        ferruresCockpit=charger(cockpitmetal::maillage<Sommet>());
        veinesFractales=charger(prismefractal::maillage<Sommet>());
        for(int i=0;i<2;++i)archesConte[i]=charger(transeconte::maillage<Sommet>(i!=0));
        D3D11_SAMPLER_DESC samp{};
        samp.Filter=D3D11_FILTER_ANISOTROPIC;
        samp.AddressU=samp.AddressV=samp.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;
        samp.MaxAnisotropy=4;samp.ComparisonFunc=D3D11_COMPARISON_NEVER;samp.MaxLOD=D3D11_FLOAT32_MAX;
        verifier(gpu->CreateSamplerState(&samp,&repete),"Filtrage des surfaces");
        samp.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;samp.AddressV=D3D11_TEXTURE_ADDRESS_CLAMP;
        verifier(gpu->CreateSamplerState(&samp,&equirect),"Filtrage de l'environnement HDR");
        samp.AddressU=D3D11_TEXTURE_ADDRESS_CLAMP;
        verifier(gpu->CreateSamplerState(&samp,&bord),"Filtrage miroir et composition");
        chargerEnvironnement();
    }
#if defined(RICOCHEY_VIRAGES_LOCAL) || defined(RICOCHEY_VOYAGE_DIRECT)
    ID3D11Device* peripheriqueQA()const{return gpu.Get();}
#endif
#ifdef RICOCHEY_FILE_COURTE
    UINT latenceWARP()const{
        if(!logiciel||!chaine)throw std::runtime_error("Fenetre WARP attendue");
        ComPtr<IDXGIDevice1> dxgi;
        verifier(gpu.As(&dxgi),"WARP : IDXGIDevice1 inaccessible");
        UINT valeur=0;
        verifier(dxgi->GetMaximumFrameLatency(&valeur),"WARP : relecture de la file DXGI");
        return valeur;
    }
#endif
#ifdef RICOCHEY_CANDIDAT_VOYAGE
    struct MesureAffichage { unsigned ok=0,autres=0;double maxMs=0.; };
    MesureAffichage* mesureAffichage=nullptr;
#endif
    bool warp() const {return logiciel;}
    unsigned archesDessinees()const{return archesVisible;}
    unsigned veinesDessinees()const{return veinesVisibles;}
    unsigned traitsOeilDessines()const{return traitsOeilVisibles;}
    void lumiere(scene::V p,scene::V c){impact=p;eclat=c;}
    void dimensionner(UINT w,UINT h){
        if(!w||!h||(w==largeur&&h==hauteur))return;
        commandes->OMSetRenderTargets(0,nullptr,nullptr);
        ID3D11ShaderResourceView* vide[6]{};commandes->PSSetShaderResources(0,6,vide);
        cible.Reset();profondeur.Reset();texture.Reset();
        D3D11_TEXTURE2D_DESC t{};
        t.Width=w;t.Height=h;t.MipLevels=1;t.ArraySize=1;t.SampleDesc.Count=1;t.Usage=D3D11_USAGE_DEFAULT;
        // La vue sRGB sur une texture UNORM typée n'est permise que
        // pour le tampon DXGI : la cible d'essai doit être sRGB dès sa création.
        t.Format=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;t.BindFlags=D3D11_BIND_RENDER_TARGET;
        if(chaine){
            {
                gel::Zone ajustement(gel::Phase::resize);
                verifier(chaine->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0),"Redimensionnement DXGI");
            }
            verifier(chaine->GetBuffer(0,IID_PPV_ARGS(&texture)),"Image de la fenêtre DXGI");
        }else verifier(gpu->CreateTexture2D(&t,nullptr,&texture),"Image hors écran");
        D3D11_RENDER_TARGET_VIEW_DESC v{};
        v.Format=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;v.ViewDimension=D3D11_RTV_DIMENSION_TEXTURE2D;
        verifier(gpu->CreateRenderTargetView(texture.Get(),&v,&cible),"Cible couleur");
        t.Format=DXGI_FORMAT_D32_FLOAT;t.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        ComPtr<ID3D11Texture2D> z;
        verifier(gpu->CreateTexture2D(&t,nullptr,&z),"Tampon profondeur");
        verifier(gpu->CreateDepthStencilView(z.Get(),nullptr,&profondeur),"Vue profondeur");
        sceneHDR=creerHDR(w,h,false,false);
        refletHDR=creerHDR(std::max(1u,w/2),std::max(1u,h/2),true,true);
        haloHDR=creerHDR(std::max(1u,w/4),std::max(1u,h/4),false,false);
        largeur=w;hauteur=h;
    }
    void chargerCockpit(UINT w,UINT h,const void* image){
        if(!image||!w||!h)return;
        if(!cockpitTexture||w!=cockpitW||h!=cockpitH){
            D3D11_TEXTURE2D_DESC t{};
            t.Width=w;t.Height=h;t.ArraySize=1;t.MipLevels=1;t.Format=DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
            t.SampleDesc.Count=1;t.Usage=D3D11_USAGE_DEFAULT;t.BindFlags=D3D11_BIND_SHADER_RESOURCE;
            verifier(gpu->CreateTexture2D(&t,nullptr,cockpitTexture.ReleaseAndGetAddressOf()),"Texture cockpit");
            verifier(gpu->CreateShaderResourceView(cockpitTexture.Get(),nullptr,cockpitVue.ReleaseAndGetAddressOf()),"Vue cockpit");
            cockpitW=w;cockpitH=h;
        }
        commandes->UpdateSubresource(cockpitTexture.Get(),0,nullptr,image,w*4,0);
    }
#if (defined(RICOCHEY_QA) && RICOCHEY_QA) || (defined(RICOCHEY_DEMO_REALISATION_WIN) && RICOCHEY_DEMO_REALISATION_WIN)
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    unsigned dessinsNavetteQA()const{return appelsNavette;}
#endif
    unsigned trianglesVaisseauDemo()const{return trianglesNavette;}
    float nezVaisseauDemo()const{return avantNavette;}
    bool preparerExterieurDemo(){return preparerNavette()&&initialiserCameraDemoQA();}
    bool rendreExterieurDemo(const scene::Scene& plan,const realisationdemo::Plan& p,float z,bool cockpit,bool presenter
#if defined(RICOCHEY_QA) && RICOCHEY_QA
                             ,bool temoinSansNavette=false
#endif
    ){
        if(!p||!std::isfinite(z)||plan.vue.ambiance.w>.5f||
            !realisationdemo::format(plan.vue.projection.x,plan.vue.projection.y)||
            !realisationdemo::navetteCadree(p,z,plan.vue.projection.x/plan.vue.projection.y,plan.vue.monde.y)||
            !preparerExterieurDemo()||z+avantNavette+30.f>=plan.vue.monde.z)return false;
        const auto orientation=windemo::orienter({p.oeil.x,p.oeil.y,p.oeil.z},p.lacet,p.tangage,p.focale,
            {plan.vue.monde.x,plan.vue.monde.y,0.f},true,true,false,true);
        if(!windemo::active(orientation.base))return false;
        struct Nettoie{
            const windemo::Plan*& p;std::optional<float>& z;
            ~Nettoie(){p=nullptr;z.reset();}
        } garde{planCameraQA,navetteZ};
        planCameraQA=&orientation;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        if(!temoinSansNavette)
#endif
            navetteZ=z;
        // Exactement comme Metal pour un plan extérieur : aucune image du
        // miroir ou des optiques axiales. Le HUD 2D reste dessinable.
        rendre(plan,true,false,cockpit,presenter);
        return true;
    }
    // Ne modifie pas Scene/Partie, n'expose aucune commande joueur. Les
    // passes non portées restent au cockpit tant que la base n'est pas valide.
    bool rendreCameraDemoQA(const scene::Scene& scene,const windemo::Plan& plan){
        // Faux : l'appelant reprend son rendu cockpit historique, avec
        // SES propres paramètres (HUD, miroir, Confort et réfractions).
        if(!windemo::active(plan.base)||scene.vue.ambiance.w>.5f||!initialiserCameraDemoQA())return false;
        struct Nettoie{const windemo::Plan*& p;~Nettoie(){p=nullptr;}} garde{planCameraQA};
        planCameraQA=&plan;
        rendre(scene,true,false,false,false); // Pas de miroir, HUD ni réfraction axiale externes.
        return true;
    }
#endif
    void rendre(const scene::Scene& plan,bool reliefActif=true,bool miroirActif=true,bool cockpit=false,bool presenter=true,bool ferrures=false,bool eclairageCockpit=true,const TranseVolume& volume={},const oeilsas::Motif& oeil={},const Refraction& vision={}){
        if(!cible)return;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        appelsNavette=0;
#endif
        archesVisible=0;veinesVisibles=0;
        traitsOeilVisibles=0;
        ID3D11ShaderResourceView* vide[3]{};commandes->PSSetShaderResources(3,3,vide);
        commandes->RSSetState(raster.Get());
        commandes->IASetInputLayout(disposition.Get());commandes->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        commandes->VSSetShader(vertex.Get(),nullptr,0); commandes->PSSetShader(pixel.Get(),nullptr,0);
        ID3D11Buffer* cb[]={constantes[0].Get(),constantes[1].Get(),constantes[2].Get(),constantes[3].Get(),constantes[4].Get(),constantes[5].Get(),constantes[6].Get()};
        commandes->VSSetConstantBuffers(0,7,cb);commandes->PSSetConstantBuffers(0,7,cb);
        ID3D11Buffer* optique=constantes[7].Get();
        commandes->PSSetConstantBuffers(7,1,&optique);
        commandes->UpdateSubresource(optique,0,nullptr,&vision,0,0);
        commandes->UpdateSubresource(cb[6],0,nullptr,&volume,0,0);
#if (defined(RICOCHEY_QA) && RICOCHEY_QA) || (defined(RICOCHEY_DEMO_REALISATION_WIN) && RICOCHEY_DEMO_REALISATION_WIN)
        if(planCameraQA){
            auto vue=plan.vue;
            const auto o=planCameraQA->oeil;vue.oeil={o.x,o.y,o.z,0};
            if(planCameraQA->focale>0.f)vue.projection.z=planCameraQA->focale;
            ID3D11Buffer* base=constanteDemo.Get();
            commandes->UpdateSubresource(base,0,nullptr,&planCameraQA->base,0,0);
            commandes->VSSetConstantBuffers(8,1,&base);
            commandes->VSSetShader(vertexDemo.Get(),nullptr,0);
            commandes->PSSetShader(pixelDemo.Get(),nullptr,0);
            commandes->UpdateSubresource(cb[1],0,nullptr,&vue,0,0);
        }else
#endif
        commandes->UpdateSubresource(cb[1],0,nullptr,&plan.vue,0,0);
        commandes->UpdateSubresource(cb[2],0,nullptr,&plan.reflet,0,0);
        commandes->UpdateSubresource(cb[4],0,nullptr,&plan.contactsSol,0,0);
        const auto& cartes0=chargerSurface(plan.textures[0].c_str());
        const auto& cartes1=plan.reflet.sections.y>.5f?chargerSurface(plan.textures[1].c_str()):cartes0;
        ID3D11SamplerState* samplers[]={repete.Get(),equirect.Get(),bord.Get()};commandes->PSSetSamplers(0,3,samplers);
        ID3D11ShaderResourceView* hdr=environnement.Get();commandes->PSSetShaderResources(2,1,&hdr);
        int secteurCharge=-1;
        std::vector<const scene::Dessin*> fondus;
        const auto etats=[&](int depth,int blend){
            commandes->OMSetDepthStencilState(profondeurEtats[depth].Get(),0);
            commandes->OMSetBlendState(melanges[blend].Get(),nullptr,~0u);
        };
        const auto dessin=[&](const scene::Dessin& o){
            const int codeVision=int(volume.dose.z)&~4;
            const bool sculpter=volume.dose.x>.001f&&(codeVision==17||codeVision==26||codeVision==43);
            const Maillage* g=&formes[o.forme];
            if(int(o.pose.centre.w)==scene::Obstacle&&peaux[o.forme].sommets&&
               (sculpter||reliefsolide::atteint(o.pose.centre,o.pose.taille,plan.reflet.onde)||
                reliefsolide::atteint(o.pose.centre,o.pose.taille,plan.reflet.ondeBis)))g=&peaux[o.forme];
            if(o.porte>=0){
                const auto& t=plan.portes[o.porte];
                auto& p=portesActives[t.cle];
                const bool dense=sculpter||reliefsolide::dalle(o.pose.centre.z,t.epaisseur,plan.reflet.onde)||
                                 reliefsolide::dalle(o.pose.centre.z,t.epaisseur,plan.reflet.ondeBis);
                if(p.dense!=dense||!p.identique(t)){
                    auto mesh=portes::maillage(t.largeur,t.hauteur,t.epaisseur,t.trous);
                    if(dense)mesh=reliefporte::densifier(mesh);
                    p.maille=charger(mesh);p.description=t;p.dense=dense;
                }
                g=&p.maille;
            }
            if(!g->sommets)return;
            if(secteurCharge!=o.secteur){
                secteurCharge=o.secteur;const auto& cartes=o.secteur?cartes1:cartes0;
                ID3D11ShaderResourceView* maps[]={cartes[0].Get(),cartes[1].Get()};
                commandes->PSSetShaderResources(0,2,maps);
            }
            commandes->UpdateSubresource(cb[0],0,nullptr,&o.pose,0,0);
            const auto emet=[&](const Maillage& maillage,const PoseGeometrie& pose){
                commandes->UpdateSubresource(cb[3],0,nullptr,&pose,0,0);
                ID3D11Buffer* b=maillage.buffer.Get();UINT zero=0;
                commandes->IASetVertexBuffers(0,1,&b,&maillage.pas,&zero);
                commandes->Draw(maillage.sommets,0);
            };
            const auto dessinerPeau=[&](){
                if(o.forme==scene::Bloc&&int(o.pose.centre.w)<=scene::Sol&&o.pose.taille.z>180.f){
                    const auto& c=o.pose.centre;const auto& t=o.pose.taille;const auto& d=plan.vue.monde;
                    const int face=t.x<=5.f&&std::abs(std::abs(c.x)-d.x)<8.f?(c.x<0.f?-1:1):
                                   t.y<=5.f&&std::abs(std::abs(c.y)-d.y)<8.f?(c.y<0.f?-2:2):0;
                    if(face){emet(peauCapsule,{c,t,{float(face),0,0,0}});return true;}
                }
                return false;
            };
            if(volume.dose.x>.001f&&dessinerPeau())return;
            const auto& forme=o.pose;
            const float centreZ=forme.centre.z-plan.vue.oeil.z;
            const float demiZ=.5f*forme.taille.z;
            const bool musical=plan.reflet.pulsation.x>.001f&&centreZ+demiZ>105.f&&centreZ-demiZ<4400.f;
            if(reliefActif&&o.forme==scene::Bloc&&int(o.pose.centre.w)<=scene::Sol){
                int face=0;
                reliefparoi::Intervalle zone{};
                for(const auto onde:{plan.reflet.onde,plan.reflet.ondeBis}){
                    const int f=reliefparoi::face(o.pose.centre,o.pose.taille,plan.vue.monde,onde);
                    if(!f)continue;
                    const auto z=reliefparoi::zone(o.pose.centre,o.pose.taille,f,onde);
                    if(face){zone.debut=std::min(zone.debut,z.debut);zone.fin=std::max(zone.fin,z.fin);}
                    else{zone=z;face=f;}
                }
                if(face&&zone.fin-zone.debut>.01f){
                    const auto tranche=[&](float a,float b,bool courbe){
                        if(b-a<=.01f)return;
                        PoseGeometrie p{o.pose.centre,o.pose.taille,{(courbe||musical)?float(face):0.f,0,0,0}};
                        p.centre.z=(a+b)*.5f;p.taille.z=b-a;
                        emet((courbe||musical)?grilleOnde:*g,p);
                    };
                    const float demi=o.pose.taille.z*.5f;
                    tranche(o.pose.centre.z-demi,zone.debut,false);
                    tranche(zone.debut,zone.fin,true);
                    tranche(zone.fin,o.pose.centre.z+demi,false);
                    return;
                }
            }
            if(musical&&dessinerPeau())return;
            emet(*g,{o.pose.centre,o.pose.taille,{0,reliefActif?1.f:0.f,0,0}});
        };
        const auto viewport=[&](UINT w,UINT h){
            const D3D11_VIEWPORT v{0,0,float(w),float(h),0,1};commandes->RSSetViewports(1,&v);
        };
#if (defined(RICOCHEY_QA) && RICOCHEY_QA) || (defined(RICOCHEY_DEMO_REALISATION_WIN) && RICOCHEY_DEMO_REALISATION_WIN)
        const auto dessinerNavette=[&](size_t k){
            const auto& m=navetter01::materiaux[k];
            scene::Pose p{};
            p.centre={0.f,0.f,*navetteZ,21.f};p.taille={1.f,1.f,1.f,0.f};
            p.teinte={m.couleur[0],m.couleur[1],m.couleur[2],m.couleur[3]};
            p.matiere={m.rugosite,m.metal,m.emission,float(k)};
            const PoseGeometrie geom{p.centre,p.taille,{}};
            commandes->UpdateSubresource(cb[0],0,nullptr,&p,0,0);
            commandes->UpdateSubresource(cb[3],0,nullptr,&geom,0,0);
            ID3D11Buffer* b=navette[k].buffer.Get();UINT zero=0;
            commandes->IASetVertexBuffers(0,1,&b,&navette[k].pas,&zero);
            commandes->Draw(navette[k].sommets,0);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            ++appelsNavette;
#endif
        };
#endif
        const auto zSol=plan.vue.monde.y-3.5f;
        const auto passe=[&](bool miroir){
            auto& hdr=miroir?refletHDR:sceneHDR;
            ID3D11RenderTargetView* cible=hdr.couleur.Get();
            auto* z=miroir?refletHDR.profondeur.Get():profondeur.Get();
            commandes->OMSetRenderTargets(1,&cible,z);viewport(hdr.w,hdr.h);
            constexpr float fondMirror[]={.013f,.018f,.032f,1.f},fondScene[]={.002f,.003f,.008f,1.f};
            commandes->ClearRenderTargetView(cible,miroir?fondMirror:fondScene);
            commandes->ClearDepthStencilView(z,D3D11_CLEAR_DEPTH,1,0);
            const Passe reglages{{miroir?1.f:0.f,zSol,miroirActif&&!miroir?float(largeur):0.f,
                miroirActif&&!miroir?float(hauteur):0.f},
                {0,0,float(largeur),float(hauteur)},impact,eclat};
            commandes->UpdateSubresource(cb[5],0,nullptr,&reglages,0,0);
            etats(0,0);fondus.clear();
            for(const auto& o:plan.objets){
                const int mat=int(o.pose.centre.w);
                if(mat==scene::Verre||mat==scene::Fissure||(miroir&&(mat==scene::Sol||mat==scene::Cadre)))continue;
                if(o.pose.teinte.w<1){fondus.push_back(&o);continue;}
                dessin(o);
            }
#if (defined(RICOCHEY_QA) && RICOCHEY_QA) || (defined(RICOCHEY_DEMO_REALISATION_WIN) && RICOCHEY_DEMO_REALISATION_WIN)
            if(!miroir&&navetteZ)
                for(size_t k=0;k<navetter01::Verriere;++k)dessinerNavette(k);
#endif
            // Une seule instanciation proche de l'œil, hors de la passe du
            // miroir et hors de la scène physique/collision.
            if(!miroir&&ferrures){
                auto p=cockpitmetal::montage(plan.vue,plan.vue.ambiance.w>.5f);
                p.matiere.w=eclairageCockpit?1.f:0.f;
                const PoseGeometrie geom{p.centre,p.taille,{}};
                commandes->UpdateSubresource(cb[0],0,nullptr,&p,0,0);
                commandes->UpdateSubresource(cb[3],0,nullptr,&geom,0,0);
                ID3D11Buffer* b=ferruresCockpit.buffer.Get();UINT zero=0;
                commandes->IASetVertexBuffers(0,1,&b,&ferruresCockpit.pas,&zero);
                commandes->Draw(ferruresCockpit.sommets,0);
            }
            if(!miroir&&volume.dose.x>.001f&&volume.dose.z>=8.f&&volume.dose.z<16.f){
                etats(2,2);
                for(const auto& o:plan.objets)if(o.porte>=0){
                    const auto& porte=plan.portes[o.porte];
                    const auto p=transeconte::montage(o,porte,plan.vue,volume.dose.x);
                    if(p.teinte.w<=.001f)continue;
                    const auto& arche=archesConte[porte.trous[0].Shape=="round"?1:0];
                    const PoseGeometrie geom{p.centre,p.taille,{}};
                    commandes->UpdateSubresource(cb[0],0,nullptr,&p,0,0);
                    commandes->UpdateSubresource(cb[3],0,nullptr,&geom,0,0);
                    ID3D11Buffer* b=arche.buffer.Get();UINT zero=0;
                    commandes->IASetVertexBuffers(0,1,&b,&arche.pas,&zero);
                    commandes->Draw(arche.sommets,0);
                    ++archesVisible;
                }
            }
            if(!miroir&&oeil.nombre){
                etats(2,2);
                for(size_t i=0;i<oeil.nombre;++i){
                    const auto& p=oeil.traits[i];
                    dessin(scene::Dessin{p,scene::Bloc,0});
                    ++traitsOeilVisibles;
                }
            }
            std::sort(fondus.begin(),fondus.end(),[](auto a,auto b){return a->pose.centre.z>b->pose.centre.z;});
            for(const auto* o:fondus){
                etats(0,1);dessin(*o); // Prépass profondeur : une seule surface transparente par pixel.
                etats(1,2);dessin(*o);
            }
            if(!miroir){
                etats(2,2);
                if(volume.dose.x>.001f&&volume.dose.z>=32.f&&volume.dose.z<40.f){
                    const float oeil=plan.vue.oeil.z;
                    constexpr float distance=720.f;
                    const float repere=std::floor((oeil+350.f)/distance)*distance;
                    for(int i=0;i<prismefractal::limite/2;++i){
                        const float z=repere+(i+1)*distance;
                        bool sas=false;
                        for(int j=0;j<int(volume.dose.w);++j)
                            if(std::abs(z-volume.sas[j])<205.f)sas=true;
                        if(sas)continue;
                        for(float cote:{-1.f,1.f}){
                            const float x=cote*plan.vue.monde.x;
                            const bool paroi=std::any_of(plan.objets.begin(),plan.objets.end(),[&](const auto& o){
                                return int(o.pose.centre.w)==scene::Paroi&&o.pose.taille.x<=5.f&&
                                    std::abs(o.pose.centre.x-x)<8.f&&
                                    std::abs(o.pose.centre.z-z)<o.pose.taille.z*.5f;
                            });
                            if(!paroi)continue;
                            const float h=.24f+.19f*std::sin(z*.008f+cote);
                            const auto p=prismefractal::montage(z,cote,h,plan.vue,volume.dose.x);
                            if(p.teinte.w<=.001f)continue;
                            const PoseGeometrie geom{p.centre,p.taille,{}};
                            commandes->UpdateSubresource(cb[0],0,nullptr,&p,0,0);
                            commandes->UpdateSubresource(cb[3],0,nullptr,&geom,0,0);
                            ID3D11Buffer* b=veinesFractales.buffer.Get();UINT zero=0;
                            commandes->IASetVertexBuffers(0,1,&b,&veinesFractales.pas,&zero);
                            commandes->Draw(veinesFractales.sommets,0);
                            ++veinesVisibles;
                        }
                    }
                }

                for(const auto& o:plan.objets){
                    const int mat=int(o.pose.centre.w);
                    if(mat==scene::Verre||mat==scene::Fissure)dessin(o);
                }
#if (defined(RICOCHEY_QA) && RICOCHEY_QA) || (defined(RICOCHEY_DEMO_REALISATION_WIN) && RICOCHEY_DEMO_REALISATION_WIN)
                // Une seule couche transparente, quel que soit le nombre d’objets du secteur.
                if(navetteZ)dessinerNavette(navetter01::Verriere);
#endif
            }
            commandes->OMSetRenderTargets(0,nullptr,nullptr);
        };
        if(miroirActif){
            passe(true);
            commandes->GenerateMips(refletHDR.source.Get());
            ID3D11ShaderResourceView* ref=refletHDR.source.Get();commandes->PSSetShaderResources(3,1,&ref);
        }
        passe(false);
        commandes->IASetInputLayout(nullptr);
        commandes->VSSetShader(pleinEcran.Get(),nullptr,0);
        commandes->OMSetBlendState(melanges[0].Get(),nullptr,~0u);
        commandes->OMSetDepthStencilState(nullptr,0);
        {
            ID3D11RenderTargetView* rt=haloHDR.couleur.Get();
            commandes->OMSetRenderTargets(1,&rt,nullptr);viewport(haloHDR.w,haloHDR.h);
            ID3D11ShaderResourceView* hdr=sceneHDR.source.Get();
            commandes->PSSetShaderResources(4,1,&hdr);
            commandes->PSSetShader(haloPixel.Get(),nullptr,0);commandes->Draw(3,0);
        }
        {
            ID3D11RenderTargetView* rt=cible.Get();
            commandes->OMSetRenderTargets(1,&rt,nullptr);viewport(largeur,hauteur);
            ID3D11ShaderResourceView* halo=haloHDR.source.Get();
            commandes->PSSetShaderResources(5,1,&halo);
            commandes->PSSetShader(etalonnagePixel.Get(),nullptr,0);commandes->Draw(3,0);
        }
        // Les plaques réfractent la scène HDR directement sur le GPU.
        if(cockpit&&cockpitVue){
            ID3D11ShaderResourceView* encre=cockpitVue.Get();
            commandes->PSSetShaderResources(6,1,&encre);
            commandes->PSSetShader(cockpitPixel.Get(),nullptr,0);commandes->Draw(3,0);
            commandes->PSSetShaderResources(6,1,vide);
        }
        commandes->PSSetShaderResources(3,3,vide);
#ifdef RICOCHEY_CANDIDAT_VOYAGE
        if(chaine&&presenter&&mesureAffichage){
            const auto t=std::chrono::steady_clock::now();
            gel::Zone attente(gel::Phase::present);
            const auto hr=chaine->Present(1,0);
            attente.presentation(hr);
            const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
            mesureAffichage->maxMs=std::max(mesureAffichage->maxMs,ms);
            if(hr==S_OK)++mesureAffichage->ok;else ++mesureAffichage->autres;
            verifier(hr,"Présentation DXGI de contrôle");
            return;
        }
#endif
        if(chaine&&presenter){
            gel::Zone attente(gel::Phase::present);
            const auto resultat=chaine->Present(1,0);
            attente.presentation(resultat);
            verifier(resultat,"Présentation DXGI");
        }
    }
    // Vérifie par lecture des vrais pixels, au lieu de déclarer le succès à
    // partir de la seule construction de l'appareil Direct3D.
    unsigned couleurs(const std::filesystem::path& bmp={}) {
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
        std::vector<unsigned char> bgra;
        if(!bmp.empty()){
            bgra.resize(size_t(largeur)*hauteur*4);
            for(UINT y=0;y<hauteur;++y)for(UINT x=0;x<largeur;++x){
                const auto* p=image+y*m.RowPitch+x*4;
                auto* q=bgra.data()+(size_t(y)*largeur+x)*4;
                q[0]=p[2];q[1]=p[1];q[2]=p[0];q[3]=p[3];
            }
        }
        commandes->Unmap(lecture.Get(),0);
        if(!bmp.empty()){
            BITMAPFILEHEADER f{};BITMAPINFOHEADER h{};
            f.bfType=0x4d42;f.bfOffBits=sizeof(f)+sizeof(h);f.bfSize=f.bfOffBits+DWORD(bgra.size());
            h.biSize=sizeof(h);h.biWidth=static_cast<LONG>(largeur);h.biHeight=-static_cast<LONG>(hauteur);
            h.biPlanes=1;h.biBitCount=32;h.biCompression=BI_RGB;h.biSizeImage=DWORD(bgra.size());
            std::ofstream out(bmp,std::ios::binary);
            if(!out.write(reinterpret_cast<const char*>(&f),sizeof(f)).write(reinterpret_cast<const char*>(&h),sizeof(h))
                .write(reinterpret_cast<const char*>(bgra.data()),bgra.size()))throw std::runtime_error("Capture D3D illisible");
        }
        return dif;
    }
};
}
