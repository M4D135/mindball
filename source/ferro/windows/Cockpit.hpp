#pragma once
#include <windows.h>
#include "../Partie.hpp"
#include "../BossVoyage.hpp"
#include "../ConsigneVoyage.hpp"
#include "../CloisonBriques.hpp"
#include "../Son.hpp"
#include "VerreCockpit.hpp"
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
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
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
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
    AvisSauvegarde sauvegarde=AvisSauvegarde::Aucun;
#endif
    bool termine=false,avanceSuspendue=false;
    int largeurVue=0,hauteurVue=0;
    bool operator==(const EtatCockpit&)const=default;
    bool bilanOuAttente()const{
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
        if(sauvegarde!=AvisSauvegarde::Aucun)return true;
#endif
        return termine||vies<=0||pause;
    }
};
inline std::wstring statutEffacement(const EtatCockpit& e){
    if(!e.avanceSuspendue||e.secondesDemo>=0||e.bilanOuAttente())return {};
    const int n=6-e.cibles;
    if(!n)return traduire(e.langue,L"Ouverture du sas",L"Airlock opening",L"Abriendo la esclusa");
    const auto debut=traduire(e.langue,L"Avance suspendue · ",L"Holding position · ",L"Avance en pausa · ");
    const auto fin=n==1?traduire(e.langue,L" cible à briser",L" target left",L" blanco restante"):
                        traduire(e.langue,L" cibles à briser",L" targets left",L" blancos restantes");
    return debut+std::to_wstring(n)+fin;
}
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
    EtatCockpit resultat{e.Stage+1,ch,j.nbStages(),cibles,sceaux,requis,j.polariteVoyage(),
        int(std::clamp(e.PierceTime/7.f,0.f,1.f)*32),int(std::max(e.Speed,0.f)/10)*10,
        e.Lives,e.Score,e.Combo,demo?std::max(0,int(Partie::secondesPresentation)-int(e.Tick/120)):-1,portrait,j.arcade(),j.ancreVoyage(ch),j.sortieArcade(),
        j.chargePrise()||j.chargeExpiree(),e.bBallStuck,turbo,e.bShield,confort,
        e.Mode==ERicocheyRunMode::Infinite,j.chocCoque()>.08f,pause,std::move(nom),langue,phase,passage,alternateur
#ifdef RICOCHEY_VOYAGE_VIRAGE
        ,j.voyageLong()&&e.bServiceDiffere
#endif
    };
    resultat.termine=j.victoire();
    resultat.avanceSuspendue=j.avanceSuspendue();
    return resultat;
}
class Cockpit {
    VerreCockpit verre;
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
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    bool turboTraceQA()const{return precedent&&precedent->turbo;}
#endif
    bool compteurComplet()const{return compteurRentre;}
    bool aideComplete()const{return aideRentre;}
    const std::wstring& aideAffichee()const{return aide;}
    bool tracer(const EtatCockpit& e){
        if(precedent==e)return false;
        // Conserver les proportions des lettres et des pastilles lors du
        // passage 16:9 ↔ 9:16. Borner la DIB pour les formats extrêmes.
        const bool mesure=e.largeurVue>0&&e.hauteurVue>0;
        const double ratio=mesure?double(e.largeurVue)/e.hauteurVue:1.;
        const int W=e.portrait?440:mesure?std::clamp(int(std::lround(540*ratio)),768,956):956;
        const int H=mesure?std::clamp(int(std::lround(W/ratio)),e.portrait?468:400,1024):(e.portrait?956:440);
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
            encre=RGB(242,250,255),calme=RGB(193,217,235),rose=RGB(255,131,199),vert=RGB(131,248,203);
        const COLORREF cyan=e.confort?RGB(148,225,223):RGB(110,242,235);
        const COLORREF ambre=e.confort?RGB(255,207,158):RGB(255,183,108);
        auto box=[&](int x,int y,int a,int b,COLORREF c){
            const auto br=CreateSolidBrush(c);const RECT r{x,y,x+a,y+b};FillRect(dc,&r,br);DeleteObject(br);
        };
        using V=VerreCockpit;
        const auto vitre=[&](V::Emplacement place,int x,int y,int a,int b,COLORREF ton){
            verre.poser(place,pixels,w,h,x,y,a,b,ton,e.confort);
        };
        auto capsule=[&](int x,int y,int a,int b,COLORREF c){
            const auto br=CreateSolidBrush(c);
            const auto fond=SelectObject(dc,br),trait=SelectObject(dc,GetStockObject(NULL_PEN));
            RoundRect(dc,x,y,x+a,y+b,b,b);
            SelectObject(dc,trait);SelectObject(dc,fond);DeleteObject(br);
        };
        const auto panneau=[&](int largeur,int hauteur,COLORREF ton){
            const int haut=(h-hauteur)/2;
            vitre(V::Dialogue,(w-largeur)/2,haut,largeur,hauteur,ton);
            capsule(w/2-19,haut+7,38,3,ton);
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
                const auto f=CreateFontW(-corps,0,0,0,size>=15?FW_BOLD:FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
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
            const int iw=e.portrait?84:126,ix=sens?w-iw-9:9,iy=y-58;
            vitre(sens?V::Droite:V::Gauche,ix,iy,iw,48,sens?vert:(e.alerte?ambre:cyan));
            capsule(ix+iw/2-8,iy+4,16,2,sens?vert:(e.alerte?ambre:cyan));
            const auto tr=[&](const wchar_t* fr,const wchar_t* en,const wchar_t* es){return traduire(e.langue,fr,en,es);};
            const auto cadran=sens?tr(L"INTÉGRITÉ",L"INTEGRITY",L"INTEGRIDAD"):
                e.portrait?tr(L"MOTEUR",L"ENGINE",L"MOTOR"):tr(L"PROPULSION",L"THRUST",L"IMPULSO");
            texte(ix+4,iy+7,iw-8,16,cadran,e.portrait?9:11,calme,true,true,2);
            const auto vies=std::to_wstring(std::max(0,e.vies))+
                (e.vies==1?tr(L" VIE",L" LIFE",L" VIDA"):tr(L" VIES",L" LIVES",L" VIDAS"));
            const auto texteBas=sens?(e.armure?tr(L"BOUCLIER",L"SHIELD",L"ESCUDO"):vies):
                e.alerte?(e.portrait?tr(L"CHOC COQUE",L"IMPACT",L"IMPACTO"):tr(L"TURBO COUPÉ",L"BOOST OFF",L"TURBO INACTIVO")):
                e.lancer?(e.portrait?tr(L"EN ATTENTE",L"READY",L"LISTO"):tr(L"BILLE AU REPOS",L"BALL AT REST",L"BOLA EN REPOSO")):
                e.turbo?tr(L"TURBO",L"BOOST",L"TURBO"):std::to_wstring(e.vitesse);
            texte(ix+4,iy+21,iw-8,22,texteBas,e.portrait?11:14,sens?(e.armure?vert:encre):(e.turbo||e.alerte?ambre:cyan),true,true,4);
        }
        compteurRentre=aideRentre=false;
        aide.clear();
        if(e.voyage){
            const int x=w/2-142,top=e.portrait?28:18;
            constexpr const wchar_t* secteurs[]={L"EFFACEMENT 6",L"RÉSONANCE",L"ESSAIM",L"OBSERVATOIRE",L"DÉPHASEUR",L"VORTEX",L"HORIZON"};
            const bool progression=e.ancre&&(e.chapitre==0||e.chapitre==2);
            const int hauteur=e.nbSceaux?61:progression?78:60;
            vitre(V::Cap,x,top,284,hauteur,rose);
            capsule(x+11,top+13,10,9,rose);
            capsule(x+206,top+11,2,13,RGB(149,134,170));
            // Le compteur a sa propre colonne, sans recouvrir le chapitre.
            // Garder les espaces de « 106 / 160 », y compris en portrait.
#ifdef RICOCHEY_VOYAGE_VIRAGE
            if(!e.ancre&&!e.nbSceaux)
                texte(x+22,top+5,181,24,traduire(e.langue,L"TRAVERSÉE",L"PASSAGE",L"TRAVESÍA"),17,encre,true);
            else
#endif
            texte(x+22,top+5,181,24,e.nbSceaux?e.nom:e.chapitre==0&&e.ancre?
                traduire(e.langue,L"EFFACEMENT 6",L"WIPEOUT 6",L"BORRADO 6"):secteurs[std::clamp(e.chapitre,0,6)],17,encre,true);
            compteurRentre=texte(x+209,top+7,68,20,std::to_wstring(e.section)+L" / "+std::to_wstring(e.total),10,calme,true,true,1);
            if(e.chapitre==0&&e.ancre)for(int j=0;j<6;++j)
                capsule(x+31+j*38,top+34,30,6,j<e.cibles?rose:RGB(113,108,148));
            if(e.chapitre==2&&e.ancre){
                capsule(x+30,top+34,224,6,acier);if(e.percee)capsule(x+30,top+34,224*e.percee/32,6,vert);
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
            if(e.bilanOuAttente())aide.clear();
#endif
            if(e.nbSceaux){
                const auto titre=e.passageBoss?tr(L"SAS OUVERT",L"AIRLOCK OPEN",L"ESCLUSA ABIERTA"):
                    e.sceaux==e.nbSceaux?tr(L"OUVERTURE DU SAS",L"AIRLOCK OPENING",L"ABRIENDO LA ESCLUSA"):
                    std::wstring(tr(L"MODULES",L"MODULES",L"MÓDULOS"))+L"   "+std::to_wstring(e.sceaux)+L" / "+std::to_wstring(e.nbSceaux);
                texte(x+5,top+28,274,21,titre,13,e.passageBoss?vert:encre,true);
            }else if(const auto statut=statutEffacement(e);!statut.empty()){
                // La ligne sous les six repères reste indépendante du rappel
                // de service, entre les instruments du bas.
                compteurRentre&=texte(x+8,top+hauteur-32,268,26,statut,13,encre,true,true,5);
            }else if(aide.empty()){
                const bool bilan=e.bilanOuAttente();
                const auto titreEtat=bilan?tr(L"VOYAGE",L"JOURNEY",L"VIAJE"):txt;
                texte(x+8,top+hauteur-32,268,26,titreEtat,12,bilan?calme:e.sortie?vert:encre,true,true,5);
            }
            if(!aide.empty()){
                // Entre les instruments latéraux, au-dessus du bord du cockpit.
                // L'ouverture et la trajectoire gardent le milieu de l'image.
                const int marge=(e.portrait?84:126)+15;
                const int largeur=std::min(w-2*marge,310);
                const int bas=y-40;
                if(largeur>20){
                    const int gauche=(w-largeur)/2;
                    vitre(V::Conseil,gauche,bas,largeur,32,cyan);
                    aideRentre=texte(gauche+9,bas+2,largeur-18,27,aide,12,
                        e.phase==consignevoyage::Phase::Avancer?vert:encre,true,true,4);
                }
            }
        }else{
            vitre(V::Cap,w/2-121,18,242,52,cyan);
            const bool tuto=e.secondesDemo>=0;
            const auto tr=[&](const wchar_t* fr,const wchar_t* en,const wchar_t* es){return traduire(e.langue,fr,en,es);};
            const auto mode=tuto?tr(L"DÉMO",L"DEMO",L"DEMO"):tr(L"INFINI",L"ENDLESS",L"INFINITO");
            texte(w/2-114,23,228,20,mode+std::wstring(tr(L"   ·   SECTEUR ",L"   ·   SECTOR ",L"   ·   SECTOR "))+std::to_wstring(e.section),13,encre,true,true,5);
            texte(w/2-114,43,228,20,tuto?std::to_wstring(e.secondesDemo)+tr(L" s   ·   ÉCHAP : QUITTER",L" s   ·   ESC: QUIT",L" s   ·   ESC: SALIR"):
                L"SCORE "+std::to_wstring(e.score)+L"   ·   COMBO "+std::to_wstring(e.combo),11,calme,true);
        }
#ifdef RICOCHEY_VOYAGE_VIRAGE
#if defined(RICOCHEY_CANDIDAT_VOYAGE) || defined(RICOCHEY_VOYAGE_DIRECT)
        if(e.sauvegarde!=AvisSauvegarde::Aucun){
            const bool erreur=e.sauvegarde==AvisSauvegarde::Echec;
            const int hauteur=erreur?136:72;
            panneau(358,hauteur,erreur?rose:cyan);
            aide=texteSauvegarde(e.sauvegarde,e.langue);
            aideRentre=texte(w/2-169,h/2-(erreur?47:13),338,32,aide,19,encre,true,true,4);
            if(erreur){
                aideRentre&=texte(w/2-169,h/2-8,338,23,traduire(e.langue,
                    L"R / A   Réessayer",L"R / A   Retry",L"R / A   Reintentar"),14,cyan,true,true,3);
                aideRentre&=texte(w/2-169,h/2+25,338,22,traduire(e.langue,
                    L"Fermer pour quitter sans ce point",L"Close to quit without this save",
                    L"Cierra para salir sin guardar"),12,calme,true,true,3);
            }
        }else
#endif
        // Les deux fins arrêtent le vol. L’action suivante reste visible en jeu.
        if(e.vies<=0||e.termine){
            const auto tr=[&](const wchar_t* fr,const wchar_t* en,const wchar_t* es){return traduire(e.langue,fr,en,es);};
            panneau(358,148,e.termine?vert:rose);
            const auto bilan=e.termine?tr(L"VOYAGE TERMINÉ",L"JOURNEY COMPLETE",L"VIAJE COMPLETADO")
                                      :tr(L"FIN DE PARTIE",L"GAME OVER",L"FIN DE PARTIDA");
            const bool titreComplet=texte(w/2-169,h/2-50,338,27,bilan,19,encre,true,true,6);
            texte(w/2-169,h/2-19,338,21,L"SCORE   "+std::to_wstring(e.score),13,calme,true);
            aide=e.termine?tr(L"R / A   RECOMMENCER",L"R / A   PLAY AGAIN",L"R / A   VOLVER A JUGAR"):
                 e.voyage?tr(L"R / A   REPRENDRE AU DERNIER SAS",L"R / A   RESUME AT LAST CHECKPOINT",L"R / A   VOLVER AL ÚLTIMO CONTROL"):
                           tr(L"R / A   NOUVEAU VOL",L"R / A   NEW RUN",L"R / A   NUEVO VUELO");
            aideRentre=texte(w/2-169,h/2+7,338,22,aide,14,cyan,true,true,6)&&titreComplet;
            texte(w/2-169,h/2+31,338,20,tr(L"T / Y   RETOUR AU TITRE",L"T / Y   BACK TO TITLE",L"T / Y   VOLVER AL INICIO"),12,encre,true);
        }else
#endif
        if(e.pause){
            const auto tr=[&](const wchar_t* fr,const wchar_t* en,const wchar_t* es){return traduire(e.langue,fr,en,es);};
            panneau(354,118,cyan);
            texte(w/2-164,h/2-41,328,28,tr(L"PAUSE",L"PAUSED",L"PAUSA"),19,encre,true);
            texte(w/2-164,h/2-9,328,22,tr(L"ÉCHAP / A : REPRENDRE · T / Y : TITRE",
                L"ESC / A: RESUME · T / Y: TITLE",L"ESC / A: CONTINUAR · T / Y: INICIO"),13,cyan,true,true,3);
            texte(w/2-164,h/2+16,328,24,tr(L"D : DÉMO DEPUIS LE TITRE · C : CONFORT",
                L"D: DEMO FROM TITLE · C: COMFORT",L"D: DEMO DESDE INICIO · C: CONFORT"),12,calme,true,true,3);
        }
        GdiFlush();
        precedent=e;return true;
    }
};
}
