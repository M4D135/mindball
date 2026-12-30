// Mindball, hôte Windows. La fenêtre fournit les commandes et une horloge au même
// pas fixe que Mac.mm. Le test hors écran n'ouvre ni profil ni sortie audio.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0a00
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <objbase.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <roapi.h>
#include <winstring.h>
#include <windows.ui.viewmanagement.h>
#undef TEXT
#undef interface
#include "Manette.hpp"
#include "Poses.hpp"
#include "rendu/Rendu.hpp"
#include <chrono>
#include <exception>
#include <future>
#include <string_view>

namespace tripwin {
namespace fs=std::filesystem;
using E=ui::Ecran;
using A=ui::Action;
using Horloge=std::chrono::steady_clock;

std::wstring unicode(const char* s) {
    const int n=MultiByteToWideChar(CP_UTF8,0,s,-1,nullptr,0);
    if(!n)return L"Mindball";
    std::wstring r(n,0);MultiByteToWideChar(CP_UTF8,0,s,-1,r.data(),n);
    r.pop_back();return r;
}
std::string texte(const wchar_t* s) {
    int n=WideCharToMultiByte(CP_UTF8,0,s,-1,nullptr,0,nullptr,nullptr);
    if(!n)return {};
    std::string r(n,0);WideCharToMultiByte(CP_UTF8,0,s,-1,r.data(),n,nullptr,nullptr);
    r.pop_back();return r;
}
fs::path ressources() {
    std::wstring nom(32768,0);
    const auto n=GetModuleFileNameW(nullptr,nom.data(),DWORD(nom.size()));
    if(!n||n>=nom.size())throw std::runtime_error("Chemin de Mindball.exe inaccessible.");
    nom.resize(n);
    auto r=fs::path(nom).parent_path()/L"ressources";
    if(!fs::is_regular_file(r/L"HLSL/programmes.json"))
        throw std::runtime_error("Le dossier ressources doit rester à côté de Mindball.exe.");
    return r;
}
struct Essai {
    bool cache=false,photos=false,pilote=false,titre=false;
    int largeur=1280,hauteur=720,images=3,scenario=jeutrip::RobotLibre;
    fs::path dossier;
    std::string poses;
    Essai(int n,wchar_t** a) {
        if(n==1)return;
        const std::wstring_view action=a[1];
        const auto dimensions=[&](int w,int h){
            if(w<128||h<128||w>8192||h>8192)throw std::runtime_error("Dimensions des photos hors limites");
            largeur=w;hauteur=h;
        };
        if(action==L"--poses"&&(n==4||n==6)) {
            cache=photos=true;dossier=a[2];poses=texte(a[3]);
            dimensions(n==6?_wtoi(a[4]):1920,n==6?_wtoi(a[5]):1080);
            if(!std::getenv("TRIP_SECTION"))_putenv_s("TRIP_SECTION","3");
        } else if(action==L"--titre"&&(n==3||n==5)) {
            cache=titre=true;dossier=a[2];
            if(dossier.empty())throw std::runtime_error("Dossier du titre manquant.");
            dimensions(n==5?_wtoi(a[3]):2560,n==5?_wtoi(a[4]):1440);
        } else if(action==L"--verifier-demarrage"&&n==2)cache=true;
        else if(action==L"--pilote"&&(n==4||n==5)) {
            cache=pilote=true;scenario=jeutrip::scenario(texte(a[2]).c_str());images=_wtoi(a[3]);
            if(scenario<0||images<1||images>360000)throw std::runtime_error("Scénario ou nombre d'images incorrect.");
            if(n==5)dossier=a[4];
        } else throw std::runtime_error("Paramètres de Mindball non reconnus.");
        if(!dossier.empty())fs::create_directories(dossier);
    }
};
// Préférences Windows en lecture seule. La transparence reste indépendante
// du mode Confort et n’est jamais enregistrée dans le carnet du joueur.
static bool reduireTransparence(){
    HIGHCONTRASTW contraste{sizeof(HIGHCONTRASTW)};
    if(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof contraste,&contraste,0)&&
       (contraste.dwFlags&HCF_HIGHCONTRASTON))return true;
    constexpr wchar_t classe[]=L"Windows.UI.ViewManagement.UISettings";
    HSTRING_HEADER enTete{};
    HSTRING nom{};
    Microsoft::WRL::ComPtr<IInspectable> objet;
    Microsoft::WRL::ComPtr<ABI::Windows::UI::ViewManagement::IUISettings4> effets;
    boolean actifs=true;
    return SUCCEEDED(WindowsCreateStringReference(classe,UINT32(std::size(classe)-1),&enTete,&nom))&&
           SUCCEEDED(RoActivateInstance(nom,&objet))&&SUCCEEDED(objet.As(&effets))&&
           SUCCEEDED(effets->get_AdvancedEffectsEnabled(&actifs))&&!actifs;
}
class Application {
    Boucle boucle;
    ui::Hud hud;
    win::XInput manette;
    win::EvenementsPad gestes;
    HWND hwnd=nullptr;
    WINDOWPLACEMENT place{};
    bool actif=false,pret=false,charge=false,quitter=false,audio=false,tempsCoupe=false,vueMontree=false;
    std::exception_ptr erreur;
    void relacher() {
        gestes.proteger();boucle.main.relacher();hud.relacher();hud.effacerFocus();
        if(GetCapture()==hwnd)ReleaseCapture();
    }
    void agir(ui::Clic c) {
        if(!vueMontree||c.action==A::Aucune)return;
        const auto e=boucle.vue.ecran;
        const auto av=boucle.vue.avertissement;
        if(audio)son::interface(ERicocheyStinger::UiClick);
        if(c.action==A::Quitter){quitter=true;return;}
        if(c.action==A::PleinEcran)pleinEcran();
        boucle.agir(c);
        if(av!=boucle.vue.avertissement||e!=boucle.vue.ecran||c.action==A::Rejouer) {
            relacher();tempsCoupe=true;vueMontree=false;
        }
    }
    void valider() {
        auto c=hud.confirmerFocus(boucle.vue.ecran);
        if(c.action==A::Aucune) {
            if(boucle.vue.avertissement==avertissement::AvantDeJouer)
                c={A::Avertissement,boucle.vue.confort?avertissement::JouerConfort:avertissement::Jouer};
            else if(boucle.vue.avertissement)c={A::Avertissement,avertissement::Fermer};
            else if(boucle.vue.ecran==E::Titre)c={A::Jouer};
            else if(boucle.vue.ecran==E::Pause)c={A::Reprendre};
            else if(boucle.vue.ecran==E::Fin)c={A::Rejouer};
        }
        agir(c);
    }
    void retour() {
        if(boucle.vue.avertissement)agir({A::Avertissement,avertissement::Fermer});
        else if(boucle.vue.ecran==E::Options)agir({A::Retour});
        else if(boucle.vue.ecran==E::Pause)agir({A::Reprendre});
        else if(boucle.vue.ecran==E::Jeu)agir({A::Pause});
    }
    void pad() {
        DWORD source;
        const auto lecture=manette.echantillon(source);
        const auto g=gestes.actualiser(lecture,source,actif&&vueMontree);
        auto& m=boucle.main;
        m.manette=m.turbo=false;
        if(!g.disponible){m.pad=false;m.lisse={};return;}
        if(g.direction||g.nouveauA||g.nouveauB||g.nouveauMenu||g.service){
            boucle.vue.attenteTitre=0;
            if(boucle.vue.demoTrip){agir({A::Menu});return;}
        }
        if(boucle.vue.ecran!=E::Jeu) {
            if(g.direction)hud.tabuler(boucle.vue.ecran,g.direction,boucle.vue.vol);
            if(g.nouveauA)valider();
            else if(g.nouveauB||g.nouveauMenu)retour();
        } else if(g.nouveauMenu)retour();
        else if(g.nouveauA&&boucle.passerOuverture())gestes.proteger();
        else {
            if(g.visee)m.stick();
            m.axe=g.axe;m.boutonsPad(g.avance,g.turbo,g.service);
        }
    }
    void touche(int k,bool tenue) {
        auto& m=boucle.main;
        const auto e=boucle.vue.ecran;
        if(tenue){boucle.vue.attenteTitre=0;if(boucle.vue.demoTrip){agir({A::Menu});return;}}
        if(k==VK_ESCAPE&&tenue){retour();return;}
        if(k==VK_TAB&&tenue){hud.tabuler(e,GetKeyState(VK_SHIFT)<0?-1:1,boucle.vue.vol);return;}
        if(!boucle.vue.avertissement&&e>=E::Jeu) {
            if(k=='R'&&tenue){agir({A::Rejouer});return;}
            if(k=='N'&&tenue){boucle.vue.pleineDefinition=!boucle.vue.pleineDefinition;boucle.enregistrer();return;}
        }
        if(e!=E::Jeu) {
            if(!tenue)return;
            if(k==VK_RETURN||k==VK_SPACE)valider();
            else if(k==VK_LEFT||k==VK_UP)hud.tabuler(e,-1,boucle.vue.vol);
            else if(k==VK_RIGHT||k==VK_DOWN)hud.tabuler(e,1,boucle.vue.vol);
            return;
        }
        if(tenue) {
            using T=secret::Touche;
            auto& aventure=boucle.jeu.aventureEssai();
            const auto code=k==VK_UP?T::Haut:k==VK_DOWN?T::Bas:k==VK_LEFT?T::Gauche:k==VK_RIGHT?T::Droite:
                            k=='B'?T::B:k=='A'?T::A:T::Autre;
            if(aventure.clavier.frappe(code))aventure.code=true;
            if(k>='1'&&k<='3')boucle.appeler(k-'0');
            if(k>=VK_NUMPAD1&&k<=VK_NUMPAD3)boucle.appeler(k-VK_NUMPAD0);
            if(k==VK_SPACE&&boucle.passerOuverture())return;
            if(k==VK_SPACE||k=='Q')m.lance=true;
        }
        switch(k){
            case VK_LEFT:m.gauche=tenue;if(tenue)m.fleche(jeutrip::Fleches::Gauche);break;
            case VK_RIGHT:m.droite=tenue;if(tenue)m.fleche(jeutrip::Fleches::Droite);break;
            case VK_UP:m.haut=tenue;if(tenue)m.fleche(jeutrip::Fleches::Haut);break;
            case VK_DOWN:m.bas=tenue;if(tenue)m.fleche(jeutrip::Fleches::Bas);break;
            case VK_SPACE:m.espace=tenue;break;
            case 'Q':m.q=tenue;break;
            case 'S':m.s=tenue;break;
        }
    }
    void souris(UINT message,int x,int y) {
        boucle.vue.attenteTitre=0;
        if(message==WM_LBUTTONDOWN||message==WM_RBUTTONDOWN){
            if(boucle.vue.demoTrip){agir({A::Menu});return;}
        }
        auto& m=boucle.main;
        m.position(double(x)/boucle.largeur,double(y)/boucle.hauteur);
        if(message==WM_RBUTTONDOWN&&boucle.vue.ecran==E::Jeu) {
            // Recevoir aussi le relâchement du turbo hors de la fenêtre.
            SetCapture(hwnd);
            m.clicDroit=true;
        }
        if(message!=WM_LBUTTONDOWN)return;
        SetCapture(hwnd);
        if(boucle.passerOuverture())return;
        const auto c=hud.presser(x,y);
        if(c.action!=A::Aucune)agir(c);
        else if(boucle.vue.ecran==E::Fin&&!boucle.vue.avertissement)agir({A::Rejouer});
        else if(boucle.vue.ecran==E::Jeu)m.clic=m.lance=true;
    }
    void pleinEcran() {
        if(!boucle.vue.pleinEcran) {
            MONITORINFO m{};
            m.cbSize=sizeof m;place.length=sizeof place;
            if(!GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&m)||!GetWindowPlacement(hwnd,&place))return;
            const auto& r=m.rcMonitor;
            boucle.vue.pleinEcran=true;
            SetWindowLongPtrW(hwnd,GWL_STYLE,WS_POPUP|WS_VISIBLE);
            SetWindowPos(hwnd,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
        } else {
            boucle.vue.pleinEcran=false;
            SetWindowLongPtrW(hwnd,GWL_STYLE,WS_OVERLAPPEDWINDOW|WS_VISIBLE);
            SetWindowPlacement(hwnd,&place);
            SetWindowPos(hwnd,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);
        }
        tempsCoupe=true;
    }
    void curseur(POINT p) {
        const double x=double(p.x)/boucle.largeur,y=double(p.y)/boucle.hauteur;
        const bool coin=boucle.hauteur>boucle.largeur?
            x>=168./440&&x<=272./440&&y>=764./956&&y<=827./956:
            x>=848./956&&y<=62./440;
        const bool visible=boucle.vue.ecran!=E::Jeu||(!trip::horsJeu(trip::courant())&&coin);
        SetCursor(visible?LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)):nullptr);
    }
    LRESULT traiter(UINT msg,WPARAM w,LPARAM l) {
        switch(msg) {
            case WM_CLOSE:quitter=true;return 0;
            case WM_GETMINMAXINFO:reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize={400,330};return 0;
            case WM_ERASEBKGND:return 1;
            case WM_PAINT: {
                PAINTSTRUCT p;HDC dc=BeginPaint(hwnd,&p);
                if(!pret){
                    RECT r;GetClientRect(hwnd,&r);FillRect(dc,&r,(HBRUSH)GetStockObject(BLACK_BRUSH));
                    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(165,165,165));
                    DrawTextW(dc,L"" TRIP_NOM L"  ·  Préparation des images…",-1,&r,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
                }
                EndPaint(hwnd,&p);return 0;
            }
            case WM_SETTINGCHANGE:
            case WM_THEMECHANGED:
                if(boucle.joueur)boucle.vue.reduireTransparence=reduireTransparence();
                break;
            case WM_DPICHANGED: {
                if(!boucle.vue.pleinEcran) {
                    auto r=reinterpret_cast<RECT*>(l);
                    SetWindowPos(hwnd,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
                }
                return 0;
            }
            case WM_SIZE:
                if(LOWORD(l)&&HIWORD(l))boucle.taille(LOWORD(l),HIWORD(l));
                tempsCoupe=true;return 0;
            case WM_ACTIVATEAPP:
                actif=w!=0;tempsCoupe=true;
                if(!actif&&pret){relacher();boucle.pauser();boucle.vue.attenteTitre=0;}
                return 0;
            case WM_SETCURSOR:
                if(LOWORD(l)==HTCLIENT&&pret&&actif) {
                    POINT p;GetCursorPos(&p);ScreenToClient(hwnd,&p);
                    curseur(p);
                    return TRUE;
                }
                break;
            case WM_SYSKEYDOWN:
                if(w==VK_RETURN&&!(l&(1L<<30))){pleinEcran();return 0;}
                break;
            case WM_KEYDOWN:case WM_KEYUP:
                if(msg==WM_KEYDOWN&&(l&(1L<<30)))return 0;
                if(w==VK_F11&&msg==WM_KEYDOWN)pleinEcran();
                else if(pret&&actif&&vueMontree)touche(int(w),msg==WM_KEYDOWN);
                return 0;
            case WM_CANCELMODE:case WM_CAPTURECHANGED:
                hud.relacher();boucle.main.boutonsRestants(false,false);
                if(msg==WM_CANCELMODE&&GetCapture()==hwnd)ReleaseCapture();
                return 0;
            case WM_LBUTTONUP:case WM_RBUTTONUP:
                boucle.main.boutonsRestants(w&MK_LBUTTON,w&MK_RBUTTON);
                if(!(w&MK_LBUTTON))hud.relacher();
                if(!(w&(MK_LBUTTON|MK_RBUTTON))&&GetCapture()==hwnd)ReleaseCapture();
                return 0;
            case WM_MOUSEWHEEL:
                if(pret&&actif&&vueMontree){
                    boucle.vue.attenteTitre=0;
                    if(boucle.vue.demoTrip)agir({A::Menu});
                }
                return 0;
            case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:
                if(pret&&actif&&vueMontree)souris(msg,GET_X_LPARAM(l),GET_Y_LPARAM(l));
                return 0;
        }
        return DefWindowProcW(hwnd,msg,w,l);
    }
    static LRESULT CALLBACK procedure(HWND fen,UINT msg,WPARAM w,LPARAM l) noexcept {
        if(msg==WM_NCCREATE) {
            auto* p=static_cast<Application*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
            p->hwnd=fen;SetWindowLongPtrW(fen,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(p));
        }
        auto* p=reinterpret_cast<Application*>(GetWindowLongPtrW(fen,GWLP_USERDATA));
        if(!p)return DefWindowProcW(fen,msg,w,l);
        try{return p->traiter(msg,w,l);}
        catch(...){p->erreur=std::current_exception();p->quitter=true;return 0;}
    }
    void messages() {
        MSG m;
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){
            if(m.message==WM_QUIT){quitter=true;return;}
            TranslateMessage(&m);DispatchMessageW(&m);
            if(erreur)std::rethrow_exception(erreur);
        }
    }
    void image(Rendu& rendu,double dpi,bool temoinPlat=false) {
        const auto& v=boucle.vue;
        const auto* pixels=hud.dessiner(boucle.largeur,boucle.hauteur,v,boucle.jeu,dpi);
        rendu.afficher(boucle.jeu,boucle.effets,boucle.collecte,boucle.largeur,boucle.hauteur,v,boucle.horloge,pixels,hud.revision(),temoinPlat);
        // Quand une touche passe de la pause au jeu, la souris peut rester immobile.
        if(actif){
            POINT p;
            if(GetCursorPos(&p)&&WindowFromPoint(p)==hwnd&&ScreenToClient(hwnd,&p)&&
               p.x>=0&&p.x<boucle.largeur&&p.y>=0&&p.y<boucle.hauteur)curseur(p);
        }
        vueMontree=true;
    }
public:
    ~Application(){
        if(audio)son::fermer();
        if(hwnd&&IsWindow(hwnd))DestroyWindow(hwnd);
    }
    int executer(HINSTANCE instance,const Essai& test) {
        WNDCLASSW classe{};
        classe.hInstance=instance;classe.lpfnWndProc=procedure;classe.lpszClassName=L"" TRIP_NOM L".FERRO";
        classe.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));classe.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
        if(!RegisterClassW(&classe))throw std::runtime_error("Classe de fenêtre indisponible.");
        DWORD style=test.cache?WS_POPUP:WS_OVERLAPPEDWINDOW;
        if(!CreateWindowExW(0,classe.lpszClassName,unicode(TRIP_NOM).c_str(),style,
            test.cache?0:CW_USEDEFAULT,test.cache?0:CW_USEDEFAULT,test.largeur,test.hauteur,
            nullptr,nullptr,instance,this))throw std::runtime_error("Impossible d’ouvrir la fenêtre.");
        if(!test.cache){ShowWindow(hwnd,SW_SHOW);pleinEcran();UpdateWindow(hwnd);}
        RECT r;GetClientRect(hwnd,&r);boucle.taille(r.right,r.bottom);
        if(!test.cache)if(auto p=_wgetenv(L"LOCALAPPDATA");p&&*p)boucle.fichier=fs::path(p)/TRIP_NOM/L"options.txt";
        const int langue=PRIMARYLANGID(GetUserDefaultUILanguage());
        BOOL animations=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animations,0);
        boucle.ouvrir(!test.cache,langue==LANG_FRENCH?"fr":langue==LANG_SPANISH?"es":"en",!test.cache&&!animations);
        if(!test.cache)boucle.vue.reduireTransparence=reduireTransparence();
        // Même point de départ que BandeTrip.hpp. Seul --pilote démarre
        // directement dans le couloir. --verifier-demarrage garde le film.
        if(!test.cache&&boucle.options.complet&&boucle.vue.pleinEcran!=boucle.options.profil.pleinEcran)pleinEcran();
        if(test.pilote&&!std::getenv("TRIP_OUVERTURE"))trip::recommencer(trip::courant());
        if(test.cache&&!std::getenv("TRIP_TRACE_DX"))_putenv_s("TRIP_TRACE_DX","1");
        // Certains pilotes prennent plusieurs secondes à préparer les programmes.
        // On continue de servir les messages, y compris si la fenêtre se ferme.
        auto futur=std::async(std::launch::async,[this,dossier=ressources()]{
            const auto com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
            struct Fin{HRESULT r;~Fin(){if(SUCCEEDED(r))CoUninitialize();}} fin{com};
            return std::make_unique<Rendu>(hwnd,dossier);
        });
        while(futur.wait_for(std::chrono::milliseconds(8))!=std::future_status::ready)messages();
        auto rendu=futur.get();
        if(quitter)return 0;
        pret=true;
        if(test.cache) {
            if(test.titre){
                // Même horloge que le contrôle d'accueil Metal. Aucune écriture de profil.
                boucle.accueil();
                for(int i=0;i<3;++i){
                    boucle.avancer(1./60.,test.scenario);
                    if(i==2)rendu->capturer(test.dossier/L"titre.png");
                    image(*rendu,2.);messages();if(quitter)return 2;
                }
                return boucle.vue.ecran==E::Titre?0:2;
            }
            if(test.photos)poses(boucle,test.poses,[&](auto nom,imagetrip::Panneau panneau){
                rendu->capturer(test.dossier/nom);
                image(*rendu,2.,panneau==imagetrip::Panneau::Plat);
                messages();
            },[&]{
                image(*rendu,2.);
                messages();
            });
            else for(int i=0;i<test.images;++i) {
                boucle.avancer(1./60.,test.scenario);
                if(i==test.images-1&&!test.dossier.empty())rendu->capturer(test.dossier/L"pilote.png");
                image(*rendu,1.);messages();if(quitter)return 2;
            }
            if(!test.photos&&!test.dossier.empty()){
                const auto& e=boucle.jeu.etat();
                std::ofstream trace(test.dossier/L"pilote.txt");
                trace.precision(17);trace<<e.Tick<<' '<<e.Travel<<' '<<e.Ball.X<<' '<<e.Ball.Y<<' '<<e.BallDepth<<'\n';
                if(!trace)return 3;
            }
            return 0;
        }
        actif=GetForegroundWindow()==hwnd;
        if(!actif)boucle.pauser();
        auto dernier=Horloge::now();
        while(!quitter) {
            messages();if(quitter)break;
            pad();
            if(IsIconic(hwnd)||!actif){
                boucle.vue.attenteTitre=0;
                if(audio)son::ambiance(false,false,boucle.jeu.etat().Lives);
                MsgWaitForMultipleObjects(0,nullptr,FALSE,40,QS_ALLINPUT);
                tempsCoupe=true;continue;
            }
            if(!charge&&boucle.vue.avertissement!=avertissement::AvantDeJouer){
                charge=true;audio=son::ouvrir();
                if(audio)boucle.appliquer();
                tempsCoupe=true;
            }
            const auto maintenant=Horloge::now();
            const double dt=std::exchange(tempsCoupe,false)?0.:std::chrono::duration<double>(maintenant-dernier).count();
            dernier=maintenant;
            boucle.avancer(dt);
            image(*rendu,std::max(1.,double(GetDpiForWindow(hwnd))/96.));
        }
        return 0;
    }
};
} // namespace tripwin

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const auto com=RoInitialize(RO_INIT_MULTITHREADED);
    struct Fin{HRESULT r;~Fin(){if(SUCCEEDED(r))RoUninitialize();}} fin{com};
    int n=0;
    auto args=CommandLineToArgvW(GetCommandLineW(),&n);
    if(!args)return 1;
    struct Liberation{wchar_t** p;~Liberation(){LocalFree(p);}} liberation{args};
    try {
        const tripwin::Essai test(n,args);
        auto app=std::make_unique<tripwin::Application>();
        return app->executer(instance,test);
    } catch(const std::exception& e) {
        OutputDebugStringW(tripwin::unicode(e.what()).c_str());
        if(n==1)MessageBoxW(nullptr,tripwin::unicode(e.what()).c_str(),L"" TRIP_NOM,MB_OK|MB_ICONERROR);
        else std::fprintf(stderr,TRIP_NOM " : %s\n",e.what());
        return 1;
    }
}
