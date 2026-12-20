#include "RenduVirages.hpp"
using namespace renduvirages;
using namespace volumecouloir;
namespace {
// Fenêtre Win32 privée QA : clic/clavier réel au niveau des messages,
// sans focus du bureau et sans réutiliser les commandes du jeu publié.
class EntreesWinQA {
    HWND h=nullptr;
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
                if(w=='E')e->prise=true;
                return 0;
            case WM_KEYUP:
                if(w==VK_SPACE)e->espace=false;
                if(w=='W')e->avancer=false;
                if(w=='E')e->prise=false;
                return 0;
            case WM_KILLFOCUS:
                e->avancer=e->prise=e->espace=e->service=false;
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
    FRicocheyInputFrame lire(){
        FRicocheyInputFrame in;
        in.bPaddleAbsolute=true;in.PaddleX=x;in.PaddleY=y;
        in.bAdvance=avancer;in.bLaunch=service||prise;service=false;
        return in;
    }
};

}
int main(int argc,char** argv){
    try{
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
