#pragma once
#include <windows.h>
#include "../Partie.hpp"
#include "../BossVoyage.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <optional>
#include <initializer_list>


#include <string>

namespace win {
struct EtatCockpit {
    int section,chapitre,total,cibles,sceaux,nbSceaux,cap,percee,vitesse,vies,score,combo,secondesDemo;
    bool portrait,voyage,ancre,sortie,charge,lancer,turbo,armure,confort,link,alerte,pause;
    std::wstring nom;
    bool operator==(const EtatCockpit&)const=default;
};
inline EtatCockpit cockpitEtat(const Partie& j,std::wstring nom,bool portrait,bool confort,bool turbo,bool pause,bool demo=false){
    const auto& e=j.etat();
    const auto ch=j.chapitreVoyage(e.Stage);
    return {e.Stage+1,ch,j.nbStages(),j.ciblesArcade(),j.noyauxDetruits(),
        bossvoyage::estBoss(j.stage())?bossvoyage::requis(j.stage()):0,j.polariteVoyage(),
        int(std::clamp(e.PierceTime/7.f,0.f,1.f)*32),int(std::max(e.Speed,0.f)/10)*10,
        e.Lives,e.Score,e.Combo,demo?std::max(0,int(Partie::secondesPresentation)-int(e.Tick/120)):-1,portrait,j.arcade(),j.ancreVoyage(ch),j.sortieArcade(),
        j.chargePrise()||j.chargeExpiree(),e.bBallStuck,turbo,e.bShield,confort,
        e.Mode==ERicocheyRunMode::Infinite,j.chocCoque()>.08f,pause,std::move(nom)};
}
class Cockpit {
    HDC dc=nullptr;
    HBITMAP image=nullptr;
    HGDIOBJ ancienne=nullptr;
    void* pixels=nullptr;
    int w=0,h=0;
    bool compteurRentre=false;
    std::optional<EtatCockpit> precedent;
    void fermer(){
        if(image){SelectObject(dc,ancienne);DeleteObject(image);image=nullptr;}
        if(dc){DeleteDC(dc);dc=nullptr;}
    }
public:
    Cockpit()=default;
    Cockpit(const Cockpit&)=delete;
    Cockpit& operator=(const Cockpit&)=delete;
    ~Cockpit(){fermer();}
    void invalider(){precedent.reset();}

    unsigned largeur()const{return w;}
    unsigned hauteur()const{return h;}
    const void* octets()const{return pixels;}
    bool compteurComplet()const{return compteurRentre;}
    bool tracer(const EtatCockpit& e){
        if(precedent==e)return false;
        const int W=e.portrait?440:956,H=e.portrait?956:440;
        if(!dc||W!=w||H!=h){
            fermer();w=W;h=H;
            dc=CreateCompatibleDC(nullptr);
            BITMAPINFO b{};auto& i=b.bmiHeader;
            i.biSize=sizeof(i);i.biWidth=w;i.biHeight=-h;i.biPlanes=1;i.biBitCount=32;i.biCompression=BI_RGB;
            if(dc)image=CreateDIBSection(dc,&b,DIB_RGB_COLORS,&pixels,nullptr,0);
            if(!image||!pixels)throw std::runtime_error("Tampon cockpit Windows indisponible");
            ancienne=SelectObject(dc,image);
        }
        constexpr COLORREF noir=RGB(7,11,18),acier=RGB(39,53,67),graphite=RGB(17,25,37),
            encre=RGB(233,245,251),calme=RGB(161,183,196),rose=RGB(248,105,182),vert=RGB(99,225,164);
        const COLORREF cyan=e.confort?RGB(76,132,142):RGB(58,207,208);
        const COLORREF ambre=e.confort?RGB(160,105,70):RGB(255,132,52);
        auto box=[&](int x,int y,int a,int b,COLORREF c){
            const auto br=CreateSolidBrush(c);const RECT r{x,y,x+a,y+b};FillRect(dc,&r,br);DeleteObject(br);
        };
        auto cadre=[&](int x,int y,int a,int b,COLORREF c,COLORREF trait){
            box(x,y,a,b,trait);box(x+1,y+1,a-2,b-2,c);
        };
        auto pol=[&](const std::initializer_list<POINT>& p,COLORREF c){
            const auto br=CreateSolidBrush(c);const auto bp=SelectObject(dc,br);
            const auto pp=SelectObject(dc,GetStockObject(NULL_PEN));Polygon(dc,p.begin(),int(p.size()));
            SelectObject(dc,pp);SelectObject(dc,bp);DeleteObject(br);
        };
        auto ligne=[&](const std::initializer_list<POINT>& p,COLORREF c,int ep){
            const auto pen=CreatePen(PS_SOLID,ep,c);const auto old=SelectObject(dc,pen);
            Polyline(dc,p.begin(),int(p.size()));SelectObject(dc,old);DeleteObject(pen);
        };
        auto texte=[&](int x,int y,int a,int b,const std::wstring& mot,int size,COLORREF c,bool centre=false,bool verifier=false){
            const auto f=CreateFontW(-std::lround(size*(e.portrait?1.24f:1.f)),0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Segoe UI");
            const auto old=SelectObject(dc,f);SetTextColor(dc,c);SetBkMode(dc,TRANSPARENT);
            RECT r{x,y,x+a,y+b};
            SIZE emprise{};
            const bool rentre=!verifier||(GetTextExtentPoint32W(dc,mot.data(),int(mot.size()),&emprise)&&emprise.cx<=a&&emprise.cy<=b);
            DrawTextW(dc,mot.c_str(),-1,&r,DT_SINGLELINE|DT_NOPREFIX|DT_VCENTER|DT_END_ELLIPSIS|(centre?DT_CENTER:DT_LEFT));
            SelectObject(dc,old);DeleteObject(f);
            return rentre;
        };
        box(0,0,w,h,RGB(0,0,0)); // Noir réservé au masque transparent HLSL.
        const int y=int(h*(e.portrait?.93f:.94f)),aile=int(w*(e.portrait?.15f:.17f));
        box(0,y,w,h-y,noir);
        pol({{0,y},{w,y},{int(w*.81f),h-2},{int(w*.19f),h-2}},graphite);
        ligne({{int(w*.15f),y+1},{int(w*.85f),y+1}},acier,2);
        for(int sens:{0,1}){
            const auto p=[&](int x,int yy){return POINT{sens?w-x:x,yy};};
            pol({p(0,int(h*.45f)),p(int(aile*.17f),int(h*.65f)),p(aile,y),p(0,y+4)},acier);
            pol({p(0,int(h*.65f)),p(int(aile*.29f),y-9),p(int(aile*.80f),y+5),p(0,y+7)},graphite);
            pol({p(0,0),p(int(w*.19f),0),p(int(w*.12f),int(h*.025f)),p(0,int(h*.13f))},graphite);
            ligne({p(1,int(h*.49f)),p(int(aile*.19f),int(h*.68f)),p(int(aile*.93f),y-1)},acier,2);
            ligne({p(5,int(h*.70f)),p(int(aile*.43f),y-4),p(int(aile*.66f),y-4)},e.turbo?ambre:cyan,2);
            ligne({p(2,int(h*.103f)),p(int(w*.12f),int(h*.021f)),p(int(w*.173f),1)},acier,1);
            const int iw=std::max(62,int(w*.119f)),ix=sens?w-iw-9:9,iy=y-50;
            cadre(ix,iy,iw,39,noir,acier);
            texte(ix+5,iy+1,iw-10,15,sens?L"INTÉGRITÉ":e.portrait?L"MOTEUR":L"PROPULSION",e.portrait?9:10,calme);
            const auto texteBas=sens?(e.armure?L"BOUCLIER":std::to_wstring(std::max(0,e.vies))+L" VIES"):
                                      (e.alerte?(e.portrait?L"CHOC COQUE":L"TURBO COUPÉ"):e.lancer?(e.portrait?L"EN ATTENTE":L"BILLE AU REPOS"):e.turbo?L"TURBO":std::to_wstring(e.vitesse));
            texte(ix+5,iy+15,iw-10,22,texteBas,e.portrait?9:10,sens?(e.armure?vert:encre):(e.turbo||e.alerte?ambre:cyan));
        }
        compteurRentre=false;
        if(e.voyage){
            const int x=w/2-142,top=e.portrait?28:18;
            constexpr const wchar_t* secteurs[]={L"EFFACEMENT 6",L"RÉSONANCE",L"ESSAIM",L"OBSERVATOIRE",L"DÉPHASEUR",L"VORTEX",L"HORIZON"};
            cadre(x,top,284,84,RGB(33,14,46),rose);
            // Le compteur a sa propre colonne, sans recouvrir le chapitre.
            // Garder les espaces de « 106 / 160 », y compris en portrait.
            texte(x+22,top+3,181,24,e.nbSceaux?e.nom:secteurs[std::clamp(e.chapitre,0,6)],17,encre,true);
            compteurRentre=texte(x+211,top+4,68,18,std::to_wstring(e.section)+L" / "+std::to_wstring(e.total),9,calme,true,true);
            if(e.chapitre==0&&e.ancre)for(int j=0;j<6;++j)
                cadre(x+31+j*38,top+31,30,13,j<e.cibles?rose:RGB(63,35,85),RGB(174,130,207));
            if(e.chapitre==2&&e.ancre){
                box(x+30,top+33,224,6,acier);box(x+30,top+33,224*e.percee/32,6,vert);
            }
            const auto txt=e.nbSceaux?(e.sceaux==e.nbSceaux?L"SAS · OUVERTURE":L"MODULES NEUTRALISÉS  "+std::to_wstring(e.sceaux)+L" / "+std::to_wstring(e.nbSceaux)):
                !e.ancre?L"RAMÈNE LA BILLE · OUVRE LE PASSAGE":e.chapitre>=6?L"VERS LA LUMIÈRE":
                e.chapitre==5?L"SUIS LES ANNEAUX RONDS ET OVALES":
                e.chapitre==4?(e.cap<0?L"VOIE AZUR":e.cap>0?L"VOIE AMBRE":L"VOIE NEUTRE"):
                e.chapitre==3?L"AZUR À GAUCHE · AMBRE À DROITE":
                e.chapitre==2?(e.percee?L"PERCÉE ACTIVE":e.charge?L"FRANCHIS LA FORMATION":L"CAPTE LA CHARGE AVEC LA RAQUETTE"):
                e.chapitre==1?L"SUIS LA BILLE":e.sortie?L"SAS OUVERT · AVANCE":e.cibles==6?L"OUVERTURE DU SAS":L"BRISE LES SIX CIBLES";
            texte(x+4,top+49,276,26,txt,11,e.sortie?vert:encre,true);
        }else{
            cadre(w/2-105,18,210,41,noir,cyan);
            const bool tuto=e.secondesDemo>=0;
            texte(w/2-101,20,202,18,(tuto?L"DÉMO":L"INFINI")+std::wstring(L"   ·   SECTEUR ")+std::to_wstring(e.section),13,encre,true);
            texte(w/2-101,38,202,17,tuto?std::to_wstring(e.secondesDemo)+L" s   ·   ÉCHAP : QUITTER":
                L"SCORE "+std::to_wstring(e.score)+L"   ·   COMBO "+std::to_wstring(e.combo),11,calme,true);
        }
        if(e.pause){cadre(w/2-100,h/2-26,200,52,noir,cyan);texte(w/2-96,h/2-22,192,44,L"PAUSE · ÉCHAP POUR REPRENDRE",12,encre,true);}
        GdiFlush();
        precedent=e;return true;
    }
};
}
