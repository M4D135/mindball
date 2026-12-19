#pragma once
#include <windows.h>
#include <gdiplus.h>
#undef interface // Le SDK COM le définit ; son::interface est une fonction C++.

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>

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
    bool vertical() const {return h>w;}
    struct Rect {
        float x,y,w,h;
        bool contient(float a,float b)const{return a>=x&&a<x+w&&b>=y&&b<y+h;}
    };
    float sx()const{return w/(vertical()?440.f:1280.f);}
    float sy()const{return h/(vertical()?956.f:720.f);}
    float marge()const{return vertical()?22.f:47.f;}
    float bas()const{return vertical()?439.f:408.f;}
    Rect photo()const{return vertical()?Rect{0,134,440,290}:Rect{422,33,858,395};}
    // Comme Metal/CoreGraphics : zoom cover, puis centrage vertical à 0,54.
    Rect recadrage(float largeur,float hauteur)const{
        const auto p=photo();
        const float iw=p.w*sx(),ih=p.h*sy(),k=std::max(iw/largeur,ih/hauteur);
        return {p.x*sx()+(iw-largeur*k)*.5f,p.y*sy()+ih*.5f-hauteur*k*.54f,largeur*k,hauteur*k};
    }
    Rect carte(bool infini)const{return vertical()?Rect{22.f,471.f+(infini?126.f:0.f),396,115}:
        Rect{47.f+(infini?602.f:0.f),442,584,147};}
    Rect action(bool infini)const{
        const auto r=carte(infini);
        return {r.x+14,r.y+r.h-40,vertical()?(!infini&&reprise?r.w*.52f:r.w-28):r.w*.48f,32};
    }
    Rect nouveau()const{
        const auto r=carte(false),a=action(false);
        return {r.x+23+a.w,a.y,r.w-37-a.w,32};
    }
    Rect aide()const{return vertical()?Rect{22,811,110,42}:Rect{47,614,130,42};}
    Rect options()const{auto r=aide();r.x+=vertical()?121.f:143.f;return r;}
    Rect demo()const{return vertical()?Rect{22,732,396,61}:Rect{841,607,392,56};}
    CibleAccueil cible(int x,int y)const{
        if(sx()<=0||sy()<=0)return CibleAccueil::Aucune;
        const float a=x/sx(),b=y/sy();
        if(reprise&&nouveau().contient(a,b))return CibleAccueil::Nouveau;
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
        constexpr COLORREF nuit=RGB(13,20,31),acier=RGB(43,57,70),rail=RGB(72,101,121),
            encre=RGB(232,246,254),calme=RGB(200,221,233),cyan=RGB(93,239,239),rose=RGB(237,158,210),
            ambre=RGB(252,204,129),ombre=RGB(24,34,48);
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
            const auto police=CreateFontW(-std::max(1,int(std::min(sx(),sy())*taille)),0,0,0,fort?FW_BOLD:FW_NORMAL,
                FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
                ANTIALIASED_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Segoe UI");
            const auto old=SelectObject(dc,police);SetTextColor(dc,couleur);SetBkMode(dc,TRANSPARENT);
            RECT rr{X(r.x),Y(r.y),X(r.x+r.w),Y(r.y+r.h)};
            DrawTextW(dc,t,-1,&rr,DT_SINGLELINE|DT_NOPREFIX|DT_VCENTER|DT_END_ELLIPSIS|(centre?DT_CENTER:DT_LEFT));
            SelectObject(dc,old);DeleteObject(police);
        };
        boite({0,0,W,H},nuit);
        if(image){
            using namespace Gdiplus;
            Graphics g(dc);
            g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            g.SetPixelOffsetMode(PixelOffsetModeHalf);
            const auto p=photo();const auto r=recadrage(float(image->GetWidth()),float(image->GetHeight()));
            g.SetClip(RectF(p.x*sx(),p.y*sy(),p.w*sx(),p.h*sy()));
            g.DrawImage(image,RectF(r.x,r.y,r.w,r.h));
            g.ResetClip();
            const auto b=bas();
            const RectF voile=v?RectF(0,134*sy(),float(w),118*sy()):RectF(422*sx(),33*sy(),295*sx(),(b-13)*sy());
            LinearGradientBrush ombrage(voile,Color(255,13,20,31),Color(0,13,20,31),
                v?LinearGradientModeVertical:LinearGradientModeHorizontal);
            g.FillRectangle(&ombrage,voile);
            if(!v){
                const PointF bord[]={{(W-140)*sx(),0},{float(w),0},{float(w),b*sy()},{(W-64)*sx(),b*sy()}};
                LinearGradientBrush cadrePhoto(PointF((W-140)*sx(),0),PointF(float(w),0),
                    Color(255,44,58,71),Color(255,13,20,31));
                g.FillPolygon(&cadrePhoto,bord,4);
            }
            const RectF pupitre(0,b*sy(),float(w),(H-b)*sy());
            LinearGradientBrush fond(pupitre,Color(255,43,57,70),Color(255,13,20,31),LinearGradientModeVertical);
            g.FillRectangle(&fond,pupitre);
        }else{
            // Le jeu reste navigable si la ressource a été déplacée.
            const auto p=photo();cadre(p,acier,rail);
            const float cx=p.x+p.w*.63f,cy=p.y+p.h*.58f;
            for(float t:{.05f,.28f,.49f,.65f,.78f,.86f,.92f,.96f,.99f}){
                const auto a=std::lerp(p.x,cx,t),b=std::lerp(p.x+p.w,cx,t),haut=std::lerp(p.y,cy,t),sol=std::lerp(p.y+p.h,cy,t);
                ligne(a,sol,a,haut,cyan);ligne(a,haut,b,haut,cyan);
                ligne(b,haut,b,sol,rose);ligne(a,sol,b,sol,rose);
            }
            boite({0,bas(),W,H-bas()},acier);
        }
        boite({0,0,W,v?46.f:66.f},ombre);
        ligne(0,v?46.f:66.f,W,v?46.f:66.f,rail);
        boite({m,v?14.f:23.f,19,3},cyan);
        texte({m+28,v?5.f:13.f,250,v?24.f:32.f},L"FERRO   /   R-01",v?12:15,calme,true);
        texte({m,v?54.f:101.f,380,36},L"À BORD DU R-01",v?13:15,cyan,true);
        texte({m-4,v?79.f:125.f,v?398.f:545.f,v?73.f:131.f},L"RICOCHEY",v?57:102,encre,true);
        texte({m,v?148.f:252.f,v?392.f:430.f,33},L"Pilote le vaisseau. Garde la balle en jeu.",v?15:19,calme,false);
        if(!v){boite({m,313,84,5},cyan);boite({m+90,313,23,5},rose);}
        ligne(0,bas()+15,m*.52f,bas()+15,rail,3);
        ligne(m*.52f,bas()+15,m,bas(),rail,3);ligne(m,bas(),W-m,bas(),cyan);
        ligne(W-m,bas(),W-m*.52f,bas()+15,rail,3);ligne(W-m*.52f,bas()+15,W,bas()+15,rail,3);
        texte({m+1,bas()+6,280,29},L"CHOISIR SON VOL",v?13:15,calme,true);
        const auto allumer=[&](Rect r,CibleAccueil c){
            if(focus!=c)return;
            ligne(r.x,r.y,r.x+r.w,r.y,ambre,2);ligne(r.x+r.w,r.y,r.x+r.w,r.y+r.h,ambre,2);
            ligne(r.x,r.y+r.h,r.x+r.w,r.y+r.h,ambre,2);ligne(r.x,r.y,r.x,r.y+r.h,ambre,2);
        };
        for(bool infini:{false,true}){
            const auto r=carte(infini);const bool choisie=infini==infiniChoisi,relire=!infini&&reprise;
            const auto accent=infini?cyan:rose;
            cadre(r,choisie?(infini?RGB(35,51,63):RGB(47,44,62)):ombre,choisie?accent:rail,choisie?2:1);
            boite({r.x,r.y,4,r.h},choisie?accent:rail);
            texte({r.x+13,r.y+5,35,25},infini?L"02":L"01",v?13:16,accent,true);
            texte({r.x+48,r.y,r.w-55,v?48.f:57.f},infini?L"Infini":L"Voyage",v?31:39,encre,true);
            const auto relance=L"Reprise au sas "+std::to_wstring(sas)+L" / 160";
            texte({r.x+15,r.y+(v?43.f:52.f),r.w-30,31},infini?L"Parcours généré · aucun vol identique":
                relire?relance.c_str():L"≈ 1 h · 160 sections · 3 boss",v?15:17,calme,false);
            const auto btn=action(infini);
            cadre(btn,choisie?accent:acier,choisie?accent:rail);
            texte(btn,infini?L"DÉCOLLER":relire?L"REPRENDRE":L"COMMENCER",v?13:14,choisie?nuit:encre,true,true);
            if(relire){const auto b=nouveau();cadre(b,acier,rail);texte(b,L"NOUVEAU",v?12:14,encre,true,true);allumer(b,CibleAccueil::Nouveau);}
            else if(choisie&&!v)texte({btn.x+btn.w+15,btn.y,190,btn.h},L"ENTRÉE / A",12,accent,true);
            allumer(r,infini?CibleAccueil::Infini:CibleAccueil::Voyage);
        }
        const auto d=demo();
        cadre(d,ombre,ambre);
        const auto b=CreateSolidBrush(ambre);
        const auto br=SelectObject(dc,b),p=SelectObject(dc,GetStockObject(NULL_PEN));
        const POINT picto[]={{X(d.x+14),Y(d.y+17)},{X(d.x+31),Y(d.y+d.h*.5f)},{X(d.x+14),Y(d.y+d.h-17)}};
        Polygon(dc,picto,3);
        SelectObject(dc,p);SelectObject(dc,br);DeleteObject(b);
        texte({d.x+45,d.y+3,d.w-56,31},L"Voir la démo",v?21:23,encre,true);
        texte({d.x+45,d.y+31,d.w-56,22},L"Pilotage automatique · 3 min",v?13:14,calme,false);
        allumer(d,CibleAccueil::Demo);
        auto bouton=[&](Rect r,const wchar_t* t,CibleAccueil c){cadre(r,ombre,rail);texte(r,t,14,encre,true,true);allumer(r,c);};
        bouton(aide(),L"AIDE",CibleAccueil::Aide);bouton(options(),L"OPTIONS",CibleAccueil::Options);
        texte({m,v?870.f:673.f,W-2*m,22},L"FLÈCHES / CROIX : VOL  ·  TAB : COMMANDES  ·  ENTRÉE / A",v?10:11,calme,true);
        if(avertissement)texte({m,v?902.f:695.f,W-2*m,19},L"Sauvegarde Voyage indisponible",v?11:12,rose,true);
    }
};
}
