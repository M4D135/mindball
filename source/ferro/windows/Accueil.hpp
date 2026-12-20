#pragma once
#include <windows.h>
#include <gdiplus.h>
#undef interface // Le SDK COM le définit ; son::interface est une fonction C++.

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>

#include "../RouteVoyage.hpp"
#include <optional>

namespace win {
enum class CibleAccueil { Aucune, Voyage, Infini, Nouveau, Aide, Options, Demo };
class ImagePont {
    ULONG_PTR session=0;
    std::unique_ptr<Gdiplus::Image> photo;
public:
    ImagePont()=default;
    ImagePont(const ImagePont&)=delete;
    ImagePont& operator=(const ImagePont&)=delete;
    ~ImagePont(){photo.reset();if(session)Gdiplus::GdiplusShutdown(session);}
    void ouvrir(const std::filesystem::path& fichier){
        Gdiplus::GdiplusStartupInput config;
        if(!session&&Gdiplus::GdiplusStartup(&session,&config,nullptr)!=Gdiplus::Ok)return;
        auto originale=std::make_unique<Gdiplus::Image>(fichier.c_str());
        if(originale->GetLastStatus()==Gdiplus::Ok&&originale->GetWidth()>0&&originale->GetHeight()>0)
            photo=std::move(originale);
    }
    Gdiplus::Image* image()const{return photo.get();}
};
struct Accueil {
    int w,h;
    bool reprise,infiniChoisi,avertissement;
    CibleAccueil focus=CibleAccueil::Aucune;
    int langue=0;
    std::wstring version;
    std::optional<routevoyage::Action> route;
    bool secondaire=false;
    const wchar_t* libelleSecondaire=nullptr;
    bool deuxRoutes()const{return !route?reprise:secondaire;}
    const wchar_t* tr(const wchar_t* fr,const wchar_t* en,const wchar_t* es)const{return langue==1?en:langue==2?es:fr;}
    bool vertical() const {return h>w;}
    struct Rect {
        float x,y,w,h;
        bool contient(float a,float b)const{return a>=x&&a<x+w&&b>=y&&b<y+h;}
    };
    float sx()const{return w/(vertical()?440.f:1280.f);}
    float sy()const{return h/(vertical()?956.f:720.f);}
    float marge()const{return vertical()?24.f:42.f;}
    Rect panneau()const{return vertical()?Rect{24,175,392,244}:Rect{543,97,695,473};}
    Rect photo()const{auto p=panneau();return {p.x+5,p.y+7,p.w-10,p.h-14};}
    float coin()const{return vertical()?20.f:38.f;}
    // Même recadrage cover que le pupitre Metal, centre vertical 0,49.
    Rect recadrage(float largeur,float hauteur)const{
        const auto p=photo();
        const float iw=p.w*sx(),ih=p.h*sy(),k=std::max(iw/largeur,ih/hauteur);
        return {p.x*sx()+(iw-largeur*k)*.5f,p.y*sy()+ih*.5f-hauteur*k*.49f,largeur*k,hauteur*k};
    }
    Rect carte(bool infini)const{return vertical()?Rect{24,476+(infini?149.f:0.f),392,134}:
        Rect{42,273+(infini?144.f:0.f),461,130};}
    Rect action(bool infini)const{
        const auto r=carte(infini);
        return {r.x+(vertical()?71.f:82.f),r.y+r.h-38,!infini&&deuxRoutes()?147.f:188.f,28};
    }
    Rect nouveau()const{
        const auto r=carte(false),a=action(false);
        const auto x=a.x+a.w+10;
        return {x,a.y,r.x+r.w-14-x,28};
    }
    Rect demo()const{return vertical()?Rect{33,783,177,68}:Rect{51,612,269,44};}
    Rect aide()const{return vertical()?Rect{219,783,80,68}:Rect{329,612,126,44};}
    Rect options()const{return vertical()?Rect{308,783,90,68}:Rect{464,612,143,44};}
    CibleAccueil cible(int x,int y)const{
        if(sx()<=0||sy()<=0)return CibleAccueil::Aucune;
        const float a=x/sx(),b=y/sy();
        if(deuxRoutes()&&nouveau().contient(a,b))return CibleAccueil::Nouveau;
        if(carte(false).contient(a,b))return CibleAccueil::Voyage;
        if(carte(true).contient(a,b))return CibleAccueil::Infini;
        if(aide().contient(a,b))return CibleAccueil::Aide;
        if(options().contient(a,b))return CibleAccueil::Options;
        if(demo().contient(a,b))return CibleAccueil::Demo;
        return CibleAccueil::Aucune;
    }
    void dessiner(HDC dc,int sas,Gdiplus::Image* image)const{
        if(sx()<=0||sy()<=0)return;
        const bool v=vertical();
        const float W=v?440.f:1280.f,H=v?956.f:720.f,m=marge();
        constexpr COLORREF nuit=RGB(8,15,23),acier=RGB(30,46,61),rail=RGB(63,92,111),
          encre=RGB(232,246,254),calme=RGB(168,194,207),cyan=RGB(83,232,218),
          ambre=RGB(255,168,97),ombre=RGB(12,21,32);
        auto X=[&](float x){return int(std::lround(x*sx()));};
        auto Y=[&](float y){return int(std::lround(y*sy()));};
        auto boite=[&](Rect r,COLORREF couleur){
            RECT rr{X(r.x),Y(r.y),X(r.x+r.w),Y(r.y+r.h)};
            const auto b=CreateSolidBrush(couleur);FillRect(dc,&rr,b);DeleteObject(b);
        };
        auto cadre=[&](Rect r,COLORREF couleur,COLORREF bord,int ep=1){
            boite(r,bord);boite({r.x+ep,r.y+ep,r.w-2*ep,r.h-2*ep},couleur);
        };
        auto ligne=[&](float x,float y,float a,float b,COLORREF c,int ep=1){
            const auto p=CreatePen(PS_SOLID,std::max(1,int(sy()*ep)),c);
            const auto old=SelectObject(dc,p);MoveToEx(dc,X(x),Y(y),nullptr);LineTo(dc,X(a),Y(b));
            SelectObject(dc,old);DeleteObject(p);
        };
        auto texte=[&](Rect r,const wchar_t* t,int taille,COLORREF couleur,bool fort,bool centre=false){
            RECT rr{X(r.x),Y(r.y),X(r.x+r.w),Y(r.y+r.h)};
            // Un client portrait raccourci ne doit pas rapetisser les
            // petites lettres autant que ses panneaux. Ajuster à la boîte
            // et au vrai texte, surtout pour les traductions longues.
            const float echelle=v&&taille<=19?std::min(sx(),std::max(.82f,sy())):std::min(sx(),sy());
            const int pixel=std::max(1,std::min(int(std::lround(echelle*taille)),int(rr.bottom-rr.top-2)));
            const auto creer=[&](int size){
                return CreateFontW(-size,0,0,0,fort?FW_BOLD:FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Segoe UI");
            };
            auto police=creer(pixel);
            const auto old=SelectObject(dc,police);
            SIZE mesure{};
            GetTextExtentPoint32W(dc,t,lstrlenW(t),&mesure);
            if(mesure.cx>rr.right-rr.left&&mesure.cx>0){
                const auto ajustee=creer(std::max(1,int(pixel*(rr.right-rr.left)/mesure.cx)));
                SelectObject(dc,ajustee);DeleteObject(police);police=ajustee;
            }
            SetTextColor(dc,couleur);SetBkMode(dc,TRANSPARENT);
            DrawTextW(dc,t,-1,&rr,DT_SINGLELINE|DT_NOPREFIX|DT_VCENTER|DT_END_ELLIPSIS|(centre?DT_CENTER:DT_LEFT));
            SelectObject(dc,old);DeleteObject(police);
        };
        using namespace Gdiplus;
        {
            Graphics g(dc);
            LinearGradientBrush fond(PointF(0,0),PointF(float(w),float(h)),
                Color(255,29,44,59),Color(255,8,15,23));
            g.FillRectangle(&fond,0,0,w,h);
        }
        const auto p=panneau();const auto k=coin();
        const POINT plate[]={{X(p.x+k),Y(p.y)},{X(p.x+p.w),Y(p.y)},
            {X(p.x+p.w-k),Y(p.y+p.h)},{X(p.x),Y(p.y+p.h)}};
        auto polygone=[&](const POINT* points,int n,COLORREF couleur){
            const auto b=CreateSolidBrush(couleur);
            const auto br=SelectObject(dc,b),pen=SelectObject(dc,GetStockObject(NULL_PEN));
            Polygon(dc,points,n);
            SelectObject(dc,pen);SelectObject(dc,br);DeleteObject(b);
        };
        polygone(plate,4,acier);
        const POINT fenetre[]={{X(p.x+k+6),Y(p.y+7)},{X(p.x+p.w-9),Y(p.y+7)},
            {X(p.x+p.w-k-6),Y(p.y+p.h-7)},{X(p.x+9),Y(p.y+p.h-7)}};
        polygone(fenetre,4,ombre);
        if(image){
            Graphics g(dc);
            g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            g.SetPixelOffsetMode(PixelOffsetModeHalf);
            GraphicsPath masque;
            PointF contour[4];
            for(int i=0;i<4;++i)contour[i]=PointF(float(fenetre[i].x),float(fenetre[i].y));
            masque.AddPolygon(contour,4);g.SetClip(&masque);
            const auto r=recadrage(float(image->GetWidth()),float(image->GetHeight()));
            g.DrawImage(image,RectF(r.x,r.y,r.w,r.h));
        }else{
            // Repli filaire dans le même masque, sans ressource de vitrine.
            HRGN masque=CreatePolygonRgn(fenetre,4,WINDING);
            const auto sauvegarde=SaveDC(dc);SelectClipRgn(dc,masque);
            const float cx=p.x+p.w*.54f,cy=p.y+p.h*.53f;
            for(float t:{.05f,.28f,.49f,.65f,.78f,.86f,.92f,.96f,.99f}){
                const auto a=std::lerp(p.x,cx,t),b=std::lerp(p.x+p.w,cx,t);
                const auto haut=std::lerp(p.y,cy,t),sol=std::lerp(p.y+p.h,cy,t);
                ligne(a,sol,a,haut,cyan);ligne(a,haut,b,haut,cyan);
                ligne(b,haut,b,sol,ambre);ligne(a,sol,b,sol,ambre);
            }
            RestoreDC(dc,sauvegarde);DeleteObject(masque);
        }
        ligne(p.x+9,p.y+p.h-7,p.x+k+6,p.y+7,rail,2);
        ligne(p.x+k+6,p.y+7,p.x+p.w-9,p.y+7,rail);
        for(int i=0;i<5;++i){
            boite({p.x+k+10+8*i,p.y-5,4,2},cyan);
            boite({p.x+p.w-k-10-8*i,p.y+p.h+3,4,2},ambre);
        }
        boite({0,0,W,64},ombre);
        ligne(m,64,W-m,64,rail);
        boite({m,22,25,4},cyan);boite({m+29,22,6,4},ambre);
#ifdef RICOCHEY_CANDIDAT_VOYAGE
        texte({m,27,105,24},L"VOYAGE C1",v?13:14,ambre,true);
#else
        texte({m,27,105,24},L"FERRO   /   R-01",v?13:14,calme,true);
#endif
        const auto plaque=version.empty()?std::wstring{}:tr(L"VERSION ",L"VERSION ",L"VERSIÓN ")+version;
        texte({v?151.f:540.f,17,v?198.f:336.f,30},plaque.c_str(),v?13:15,calme,true,true);
        texte({m-2,v?78.f:105.f,v?398.f:495.f,v?71.f:93.f},L"RICOCHEY",v?53:69,encre,true);
        boite({m,v?151.f:200.f,33,3},cyan);boite({m+37,v?151.f:200.f,12,3},ambre);
        const float dest=v?442.f:239.f;
        texte({m,dest,250,27},tr(L"DESTINATIONS",L"DESTINATIONS",L"DESTINOS"),v?15:16,calme,true);
        const auto premier=carte(false),dernier=carte(true);
        cadre({premier.x-8,premier.y-7,premier.w+16,dernier.y+dernier.h-premier.y+14},acier,rail);
        auto focusActif=[&](Rect r,CibleAccueil c){
            if(focus!=c)return;
            ligne(r.x,r.y,r.x+r.w,r.y,encre,2);ligne(r.x+r.w,r.y,r.x+r.w,r.y+r.h,encre,2);
            ligne(r.x+r.w,r.y+r.h,r.x,r.y+r.h,encre,2);ligne(r.x,r.y+r.h,r.x,r.y,encre,2);
        };
        for(bool infini:{false,true}){
            const auto r=carte(infini);const bool choisie=infini==infiniChoisi,relire=!infini&&reprise;
            const auto accent=infini?cyan:ambre;
            cadre(r,choisie?(infini?RGB(15,35,42):RGB(37,27,25)):ombre,choisie?accent:rail,choisie?2:1);
            boite({r.x,r.y,5,r.h},choisie?accent:rail);
            const float band=v?57.f:68.f,txt=r.x+band+14.f;
            ligne(r.x+band,r.y+12,r.x+band,r.y+r.h-12,rail);
            texte({r.x+7,r.y+13,band-11,19},infini?L"02":L"01",14,accent,true,true);
            const float px=r.x+band*.54f,py=r.y+r.h*.60f;
            if(infini){
                const float d[][2]={{-14,0},{-8,-6},{-3,-5},{4,5},{9,6},{14,0},{9,-6},{4,-5},{-3,5},{-8,6},{-14,0}};
                for(int i=1;i<11;++i)ligne(px+d[i-1][0],py+d[i-1][1],px+d[i][0],py+d[i][1],accent,2);
            }else{
                cadre({px-14,py-12,28,24},ombre,accent);
                cadre({px-8,py-7,16,14},ombre,calme);boite({px-2,py-1,4,2},accent);
            }
            texte({txt,r.y+5,r.x+r.w-txt-11,44},infini?tr(L"Infini",L"Endless",L"Infinito"):tr(L"Voyage",L"Journey",L"Viaje"),v?31:35,encre,true);
            const auto relance=std::wstring(tr(L"Reprise au sas ",L"Resume at airlock ",L"Continuar en esclusa "))+std::to_wstring(sas)+L" / 160";
            texte({txt,r.y+48,r.x+r.w-txt-11,27},infini?tr(L"Parcours sans fin, généré à chaque vol",L"A new endless route on each flight",L"Ruta sin fin, distinta en cada vuelo"):
                relire?relance.c_str():tr(L"Campagne · 160 sections · 3 boss",L"Campaign · 160 stages · 3 bosses",L"Campaña · 160 tramos · 3 jefes"),v?14:15,calme,false);
            const auto btn=action(infini);
            cadre(btn,choisie?accent:acier,choisie?accent:rail);
            texte(btn,infini?tr(L"DÉCOLLER",L"TAKE OFF",L"DESPEGAR"):route==routevoyage::Action::Aucune?
                 tr(L"INDISPONIBLE",L"UNAVAILABLE",L"NO DISPONIBLE"):route==routevoyage::Action::RecommencerCapsules?
                 tr(L"RECOMMENCER",L"RESTART",L"REINICIAR"):relire?
                 tr(L"REPRENDRE",L"CONTINUE",L"CONTINUAR"):tr(L"COMMENCER",L"BEGIN",L"EMPEZAR"),v?14:15,choisie?nuit:encre,true,true);
            if(!infini&&deuxRoutes()){
                const auto autre=nouveau();cadre(autre,acier,rail);
                texte(autre,libelleSecondaire?libelleSecondaire:tr(L"NOUVEAU",L"NEW RUN",L"NUEVA"),v?13:14,encre,true,true);focusActif(autre,CibleAccueil::Nouveau);
            }
            focusActif(r,infini?CibleAccueil::Infini:CibleAccueil::Voyage);
        }
        cadre({m,v?774.f:603.f,W-2*m,v?87.f:62.f},acier,rail);
        const auto d=demo();cadre(d,ombre,rail);
        const POINT picto[]={{X(d.x+14),Y(d.y+d.h*.5f-6)},{X(d.x+24),Y(d.y+d.h*.5f)},{X(d.x+14),Y(d.y+d.h*.5f+6)}};
        polygone(picto,3,ambre);
        texte({d.x+35,d.y+(v?6.f:2.f),d.w-40,v?33.f:23.f},tr(L"Démo",L"Demo",L"Demo"),v?19:16,encre,true);
        texte({d.x+35,d.y+(v?35.f:24.f),d.w-40,20},tr(L"Vol automatique",L"Autopilot",L"Vuelo automático"),v?13:12,calme,false);
        focusActif(d,CibleAccueil::Demo);
        auto bouton=[&](Rect r,const wchar_t* t,CibleAccueil c){cadre(r,ombre,rail);texte(r,t,v?15:16,encre,true,true);focusActif(r,c);};
        bouton(aide(),tr(L"Aide",L"Help",L"Ayuda"),CibleAccueil::Aide);
        bouton(options(),tr(L"Options",L"Options",L"Opciones"),CibleAccueil::Options);
        texte({m,v?879.f:678.f,W-2*m,24},tr(L"TAB / CROIX : CHOISIR   ·   ENTRÉE / A : OUVRIR",
               L"TAB / D-PAD: SELECT   ·   ENTER / A: OPEN",L"TAB / CRUCETA: ELEGIR   ·   INTRO / A: ABRIR"),v?11:12,calme,true);
        if(avertissement)texte({m,v?915.f:699.f,W-2*m,21},tr(L"Sauvegarde Voyage indisponible",
               L"Journey save unavailable",L"Guardado de viaje no disponible"),v?13:12,ambre,true);
    }
};
}
