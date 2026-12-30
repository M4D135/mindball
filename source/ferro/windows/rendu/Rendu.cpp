// L'hôte ne décide ni de la perspective ni des collisions. Il consomme les mêmes
// listes de dessins, maillages, poses et uniformes que Mac.mm.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "Rendu.hpp"
#include <d3d11.h>
#include <d3dcompiler.h>
#include "../nuanceurs/CacheDX.hpp"
#include <wrl/client.h>
#include <wincodec.h>
#undef TEXT
#undef interface
#include "Son.hpp"
#include "Menu.hpp"
#include "VerreUI.hpp"
#include "OptiqueEcran.hpp"
#include "CockpitMetal.hpp"
#include "Pulsation.hpp"
#include "PrismeFractal.hpp"
#include "OeilSas.hpp"
#include "RamureSas.hpp"
#include "TranseConte.hpp"
#include "VitrailVortex.hpp"
#include "ReliefPorte.hpp"
#include "ReliefSolide.hpp"
#include "essai/trip/DessinTrip.hpp"
#include "essai/trip/Geometrie.hpp"
#include "../nuanceurs/Garde.hpp"
#include "../nuanceurs/Ouverture.hpp"
#include "../nuanceurs/PerceptionDX.hpp"
#include "RencontresDX.hpp"
#include "FichiersDX.hpp"
#include "Composition.hpp"
#include <fstream>
#include <unordered_map>

namespace tripwin {
namespace fs=std::filesystem;
using Microsoft::WRL::ComPtr;
using Lecture=ID3D11ShaderResourceView;
using Ecriture=ID3D11RenderTargetView;
using VS=ID3D11VertexShader;
using PS=ID3D11PixelShader;
using V=scene::V;
struct Sommet {V p,n;};
static_assert(sizeof(Sommet)==32 && sizeof(portes::Sommet)==48);
static constexpr auto hdr=DXGI_FORMAT_R16G16B16A16_FLOAT;
static constexpr auto bgra=DXGI_FORMAT_B8G8R8A8_UNORM;
static void exiger(HRESULT h,const std::string& nom){
    if(FAILED(h))throw std::runtime_error(TRIP_NOM " Direct3D, "+nom+" ("+std::to_string(h)+")");
}
struct Image {
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<Ecriture> cible;
    ComPtr<Lecture> vue;
    ComPtr<ID3D11DepthStencilView> z;
    ComPtr<ID3D11UnorderedAccessView> calcul;
};
struct Forme {
    ComPtr<Lecture> sommets;
    unsigned n=0;
};
struct Porte {
    Forme forme;
    scene::PorteActive cle;
    bool dense=false;
    bool identique(const scene::PorteActive& p,bool detail)const{
        if(!forme.n||detail!=dense||cle.largeur!=p.largeur||cle.hauteur!=p.hauteur||
           cle.epaisseur!=p.epaisseur||cle.trous.Num()!=p.trous.Num())return false;
        for(int i=0;i<cle.trous.Num();++i){
            const auto& a=cle.trous[i];const auto& b=p.trous[i];
            if(a.X!=b.X||a.Y!=b.Y||a.Width!=b.Width||a.Height!=b.Height||
               a.Shape!=b.Shape||a.Rotation!=b.Rotation)return false;
        }
        return true;
    }
};
struct Rendu::Interne {
    ComPtr<ID3D11Device> gpu;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGISwapChain> chaine;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11SamplerState> filtres[4];
    ComPtr<ID3D11BlendState> melange,masque;
    ComPtr<ID3D11DepthStencilState> profondeur,verre,egale;
    ComPtr<VS> tunnel,triangle,tableau,plateauSommet;
    ComPtr<PS> plateauPixel,raccord;
    ComPtr<PS> objet,voile,etalonner,verrePanneau,pixel,cadreVif,profondeurMS;
    ComPtr<ID3D11ComputeShader> halo;
    ComPtr<ID3D11Buffer> constantes[2][11];
    unsigned tailles[2][11]{};
    Image couleurMS,zMS,zPlan;
    bool aa=false,horsEcran=false;
    ComPtr<Ecriture> ecranBrut;
    Image ecran,monde,sceneZ,reflet,refletZ,air,brume,distance,lum,hud,copie;
    std::uint64_t revisionToile{};
    unsigned w=0,h=0,largeur=0,hauteur=0,num=0;
    double dernier=-1;
    float phase=0,mesure=0,tempo=0,basse=0;
    musique::Pulsation pulsationVoyage;
    fs::path hlsl,photo;
    tripdx::Garde garde;
    tripdx::Ouverture ouverture;
    tripdx::PerceptionDX perception;
    tripdx::RencontresDX rencontres;
    tripdx::FichiersDX fichiers;
    Forme modeles[scene::Nombre],peaux[scene::Nombre],bloc,pres,loin,ferrures;
    Forme prismesSas[5],archeConte[2],cristauxFractals;
    std::unordered_map<int,Porte> portesCache;
    scene::Scene sc;
    Partie::VueSasMobile suivi{};

    void compiler(const char* nom,auto& stage,const char* profil,const D3D_SHADER_MACRO* macros=nullptr,
                  UINT options=D3DCOMPILE_OPTIMIZATION_LEVEL1){
        ComPtr<ID3DBlob> code,erreur;
        const auto chemin=hlsl/(std::string(nom)+".hlsl");
        auto resultat=::tripdx::compilerDX(chemin.c_str(),macros,nullptr,nom,profil,
                                        options,0,&code,&erreur);
        if(FAILED(resultat)&&erreur)throw std::runtime_error(std::string(nom)+" : "+
            std::string((const char*)erreur->GetBufferPointer(),erreur->GetBufferSize()));
        exiger(resultat,nom);
        auto p=code->GetBufferPointer();auto n=code->GetBufferSize();
        using T=std::decay_t<decltype(stage)>;
        if constexpr(std::is_same_v<T,ComPtr<VS>>)exiger(gpu->CreateVertexShader(p,n,nullptr,&stage),nom);
        else if constexpr(std::is_same_v<T,ComPtr<PS>>)exiger(gpu->CreatePixelShader(p,n,nullptr,&stage),nom);
        else exiger(gpu->CreateComputeShader(p,n,nullptr,&stage),nom);
    }
    // Comme Lieux.hpp, ne garder que le décor actif dans chaque programme.
    // Les variantes compilent en arrière-plan, sans toucher au contexte immédiat.
    struct Variante {
        ComPtr<PS> programme;
        std::future<ComPtr<PS>> preparation;
        bool demandee() const { return programme || preparation.valid(); }
    };
    std::array<Variante,36> lieux;
    static int cle(trip::Genre g,int v){
        return g==trip::Genre::Prisme?1+std::clamp(v,0,3):g==trip::Genre::Dub?
            5+std::clamp(v,0,3):g==trip::Genre::Enfer?9:0;
    }
    static int effet(int sorte,int v){return sorte?20+5*std::clamp(v,0,2)+sorte:20;}
    ComPtr<PS> decor(int k){
        ComPtr<PS> resultat;
        const char* chiffres[]={"0","1","2","3"};
        if(k<20){
            const int id=k%10;
            const int g=id==0?0:id<5?1:id<9?2:3,v=id==0||id==9?0:(id-1)%4;
            const D3D_SHADER_MACRO choix[]={{"TRIP_kLieuGenre",chiffres[g]},
                {"TRIP_kLieuVariante",chiffres[v]},{"TRIP_kLieuQuitte",chiffres[k>=10]},
                {"TRIP_matiereFixe","-1"},{nullptr,nullptr}};
            // Un décor complet peut monopoliser FXC plus de dix minutes
            // pendant l'optimisation. Conserver les mêmes calculs et leur
            // ordre dans le programme des lieux. Le couloir nu reste en O1.
            compiler("surface",resultat,"ps_5_0",choix,
                     g?D3DCOMPILE_SKIP_OPTIMIZATION:D3DCOMPILE_OPTIMIZATION_LEVEL1);
        }else{
            // Même sélection que Lieux::passe pour Astral, Chair et Gouffre.
            constexpr int sans[][3]={{0,1,1},{0,0,1},{1,0,1},{1,0,0},{0,1,0},{0,0,0}};
            const int i=k==20?0:1+(k-21)%5,v=k==20?0:(k-21)/5;
            const D3D_SHADER_MACRO choix[]={{"TRIP_kSansAstral",chiffres[sans[i][0]]},
                {"TRIP_kSansChair",chiffres[sans[i][1]]},{"TRIP_kSansGouffre",chiffres[sans[i][2]]},
                {"TRIP_kEnferVariante",chiffres[v]},{nullptr,nullptr}};
            // Même contrainte pour les présences de l'Enfer. L'effet
            // Astral seul est déjà léger et reste compilé en O1.
            compiler("voilePresences",resultat,"ps_5_0",choix,
                     i?D3DCOMPILE_SKIP_OPTIMIZATION:D3DCOMPILE_OPTIMIZATION_LEVEL1);
        }
        return resultat;
    }
    PS* utiliser(int k){
        auto& p=lieux.at(k);
        if(!p.programme)p.programme=p.preparation.valid()?p.preparation.get():decor(k);
        return p.programme.Get();
    }
    void anticiper(const trip::Etat& e){
        using namespace std::chrono_literals;
        int libres=2;
        for(auto& p:lieux)
            if(p.preparation.valid()&&p.preparation.wait_for(0s)!=std::future_status::ready)--libres;
        auto prevoir=[&](int k){
            if(libres>0&&!lieux[k].demandee()){
                lieux[k].preparation=std::async(std::launch::async,[this,k]{return decor(k);});
                --libres;
            }
        };
        if(e.genre!=trip::Genre::Aucun)prevoir(10+cle(e.genre,e.variante));
        if(e.genre==trip::Genre::Enfer)for(int i=1;i<=5;++i)prevoir(effet(i,e.variante));
        for(auto g:{trip::Genre::Prisme,trip::Genre::Dub,trip::Genre::Enfer})
            prevoir(cle(g,trip::lieuVoulu(e,g)));
        for(int i=1;i<=2;++i)prevoir(effet(i,trip::lieuVoulu(e,trip::Genre::Enfer)));
    }

    Forme maillage(const auto& v){
        if(v.empty())return {};
        D3D11_BUFFER_DESC b{};b.ByteWidth=UINT(sizeof(v[0])*v.size());b.StructureByteStride=sizeof(V);
        b.BindFlags=D3D11_BIND_SHADER_RESOURCE;b.Usage=D3D11_USAGE_IMMUTABLE;b.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        D3D11_SUBRESOURCE_DATA donnees{v.data()};
        ComPtr<ID3D11Buffer> tampon;
        exiger(gpu->CreateBuffer(&b,&donnees,&tampon),"maillage");
        Forme f;f.n=unsigned(v.size());
        D3D11_SHADER_RESOURCE_VIEW_DESC d{};d.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;
        d.Buffer.NumElements=b.ByteWidth/sizeof(V);
        exiger(gpu->CreateShaderResourceView(tampon.Get(),&d,&f.sommets),"sommets");
        return f;
    }
    void geometrie(const fs::path& dossier){
        const char* noms[]={"Ball","","Cylinder","Cone","Pyramid","Brick","MagnetBody","MagnetTips",
                             "Bumper","PickupLife","PickupShield","PickupX2","PickupGeneric"};
        for(unsigned i=0;i<std::size(noms);++i){
            if(i==scene::Bloc)continue;
            std::ifstream fichier(dossier/(std::string(noms[i])+".sommets"),std::ios::binary|std::ios::ate);
            auto n=std::streamoff(fichier.tellg());
            if(n<=0||n>128*1024*1024||n%(3*sizeof(Sommet)))throw std::runtime_error("Maillage invalide");
            std::vector<Sommet> points(n/sizeof(Sommet));fichier.seekg(0);
            if(!fichier.read((char*)points.data(),n))throw std::runtime_error("Maillage tronqué");
            modeles[i]=maillage(points);
            if(i==scene::Brique||i==scene::Cylindre||i==scene::Cone||i==scene::Pyramide||i==scene::Rebond)
                peaux[i]=maillage(reliefsolide::densifier(points.data(),points.size()));
        }
        modeles[scene::Bloc]=maillage(reliefparoi::cube<Sommet>());
        ferrures=maillage(cockpitmetal::maillage<Sommet>());
        for(int i=1;i<=4;++i)prismesSas[i]=maillage(vitrailvortex::maillage<Sommet>(vitrailvortex::Famille(i)));
        for(int i=0;i<2;++i)archeConte[i]=maillage(transeconte::maillage<Sommet>(i!=0));
        cristauxFractals=maillage(prismefractal::maillage<Sommet>());
        bloc=maillage(jeutrip::blocBiseaute<Sommet>());
        pres=maillage(reliefparoi::maillage<Sommet>(40,160));
        loin=maillage(reliefparoi::maillage<Sommet>(24,96));
        for(auto i:{scene::Capsule,scene::Comprime,scene::LootPastille,scene::LootFiole,scene::LootCristal}){
            const auto genre=i==scene::Capsule?loot::Gelule:i==scene::Comprime?loot::Cachet:
                i==scene::LootPastille?loot::Pastille:i==scene::LootFiole?loot::Fiole:loot::Cristal;
            modeles[i]=maillage(loot::maillage<Sommet>(genre));
        }
        modeles[scene::ArcadeVitrine]=maillage(arcadefantome::vitrine<Sommet>());
        for(auto i:{scene::BobineAtelier,scene::MasselotteAtelier,scene::BobineAtelierLoin})
            modeles[i]=maillage(ateliermagnetique::maillage<Sommet>(i==scene::MasselotteAtelier,i==scene::BobineAtelierLoin));
        modeles[scene::MeduseAbyssale]=maillage(galerievitree::meduse<Sommet>());
        for(auto i:{scene::ArbreSerre,scene::FougereSerre})modeles[i]=maillage(serre::maillage<Sommet>(i==scene::FougereSerre));
    }
    HWND fenetreJeu;
    Interne(HWND fenetre,const fs::path& ressources):hlsl(ressources/L"HLSL"),fenetreJeu(fenetre){
        horsEcran=!IsWindowVisible(fenetre);
        tripdx::journalDX("Initialisation");
        DXGI_SWAP_CHAIN_DESC desc{};desc.BufferDesc.Format=bgra;desc.BufferCount=2;
        desc.OutputWindow=fenetre;desc.Windowed=TRUE;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.SampleDesc.Count=1;desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        const D3D_FEATURE_LEVEL niveau=D3D_FEATURE_LEVEL_11_0;
        HRESULT resultat=E_FAIL;
        for(auto type:{D3D_DRIVER_TYPE_HARDWARE,D3D_DRIVER_TYPE_WARP}){
            resultat=D3D11CreateDeviceAndSwapChain(nullptr,type,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                &niveau,1,D3D11_SDK_VERSION,&desc,&chaine,&gpu,nullptr,&ctx);
            if(SUCCEEDED(resultat)){
                tripdx::journalDX("Peripherique",type==D3D_DRIVER_TYPE_WARP?"WARP":"GPU");
                break;
            }
        }
        exiger(resultat,"initialisation");
        ComPtr<IDXGIFactory> usine;
        if(SUCCEEDED(chaine->GetParent(IID_PPV_ARGS(&usine))))usine->MakeWindowAssociation(fenetre,DXGI_MWA_NO_ALT_ENTER);
        UINT couleur=0,z=0;
        aa=SUCCEEDED(gpu->CheckMultisampleQualityLevels(hdr,4,&couleur))&&couleur>0&&
           SUCCEEDED(gpu->CheckMultisampleQualityLevels(DXGI_FORMAT_D32_FLOAT,4,&z))&&z>0;
        D3D11_RASTERIZER_DESC r{};r.MultisampleEnable=aa;r.FillMode=D3D11_FILL_SOLID;r.CullMode=D3D11_CULL_NONE;r.DepthClipEnable=TRUE;
        exiger(gpu->CreateRasterizerState(&r,&raster),"rastérisation");
        D3D11_DEPTH_STENCIL_DESC d{};d.DepthEnable=TRUE;d.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;
        d.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;
        exiger(gpu->CreateDepthStencilState(&d,&profondeur),"profondeur");
        d.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;
        exiger(gpu->CreateDepthStencilState(&d,&verre),"verre");
        d.DepthFunc=D3D11_COMPARISON_EQUAL;
        exiger(gpu->CreateDepthStencilState(&d,&egale),"masque");
        D3D11_BLEND_DESC b{};
        b.RenderTarget[0]={TRUE,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,
                            D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,D3D11_COLOR_WRITE_ENABLE_ALL};
        exiger(gpu->CreateBlendState(&b,&melange),"transparence");
        b.RenderTarget[0].RenderTargetWriteMask=0;b.RenderTarget[0].BlendEnable=FALSE;
        exiger(gpu->CreateBlendState(&b,&masque),"masque de profondeur");
        for(unsigned i=0;i<4;i++){
            D3D11_SAMPLER_DESC f{};f.AddressU=f.AddressV=f.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
            f.Filter=i==3?D3D11_FILTER_MIN_MAG_MIP_POINT:i==1?D3D11_FILTER_ANISOTROPIC:D3D11_FILTER_MIN_MAG_MIP_LINEAR;
            if(i==1||i==2)f.AddressU=D3D11_TEXTURE_ADDRESS_WRAP;
            if(i==1)f.AddressV=D3D11_TEXTURE_ADDRESS_WRAP;
            f.MaxLOD=D3D11_FLOAT32_MAX;f.MaxAnisotropy=4;f.ComparisonFunc=D3D11_COMPARISON_NEVER;
            exiger(gpu->CreateSamplerState(&f,&filtres[i]),"filtre");
        }
        fichiers.preparer(gpu.Get(),ctx.Get(),ressources);
        geometrie(ressources/L"Maillages");
        compiler("tunnel",tunnel,"vs_5_0");utiliser(0);
        compiler("objetPixel",objet,"ps_5_0");compiler("cadreVif",cadreVif,"ps_5_0");
        compiler("voileSommet",triangle,"vs_5_0");utiliser(20);
        compiler("voileImage",voile,"ps_5_0");compiler("halo",halo,"cs_5_0");
        compiler("tableau",tableau,"vs_5_0");compiler("etalonner",etalonner,"ps_5_0");
        compiler("pixel",pixel,"ps_5_0");compiler("verrePanneau",verrePanneau,"ps_5_0");
        if(aa)compiler("profondeurMS",profondeurMS,"ps_5_0");
        rencontres.preparer(gpu.Get(),hlsl,!horsEcran);
        if(!horsEcran)preparerFilm();
        perception.preparer(gpu.Get(),hlsl,horsEcran);garde.preparer(gpu.Get(),hlsl);
        tripdx::journalDX("Rendu pret");
    }
    void preparerFilm(){
        compiler("plateauSommet",plateauSommet,"vs_5_0");
        compiler("plateauPixel",plateauPixel,"ps_5_0");
        compiler("raccordImage",raccord,"ps_5_0");
    }
    Image cible(unsigned x,unsigned y,DXGI_FORMAT format=hdr,bool mips=false,bool calcul=false,unsigned echantillons=1){
        Image a;
        D3D11_TEXTURE2D_DESC t{};t.Width=x;t.Height=y;t.ArraySize=1;t.MipLevels=mips?0:1;
        t.Format=format;t.SampleDesc.Count=echantillons;t.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        const bool profondeur=format==DXGI_FORMAT_R32_TYPELESS;
        t.BindFlags|=profondeur?D3D11_BIND_DEPTH_STENCIL:calcul?D3D11_BIND_UNORDERED_ACCESS:D3D11_BIND_RENDER_TARGET;
        if(mips)t.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
        exiger(gpu->CreateTexture2D(&t,nullptr,&a.texture),"surface");
        if(profondeur){
            D3D11_DEPTH_STENCIL_VIEW_DESC p{};p.ViewDimension=echantillons>1?D3D11_DSV_DIMENSION_TEXTURE2DMS:D3D11_DSV_DIMENSION_TEXTURE2D;p.Format=DXGI_FORMAT_D32_FLOAT;
            exiger(gpu->CreateDepthStencilView(a.texture.Get(),&p,&a.z),"écriture de profondeur");
        }else if(calcul)exiger(gpu->CreateUnorderedAccessView(a.texture.Get(),nullptr,&a.calcul),"halo");
        else exiger(gpu->CreateRenderTargetView(a.texture.Get(),nullptr,&a.cible),"cible");
        D3D11_SHADER_RESOURCE_VIEW_DESC d{};d.ViewDimension=echantillons>1?D3D11_SRV_DIMENSION_TEXTURE2DMS:D3D11_SRV_DIMENSION_TEXTURE2D;
        d.Format=profondeur?DXGI_FORMAT_R32_FLOAT:format;if(echantillons==1)d.Texture2D.MipLevels=UINT(-1);
        exiger(gpu->CreateShaderResourceView(a.texture.Get(),&d,&a.vue),"lecture");
        return a;
    }
    void redimensionner(unsigned x,unsigned y,bool pleine){
        const auto taille=imagetrip::plafonner(x,y,pleine);if(x==largeur&&y==hauteur&&w==taille.width&&h==taille.height)return;
        ctx->ClearState();ecranBrut.Reset();ecran={};perception.vider();
        exiger(chaine->ResizeBuffers(0,x,y,DXGI_FORMAT_UNKNOWN,0),"redimensionnement");
        exiger(chaine->GetBuffer(0,IID_PPV_ARGS(&ecran.texture)),"image");
        exiger(gpu->CreateRenderTargetView(ecran.texture.Get(),nullptr,&ecranBrut),"sortie UNORM");
        D3D11_RENDER_TARGET_VIEW_DESC v{};v.ViewDimension=D3D11_RTV_DIMENSION_TEXTURE2D;v.Format=DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
        exiger(gpu->CreateRenderTargetView(ecran.texture.Get(),&v,&ecran.cible),"sortie sRGB");
        largeur=x;hauteur=y;
        w=std::max(2u,unsigned(taille.width));h=std::max(2u,unsigned(taille.height));
        monde=cible(w,h);sceneZ=cible(w,h,aa?DXGI_FORMAT_R32_FLOAT:DXGI_FORMAT_R32_TYPELESS);
        if(aa){
            couleurMS=cible(w,h,hdr,false,false,4);
            zMS=cible(w,h,DXGI_FORMAT_R32_TYPELESS,false,false,4);
        }else zPlan=cible(w,h,DXGI_FORMAT_R32_TYPELESS);
        reflet=cible(w/2,h/2,hdr,true);refletZ=cible(w/2,h/2,DXGI_FORMAT_R32_TYPELESS);
        air=cible(w,h);copie=cible(w,h);brume=cible(w/2,h/2);distance=cible(w/2,h/2,DXGI_FORMAT_R32_FLOAT);
        lum=cible(imagetrip::coteHalo(w),imagetrip::coteHalo(h),hdr,false,true);
        hud=cible(x,y,bgra);
        revisionToile=0;
    }
    void constante(bool fragment,unsigned i,const auto& u){
        const unsigned n=(sizeof(u)+15u)&~15u;
        auto& b=constantes[fragment][i];auto& taille=tailles[fragment][i];
        if(taille<n){
            D3D11_BUFFER_DESC d{};d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;d.Usage=D3D11_USAGE_DYNAMIC;
            d.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;d.ByteWidth=n;
            exiger(gpu->CreateBuffer(&d,nullptr,b.ReleaseAndGetAddressOf()),"uniformes");taille=n;
        }
        D3D11_MAPPED_SUBRESOURCE m{};
        exiger(ctx->Map(b.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&m),"mise à jour");
        std::memcpy(m.pData,&u,sizeof(u));ctx->Unmap(b.Get(),0);
        if(fragment)ctx->PSSetConstantBuffers(i,1,b.GetAddressOf());
        else ctx->VSSetConstantBuffers(i,1,b.GetAddressOf());
    }
    void delier(){
        Lecture* vide[8]{};
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        ctx->PSSetShaderResources(0,8,vide);ctx->VSSetShaderResources(0,2,vide);
    }
    void commencer(UINT x,UINT y,VS* sommet,Ecriture* destination,ID3D11DepthStencilView* z=nullptr,Ecriture* seconde=nullptr){
        delier();
        Ecriture* liste[]={destination,seconde};ctx->OMSetRenderTargets(seconde?2:1,liste,z);
        ctx->OMSetDepthStencilState(z?profondeur.Get():nullptr,0);
        ctx->OMSetBlendState(nullptr,nullptr,~0u);ctx->RSSetState(raster.Get());
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(sommet,nullptr,0);
        D3D11_VIEWPORT cadre{0,0,float(x),float(y),0,1};ctx->RSSetViewports(1,&cadre);
        ID3D11SamplerState* s[]={filtres[0].Get(),filtres[1].Get(),filtres[2].Get(),filtres[3].Get()};
        ctx->PSSetSamplers(0,4,s);ctx->CSSetSamplers(0,4,s);
    }
    void peindre(PS* ps,std::initializer_list<Lecture*> vues,UINT n=3){
        ctx->PSSetShaderResources(0,UINT(vues.size()),vues.begin());ctx->PSSetShader(ps,nullptr,0);ctx->Draw(n,0);
    }
    void couloir(const Partie& jeu,const fx::Effets& effets,const vitrailvortex::Collecte& collecte,const imagetrip::Tampon& t,
                 const VolumeCapsule& vision,bool confort,bool miroir,bool reflets){
        const auto& e=trip::courant();
        auto* surface=utiliser(cle(e.genre,e.variante));
        const bool relief=imagetrip::relief(e);
        const bool sculpter=vision.dose.x>.001f&&fx::Effets::visionSculptee(effets.capsuleSon);
        const bool envol=imagetrip::envolPlein(e,confort)||imagetrip::couloirCache(e,confort);
        auto& cible=miroir?reflet:aa?couleurMS:monde;auto& z=miroir?refletZ:aa?zMS:sceneZ;
        commencer(miroir?w/2:w,miroir?h/2:h,tunnel.Get(),cible.cible.Get(),z.z.Get());
        constexpr float noir[4]={.002f,.003f,.008f,1},fond[4]={.013f,.018f,.032f,1};
        ctx->ClearRenderTargetView(cible.cible.Get(),miroir?fond:noir);ctx->ClearDepthStencilView(z.z.Get(),D3D11_CLEAR_DEPTH,1,0);
        const auto& a=fichiers.cartes(sc.textures[0]);const auto& b=fichiers.cartes(sc.textures[1]);
        const bool litReflet=reflets&&!miroir;
        Lecture* textures[]={a[0].Get(),b[0].Get(),fichiers.neons(),litReflet?reflet.vue.Get():fichiers.neons()};
        ctx->PSSetShaderResources(3,4,textures);
        const V plan{miroir?1.f:0.f,sc.vue.monde.y-3.5f,litReflet?float(w):0.f,litReflet?float(h):0.f};
        const V fronts[]={sc.reflet.onde,sc.reflet.ondeBis};
        constante(false,2,sc.vue);constante(false,3,plan);constante(false,4,fronts);constante(false,5,sc.reflet.rythme);
        constante(false,8,vision);constante(false,9,sc.reflet.pulsation);constante(false,10,t);
        constante(true,2,sc.vue);constante(true,3,sc.reflet);constante(true,4,effets.lumiere(confort));
        constante(true,5,plan);constante(true,6,sc.contactsSol);constante(true,7,V{});
        constante(true,8,vision);constante(true,9,V{});constante(true,10,t);
        auto tracer=[&](const scene::Dessin& o,PS* ps){
            const auto& cartes=o.secteur?b:a;
            Lecture* res[]={cartes[0].Get(),cartes[1].Get(),cartes[2].Get()};
            ctx->PSSetShaderResources(0,3,res);
            auto pose=o.pose;
            const auto& c=pose.centre;const auto& taille=pose.taille;const int mat=int(c.w);
            const Forme* forme=&modeles[o.forme];
            const bool onde=reliefsolide::atteint(c,taille,fronts[0])||reliefsolide::atteint(c,taille,fronts[1]);
            if(o.porte>=0){
                const auto& p=sc.portes[o.porte];auto& stock=portesCache[p.cle];
                const bool dense=sculpter||relief||reliefsolide::dalle(c.z,p.epaisseur,fronts[0])||reliefsolide::dalle(c.z,p.epaisseur,fronts[1]);
                if(!stock.identique(p,dense)){
                    auto m=portes::maillage(p.largeur,p.hauteur,p.epaisseur,p.trous);
                    if(dense)m=reliefporte::densifier(m);
                    stock.forme=maillage(m);stock.cle=p;stock.dense=dense;
                }
                forme=&stock.forme;
            }else if(mat==scene::Obstacle){
                if(o.forme==scene::Bloc)forme=&bloc;
                else if(peaux[o.forme].n&&(sculpter||(relief&&!miroir)||onde))forme=&peaux[o.forme];
            }else if(o.forme==scene::Bloc&&mat<=scene::Sol&&taille.z>180.f&&
                     (vision.dose.x>.001f||(relief&&!miroir)||fronts[0].w>.001f||fronts[1].w>.001f||
                      (sc.reflet.pulsation.x>.001f&&c.z+.5f*taille.z-sc.vue.oeil.z>105.f&&
                       c.z-.5f*taille.z-sc.vue.oeil.z<4400.f))){
                const auto& d=sc.vue.monde;
                const int face=taille.x<=5.f&&std::abs(std::abs(c.x)-d.x)<8.f?(c.x<0.f?-1:1):
                               taille.y<=5.f&&std::abs(std::abs(c.y)-d.y)<8.f?(c.y<0.f?-2:2):0;
                if(face){
                    pose.ouvertures[1].rotation.w=float(face);
                    forme=c.z-.5f*taille.z-sc.vue.oeil.z>1800.f?&loin:&pres;
                }
            }
            if(!forme->n)return;
            constante(false,1,pose);constante(true,1,o.pose);
            ctx->VSSetShaderResources(0,1,forme->sommets.GetAddressOf());
            ctx->PSSetShader(ps,nullptr,0);ctx->Draw(forme->n,0);
        };
        std::vector<const scene::Dessin*> fondus;
        for(auto& o:sc.objets){
            const int mat=int(o.pose.centre.w);
            if(miroir&&(mat==scene::Sol||mat==scene::Cadre))continue;
            if(envol&&mat!=scene::Chrome&&mat!=scene::Cadre&&mat!=scene::Bonus&&mat!=scene::Etincelle&&mat!=scene::FondTrip)continue;
            if(scene::apresRencontres(mat)||mat==scene::ObjetTrip||mat==scene::RideauTrip)continue;
            if(o.pose.teinte.w>=1.f)tracer(o,surface);
            else if(o.pose.teinte.w>.004f)fondus.push_back(&o);
        }
        if(!miroir && imagetrip::cockpit(jeu.enTrip())){
            const auto pose=cockpitmetal::montage(sc.vue,confort);
            constante(false,1,pose);constante(true,1,pose);
            ctx->VSSetShaderResources(0,1,ferrures.sommets.GetAddressOf());
            ctx->PSSetShader(surface,nullptr,0);
            ctx->Draw(ferrures.n,0);
        }
        std::stable_sort(fondus.begin(),fondus.end(),[](auto u,auto v){return u->pose.centre.z>v->pose.centre.z;});
        for(auto o:fondus){
            const int mat=int(o->pose.centre.w);
            const bool plein=mat==scene::Porte||mat==scene::Obstacle||mat==scene::Cadre;
            const bool vif=mat==scene::Cadre&&o->pose.matiere.x>0;
            if(plein){
                ctx->OMSetBlendState(masque.Get(),nullptr,~0u);ctx->OMSetDepthStencilState(profondeur.Get(),0);
                tracer(*o,surface);
                if(vif){
                    ctx->OMSetRenderTargets(0,nullptr,nullptr);
                    if(aa)ctx->ResolveSubresource(copie.texture.Get(),0,couleurMS.texture.Get(),0,hdr);
                    else ctx->CopyResource(copie.texture.Get(),monde.texture.Get());
                    ctx->OMSetRenderTargets(1,cible.cible.GetAddressOf(),z.z.Get());
                    ctx->PSSetShaderResources(7,1,copie.vue.GetAddressOf());
                }
            }
            ctx->OMSetBlendState(melange.Get(),nullptr,~0u);ctx->OMSetDepthStencilState(plein?egale.Get():verre.Get(),0);
            tracer(*o,vif?cadreVif.Get():surface);
            if(vif){Lecture* vide=nullptr;ctx->PSSetShaderResources(7,1,&vide);}
        }
        if(!miroir){
            // Le décor précédent reste dans les espaces où le suivant se construit.
            if(e.avant!=trip::Genre::Aucun&&(e.avant!=trip::Genre::Enfer||confort)){
                auto* ciel=utiliser(10+cle(e.avant,e.varianteAvant));
                ctx->OMSetBlendState(melange.Get(),nullptr,~0u);ctx->OMSetDepthStencilState(egale.Get(),0);
                for(const auto& o:sc.objets){
                    const int m=int(o.pose.centre.w);
                    if((m<=scene::Obstacle||m==scene::Fer||m==scene::Ligne||m==scene::FondTrip)&&o.pose.teinte.w>.004f)
                        tracer(o,ciel);
                }
            }
            ctx->OMSetBlendState(melange.Get(),nullptr,~0u);ctx->OMSetDepthStencilState(verre.Get(),0);
            for(auto& o:sc.objets)if(int(o.pose.centre.w)==scene::ObjetTrip)tracer(o,objet.Get());
            ctx->OMSetDepthStencilState(profondeur.Get(),0);
            rencontres.dessiner(ctx.Get(),sc,jeu,confort,h);
            ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            ctx->VSSetShader(tunnel.Get(),nullptr,0);ctx->OMSetDepthStencilState(verre.Get(),0);
            ctx->OMSetBlendState(melange.Get(),nullptr,~0u);
            auto decor=[&](const Forme& forme,const scene::Pose& pose){
                constante(false,1,pose);constante(true,1,pose);
                ctx->VSSetShaderResources(0,1,forme.sommets.GetAddressOf());
                ctx->PSSetShader(surface,nullptr,0);
                ctx->Draw(forme.n,0);
            };
            if(const auto dose=collecte.dose(effets,confort);dose>.001f){
                const auto prisme=vitrailvortex::appui(jeu,sc);
                const auto famille=vitrailvortex::vision(collecte.genre);
                if(prisme.porte)decor(prismesSas[famille],vitrailvortex::montage(prisme,famille,dose));
            }
            const auto oeil=oeilsas::construire(sc,effets,confort);
            for(size_t i=0;i<oeil.nombre;++i)decor(modeles[scene::Bloc],oeil.traits[i]);
            const auto ramure=ramuresas::construire(sc,effets,confort);
            for(size_t i=0;i<ramure.nombre;++i)decor(modeles[scene::Bloc],ramure.poses[i]);
            if(vision.dose.x>.001f){
                const int variante=fx::Effets::reliefCapsule(effets.capsuleSon,true);
                if(variante==fx::Effets::Conte){
                    for(const auto& o:sc.objets)if(o.porte>=0){
                        const auto& porte=sc.portes[o.porte];
                        const auto pose=transeconte::montage(o,porte,sc.vue,vision.dose.x);
                        if(pose.teinte.w>.001f)decor(archeConte[porte.trous[0].Shape=="round"],pose);
                    }
                }else if(variante==fx::Effets::Cristaux){
                    const auto g=prismefractal::parois(sc,vision.sas,int(vision.dose.w),vision.dose.x);
                    for(int i=0;i<g.n;++i)decor(cristauxFractals,g.poses[i]);
                }
            }
            for(auto& o:sc.objets)if(scene::apresRencontres(int(o.pose.centre.w)))tracer(o,surface);
        }
        delier();if(miroir)ctx->GenerateMips(reflet.vue.Get());
    }
    void afficher(const Partie& jeu,const fx::Effets& effets,const vitrailvortex::Collecte& collecte,int x,int y,const ui::Etat& vue,double horloge,
                  const uint8_t* pixels,std::uint64_t revisionHud,bool temoinPlat){
        if(x<2||y<2)return;
        const bool confort=vue.confort,pause=vue.ecran==ui::Ecran::Pause;
        redimensionner(x,y,vue.pleineDefinition);
        const float dt=dernier<0||!photo.empty()?1.f/60.f:float(std::clamp(horloge-dernier,0.,.1));
        dernier=horloge;++num;
        if(!photo.empty())++num; // les poses sont discontinues
        const auto& e=trip::courant();
        if(!horsEcran&&IsWindowVisible(fenetreJeu))anticiper(e);
        const auto debut=horsEcran?GetTickCount64():0;
        if(horsEcran&&(num==1||!photo.empty()))tripdx::journalDX("Image",photo.empty()?"initiale":"capture");
        const bool astral=imagetrip::astral(jeu.enTrip());
        sc.construire(jeu,float(x),float(y),vue.palette,confort,&effets,true,true,true,true,true,jeu.essai()!=nullptr,true,&suivi,true);
        jeutrip::dessiner(sc,jeu);jeutrip::viderCouloir(sc,jeu);
        const auto son=son::phaseMusicale();
        const bool vibre=son.audible&&!pause&&!confort;
        if(vibre){phase=son.phaseTemps;mesure=son.phaseMesure;}
        tempo=confort?0.f:std::lerp(tempo,vibre?1.f:0.f,std::min(1.f,dt*8.f));
        basse=confort?0.f:std::lerp(basse,vibre?son.basses:0.f,std::min(1.f,dt*22.f));
        sc.reflet.rythme={phase,mesure,tempo,basse};
        sc.reflet.pulsation=pulsationVoyage.suivre(son,dt,vibre&&jeu.voyageLong());
        if(jeu.enTrip())jeutrip::accorderCadre(sc,basse,phase,vibre&&!trip::horsJeu(e)&&jeu.jeuTrip().vive<.01f);
        float bille[4]{},vitre[4]{sc.reflet.raquette.x,sc.reflet.raquette.y,
            float(jeu.etat().Travel)+FRicocheyOriginalArtSpec::PaddleDepth,jeu.demiRaquette()};
        if(!jeu.enTrip()||!jeu.etat().bServiceDiffere)
            for(auto& o:sc.objets)if(o.forme==scene::Bille&&int(o.pose.centre.w)==scene::Chrome){
                bille[0]=o.pose.centre.x;bille[1]=o.pose.centre.y;bille[2]=o.pose.centre.z;bille[3]=o.pose.taille.x*.5f;break;
            }
        auto t=imagetrip::tampon(e,imagetrip::battement(phase,mesure,tempo,e.genre),confort,bille,vitre,
            2.f*sc.vue.monde.y/std::max(1.f,sc.vue.projection.z*h),astral,float(w)/h);
        if(jeu.enTrip()){
            const auto& a=jeu.jeuTrip().tour;t.tour[0]=a.x;t.tour[1]=a.y;t.tour[2]=a.z;t.tour[3]=a.age;
        }
        imagetrip::cloisons(t,sc,jeu.jeuTrip());jeutrip::signaler(t,jeu);
        if(portesCache.size()>64)portesCache.clear();
        const auto vision=volumeCouloir(sc,effets,e,confort);
        const bool reflets=imagetrip::refletSol(e,confort);
        if(reflets)couloir(jeu,effets,collecte,t,vision,confort,true,reflets);
        couloir(jeu,effets,collecte,t,vision,confort,false,reflets);
        if(aa){
            ctx->ResolveSubresource(monde.texture.Get(),0,couleurMS.texture.Get(),0,hdr);
            // Metal utilise le premier échantillon de profondeur pour les présences et le garde-fou.
            commencer(w,h,triangle.Get(),sceneZ.cible.Get());
            peindre(profondeurMS.Get(),{zMS.vue.Get()});delier();
        }
        Lecture* finale=monde.vue.Get();
        const bool plan=imagetrip::ouverture(e,confort)||imagetrip::matin(e);
        if(!plan)ouverture.liberer();
        if(imagetrip::voile(e,astral)&&!jeutrip::dansSalle(jeu)){
            const float part=imagetrip::partPresences(e,confort);
            t.feu[2]=std::max(1.f,std::floor((w/2)*part));t.feu[3]=std::max(1.f,std::floor((h/2)*part));
            if(plan){
                if(!raccord)preparerFilm();
                // Le couloir est résolu : réutiliser ses cibles MSAA et la
                // copie de réfraction sans perturber la profondeur du garde-fou.
                auto* couleur=(aa?couleurMS:copie).cible.Get();
                auto* z=(aa?zMS:zPlan).z.Get();
                commencer(w,h,plateauSommet.Get(),couleur,z);
                const float ciel[]={.005f,.008f,.014f,0.f};
                ctx->ClearRenderTargetView(couleur,ciel);
                ctx->ClearDepthStencilView(z,D3D11_CLEAR_DEPTH,1,0);
                ctx->PSSetShader(plateauPixel.Get(),nullptr,0);
                ouverture.dessiner(gpu.Get(),ctx.Get(),fichiers,hlsl.parent_path()/L"Plans",e,t,float(w)/h,
                    [&](const PlanFilm& f){constante(false,1,f);constante(true,1,f);});
                delier();
                if(aa)ctx->ResolveSubresource(copie.texture.Get(),0,couleurMS.texture.Get(),0,hdr);
                commencer(w,h,triangle.Get(),air.cible.Get());
                constante(true,0,sc.vue);constante(true,1,t);
                peindre(raccord.Get(),{monde.vue.Get(),nullptr,copie.vue.Get()});
            }else{
                commencer(UINT(t.feu[2]),UINT(t.feu[3]),triangle.Get(),brume.cible.Get(),nullptr,distance.cible.Get());
                constante(true,0,sc.vue);constante(true,1,t);
                const int v=e.genre==trip::Genre::Enfer?e.variante:e.avant==trip::Genre::Enfer?e.varianteAvant:0;
                peindre(utiliser(effet(int(imagetrip::genrePresences(e,confort)),v)),{sceneZ.vue.Get()});
                commencer(w,h,triangle.Get(),air.cible.Get());
                peindre(voile.Get(),{monde.vue.Get(),sceneZ.vue.Get(),brume.vue.Get(),distance.vue.Get()});
            }
            delier();finale=air.vue.Get();
        }
        finale=perception.passer(ctx.Get(),finale,sc.vue,t,e,confort,dt,num,w,h,pause);
        delier();
        ctx->CSSetShader(halo.Get(),nullptr,0);ctx->CSSetShaderResources(0,1,&finale);
        ctx->CSSetUnorderedAccessViews(1,1,lum.calcul.GetAddressOf(),nullptr);
        ctx->CSSetSamplers(0,1,filtres[0].GetAddressOf());
        ctx->Dispatch((imagetrip::coteHalo(w)+7)/8,(imagetrip::coteHalo(h)+7)/8,1);
        Lecture* nul=nullptr;ID3D11UnorderedAccessView* vide=nullptr;
        ctx->CSSetShaderResources(0,1,&nul);ctx->CSSetUnorderedAccessViews(1,1,&vide,nullptr);ctx->CSSetShader(nullptr,nullptr,0);
        const auto reglage=optiqueecran::construire(sc,jeu,effets,confort,tempo,phase,
                                                     sc.reflet.arcade,sc.reflet.optique);
        bool film=imagetrip::film(e);
        garde.passer(ctx.Get(),finale,lum.vue.Get(),&reglage,sizeof(reglage),film?nullptr:sceneZ.vue.Get(),
                     sc,float(x)/y,pause?0.f:dt,num,confort,jeu.etat().bBallStuck,film);
        commencer(x,y,tableau.Get(),ecranBrut.Get());
        constante(false,0,V{0,0,1,1});constante(true,1,reglage);
        garde.lier(ctx.Get());ctx->PSSetShaderResources(4,1,sceneZ.vue.GetAddressOf());
        peindre(etalonner.Get(),{finale,lum.vue.Get()},6);
        if(pixels){
            // Les couleurs du décor sont déjà encodées. Mélanger la toile en linéaire.
            ctx->OMSetRenderTargets(1,ecran.cible.GetAddressOf(),nullptr);
            // Le décor continue de bouger sous la vitre. Seul l’envoi de la
            // toile BGRA est évité lorsque son contenu est encore en mémoire.
            const bool envoyer=!revisionToile || revisionToile!=revisionHud;
            if(envoyer){
                ctx->UpdateSubresource(hud.texture.Get(),0,nullptr,pixels,x*4,0);
                revisionToile=revisionHud;
            }
            if(horsEcran&&num<=20)tripdx::journalDX(envoyer?"Toile envoyee":"Toile conservee");
            ctx->OMSetBlendState(melange.Get(),nullptr,~0u);constante(true,2,V{1,confort?0.f:float(vue.tempsTitre),float(x)/y,vue.ecran==ui::Ecran::Titre?1.f:0.f});
            // Le décor diffusé se place sous le texte comme sur Metal.
            // Le carnet et l’avertissement couvrent déjà toute la scène.
            const bool fin=vue.ecran==ui::Ecran::Fin;
            if(!temoinPlat&&!vue.avertissement&&verreui::diffusion(pause||fin,confort,vue.reduireTransparence)){
                const bool portrait=y>x;
                const auto p=verreui::dialogue(portrait,pause,fin,fin&&e.matin);
                const auto u=verreui::uniformes(p,portrait,float(x),float(y),jeu);
                constante(false,0,u.cadre);constante(true,0,u.cadre);constante(true,1,u.mesure);
                peindre(verrePanneau.Get(),{finale},6);
                constante(false,0,V{0,0,1,1});
            }
            peindre(pixel.Get(),{hud.vue.Get()},6);
        }
        delier();
        if(!photo.empty()){fichiers.capturer(ecran.texture.Get(),photo);photo.clear();}
        exiger(chaine->Present(horsEcran?0:1,0),"présentation");
        if(horsEcran&&(num<=20||num%60==0))tripdx::journalDX("Image rendue",std::to_string(num).c_str(),GetTickCount64()-debut);
    }
};
Rendu::Rendu(HWND fenetre,const fs::path& ressources):moteur(std::make_unique<Interne>(fenetre,ressources)){}
Rendu::~Rendu()=default;
void Rendu::capturer(const fs::path& chemin){moteur->photo=chemin;}
void Rendu::afficher(const Partie& jeu,const fx::Effets& effets,const vitrailvortex::Collecte& collecte,int w,int h,const ui::Etat& vue,double horloge,
                     const uint8_t* hud,std::uint64_t revisionHud,bool temoinPlat){
    moteur->afficher(jeu,effets,collecte,w,h,vue,horloge,hud,revisionHud,temoinPlat);
}
} // namespace tripwin
