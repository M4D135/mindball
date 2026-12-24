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
#include "RaccordQA.hpp"

using Microsoft::WRL::ComPtr;
using namespace volumecouloir;
namespace {
constexpr UINT W=640,H=414;
struct Vert { float x,y,z; unsigned material; };
struct Constants { float origin[4], right[4], down[4], front[4]; };
void ok(HRESULT hr,const char* msg){if(FAILED(hr))throw std::runtime_error(std::string(msg)+" HRESULT="+std::to_string(hr));}
void require(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
// Fenêtre Win32 privée QA : clic/clavier réel au niveau des messages,
// sans focus du bureau et sans réutiliser les commandes du jeu publié.
class EntreesWinQA {
    HWND h=nullptr;
    bool reprise=false;
    bool avancer=false,prise=false,service=false,espace=false;
    float x=0,y=0;
    static LRESULT CALLBACK procedure(HWND f,UINT msg,WPARAM w,LPARAM l){
        if(msg==WM_NCCREATE){
            auto* create=reinterpret_cast<CREATESTRUCTW*>(l);
            SetWindowLongPtrW(f,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        }
        auto* e=reinterpret_cast<EntreesWinQA*>(GetWindowLongPtrW(f,GWLP_USERDATA));
        if(e)switch(msg){
            case WM_MOUSEMOVE:
                e->x=std::clamp(float(GET_X_LPARAM(l)-320)/320.f,-1.f,1.f);
                e->y=std::clamp(float(207-GET_Y_LPARAM(l))/207.f,-1.f,1.f);
                return 0;
            case WM_KEYDOWN:
                if(w==VK_SPACE){e->service|=!e->espace;e->espace=true;}
                if(w=='W')e->avancer=true;
                if(w=='R'&&!(l&(1LL<<30)))e->reprise=true;
                if(w=='E')e->prise=true;
                return 0;
            case WM_KEYUP:
                if(w==VK_SPACE)e->espace=false;
                if(w=='W')e->avancer=false;
                if(w=='E')e->prise=false;
                return 0;
            case WM_KILLFOCUS:
                e->reprise=e->avancer=e->prise=e->espace=e->service=false;
                return 0;
        }
        return DefWindowProcW(f,msg,w,l);
    }
public:
    EntreesWinQA(){
        const auto instance=GetModuleHandleW(nullptr);
        const wchar_t* nom=L"RicocheyVirageEntreesQA";
        WNDCLASSW classe{};classe.lpfnWndProc=procedure;classe.hInstance=instance;classe.lpszClassName=nom;
        require(RegisterClassW(&classe)!=0,"Enregistrer la fenetre QA");
        h=CreateWindowExW(0,nom,L"Virages QA",0,0,0,W,H,HWND_MESSAGE,nullptr,instance,this);
        require(h!=nullptr,"Creer la fenetre Win32 QA");
    }
    ~EntreesWinQA(){if(h)DestroyWindow(h);}
    void appuyer(WPARAM t){SendMessageW(h,WM_KEYDOWN,t,0);}
    void relacher(WPARAM t){SendMessageW(h,WM_KEYUP,t,0);}
    void viser(int px,int py){SendMessageW(h,WM_MOUSEMOVE,0,MAKELPARAM(px,py));}
    void perdreFocus(){SendMessageW(h,WM_KILLFOCUS,0,0);}
    bool recommencer(){const auto r=reprise;reprise=false;return r;}
    FRicocheyInputFrame lire(){
        FRicocheyInputFrame in;
        in.bPaddleAbsolute=true;in.PaddleX=x;in.PaddleY=y;
        in.bAdvance=avancer;in.bLaunch=service||prise;service=false;
        return in;
    }
};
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
struct GPU {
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
    GPU(){
        const D3D_FEATURE_LEVEL level=D3D_FEATURE_LEVEL_11_0;
        ok(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,&level,1,D3D11_SDK_VERSION,&device,nullptr,&ctx),"WARP");
        auto compile=[](const char* entry,const char* profile){
            ComPtr<ID3DBlob> code,errors;
            const auto hr=D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,entry,profile,D3DCOMPILE_ENABLE_STRICTNESS,0,&code,&errors);
            if(FAILED(hr)&&errors)std::cerr.write(static_cast<const char*>(errors->GetBufferPointer()),errors->GetBufferSize());
            ok(hr,entry);return code;
        };
        auto v=compile("vs","vs_5_0"),p=compile("ps","ps_5_0");
        ok(device->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vs),"VS");
        ok(device->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&ps),"PS");
        const D3D11_INPUT_ELEMENT_DESC elements[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"MATERIAL",0,DXGI_FORMAT_R32_UINT,0,UINT(offsetof(Vert,material)),D3D11_INPUT_PER_VERTEX_DATA,0}
        };
        ok(device->CreateInputLayout(elements,2,v->GetBufferPointer(),v->GetBufferSize(),&layout),"layout");
        D3D11_TEXTURE2D_DESC t{W,H,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET,0,0};
        ok(device->CreateTexture2D(&t,nullptr,&target),"RT");
        ok(device->CreateRenderTargetView(target.Get(),nullptr,&view),"RTV");
        t.Usage=D3D11_USAGE_STAGING;t.BindFlags=0;t.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        ok(device->CreateTexture2D(&t,nullptr,&staging),"staging");
        t.Usage=D3D11_USAGE_DEFAULT;t.BindFlags=D3D11_BIND_DEPTH_STENCIL;t.CPUAccessFlags=0;t.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;
        ok(device->CreateTexture2D(&t,nullptr,&depth),"depth");
        ok(device->CreateDepthStencilView(depth.Get(),nullptr,&depthView),"DSV");
        D3D11_BUFFER_DESC b{};b.ByteWidth=sizeof(Constants);b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        ok(device->CreateBuffer(&b,nullptr,&constants),"camera buffer");
        D3D11_RASTERIZER_DESC rs{};rs.FillMode=D3D11_FILL_SOLID;rs.CullMode=D3D11_CULL_NONE;rs.DepthClipEnable=TRUE;
        ok(device->CreateRasterizerState(&rs,&raster),"rasterizer");
    }
    std::vector<unsigned char> frame(const std::vector<Vert>& vertices,const Repere& camera){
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
        ctx->ClearRenderTargetView(view.Get(),noir);ctx->ClearDepthStencilView(depthView.Get(),D3D11_CLEAR_DEPTH,1.,0);
        ctx->OMSetRenderTargets(1,view.GetAddressOf(),depthView.Get());
        ctx->RSSetState(raster.Get());
        const D3D11_VIEWPORT viewport{0,0,float(W),float(H),0,1};ctx->RSSetViewports(1,&viewport);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->IASetInputLayout(layout.Get());
        UINT stride=sizeof(Vert),offset=0;
        ctx->IASetVertexBuffers(0,1,vb.GetAddressOf(),&stride,&offset);
        ctx->VSSetShader(vs.Get(),nullptr,0);ctx->VSSetConstantBuffers(0,1,constants.GetAddressOf());
        ctx->PSSetShader(ps.Get(),nullptr,0);ctx->Draw(UINT(vertices.size()),0);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        ctx->CopyResource(staging.Get(),target.Get());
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
int raccord(){
    raccordqa::Sequence seq;
    EntreesWinQA entree;
    GPU gpu;
    unsigned photos=0;
    while(!seq.fin()){
        if(seq.perdu()){
            entree.appuyer('R');entree.relacher('R');
            require(entree.recommencer()&&!entree.recommencer(),"Redepart unique");
            seq.reprendre();
        }
        const auto o=seq.commande();
        entree.viser(o.x,o.y);
        if(o.avance)entree.appuyer('W');else entree.relacher('W');
        if(o.action&&seq.course.defi().etat().tenue){
            entree.appuyer(VK_SPACE);entree.relacher(VK_SPACE);
        }else if(o.action)entree.appuyer('E');
        else entree.relacher('E');
        seq.pas(o,entree.lire());
        if(!seq.photo())continue;
        const auto& d=seq.course.defi();
        const auto& e=d.etat();
        std::vector<Vert> scene;
        auto ajouter=[&](const auto& mesh,unsigned m){
            for(const auto& s:mesh)scene.push_back({s.p[0],s.p[1],s.p[2],m});
        };
        for(const auto& face:peau(d.piste(),414,260,coupesBanc()))ajouter(face,1);
        for(std::size_t i=1;i<std::size(portesBanc);++i)
            ajouter(porte(d.piste(),414,260,float(epaisseurBanc),portesBanc[i],ouvertureBanc(i,414,260)),2);
        ajouter(porte(d.piste(),414,260,float(epaisseurBanc),finBanc-epaisseurBanc,{}),2);
        pad(scene,e.raquette);
        const auto temoin=gpu.frame(scene,e.oeil);
        ajouter(d.porteMobile()->maillage(d.tempsPorte()),2);
        const auto avec=gpu.frame(scene,e.oeil);
        unsigned delta=0;
        for(size_t i=0;i<avec.size();i+=3)delta+=std::memcmp(&avec[i],&temoin[i],3)!=0;
        if(seq.course.reprises()&&e.tick<=144)require(delta>100,"Ascenseur absent du rendu");
        if(!e.termine)sphere(scene,e.bille);
        const auto image=gpu.frame(scene,e.oeil);
        const auto nom=std::string("Virage-Raccord-")+std::to_string(e.tick)+".ppm";
        std::ofstream out(nom,std::ios::binary);
        out<<"P6\n"<<W<<" "<<H<<"\n255\n";
        out.write(reinterpret_cast<const char*>(image.data()),image.size());
        require(bool(out),"Capture WARP");
        std::cout<<nom<<" pixels ascenseur="<<delta<<"\n";
        ++photos;
    }
    require(photos==8,"Huit rendus WARP attendus");
    seq.valider();
    return 0;
}
int main(int argc,char** argv){
    try{
        if(argc==2&&std::strcmp(argv[1],"raccord")==0)return raccord();
        using D=DirectionBanc;
        struct Parcours {const char* option;const char* titre;D sens;};
        constexpr Parcours parcours[]={
            {"gauche","Gauche",D::gauche},{"droite","Droite",D::droite},
            {"monte","Montee",D::monte},{"descend","Descente",D::descend}
        };
        require(argc==2||(argc==3&&std::strcmp(argv[2],"rate")==0),"Specifier un sens, option rate");
        const bool rater=argc==3;
        const auto choix=std::find_if(std::begin(parcours),std::end(parcours),
            [&](const auto& sens){return std::strcmp(argv[1],sens.option)==0;});
        require(choix!=std::end(parcours),"Sens inconnu");
        challenger::Defi d(414,260,choix->sens);
        const auto plan=defirecette::plan(choix->sens).value();
        std::vector<Vert> volume;
        for(const auto& face:peau(d.piste(),414,260,coupesBanc()))for(const auto& s:face)
            volume.push_back({s.p[0],s.p[1],s.p[2],1});
        for(std::size_t i=0;i<=std::size(portesBanc);++i){
            const auto fond=i==std::size(portesBanc);
            for(const auto& s:porte(d.piste(),414,260,float(epaisseurBanc),fond?finBanc-epaisseurBanc:portesBanc[i],
                    fond?TArray<FRicocheyHoleData>{}:ouvertureBanc(i,414,260)))
                volume.push_back({s.p[0],s.p[1],s.p[2],2});
        }
        GPU gpu;
        unsigned prises=0,sorties=0,images=0;
        EntreesWinQA entree;
        entree.appuyer(VK_SPACE);
        require(entree.lire().bLaunch&&!entree.lire().bLaunch,"L'espace ne se repete pas");
        entree.appuyer(VK_SPACE);
        require(!entree.lire().bLaunch,"L'autorepetition ne relance pas");
        entree.relacher(VK_SPACE);
        entree.appuyer('E');
        require(entree.lire().bLaunch&&entree.lire().bLaunch,"La prise doit rester armee");
        entree.appuyer('W');entree.perdreFocus();
        const auto apresFocus=entree.lire();
        require(!apresFocus.bLaunch&&!apresFocus.bAdvance,"Le focus perdu relache les ordres");
        entree.appuyer('W');
        const auto fin=rater?plan.rate:plan.prise;
        double prochainArc=plan.vertical()?3105.:905.;
        for(unsigned t=0;t<fin;++t){
            const auto avantPas=d.etat();
            if(t==plan.service){entree.appuyer(VK_SPACE);entree.relacher(VK_SPACE);}
            if(t==plan.arme){
                entree.appuyer('E');
                if(rater)entree.viser(320+int(plan.eviterX*320),207-int(plan.eviterY*207));
            }
            const auto wx=entree.lire();
            const auto mac=defirecette::commandes(plan,t,rater);
            require(wx.bAdvance==mac.bAdvance&&wx.bLaunch==mac.bLaunch&&wx.bPaddleAbsolute==mac.bPaddleAbsolute&&
                    wx.PaddleX==mac.PaddleX&&wx.PaddleY==mac.PaddleY,"Ordres Win32 divergents de la recette Mac");
            d.pas(wx);
            for(const auto& contact:d.contacts())if(contact.genre==challenger::Event::Sortie){
                require(rater&&d.etat().tick==fin,"Sortie a un pas inattendu");
                ++sorties;
            }else if(contact.genre==challenger::Event::Prise){
                require(d.etat().tick==plan.prise&&std::abs(contact.t-plan.heure)<challenger::dt/65536.,
                    "Prise ni au pas ni a la phase attendus");
                ++prises;
            }
            const auto& e=d.etat();const auto p=enVue(e.oeil,e.bille);
            if(!avantPas.tenue&&!e.tenue&&d.contacts().empty()){
                const auto erreur=e.bille-(avantPas.bille+avantPas.vitesse*challenger::dt);
                require(std::sqrt(dot(erreur,erreur))<1.e-7&&e.vitesse==avantPas.vitesse,
                    "Le changement de repere ne doit pas transporter la bille libre");
            }
            require(e.oeil.origine==d.piste()(e.arc).origine,"La camera doit suivre le repere integral");
            const auto r=d.piste()(e.arc+challenger::distanceRaquette);
            require(e.raquette.x==r.x&&e.raquette.y==r.y&&
                    e.raquette.origine==r.placer(e.x,e.y),"La raquette doit suivre son propre repere");
            const auto centre=versGPU(e.bille);const auto erreur=Point{centre[0],centre[1],centre[2]}-e.bille;
            require(std::sqrt(dot(erreur,erreur))<=defirecette::borneFlottant(centre[0],centre[1],centre[2])+1.e-10,"XYZ reconstitue ou deplace");
            if(images==3||e.tenue||e.arc<prochainArc||p.z<100||std::abs(p.x)>p.z*.34||std::abs(p.y)>p.z*.28)continue;
            auto dessin=volume;
            pad(dessin,e.raquette);
            auto temoin=gpu.frame(dessin,e.oeil);
            sphere(dessin,e.bille);
            auto image=gpu.frame(dessin,e.oeil);
            unsigned paroi=0,sas=0,raquette=0,bille=0;double sx=0,sy=0;
            for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){
                const auto k=(y*W+x)*3;
                const auto a=image[k],b=image[k+1],c=image[k+2];
                bille+=(a==255&&b==255&&c==0);
                if(a==255&&b==255&&c==0){
                    require(temoin[k]!=255||temoin[k+1]!=255||temoin[k+2]!=0,"Bille deja dans le temoin masque");
                    sx+=x+.5;sy+=y+.5;
                }else require(std::memcmp(&image[k],&temoin[k],3)==0,"Masquage bille change la scene");
                raquette+=(a==0&&b==255&&c==255);
                paroi+=(a==43&&b==77&&c==107);
                sas+=(a==122&&b==59&&c==66);
            }
            if(bille<40||paroi<1000||sas<100||raquette<200)continue;
            const auto ex=W*.5+p.x/p.z*2.1*H*.5;
            const auto ey=H*.5+p.y/p.z*2.1*H*.5;
            require(std::hypot(sx/bille-ex,sy/bille-ey)<12.,"Projection WARP de la bille incompatible avec XYZ natif");
            const auto nom=std::string("Virage-")+choix->titre+(rater?"-Rate-":"-")+std::to_string(e.tick)+".ppm";
            std::ofstream out(nom,std::ios::binary);
            out<<"P6\n"<<W<<" "<<H<<"\n255\n";out.write(reinterpret_cast<const char*>(image.data()),image.size());
            require(bool(out),"Ecriture capture");
            std::cout<<std::setprecision(10)<<nom<<" arc="<<e.arc<<" bille XYZ="<<e.bille.x<<","<<e.bille.y<<","<<e.bille.z
                <<" pixels paroi/sas/raquette/bille="<<paroi<<"/"<<sas<<"/"<<raquette<<"/"<<bille
                <<" delta proj="<<std::hypot(sx/bille-ex,sy/bille-ey)<<"\n";
            ++images;prochainArc=e.arc+60.;
        }
        require(images==3&&(rater?(sorties==1&&prises==0&&d.etat().termine):
            (prises==1&&sorties==0&&d.etat().tenue)), "Attendu: trois poses et prise ou rate par vrais messages");
        std::cout<<"Win32 "<<choix->titre<<(rater?" rate":" prise")<<" : "<<d.etat().tick<<" ordres exacts, "
                 <<prises<<" prise, "<<sorties<<" sortie, profil absent.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
