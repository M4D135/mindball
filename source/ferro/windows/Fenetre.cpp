#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#undef UNICODE
#undef _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include "Direct3D.hpp"
#include "Identite.h"
#include "../Son.hpp"
#include "../BossVoyage.hpp"
#include "../PoseSerre.hpp"
#include <chrono>
#include <cstdio>
#include <memory>

namespace {
constexpr wchar_t NomFenetre[]=L"RicocheyFerro";
constexpr int Episode=101,Voyage=102,Infini=103,Pause=104,Confort=105,Muet=106,Rejouer=107;
std::wstring large(std::string_view texte){
    if(texte.empty())return {};
    const auto taille=static_cast<int>(texte.size());
    const auto compte=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,texte.data(),taille,nullptr,0);
    if(compte<=0)return L"Secteur";
    std::wstring l(compte,0);
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,texte.data(),taille,l.data(),compte);
    return l;
}
const std::filesystem::path ressources(){
    std::wstring chemin(32768,0);
    const auto n=GetModuleFileNameW(nullptr,chemin.data(),static_cast<DWORD>(chemin.size()));
    if(!n||n>=chemin.size())throw std::runtime_error("Chemin de lancement indisponible");
    chemin.resize(n);
    return std::filesystem::path(chemin).parent_path()/L"Ressources";
}
struct Application {
    Partie jeu;
    scene::Scene cadre;
    fx::Effets effets;
    FRicocheyInputFrame entree{};
    bool pause=false,confort=false,muet=false,actif=false;
    bool clic=false,droite=false,avance=false,avanceBis=false,boost=false,lancer=false;
    float tempo=0.f, dernierTemps=0.f, derniereMesure=0.f;
    int x=550,y=345;
    UINT w=1100,h=690;
    HWND fenetre=nullptr;
        std::unique_ptr<win::Moteur> rendu;
    void relacher(){clic=droite=avance=avanceBis=boost=lancer=false;}
    void commencer(int quoi){
        bool ok=quoi==Voyage?jeu.demarrerVoyage():jeu.demarrer(
            quoi==Infini?ERicocheyRunMode::Infinite:ERicocheyRunMode::Episode1);
        if(!ok)return;
        jeu.fenetre(w,h);effets={};pause=false;actif=true;relacher();
        son::lancer();
    }
    void action(int n){
        if(n==Episode||n==Voyage||n==Infini)commencer(n);
        if(n==Rejouer&&actif){jeu.rejouer();effets={};pause=false;relacher();}
        if(n==Pause&&actif){pause=!pause;relacher();}
        if(n==Confort){confort=!confort;CheckMenuItem(GetMenu(fenetre),Confort,MF_BYCOMMAND|(confort?MF_CHECKED:MF_UNCHECKED));}
        if(n==Muet){muet=!muet;son::volumes(muet?0.f:.7f,muet?0.f:.55f);CheckMenuItem(GetMenu(fenetre),Muet,MF_BYCOMMAND|(muet?MF_CHECKED:MF_UNCHECKED));}
    }
    bool pas(){
        if(!actif||pause||jeu.victoire()||jeu.perdu())return false;
        Partie::souris(entree,x,y,w,h);
        entree.bAdvance=clic||avance||avanceBis;
        entree.bBoost=droite||boost;
        entree.bLaunch=lancer;lancer=false;
        const int cibles=jeu.ciblesArcade(), salle=jeu.etat().Stage;
        jeu.pas(entree);
        if(jeu.arcade()){
            if(jeu.ciblesArcade()!=cibles)effets.bonus(ERicocheyPowerUpKind::X2);
            else if(jeu.chapitreVoyage(jeu.etat().Stage)!=jeu.chapitreVoyage(salle))effets.bonus(ERicocheyPowerUpKind::Shield);
        }
        const auto n=scene::Scene::paletteNeon(jeu.stage().Theme,false);
        effets.pas(jeu,{n.x,n.y,n.z,n.w},confort);
        const bool turbo=entree.bBoost&&jeu.boost()>.02f&&jeu.chocCoque()<=.08f&&!jeu.etat().bBallStuck;
        son::ambiance(true,turbo,jeu.etat().Lives,jeu.arcade()?jeu.ciblesArcade():-1);
        son::pas(jeu,turbo);
        son::filtreBonus(effets.deformationSon(confort));
        son::voyage(jeu.arcade(),jeu.ciblesArcade(),jeu.chapitreVoyage(jeu.etat().Stage),jeu.victoire(),
                    jeu.boost()>.38f,jeu.etat().PierceTime>0,jeu.polariteVoyage());
        return true;
    }
    void dessiner(float a){
        rendu->dimensionner(w,h);
        jeu.fenetre(w,h);
        cadre.construire(jeu,float(w),float(h),false,confort,&effets,true,true,true,true);
        const auto audio=son::phaseMusicale();
        const bool vibre=audio.audible&&actif&&!muet&&!pause&&!confort&&!jeu.victoire()&&!jeu.perdu();
        if(vibre){dernierTemps=audio.phaseTemps;derniereMesure=audio.phaseMesure;}
        tempo=confort?0.f:std::lerp(tempo,vibre?1.f:0.f,std::clamp(a*8.f,0.f,1.f));
        cadre.reflet.rythme={dernierTemps,derniereMesure,tempo,0.f};
        const auto lampe=effets.lumiere(confort);
        const auto& theme=jeu.stage().Theme.Light;
        const float expo=jeu.arcade()?-.20f:jeu.etat().Stage==0||theme=="bright"?.34f:theme=="dark"?-.05f:.10f;
        rendu->lumiere(expo+.55f*effets.victoire*effets.victoire,(confort?.4f:1.f)*effets.danger,
            {lampe.position.x,lampe.position.y,lampe.position.z,lampe.position.w},
            {lampe.teinte.x,lampe.teinte.y,lampe.teinte.z,lampe.teinte.w});
        rendu->rendre(cadre);
    }
};
LRESULT CALLBACK traiter(HWND f,UINT message,WPARAM wp,LPARAM lp) {
    auto* a=reinterpret_cast<Application*>(GetWindowLongPtrW(f,GWLP_USERDATA));
    if(message==WM_NCCREATE){
        const auto* parameters=reinterpret_cast<CREATESTRUCTW*>(lp);
        a=static_cast<Application*>(parameters->lpCreateParams);
        SetWindowLongPtrW(f,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(a));
        a->fenetre=f;
    }
    if(!a)return DefWindowProcW(f,message,wp,lp);
    switch(message){
        case WM_ERASEBKGND:return 1;
        case WM_DESTROY: PostQuitMessage(0);return 0;
        case WM_SIZE: a->w=LOWORD(lp);a->h=HIWORD(lp);return 0;
        case WM_COMMAND: a->action(LOWORD(wp));return 0;
        case WM_KILLFOCUS: case WM_CAPTURECHANGED: a->relacher();return 0;
        case WM_MOUSEMOVE: a->x=GET_X_LPARAM(lp);a->y=GET_Y_LPARAM(lp);return 0;
        case WM_LBUTTONDOWN: SetCapture(f);a->clic=true;a->lancer=true;return 0;
        case WM_RBUTTONDOWN: SetCapture(f);a->droite=true;return 0;
        case WM_LBUTTONUP: a->clic=false;if(!a->droite&&GetCapture()==f)ReleaseCapture();return 0;
        case WM_RBUTTONUP: a->droite=false;if(!a->clic&&GetCapture()==f)ReleaseCapture();return 0;
        case WM_KEYDOWN: case WM_KEYUP:{
            const bool actif=message==WM_KEYDOWN;
            if(wp=='Q'||wp==VK_SPACE){
                (wp=='Q'?a->avance:a->avanceBis)=actif;
                if(actif&&(lp&(1LL<<30))==0)a->lancer=true;
            }
            else if(wp=='S')a->boost=actif;
            else if(actif&&(lp&(1LL<<30))==0){
                switch(wp){
                    case '1':a->action(Episode);break;
                    case '2':a->action(Voyage);break;
                    case '3':a->action(Infini);break;
                    case 'R':a->action(Rejouer);break;
                    case 'C':a->action(Confort);break;
                    case 'M':a->action(Muet);break;
                    case VK_ESCAPE:a->action(Pause);break;
                }
            }
            return 0;
        }
    }
    return DefWindowProcW(f,message,wp,lp);
}
int essai(bool warp,const std::filesystem::path& log){
    win::Moteur gpu(nullptr,warp,ressources());
    Partie jeu;
    if(!jeu.demarrer(ERicocheyRunMode::Episode1))throw std::runtime_error("Épisode 1 absent");
    constexpr unsigned w=640,h=400;
    jeu.fenetre(w,h);gpu.dimensionner(w,h);
    scene::Scene image;unsigned pixels=0,contacts=0;
    for(unsigned i=0;i<240;++i){
        jeu.pas(jeu.pilote());contacts+=unsigned(jeu.evenements().Num());
        if(i%12==0){image.construire(jeu,w,h,false,false);gpu.rendre(image);}
    }
    pixels=gpu.couleurs();
    const auto episode=pixels>500&&image.objets.size()>20&&jeu.etat().Tick==240&&jeu.etat().Travel>1&&contacts>0;
    std::ofstream out(log);
    if(!out)throw std::runtime_error("Impossible d’écrire le journal d’essai");
    out<<"Direct3D11 "<<(gpu.warp()?"WARP":"materiel")<<" ; 240 pas ; "
       <<pixels<<" pixels eclaires ; "<<image.objets.size()<<" objets ; "
       <<contacts<<" evenements ; episode "<<(episode?"OK":"ECHEC")<<'\n';
    const bool voyage=jeu.demarrerVoyage()&&jeu.arcade()&&jeu.nbStages()==160&&jeu.suivant()&&jeu.longueurVoyage()>1799992;
    image.construire(jeu,w,h,false,false);gpu.rendre(image);
    const auto pixelsVoyage=gpu.couleurs();
    const bool infini=jeu.demarrer(ERicocheyRunMode::Infinite)&&!jeu.arcade()&&jeu.suivant();
    for(unsigned i=0;i<22000&&jeu.etat().Stage==0&&!jeu.perdu();++i)jeu.pas(jeu.pilote());
    image.construire(jeu,w,h,false,false);gpu.rendre(image);
    const auto pixelsInfini=gpu.couleurs();
    const int secteurInfini=jeu.etat().Stage;
    const bool infiniContinue=!jeu.victoire()&&!jeu.perdu();
    bool serre=true;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    serre=poseserre::ouvrir(jeu);
    gpu.dimensionner(poseserre::Largeur,poseserre::Hauteur);
    image.construire(jeu,poseserre::Largeur,poseserre::Hauteur,false,false);
    poseserre::rapport(jeu,image);
    gpu.lumiere(-.20f,0,{},{ });
    const auto plantes=std::count_if(image.objets.begin(),image.objets.end(),
        [](const auto& o){return o.forme==scene::ArbreSerre||o.forme==scene::FougereSerre;});
    gpu.rendre(image);
    const auto pixelsSerre=gpu.couleurs(log.parent_path()/L"Pose-Serre-D3D.bmp");
    gpu.rendre(image,true,false);
    gpu.couleurs(log.parent_path()/L"Pose-Serre-sans-miroir-D3D.bmp");
    image.objets.erase(std::remove_if(image.objets.begin(),image.objets.end(),
        [](const auto& o){return o.forme==scene::ArbreSerre||o.forme==scene::FougereSerre;}),image.objets.end());
    gpu.rendre(image);
    gpu.couleurs(log.parent_path()/L"Pose-Serre-sans-plantes-D3D.bmp");
    out<<"Serre : "<<plantes<<" plantes triangulees, "<<pixelsSerre<<" pixels eclaires.\n";
    serre=serre&&plantes>10&&pixelsSerre>500;
    // Isoler la vraie déformation de la matière : signal d'onde identique
    // dans les deux images et seul le maillage relief est désactivé.
    const bool couloir=jeu.demarrer(ERicocheyRunMode::Episode1);
    jeu.fenetre(poseserre::Largeur,poseserre::Hauteur);jeu.poseQA(900,1250,1000,139);
    image.construire(jeu,poseserre::Largeur,poseserre::Hauteur,false,false);
    image.reflet.onde={0.f,0.f,1400.f,.54f};
    gpu.rendre(image,true);
    const auto pixelsRelief=gpu.couleurs(log.parent_path()/L"Pose-Relief-D3D.bmp");
    gpu.rendre(image,false);
    gpu.couleurs(log.parent_path()/L"Pose-Relief-plat-D3D.bmp");
    out<<"Relief : "<<pixelsRelief<<" pixels eclaires ; comparaison geometrique.\n";
    serre=serre&&couloir&&pixelsRelief>500;
#endif
    const bool ok=episode&&voyage&&pixelsVoyage>500&&infini&&secteurInfini==1&&infiniContinue&&pixelsInfini>500&&serre;
    out<<"Voyage : "<<pixelsVoyage<<" pixels eclaires ; Infini : "<<pixelsInfini
       <<" pixels eclaires, secteur "<<secteurInfini+1<<"; resultat "<<(ok?"OK":"ECHEC")<<'\n';
    return ok?0:4;
}
int application(HINSTANCE programme,int montrer,bool warp){
    Application a;
    WNDCLASSEXW classe{};
    classe.cbSize=sizeof(classe);classe.style=CS_HREDRAW|CS_VREDRAW;classe.hInstance=programme;
    classe.lpszClassName=NomFenetre;classe.lpfnWndProc=traiter;classe.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
    const auto icone=MAKEINTRESOURCEW(RICOCHEY_ICONE);
    classe.hIcon=static_cast<HICON>(LoadImageW(programme,icone,IMAGE_ICON,
        GetSystemMetrics(SM_CXICON),GetSystemMetrics(SM_CYICON),LR_SHARED));
    classe.hIconSm=static_cast<HICON>(LoadImageW(programme,icone,IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED));
    if(!RegisterClassExW(&classe))throw std::runtime_error("Classe de fenêtre indisponible");
    const auto menu=CreateMenu(), partie=CreatePopupMenu(), reglages=CreatePopupMenu();
    AppendMenuW(partie,MF_STRING,Episode,L"Épisode 1\t1");AppendMenuW(partie,MF_STRING,Voyage,L"Voyage · 7 chapitres / 160 sections\t2");
    AppendMenuW(partie,MF_STRING,Infini,L"Infini · nouveau parcours\t3");AppendMenuW(partie,MF_STRING,Pause,L"Pause\tÉchap");
    AppendMenuW(partie,MF_STRING,Rejouer,L"Rejouer\tR");AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(partie),L"Jouer");
    AppendMenuW(reglages,MF_STRING,Confort,L"Mode confort\tC");AppendMenuW(reglages,MF_STRING,Muet,L"Couper le son\tM");
    AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(reglages),L"Options");
    SetProcessDPIAware();
    RECT r{0,0,1100,690};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,TRUE);
    auto f=CreateWindowExW(0,NomFenetre,L"Ricochey FERRO — préversion Windows",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,
                           r.right-r.left,r.bottom-r.top,nullptr,menu,programme,&a);
    if(!f)throw std::runtime_error("Fenêtre Win32 indisponible");
    a.rendu=std::make_unique<win::Moteur>(f,warp,ressources());
    a.commencer(Episode);
    son::ouvrir();son::volumes(.7f,.55f);
    struct SortieAudio{~SortieAudio(){son::fermer();}} sortie;
    ShowWindow(f,montrer);UpdateWindow(f);
    using Horloge=std::chrono::steady_clock;
    auto ancien=Horloge::now(), titre=ancien;
    double attente=0;
    constexpr double dt=1./120;
    for(;;){
        MSG message;
        while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){
            if(message.message==WM_QUIT)return 0;
            TranslateMessage(&message);DispatchMessageW(&message);
        }
        auto maintenant=Horloge::now();
        if(!a.w||!a.h){attente=0;ancien=maintenant;Sleep(25);continue;}
        const auto elapsed=std::chrono::duration<double>(maintenant-ancien).count();
        attente=std::min(.10,attente+elapsed);
        ancien=maintenant;
        while(attente>=dt){a.pas();attente-=dt;}
        if(maintenant-titre>=std::chrono::milliseconds(200)){
            titre=maintenant;
            const auto& e=a.jeu.etat();
            auto nom=std::wstring(L"Ricochey FERRO · ")+
              (a.pause?L"PAUSE · ":a.jeu.victoire()?L"VICTOIRE · ":a.jeu.perdu()?L"FIN · ":L"")+
              (a.jeu.arcade()?L"Voyage":e.Mode==ERicocheyRunMode::Infinite?L"Infini":L"Épisode 1")+L" · "+
              large(a.jeu.stage().Name)+L" · "+
              (a.jeu.arcade()?L"Chapitre "+std::to_wstring(a.jeu.chapitreVoyage(e.Stage)+1)+L"/7 · Section ":L"Section ")+
              std::to_wstring(e.Stage+1)+(a.jeu.arcade()?L"/160":L"")+
              L" · Score "+std::to_wstring(e.Score)+L" · Vies "+std::to_wstring(e.Lives)+
              (a.rendu->warp()?L" · WARP":L" · Direct3D");
            if(bossvoyage::estBoss(a.jeu.stage()))
                nom+=L" · Sceaux "+std::to_wstring(a.jeu.noyauxDetruits())+L"/"+
                     std::to_wstring(bossvoyage::requis(a.jeu.stage()));
            if(e.bBallStuck)nom+=L" · Lance la bille pour avancer";
            else if(a.jeu.chocCoque()>.08f)nom+=L" · Impact coque : turbo coupé";
            SetWindowTextW(f,nom.c_str());
        }
        a.dessiner(float(elapsed));
    }
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int montrer){
    bool test=false,warp=false;
    std::filesystem::path log=L"Ricochey-Essai.txt";
    int n=0;
    auto arguments=CommandLineToArgvW(GetCommandLineW(),&n);
    for(int i=1;i<n;++i){
        const auto ac=std::wstring_view(arguments[i]);
        if(ac==L"--essai")test=true;
        else if(ac==L"--warp")warp=true;
        else if(ac==L"--journal"&&i+1<n)log=arguments[++i];
    }
    LocalFree(arguments);
    try {return test?essai(warp,log):application(instance,montrer,warp);}
    catch(const std::exception& e){
        if(test){
            std::ofstream out(log);out<<e.what()<<'\n';
        }else MessageBoxA(nullptr,e.what(),"Ricochey FERRO",MB_ICONERROR|MB_OK);
        return 2;
    }
}
