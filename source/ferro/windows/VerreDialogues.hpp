#pragma once
#include "Cockpit.hpp"
#include "Manette.hpp"
#include "JournalGel.hpp"
#include <span>
#include <gdiplus.h>
#undef interface
#include <filesystem>
#include <memory>
#include <cwchar>
#include <fstream>
#include <vector>

// Boîtes secondaires du pont. La même composition sert aux vraies commandes
// Win32 et à la recette hors écran. Aucun pixel du bureau n'est lu.
namespace win::verre {
struct LiaisonPad {
    XInput* manette=nullptr;
    EvenementsPad* jeu=nullptr;
};
struct Panneau {
    static constexpr int Largeur=448, Texte=40, Reglage=70, Langue=73;
    struct Zone {
        int id,x,y,w,h;
        const wchar_t* nom;
        bool selection=false;
    };
    LangueAide langue;
    bool confort;
    Gdiplus::Image* pont;
    const wchar_t* titre;
    int hauteur,defaut;
    std::vector<Zone> zones;
    float echelle=1.f;
    LiaisonPad entree{};
    EvenementsPad navigation;
    std::span<const WORD> sequenceTest{};
    size_t indexTest=0;
    static constexpr UINT_PTR minuteur=71;
    void sonder(HWND f){
        DWORD id=XUSER_MAX_COUNT;
        XINPUT_GAMEPAD etat{};
        const bool test=!sequenceTest.empty();
        if(test){
            if(indexTest>=sequenceTest.size()){EndDialog(f,-2);return;}
            etat.wButtons=sequenceTest[indexTest++];id=0;
        }else if(entree.manette)etat=entree.manette->echantillon(id);
        const auto geste=navigation.actualiser(etat,id,test||(GetForegroundWindow()==f&&!IsIconic(f)));
        if(!geste.disponible)return;
        if(geste.nouveauB){EndDialog(f,IDCANCEL);return;}
        HWND focus=GetFocus();
        if(!focus||GetParent(focus)!=f)focus=GetDlgItem(f,defaut);
        if(geste.direction){
            if(const auto suivant=GetNextDlgTabItem(f,focus,geste.direction<0))
                SendMessageW(f,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(suivant),TRUE);
        }else if(geste.nouveauA&&focus)SendMessageW(focus,BM_CLICK,0,0);
    }
    // Une seule réduction par dialogue, y compris si le focus circule.
    static std::unique_ptr<Gdiplus::Bitmap> diffuser(Gdiplus::Image* photo,bool opaque){
        if(!photo||opaque)return {};
        auto resultat=std::make_unique<Gdiplus::Bitmap>(18,12,PixelFormat32bppRGB);
        Gdiplus::Graphics petit(resultat.get());
        petit.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        if(petit.DrawImage(photo,0,0,18,12)!=Gdiplus::Ok)return {};
        return resultat;
    }
    std::unique_ptr<Gdiplus::Bitmap> miniature=diffuser(pont,confort);
    const Zone* trouver(int id)const{
        for(auto& z:zones)if(z.id==id)return &z;
        return nullptr;
    }
    static void arrondi(Gdiplus::GraphicsPath& p,float x,float y,float w,float h,float r){
        const float d=r*2.f;
        p.AddArc(x,y,d,d,180.f,90.f);p.AddArc(x+w-d,y,d,d,270.f,90.f);
        p.AddArc(x+w-d,y+h-d,d,d,0.f,90.f);p.AddArc(x,y+h-d,d,d,90.f,90.f);
        p.CloseFigure();
    }
    static void mot(Gdiplus::Graphics& g,const wchar_t* texte,Gdiplus::RectF r,float taille,
                    Gdiplus::Color teinte,bool gras,bool centre=false,bool lignes=false){
        using namespace Gdiplus;
        Font police(L"Segoe UI",taille,gras?FontStyleBold:FontStyleRegular,UnitPixel);
        StringFormat format;
        format.SetLineAlignment(StringAlignmentCenter);
        format.SetAlignment(centre?StringAlignmentCenter:StringAlignmentNear);
        if(!lignes)format.SetFormatFlags(StringFormatFlagsNoWrap);
        SolidBrush encre(teinte);
        g.DrawString(texte,-1,&police,r,&format,&encre);
    }
    void preparer(Gdiplus::Graphics& g)const{
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        g.ScaleTransform(echelle,echelle);
    }
    void fond(Gdiplus::Graphics& g)const{
        using namespace Gdiplus;
        const float h=float(hauteur);
        GraphicsPath vitre;
        arrondi(vitre,.8f,.8f,Largeur-1.6f,h-1.6f,25.f);
        const auto initial=g.Save();
        g.SetClip(&vitre);
        // Une miniature du décor du pont diffuse ses couleurs sous le verre.
        // Le fond opaque Confort fonctionne aussi sans image.
        g.Clear(Color(255,10,23,37));
        if(miniature){
            g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
            g.DrawImage(miniature.get(),RectF(-42.f,-38.f,Largeur+84.f,h+76.f));
        }
        LinearGradientBrush bleu(PointF(0.f,0.f),PointF(120.f,h),
            Color(confort?255:208,20,45,65),Color(confort?255:233,6,16,30));
        g.FillPath(&bleu,&vitre);
        if(!confort){
            LinearGradientBrush reflet(PointF(0,0),PointF(448,h),Color(54,169,246,255),Color(0,122,165,233));
            g.FillPath(&reflet,&vitre);
        }
        LinearGradientBrush bord(PointF(0,0),PointF(156,h),Color(225,224,255,255),Color(85,109,198,217));
        Pen fin(&bord,1.3f);
        g.DrawPath(&fin,&vitre);
        const Color jade(255,117,242,225),ambre(255,255,182,117),blanc(255,244,251,255);
        const auto accent=defaut==IDNO?ambre:jade;
        SolidBrush point(accent);
        g.FillEllipse(&point,28,28,7,7);
        mot(g,L"RICOCHEY",RectF(40,20,260,22),12,accent,true);
        mot(g,titre,RectF(26,42,397,42),27,blanc,true);
        g.Restore(initial);
    }
    void element(Gdiplus::Graphics& g,const Zone& z,bool focus,bool presse)const{
        using namespace Gdiplus;
        const float x=float(z.x),y=float(z.y),w=float(z.w),h=float(z.h);
        if(z.id==Texte){
            mot(g,z.nom,RectF(x,y,w,h),15.5f,Color(255,220,236,247),false,false,true);
            return;
        }
        const bool param=z.id>=Reglage&&z.id<Langue;
        const bool langueChoisie=z.id>=Langue&&z.selection;
        const bool fort=z.id==IDOK||z.id==IDNO||langueChoisie;
        GraphicsPath capsule;
        arrondi(capsule,x+2.f,y+2.f,w-4.f,h-4.f,param?13.f:(h-4.f)*.5f);
        LinearGradientBrush matiere(PointF(x,y),PointF(x,y+h),
            fort?Color(255,158,247,233):Color(200,62,92,115),
            fort?Color(255,86,206,199):Color(195,22,44,65));
        g.FillPath(&matiere,&capsule);
        if(presse){SolidBrush ombre(Color(54,0,9,24));g.FillPath(&ombre,&capsule);}
        LinearGradientBrush bord(PointF(x,y),PointF(x,y+h),
            Color(185,221,254,255),Color(64,148,220,231));
        Pen contour(&bord,1.f);
        g.DrawPath(&contour,&capsule);
        if(focus){
            GraphicsPath halo;
            arrondi(halo,x+.9f,y+.9f,w-1.8f,h-1.8f,param?14.f:(h-1.8f)*.5f);
            Pen anneau(Color(255,241,253,255),1.6f);
            g.DrawPath(&anneau,&halo);
        }
        if(param){
            GraphicsPath rail;
            arrondi(rail,x+w-58,y+h/2-10,40,20,10);
            SolidBrush piste(z.selection?Color(255,88,225,199):Color(255,14,30,46));
            g.FillPath(&piste,&rail);
            Pen lisere(Color(160,189,233,247),1.f);g.DrawPath(&lisere,&rail);
            SolidBrush bille(z.selection?Color(255,8,43,50):Color(255,202,223,237));
            g.FillEllipse(&bille,x+w-(z.selection?35.f:55.f),y+h/2-7.f,14.f,14.f);
        }
        mot(g,z.nom,param?RectF(x+16,y,w-81,h):RectF(x+6,y,w-12,h),14.5f,
            fort?Color(255,6,39,47):Color(255,237,248,255),true,!param);
    }
    // Boutons Win32 natifs avec noms accessibles, navigation par Tab et
    // activation par Espace. Les confirmations conservent IDNO par défaut.
    static INT_PTR CALLBACK procedure(HWND f,UINT msg,WPARAM wp,LPARAM lp){
        auto* p=reinterpret_cast<Panneau*>(GetWindowLongPtrW(f,DWLP_USER));
        if(msg==WM_INITDIALOG){
            p=reinterpret_cast<Panneau*>(lp);
            SetWindowLongPtrW(f,DWLP_USER,lp);
            SetWindowTextW(f,p->titre);
            const auto dc=GetDC(f);
            const float facteur=dc?GetDeviceCaps(dc,LOGPIXELSX)/96.f:1.f;
            if(dc)ReleaseDC(f,dc);
            RECT parent{},zone{};
            GetWindowRect(GetWindow(f,GW_OWNER),&parent);
            MONITORINFO m{sizeof(m)};
            if(GetMonitorInfoW(MonitorFromRect(&parent,MONITOR_DEFAULTTONEAREST),&m))zone=m.rcWork;
            else SystemParametersInfoW(SPI_GETWORKAREA,0,&zone,0);
            if(zone.right-zone.left<64||zone.bottom-zone.top<64){EndDialog(f,IDCANCEL);return TRUE;}
            p->echelle=std::min({facteur,(zone.right-zone.left-8.f)/Largeur,(zone.bottom-zone.top-8.f)/p->hauteur});
            const auto px=[&](int a){return int(std::lround(a*p->echelle));};
            const int w=px(Largeur),h=px(p->hauteur);
            const auto x=std::clamp<LONG>((parent.left+parent.right-w)/2,zone.left,zone.right-w);
            const auto y=std::clamp<LONG>((parent.top+parent.bottom-h)/2,zone.top,zone.bottom-h);
            SetWindowPos(f,nullptr,x,y,w,h,SWP_NOACTIVATE|SWP_NOZORDER);
            if(auto r=CreateRoundRectRgn(0,0,w+1,h+1,px(50),px(50)))
                if(!SetWindowRgn(f,r,TRUE))DeleteObject(r);
            for(const auto& z:p->zones){
                const bool texte=z.id==Texte;
                wchar_t libelle[192]{};
                const auto nom=z.id>=Reglage?libelle:z.nom;
                if(z.id>=Reglage){
                    const auto etat=z.id>=Langue?(z.selection?traduire(p->langue,L"Sélectionné",L"Selected",L"Seleccionado"):L""):
                        (z.selection?traduire(p->langue,L"Activé",L"On",L"Activado"):
                                    traduire(p->langue,L"Désactivé",L"Off",L"Desactivado"));
                    std::swprintf(libelle,std::size(libelle),L"%ls%ls%ls",z.nom,*etat?L" · ":L"",etat);
                }
                auto enfant=CreateWindowExW(0,texte?L"STATIC":L"BUTTON",nom,WS_CHILD|WS_VISIBLE|
                    (texte?SS_OWNERDRAW:WS_TABSTOP|BS_OWNERDRAW),px(z.x),px(z.y),px(z.w),px(z.h),
                    f,reinterpret_cast<HMENU>(INT_PTR(z.id)),GetModuleHandleW(nullptr),nullptr);
                if(!enfant){EndDialog(f,IDCANCEL);return TRUE;}
            }
            // La boucle modale remplace temporairement celle du jeu.
            if((p->entree.manette||!p->sequenceTest.empty())&&!SetTimer(f,minuteur,16,nullptr)){
                EndDialog(f,IDCANCEL);return TRUE;
            }
            SetFocus(GetDlgItem(f,p->defaut));
            return FALSE;
        }
        if(!p)return FALSE;
        if(msg==WM_TIMER&&wp==minuteur){p->sonder(f);return TRUE;}
        if(msg==WM_DESTROY)KillTimer(f,minuteur);
        if(msg==WM_ERASEBKGND)return TRUE;
        if(msg==WM_PAINT){
            PAINTSTRUCT ps{};
            HDC dc=BeginPaint(f,&ps);
            if(dc){Gdiplus::Graphics g(dc);p->preparer(g);p->fond(g);}
            EndPaint(f,&ps);
            return TRUE;
        }
        if(msg==WM_DRAWITEM){
            const auto* dessin=reinterpret_cast<DRAWITEMSTRUCT*>(lp);
            if(auto z=p->trouver(int(dessin->CtlID))){
                Gdiplus::Graphics g(dessin->hDC);
                p->preparer(g);g.TranslateTransform(-float(z->x),-float(z->y));
                p->fond(g);p->element(g,*z,(dessin->itemState&ODS_FOCUS)!=0,(dessin->itemState&ODS_SELECTED)!=0);
                return TRUE;
            }
        }
        if(msg==WM_CLOSE){EndDialog(f,IDCANCEL);return TRUE;}
        if(msg==WM_COMMAND&&HIWORD(wp)==BN_CLICKED){
            int id=LOWORD(wp);
            if(id==IDOK&&!p->trouver(IDOK)){
                const auto focus=GetFocus();
                id=GetParent(focus)==f?GetDlgCtrlID(focus):p->defaut;
            }
            if(id==IDCANCEL||(id!=Texte&&p->trouver(id))){EndDialog(f,id);return TRUE;}
        }
        return FALSE;
    }
    int ouvrir(HWND parent){
        struct alignas(DWORD) Modele { DLGTEMPLATE entete; WORD menu,classe,titre; };
        Modele modele{};
        modele.entete.style=WS_POPUP|WS_CLIPCHILDREN;
        modele.entete.cx=Largeur;modele.entete.cy=short(hauteur);
        gel::Zone dialogue(gel::Phase::dialogue);
        const auto choix=int(DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&modele.entete,parent,
                                           procedure,reinterpret_cast<LPARAM>(this)));
        // La première lecture au retour absorbe les boutons encore enfoncés.
        if(entree.jeu)*entree.jeu=EvenementsPad{};
        return choix;
    }
    bool capturer(const std::filesystem::path& fichier)const{
        const DWORD taille=Largeur*hauteur*4;
        std::vector<BYTE> pixels(taille);
        {
            Gdiplus::Bitmap b(Largeur,hauteur,Largeur*4,PixelFormat32bppRGB,pixels.data());
            Gdiplus::Graphics g(&b);
            preparer(g);fond(g);
            for(const auto& z:zones)element(g,z,z.id==defaut,false);
        }
        BITMAPINFOHEADER i{};
        i.biSize=sizeof(i);i.biWidth=Largeur;i.biHeight=-hauteur;i.biPlanes=1;i.biBitCount=32;
        BITMAPFILEHEADER entete{};
        entete.bfType=0x4d42;entete.bfOffBits=sizeof(entete)+sizeof(i);entete.bfSize=entete.bfOffBits+taille;
        std::ofstream out(fichier,std::ios::binary);
        out.write(reinterpret_cast<const char*>(&entete),sizeof(entete));
        out.write(reinterpret_cast<const char*>(&i),sizeof(i));
        out.write(reinterpret_cast<const char*>(pixels.data()),taille);
        return bool(out)&&std::any_of(pixels.begin(),pixels.end(),[](BYTE v){return v>230;});
    }
};
struct Boites {
    LangueAide langue;
    bool confort;
    Gdiplus::Image* pont;
    LiaisonPad entree{};
    const wchar_t* tr(const wchar_t* fr,const wchar_t* en,const wchar_t* es)const{
        return traduire(langue,fr,en,es);
    }
    Panneau avis(const wchar_t* texte,const wchar_t* titre,bool question=false,bool aide=false)const{
        const int h=aide?314:256;
        Panneau p{langue,confort,pont,titre,h,question?IDNO:IDOK,{}};
        p.zones.push_back({Panneau::Texte,26,84,396,h-171,texte});
        if(question){
            p.zones.push_back({IDYES,26,h-70,191,44,tr(L"Oui",L"Yes",L"Sí")});
            p.zones.push_back({IDNO,231,h-70,191,44,tr(L"Non",L"No",L"No")});
        }else p.zones.push_back({IDOK,26,h-70,396,44,tr(L"Fermer",L"Close",L"Cerrar")});
        p.entree=entree;
        return p;
    }
    Panneau aide()const{
        return avis(tr(
            L"Dirige la raquette à la souris.\nClic gauche ou Espace pour lancer et avancer.\nClic droit ou S pour le turbo.\nÉchap pour mettre en pause.\nManette · Croix pour choisir, A pour valider, B pour fermer.",
            L"Move the paddle with the mouse.\nLeft click or Space to serve and move.\nRight click or S to boost.\nEscape to pause.\nGamepad · D-pad to select, A to confirm, B to close.",
            L"Mueve la pala con el ratón.\nClic izquierdo o Espacio para sacar y avanzar.\nClic derecho o S para el turbo.\nEsc para pausar.\nMando · Cruceta para elegir, A para aceptar, B para cerrar."),
            tr(L"Commandes",L"Controls",L"Controles"),false,true);
    }
    Panneau options(bool muet,bool rapide)const{
        Panneau p{langue,confort,pont,tr(L"Options",L"Options",L"Opciones"),411,Panneau::Reglage,{}};
        const int r=Panneau::Reglage,l=Panneau::Langue;
        p.zones={
            {r,26,96,396,43,tr(L"Mode Confort",L"Comfort mode",L"Modo Confort"),confort},
            {r+1,26,143,396,43,tr(L"Couper le son",L"Mute audio",L"Silenciar el sonido"),muet},
            {r+2,26,190,396,43,tr(L"Croisière rapide · 525 cm/s (+5 %)",L"Faster cruise · 525 cm/s (+5%)",L"Crucero rápido · 525 cm/s (+5 %)"),rapide},
            {Panneau::Texte,26,243,396,29,tr(L"Langue de l’accueil et de l’aide",L"Home and help language",L"Idioma del inicio y de la ayuda")},
            {l,26,279,128,40,L"Français",langue==LangueAide::Francais},
            {l+1,160,279,128,40,L"English",langue==LangueAide::Anglais},
            {l+2,294,279,128,40,L"Español",langue==LangueAide::Espagnol},
            {IDCANCEL,26,341,396,44,tr(L"Fermer",L"Close",L"Cerrar")}
        };
        p.entree=entree;
        return p;
    }
    int message(HWND parent,const wchar_t* texte,const wchar_t* titre,UINT style)const{
        return avis(texte,titre,(style&MB_TYPEMASK)==MB_YESNO).ouvrir(parent);
    }
};
}
