#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#undef TEXT
#undef interface
#endif
#include "Hud.hpp"
#include "Police.hpp"
#include "../../Partie.hpp"
#include "../../essai/trip/ImageTrip.hpp"
#include "../../VerreUI.hpp"
#include "../../essai/trip/Avertissement.hpp"
#include "../../essai/trip/Nom.hpp"

extern "C" bool ferro_verriere_echelle(std::uint8_t*,size_t,unsigned,unsigned,bool,double);

namespace ui {
namespace {
using namespace toile;
thread_local int langue=0;
const char* traduction(const char* fr,const char* en,const char* es){
    return langue==1?en:langue==2?es:fr;
}
enum class T {Pause,Resume};
const char* Str(T t){
    return t==T::Pause?traduction("PAUSE","PAUSE","PAUSA"):traduction("REPRENDRE","RESUME","REANUDAR");
}
void boutonPause(FDrawCanvas& c,float x,float y,float w,float h){
    c.Verre(x,y,w,h,std::min(16.f,h*.48f),{.35f,.62f,1.f},false,.74f);
    for(float dx:{-5.f,1.75f})c.capsule(x+w*.5f+dx,y+h*.27f,3.25f,h*.46f,Ink);
}
void DrawChromeOrb(FDrawCanvas& C, const float CenterX, const float CenterY, const float Radius, const bool bActive)
{
    const int32 Segments = 44;

    if (bActive)
    {
        C.Circle(CenterX, CenterY, Radius * 1.34f, Segments,
            FLinearColor(0.10f, 0.62f, 1.0f, 0.20f), Radius * 0.42f);
    }

    const int32 Rings = 9;   // degrade du corps plus continu
    for (int32 Ring = Rings; Ring >= 1; --Ring)
    {
        const float T = static_cast<float>(Ring) / static_cast<float>(Rings);
        const float R = Radius * T;
        const FLinearColor Shell = bActive
            ? melange(FLinearColor(0.58f, 0.72f, 0.88f), FLinearColor(0.03f, 0.06f, 0.13f), T)
            : melange(FLinearColor(0.16f, 0.18f, 0.22f), FLinearColor(0.02f, 0.03f, 0.05f), T);
        C.Circle(CenterX, CenterY, R, Segments, Shell, FMath::Max(1.0f, Radius * 0.22f));
    }

    if (bActive)
    {
        C.Circle(CenterX, CenterY + Radius * 0.34f, Radius * 0.56f, Segments,
            FLinearColor(0.20f, 0.52f, 0.86f, 0.55f), Radius * 0.26f);

        C.Circle(CenterX - Radius * 0.34f, CenterY - Radius * 0.36f, Radius * 0.20f, 20,
            FLinearColor(0.96f, 0.99f, 1.0f, 0.95f), Radius * 0.22f);

        C.Circle(CenterX, CenterY, Radius * 0.97f, Segments,
            FLinearColor(0.55f, 0.80f, 1.0f, 0.60f), FMath::Max(0.8f, Radius * 0.11f));
    }
    else
    {
        C.Circle(CenterX, CenterY, Radius * 0.95f, Segments,
            FLinearColor(0.22f, 0.25f, 0.30f, 0.55f), FMath::Max(0.8f, Radius * 0.10f));
    }
}
template<class Hit>
void boutonUI(FDrawCanvas& c,Hit hit,float x,float y,float w,float h,const char* titre,
              FLinearColor accent,int taille,Action action,int valeur=0,bool premier=false) {
    c.Verre(x,y,w,h,std::min(16.f,h*.47f),accent,premier);
    c.Centered(x+5,y,w-10,h,titre,taille,Ink,true);
    hit(c.Rect(x,y,w,h),action,valeur);
}

// Les règles de mise en page, les libellés, les écrans et leurs zones de
// sélection sont lus dans les mêmes fichiers que l'application Metal.
#define TRIP_TOILE_PORTABLE
#include "../../essai/trip/AffichageTrip.hpp"
#undef TRIP_TOILE_PORTABLE
}

struct Hud::Dessin {
    struct Zone { toile::Rectangle rect; Clic clic; };
    toile::Image image;
    std::vector<Zone> zones;
    Ecran ecran=Ecran::Titre;
    int panneau=-1,focus=-1,appui=-1;
    std::vector<double> marque;
    std::uint64_t revision{};

    int chercher(double x,double y) const{
        for(int i=int(zones.size())-1;i>=0;--i)if(zones[i].rect.contient(x,y))return i;
        return -1;
    }
    Clic bouton(int i) const{return i>=0&&i<int(zones.size())?zones[i].clic:Clic{};}
    void surligner(){
        const double k=image.dpi;
        if(bouton(appui).action!=Action::Aucune){
            auto r=zones[appui].rect.interieur(2*k);
            if(r.w>=4*k&&r.h>=4*k)image.contour(r,18*k,1.8*k,{.76f,1,.98f,.93f},{.01f,.04f,.11f,.21f});
        }
        if(bouton(focus).action!=Action::Aucune){
            auto r=zones[focus].rect.interieur(3*k);
            if(r.w>=2*k&&r.h>=2*k){
                image.contour(r,19*k,5*k,{.01f,.025f,.048f,.96f});
                image.contour(r,19*k,2*k,{.93f,1,.95f,1});
            }
        }
    }
};
Hud::Hud():dessin(std::make_unique<Dessin>()){}
Hud::~Hud()=default;
std::uint64_t Hud::revision() const{return dessin->revision;}
Clic Hud::clic(double x,double y) const{return dessin->bouton(dessin->chercher(x,y));}
Clic Hud::presser(double x,double y){
    dessin->appui=dessin->chercher(x,y);
    return dessin->bouton(dessin->appui);
}
void Hud::relacher(){dessin->appui=-1;}
void Hud::effacerFocus(){dessin->focus=-1;}
bool Hud::tabuler(Ecran courant,int direction,Vol){
    auto& d=*dessin;
    const int n=int(d.zones.size());
    if(!direction||courant!=d.ecran||!n||(courant==Ecran::Jeu&&!d.panneau))return false;
    d.focus=d.focus<0?(direction>0?(courant==Ecran::Titre&&n>1?1:0):n-1):(d.focus+(direction>0?1:-1)+n)%n;
    return true;
}
Clic Hud::confirmerFocus(Ecran courant) const{
    return courant==dessin->ecran?dessin->bouton(dessin->focus):Clic{};
}
const std::uint8_t* Hud::dessiner(int largeur,int hauteur,const Etat& etat,const Partie& jeu,double echelle){
    auto& d=*dessin;
    if(largeur<=0||hauteur<=0){
        d.marque.clear();d.zones.clear();effacerFocus();relacher();return nullptr;
    }
    if(!std::isfinite(echelle)||echelle<=0)echelle=1.;
    if(d.ecran!=etat.ecran||d.panneau!=etat.avertissement){
        effacerFocus();relacher();
        d.ecran=etat.ecran;d.panneau=etat.avertissement;
    }
    const auto& t=trip::courant();
    const auto& aventure=jeu.jeuTrip().aventure;
    // Le même jeu de valeurs que dans Mac.mm évite de refaire une toile 4K à
    // chaque image pour une pause ou un indicateur inchangé.
    std::vector<double> signature{double(largeur),double(hauteur),echelle,double(etat.ecran),
        double(etat.confort),double(etat.reduireTransparence),double(etat.pleineDefinition),
        double(etat.langue),double(etat.avertissement),double(etat.langueAvertissement),
        double(t.voyages),double(trip::horsJeu(t)),double(t.matin),double(d.focus),double(d.appui)};
    const bool cockpit=etat.ecran>=Ecran::Jeu && imagetrip::cockpit(jeu.enTrip());
    signature.push_back(double(cockpit));
    signature.push_back(double(imagetrip::astral(jeu.enTrip())));
    etat.marquerOptions(signature);
    jeutrip::marquer(signature,aventure,trip::horsJeu(t));
    if(signature==d.marque)return d.image.pixels.data();
    d.zones.clear();
    d.image.ouvrir(largeur,hauteur,echelle);
    const bool portrait=hauteur>largeur;
    const float w=portrait?440:956,h=portrait?956:440;
    toile::FDrawCanvas c(d.image,largeur/echelle,hauteur/echelle,w,h);
    c.pause=etat.ecran==Ecran::Pause&&!etat.avertissement;
    c.solide=etat.confort||etat.reduireTransparence;
    if(cockpit)ferro_verriere_echelle(d.image.pixels.data(),d.image.pixels.size(),largeur,hauteur,c.solide,echelle);
    langue=std::clamp(etat.langue,0,2);
    dessinerTrip(c,portrait,w,h,etat,jeu,[&](toile::Rectangle r,Action action,int valeur){
        if(action==Action::Confort)valeur=!valeur;
        d.zones.push_back({r,{action,valeur}});
    });
    d.surligner();
    d.marque=std::move(signature);
    ++d.revision;
    return d.image.pixels.data();
}
}
