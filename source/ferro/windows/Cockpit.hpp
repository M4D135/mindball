#pragma once
#include <windows.h>
#include "../Partie.hpp"
#include "../BossVoyage.hpp"
#include "../ConsigneVoyage.hpp"
#include "../CloisonBriques.hpp"
#include "../Son.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <optional>
#include <initializer_list>


#include <string>

namespace win {
enum class LangueAide { Francais, Anglais, Espagnol };
inline const wchar_t* traduire(LangueAide langue,const wchar_t* fr,const wchar_t* en,const wchar_t* es){
    return langue==LangueAide::Anglais?en:langue==LangueAide::Espagnol?es:fr;
}
inline const wchar_t* aideVoyage(consignevoyage::Phase phase,LangueAide langue,bool boss,bool alternateur){
    using P=consignevoyage::Phase;
    switch(phase){
        case P::Viser:return traduire(langue,L"SUIS LA BILLE · SOURIS / STICK",L"TRACK THE BALL · MOUSE / STICK",L"SIGUE LA BOLA · RATÓN / STICK");
        case P::Renvoyer:return traduire(langue,L"RENVOIE LA BILLE SUR LES CIBLES",L"RETURN THE BALL AT THE TARGETS",L"DEVUELVE LA BOLA A LOS BLANCOS");
        case P::Relancer:return traduire(langue,L"RELANCE · ESPACE OU A",L"SERVE · SPACE OR A",L"LANZA · ESPACIO O A");
        case P::Avancer:return boss?traduire(langue,L"AVANCE · ESPACE OU A",L"DRIVE · SPACE OR A",L"AVANZA · ESPACIO O A"):
            traduire(langue,L"SAS OUVERT · ESPACE OU A",L"AIRLOCK OPEN · SPACE OR A",L"ESCLUSA ABIERTA · ESPACIO O A");
        case P::Duel:return traduire(langue,L"RENVOIE LA BILLE SUR LES MODULES",L"RETURN THE BALL AT THE MODULES",L"DEVUELVE LA BOLA A LOS MÓDULOS");
        case P::MurBriques:case P::Breche:
            if(alternateur)return traduire(langue,L"PASSE EN HAUT · BONUS SOUS LES BRIQUES",L"GO HIGH · BONUSES BELOW",L"PASA ARRIBA · BONOS ABAJO");
            if(phase==P::Breche)return traduire(langue,L"PASSE PAR LA BRÈCHE",L"THROUGH THE BREACH",L"CRUZA POR LA BRECHA");
            return traduire(langue,L"CASSE LES BRIQUES",L"BREAK THE BRICKS",L"ROMPE LOS LADRILLOS");
        default:return L"";
    }
}
#ifdef RICOCHEY_CANDIDAT_VOYAGE
enum class AvisSauvegarde { Aucun, EnCours, Echec };
inline const wchar_t* texteSauvegarde(AvisSauvegarde avis,LangueAide langue){
    return avis==AvisSauvegarde::Echec?
        traduire(langue,L"Sauvegarde impossible",L"Save failed",L"No se pudo guardar"):
        traduire(langue,L"Sauvegarde en cours…",L"Saving…",L"Guardando…");
}
#endif
struct EtatCockpit {
    int section,chapitre,total,cibles,sceaux,nbSceaux,cap,percee,vitesse,vies,score,combo,secondesDemo;
    bool portrait,voyage,ancre,sortie,charge,lancer,turbo,armure,confort,link,alerte,pause;
    std::wstring nom;
    LangueAide langue;
    consignevoyage::Phase phase;
    bool passageBoss,alternateur;
#ifdef RICOCHEY_VOYAGE_VIRAGE
    bool attenteService=false;
#endif
#ifdef RICOCHEY_CANDIDAT_VOYAGE
    AvisSauvegarde sauvegarde=AvisSauvegarde::Aucun;
#endif
    bool operator==(const EtatCockpit&)const=default;
};
inline EtatCockpit cockpitEtat(const Partie& j,std::wstring nom,bool portrait,bool confort,bool turbo,bool pause,bool demo=false,LangueAide langue=LangueAide::Francais){
    const auto& e=j.etat();
    const auto ch=j.chapitreVoyage(e.Stage);
    const bool boss=bossvoyage::estBoss(j.stage());
    const int requis=boss?bossvoyage::requis(j.stage()):0,cibles=j.ciblesArcade(),sceaux=j.noyauxDetruits();
    const bool passage=boss&&son::detail::passageBoss(j.stage(),j.monde(),j.temps());
    const bool alternateur=cloisonbriques::prisme(j.stage());
    const float z=alternateur?cloisonbriques::zPrisme:cloisonbriques::z;
    const bool mur=cloisonbriques::presente(j.stage())&&e.Travel>z-2600.f&&e.Travel<z+cloisonbriques::epaisseur;
    bool breche=false;
    if(mur)for(int i=0;i<j.stage().Obstacles.Num();++i)
        if(cloisonbriques::estBrique(j.stage().Obstacles[i])&&j.casse(i)){breche=true;break;}
    const auto phase=consignevoyage::lire({e.bBallStuck,ch==0&&j.ancreVoyage(ch),j.sortieArcade(),
        boss,passage,boss?sceaux:cibles,e.Volleys,requis,mur,breche});
    return {e.Stage+1,ch,j.nbStages(),cibles,sceaux,requis,j.polariteVoyage(),
        int(std::clamp(e.PierceTime/7.f,0.f,1.f)*32),int(std::max(e.Speed,0.f)/10)*10,
        e.Lives,e.Score,e.Combo,demo?std::max(0,int(Partie::secondesPresentation)-int(e.Tick/120)):-1,portrait,j.arcade(),j.ancreVoyage(ch),j.sortieArcade(),
        j.chargePrise()||j.chargeExpiree(),e.bBallStuck,turbo,e.bShield,confort,
        e.Mode==ERicocheyRunMode::Infinite,j.chocCoque()>.08f,pause,std::move(nom),langue,phase,passage,alternateur
#ifdef RICOCHEY_VOYAGE_VIRAGE
        ,j.voyageLong()&&e.bServiceDiffere
#endif
    };
}
class Cockpit {
    HDC dc=nullptr;
    HBITMAP image=nullptr;
    HGDIOBJ ancienne=nullptr;
    void* pixels=nullptr;
    int w=0,h=0;
    bool compteurRentre=false,aideRentre=false;
    std::wstring aide;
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
    bool aideComplete()const{return aideRentre;}
    const std::wstring& aideAffichee()const{return aide;}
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
        auto texte=[&](int x,int y,int a,int b,const std::wstring& mot,int size,COLORREF c,bool centre=false,
                       bool verifier=false,int reserve=0){
            const auto nominal=int(std::lround(size*(e.portrait?1.24f:1.f)));
            for(int corps=nominal;corps>=nominal-reserve;--corps){
                const auto f=CreateFontW(-corps,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                    CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Segoe UI");
                const auto old=SelectObject(dc,f);
                SIZE emprise{};
                const bool rentre=!verifier||(GetTextExtentPoint32W(dc,mot.data(),int(mot.size()),&emprise)&&emprise.cx<=a&&emprise.cy<=b);
                if(rentre||corps==nominal-reserve){
                    SetTextColor(dc,c);SetBkMode(dc,TRANSPARENT);
                    RECT r{x,y,x+a,y+b};
                    DrawTextW(dc,mot.c_str(),-1,&r,DT_SINGLELINE|DT_NOPREFIX|DT_VCENTER|DT_END_ELLIPSIS|(centre?DT_CENTER:DT_LEFT));
                    SelectObject(dc,old);DeleteObject(f);
                    return rentre;
                }
                SelectObject(dc,old);DeleteObject(f);
            }
            return false;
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
        compteurRentre=aideRentre=false;
        aide.clear();
        if(e.voyage){
            const int x=w/2-142,top=e.portrait?28:18;
            constexpr const wchar_t* secteurs[]={L"EFFACEMENT 6",L"RÉSONANCE",L"ESSAIM",L"OBSERVATOIRE",L"DÉPHASEUR",L"VORTEX",L"HORIZON"};
            cadre(x,top,284,84,RGB(33,14,46),rose);
            // Le compteur a sa propre colonne, sans recouvrir le chapitre.
            // Garder les espaces de « 106 / 160 », y compris en portrait.
#ifdef RICOCHEY_VOYAGE_VIRAGE
            if(!e.ancre&&!e.nbSceaux)
                texte(x+22,top+3,181,24,traduire(e.langue,L"TRAVERSÉE",L"PASSAGE",L"TRAVESÍA"),17,encre,true);
            else
#endif
            texte(x+22,top+3,181,24,e.nbSceaux?e.nom:secteurs[std::clamp(e.chapitre,0,6)],17,encre,true);
            compteurRentre=texte(x+211,top+4,68,18,std::to_wstring(e.section)+L" / "+std::to_wstring(e.total),9,calme,true,true);
            if(e.chapitre==0&&e.ancre)for(int j=0;j<6;++j)
                cadre(x+31+j*38,top+31,30,13,j<e.cibles?rose:RGB(63,35,85),RGB(174,130,207));
            if(e.chapitre==2&&e.ancre){
                box(x+30,top+33,224,6,acier);box(x+30,top+33,224*e.percee/32,6,vert);
            }
            const auto tr=[&](const wchar_t* fr,const wchar_t* en,const wchar_t* es){return traduire(e.langue,fr,en,es);};
            const auto txt=!e.ancre?tr(L"RAMÈNE LA BILLE · OUVRE LE PASSAGE",L"RETURN THE BALL · FIND THE OPENING",L"DEVUELVE LA BOLA · BUSCA EL PASO"):
                e.chapitre>=6?tr(L"VERS LA LUMIÈRE",L"INTO THE LIGHT",L"HACIA LA LUZ"):
                e.chapitre==5?tr(L"SUIS LES ANNEAUX RONDS ET OVALES",L"THREAD THE ROUND AND OVAL RINGS",L"CRUZA LOS ANILLOS CIRCULARES Y OVALES"):
                e.chapitre==4?(e.cap<0?tr(L"VOIE AZUR",L"AZURE ROUTE",L"RUTA AZUL"):
                    e.cap>0?tr(L"VOIE AMBRE",L"AMBER ROUTE",L"RUTA ÁMBAR"):tr(L"VOIE NEUTRE",L"NEUTRAL ROUTE",L"RUTA NEUTRA")):
                e.chapitre==3?tr(L"AZUR À GAUCHE · AMBRE À DROITE",L"AZURE LEFT · AMBER RIGHT",L"AZUL IZQ. · ÁMBAR DER."):
                e.chapitre==2?(e.percee?tr(L"PERCÉE ACTIVE",L"PIERCE ACTIVE",L"PERFORACIÓN ACTIVA"):
                    e.charge?tr(L"FRANCHIS LA FORMATION",L"THROUGH THE FORMATION",L"CRUZA LA FORMACIÓN"):
                    tr(L"CAPTE LA CHARGE AVEC LA RAQUETTE",L"CATCH THE CHARGE WITH THE PADDLE",L"CAPTURA LA CARGA CON LA PALA")):
                e.chapitre==1?tr(L"SUIS LA BILLE",L"FOLLOW THE BALL",L"SIGUE LA BOLA"):
                e.sortie?tr(L"SAS OUVERT · AVANCE",L"AIRLOCK OPEN · GO",L"ESCLUSA ABIERTA · AVANZA"):
                e.cibles==6?tr(L"OUVERTURE DU SAS",L"AIRLOCK OPENING",L"ABRIENDO LA ESCLUSA"):
                tr(L"BRISE LES SIX CIBLES",L"BREAK ALL SIX TARGETS",L"ROMPE LOS SEIS BLANCOS");
            aide=aideVoyage(e.phase,e.langue,e.nbSceaux>0,e.alternateur);
#ifdef RICOCHEY_VOYAGE_VIRAGE
            if(e.attenteService)aide=tr(L"DÉPLACE LA RAQUETTE POUR SERVIR",L"MOVE THE PADDLE TO SERVE",L"MUEVE LA PALA PARA SACAR");
            if(e.vies<=0)aide.clear();
#endif
            if(e.nbSceaux){
                const auto titre=e.passageBoss?tr(L"SAS OUVERT",L"AIRLOCK OPEN",L"ESCLUSA ABIERTA"):
                    e.sceaux==e.nbSceaux?tr(L"OUVERTURE DU SAS",L"AIRLOCK OPENING",L"ABRIENDO LA ESCLUSA"):
                    std::wstring(tr(L"MODULES",L"MODULES",L"MÓDULOS"))+L"   "+std::to_wstring(e.sceaux)+L" / "+std::to_wstring(e.nbSceaux);
                texte(x+5,top+28,274,21,titre,13,e.passageBoss?vert:encre,true);
            }
            if(!aide.empty()){
                // Entre les instruments latéraux, au-dessus du bord du cockpit.
                // L'ouverture et la trajectoire gardent le milieu de l'image.
                const int marge=std::max(62,int(w*.119f))+15;
                const int largeur=std::min(w-2*marge,310);
                const int bas=y-29;
                if(largeur>20){
                    const int gauche=(w-largeur)/2;
                    cadre(gauche,bas,largeur,25,RGB(14,24,33),RGB(49,79,91));
                    aideRentre=texte(gauche+5,bas+1,largeur-10,23,aide,11,
                        e.phase==consignevoyage::Phase::Avancer?vert:encre,true,true,4);
                }
            }else if(!e.nbSceaux){
                texte(x+4,top+49,276,26,txt,11,e.sortie?vert:encre,true);
            }
        }else{
            cadre(w/2-105,18,210,41,noir,cyan);
            const bool tuto=e.secondesDemo>=0;
            texte(w/2-101,20,202,18,(tuto?L"DÉMO":L"INFINI")+std::wstring(L"   ·   SECTEUR ")+std::to_wstring(e.section),13,encre,true);
            texte(w/2-101,38,202,17,tuto?std::to_wstring(e.secondesDemo)+L" s   ·   ÉCHAP : QUITTER":
                L"SCORE "+std::to_wstring(e.score)+L"   ·   COMBO "+std::to_wstring(e.combo),11,calme,true);
        }
#ifdef RICOCHEY_VOYAGE_VIRAGE
#ifdef RICOCHEY_CANDIDAT_VOYAGE
        if(e.sauvegarde!=AvisSauvegarde::Aucun){
            const bool erreur=e.sauvegarde==AvisSauvegarde::Echec;
            const int hauteur=erreur?118:68;
            cadre(w/2-179,h/2-hauteur/2,358,hauteur,noir,erreur?rose:cyan);
            aide=texteSauvegarde(e.sauvegarde,e.langue);
            aideRentre=texte(w/2-169,h/2-(erreur?48:16),338,32,aide,19,encre,true,true,4);
            if(erreur){
                aideRentre&=texte(w/2-169,h/2-8,338,23,traduire(e.langue,
                    L"R / A   Réessayer",L"R / A   Retry",L"R / A   Reintentar"),14,cyan,true,true,3);
                aideRentre&=texte(w/2-169,h/2+21,338,22,traduire(e.langue,
                    L"Fermer pour quitter sans ce point",L"Close to quit without this save",
                    L"Cierra para salir sin guardar"),12,calme,true,true,3);
            }
        }else
#endif
        // La boucle arrête les pas à zéro vie. Un titre Win32 modifié seul
        // laisse le dernier vol à l'écran, sans indiquer comment le quitter.
        if(e.vies<=0){
            const auto tr=[&](const wchar_t* fr,const wchar_t* en,const wchar_t* es){return traduire(e.langue,fr,en,es);};
            cadre(w/2-179,h/2-59,358,118,noir,rose);
            texte(w/2-169,h/2-50,338,27,tr(L"FIN DE PARTIE",L"GAME OVER",L"FIN DE PARTIDA"),19,encre,true);
            texte(w/2-169,h/2-19,338,21,L"SCORE   "+std::to_wstring(e.score),13,calme,true);
            aide=e.voyage?tr(L"R / A   REPRENDRE AU DERNIER SAS",L"R / A   RESUME AT LAST CHECKPOINT",L"R / A   VOLVER AL ÚLTIMO CONTROL"):
                           tr(L"R / A   NOUVEAU VOL",L"R / A   NEW RUN",L"R / A   NUEVO VUELO");
            aideRentre=texte(w/2-169,h/2+7,338,22,aide,14,cyan,true,true,4);
            texte(w/2-169,h/2+31,338,20,tr(L"T / Y   RETOUR AU TITRE",L"T / Y   BACK TO TITLE",L"T / Y   VOLVER AL INICIO"),12,encre,true);
        }else
#endif
        if(e.pause){
            const auto tr=[&](const wchar_t* fr,const wchar_t* en,const wchar_t* es){return traduire(e.langue,fr,en,es);};
            cadre(w/2-146,h/2-42,292,84,noir,cyan);
            texte(w/2-142,h/2-38,284,24,tr(L"PAUSE",L"PAUSED",L"PAUSA"),15,encre,true);
            texte(w/2-142,h/2-13,284,21,tr(L"ÉCHAP / A : REPRENDRE · T / Y : TITRE",
                L"ESC / A: RESUME · T / Y: TITLE",L"ESC / A: CONTINUAR · T / Y: INICIO"),11,encre,true,true,3);
            texte(w/2-142,h/2+9,284,23,tr(L"D : DÉMO DEPUIS LE TITRE · C : CONFORT",
                L"D: DEMO FROM TITLE · C: COMFORT",L"D: DEMO DESDE INICIO · C: CONFORT"),10,calme,true,true,3);
        }
        GdiFlush();
        precedent=e;return true;
    }
};
}
