#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <string>

namespace win {
enum class CibleAccueil { Aucune, Voyage, Infini, Nouveau, Aide, Options, Demo };
struct Accueil {
    int w,h;
    bool reprise,infiniChoisi,avertissement;
    bool vertical() const {return w*4<h*5;}
    struct Rect {
        int x,y,w,h;
        bool contient(int a,int b)const{return a>=x&&a<x+w&&b>=y&&b<y+h;}
    };
    float echelle()const{return std::min(w/(vertical()?440.f:1280.f),h/(vertical()?956.f:720.f));}
    int ox()const{return int((w-(vertical()?440:1280)*echelle())/2);}
    int oy()const{return int((h-(vertical()?956:720)*echelle())/2);}
    Rect carte(bool infini)const{return vertical()?Rect{24,402+(infini?190:0),392,175}:Rect{60+(infini?590:0),361,570,206};}
    Rect nouveau()const{
        const auto v=carte(false);return {v.x+(vertical()?232:322),v.y+v.h-50,v.w-(vertical()?248:338),35};
    }
    Rect aide()const{return vertical()?Rect{24,810,124,43}:Rect{60,608,152,43};}
    Rect options()const{auto r=aide();r.x+=r.w+12;return r;}
    Rect demo()const{auto r=options();r.x+=r.w+12;if(vertical())r.w=112;return r;}
    CibleAccueil cible(int x,int y)const{
        if(echelle()<=0)return CibleAccueil::Aucune;
        const int a=int(std::floor((x-ox())/echelle())),b=int(std::floor((y-oy())/echelle()));
        if(reprise&&nouveau().contient(a,b))return CibleAccueil::Nouveau;
        if(carte(false).contient(a,b))return CibleAccueil::Voyage;
        if(carte(true).contient(a,b))return CibleAccueil::Infini;
        if(aide().contient(a,b))return CibleAccueil::Aide;
        if(options().contient(a,b))return CibleAccueil::Options;
        if(demo().contient(a,b))return CibleAccueil::Demo;
        return CibleAccueil::Aucune;
    }
    void dessiner(HDC dc,int sas)const{
        constexpr COLORREF nuit=RGB(7,12,23),acier=RGB(15,26,41),trait=RGB(46,70,88),
            encre=RGB(232,246,254),calme=RGB(152,178,193),cyan=RGB(61,205,218),rose=RGB(239,131,185);
        const auto s=echelle();if(s<=0)return;
        auto X=[&](float x){return ox()+int(std::lround(x*s));};
        auto Y=[&](float y){return oy()+int(std::lround(y*s));};
        auto boite=[&](Rect r,COLORREF couleur){
            RECT rr{X(r.x),Y(r.y),X(r.x+r.w),Y(r.y+r.h)};
            const auto b=CreateSolidBrush(couleur);FillRect(dc,&rr,b);DeleteObject(b);
        };
        auto cadre=[&](Rect r,COLORREF couleur,COLORREF bord,int ep=1){
            boite(r,bord);boite({r.x+ep,r.y+ep,r.w-2*ep,r.h-2*ep},couleur);
        };
        auto ligne=[&](float x,float y,float a,float b,COLORREF c,int ep=1){
            const auto p=CreatePen(PS_SOLID,std::max(1,int(s*ep)),c);
            const auto old=SelectObject(dc,p);MoveToEx(dc,X(x),Y(y),nullptr);LineTo(dc,X(a),Y(b));
            SelectObject(dc,old);DeleteObject(p);
        };
        auto texte=[&](Rect r,const wchar_t* t,int taille,COLORREF couleur,bool fort,bool centre=false){
            const auto police=CreateFontW(-std::max(1,int(s*taille)),0,0,0,fort?FW_BOLD:FW_NORMAL,
                FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
                ANTIALIASED_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Segoe UI");
            const auto old=SelectObject(dc,police);SetTextColor(dc,couleur);SetBkMode(dc,TRANSPARENT);
            RECT rr{X(r.x),Y(r.y),X(r.x+r.w),Y(r.y+r.h)};
            DrawTextW(dc,t,-1,&rr,DT_SINGLELINE|DT_NOPREFIX|DT_VCENTER|DT_END_ELLIPSIS|(centre?DT_CENTER:DT_LEFT));
            SelectObject(dc,old);DeleteObject(police);
        };
        RECT total{0,0,w,h};const auto fond=CreateSolidBrush(nuit);FillRect(dc,&total,fond);DeleteObject(fond);
        const bool v=vertical();const int m=v?24:60,limite=v?416:1220;
        texte({m,v?12:25,340,26},L"R-01   /   PONT DE DÉPART",12,cyan,true);
        ligne(m,v?40:62,limite,v?40:62,trait);
        texte({m,v?48:82,v?392:640,v?76:120},L"RICOCHEY",v?57:100,encre,true);
        texte({m,v?122:204,v?392:600,32},L"Un vaisseau éteint. Chaque ricochet le rallume.",v?15:19,calme,false);
        const Rect vue=v?Rect{24,173,392,187}:Rect{725,91,495,238};
        cadre(vue,nuit,trait);
        texte({vue.x+12,vue.y+5,200,20},L"HUBLOT 01  /  NEF",11,calme,true);
        const float ax=vue.x+14.f,bx=vue.x+vue.w-14.f,ay=vue.y+41.f,by=vue.y+vue.h-13.f;
        const float cx=vue.x+vue.w*.63f,cy=vue.y+vue.h*.5f;
        for(float t:{0.f,.30f,.50f,.655f,.76f,.84f,.90f,.945f,.97f}){
            const auto a=std::lerp(ax,cx,t),b=std::lerp(bx,cx,t),haut=std::lerp(ay,cy,t),bas=std::lerp(by,cy,t);
            ligne(a,bas,a,haut,t<.67f?cyan:trait,2);ligne(a,haut,b,haut,t<.67f?cyan:trait,2);
            ligne(b,haut,b,bas,t<.67f?rose:trait,2);ligne(a,bas,b,bas,t<.67f?rose:trait);
        }
        for(float k:{0.f,.2f,.38f,.62f,.80f,1.f}){
            const auto p=std::lerp(ax,bx,k);ligne(p,by,cx,cy,trait);
        }
        const int rayon=int(vue.h*.115f);const float orbX=vue.x+vue.w*.59f,orbY=vue.y+vue.h*.646f;
        const auto ellipse=[&](float x,float y,int r,COLORREF c){
            const auto b=CreateSolidBrush(c);const auto old=SelectObject(dc,b);
            const auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
            Ellipse(dc,X(x-r),Y(y-r),X(x+r),Y(y+r));
            SelectObject(dc,pen);SelectObject(dc,old);DeleteObject(b);
        };
        ellipse(orbX,orbY,rayon,cyan);ellipse(orbX+1,orbY+1,rayon-2,RGB(34,75,108));
        ellipse(orbX-4,orbY-6,rayon*2/3,RGB(107,177,200));
        ellipse(orbX-7,orbY-9,rayon/3,encre);

        const int y=carte(false).y;
        texte({m,y-27,175,24},L"CHOISIR SON VOL",13,cyan,true);ligne(m+174,y-13,limite,y-13,trait);
        for(bool infini:{false,true}){
            const auto r=carte(infini);const bool choisie=infini==infiniChoisi,relire=!infini&&reprise;
            const auto accent=infini?cyan:rose;
            cadre(r,choisie?(infini?RGB(18,42,51):RGB(38,28,47)):acier,choisie?accent:trait,choisie?2:1);
            boite({r.x,r.y,3,r.h},choisie?accent:trait);
            auto t=[&](int dy,int ht,const wchar_t* c,int size,COLORREF col,bool b=true){
                texte({r.x+16,r.y+dy,r.w-32,ht},c,size,col,b);
            };
            t(9,24,infini?L"PROCÉDURAL":L"PARCOURS CONÇU À LA MAIN",12,choisie?accent:calme);
            t(30,46,infini?L"Infini":L"Voyage",v?30:37,encre);
            t(v?74:77,23,infini?L"Une trajectoire différente à chaque partie.":L"Traverse le vaisseau, de l’éveil à la sortie.",v?13:17,calme,false);
            const auto relance=L"REPRISE AU SAS   "+std::to_wstring(sas)+L" / 160";
            t(v?95:105,24,infini?L"Sas et obstacles générés · Aucun trajet imposé":
                relire?relance.c_str():L"≈ 1 h sans turbo · 160 sections · 3 boss",v?12:15,choisie?accent:calme);
            const Rect btn{r.x+16,r.y+r.h-50,relire?nouveau().x-r.x-26:v?r.w-32:r.w/2,35};
            cadre(btn,choisie?(infini?RGB(28,66,79):RGB(65,36,55)):nuit,choisie?accent:trait);
            texte(btn,infini?L"DÉCOLLER":relire?L"REPRENDRE":L"COMMENCER",14,encre,true,true);
            if(relire){const auto b=nouveau();cadre(b,nuit,trait);texte(b,L"NOUVEAU",13,encre,true,true);}
            else if(choisie&&!v)texte({btn.x+btn.w+15,btn.y,190,btn.h},L"ENTRÉE",12,accent,true);
        }
        auto bouton=[&](Rect r,const wchar_t* t){cadre(r,nuit,trait);texte(r,t,14,encre,true,true);};
        ligne(m,aide().y-16,limite,aide().y-16,trait);
        bouton(aide(),L"AIDE");bouton(options(),L"OPTIONS");bouton(demo(),L"DÉMO · 3 MIN");
        texte({m,v?865:665,v?392:650,18},L"FLÈCHES : CHOISIR  ·  ENTRÉE : LANCER",12,calme,true);
        if(avertissement)texte({m,v?890:688,440,18},L"Sauvegarde Voyage indisponible",12,rose,true);
        texte({m,v?915:699,230,18},L"RICOCHEY   /   FERRO",10,calme,true);
    }
};
}
