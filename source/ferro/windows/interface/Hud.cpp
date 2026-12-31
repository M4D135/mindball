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

// Le dessin garde son tampon. Ferro possède la géométrie des commandes,
// les états du clavier et de la souris, et la signature du dernier dessin.
struct ZoneHud { toile::Rectangle rect; Clic clic; };
static_assert(sizeof(ZoneHud)==40 && offsetof(ZoneHud,clic)==32);
struct Interaction;
struct ClicHud {Action action;int valeur;};
extern "C" {
    Interaction* ferro_hud_creer();
    void ferro_hud_liberer(Interaction*);
    void ferro_hud_invalider(Interaction*);
    std::uint64_t ferro_hud_revision(const Interaction*);
    bool ferro_hud_commencer(Interaction*,Ecran,int,double,const double*,size_t);
    void ferro_hud_zone(Interaction*,const ZoneHud&);
    void ferro_hud_terminer(Interaction*,std::uint8_t*,size_t,unsigned,unsigned);
    ClicHud ferro_hud_clic(Interaction*,double,double,bool,bool);
    void ferro_hud_effacer(Interaction*,bool);
    bool ferro_hud_tabuler(Interaction*,Ecran,int,bool,bool);
    ClicHud ferro_hud_confirmer(const Interaction*,Ecran);
}
struct Hud::Dessin {
    toile::Image image;
    Interaction* commandes=ferro_hud_creer();
    ~Dessin(){ferro_hud_liberer(commandes);}
};
Hud::Hud(bool enPoints):dessin(std::make_unique<Dessin>()),points(enPoints){}
Hud::~Hud()=default;
std::uint64_t Hud::revision() const{return ferro_hud_revision(dessin->commandes);}
Clic Hud::clic(double x,double y) const{const auto c=ferro_hud_clic(dessin->commandes,x,y,points,false);return {c.action,c.valeur};}
Clic Hud::presser(double x,double y){const auto c=ferro_hud_clic(dessin->commandes,x,y,points,true);return {c.action,c.valeur};}
void Hud::relacher(){ferro_hud_effacer(dessin->commandes,true);}
void Hud::effacerFocus(){ferro_hud_effacer(dessin->commandes,false);}
bool Hud::tabuler(Ecran courant,int direction,Vol){
    return ferro_hud_tabuler(dessin->commandes,courant,direction,courant!=Ecran::Jeu,courant==Ecran::Titre);
}
Clic Hud::confirmerFocus(Ecran courant) const{const auto c=ferro_hud_confirmer(dessin->commandes,courant);return {c.action,c.valeur};}
const std::uint8_t* Hud::dessiner(int largeur,int hauteur,const Etat& etat,const Partie& jeu,double echelle){
    auto& d=*dessin;
    if(largeur<=0||hauteur<=0){
        ferro_hud_invalider(d.commandes);return nullptr;
    }
    if(!std::isfinite(echelle)||echelle<=0)echelle=1.;
    const auto& t=trip::courant();
    const auto& aventure=jeu.jeuTrip().aventure;
    // Dimensions, préférences et état visibles sur les deux plateformes.
    std::vector<double> signature{double(largeur),double(hauteur),echelle,double(etat.ecran),
        double(etat.confort),double(etat.reduireTransparence),double(etat.pleineDefinition),
        double(etat.langue),double(etat.avertissement),double(etat.langueAvertissement),
        double(t.voyages),double(trip::horsJeu(t)),double(t.matin)};
    const bool cockpit=etat.ecran>=Ecran::Jeu && imagetrip::cockpit(jeu.enTrip());
    signature.push_back(double(cockpit));
    signature.push_back(double(imagetrip::astral(jeu.enTrip())));
    etat.marquerOptions(signature);
    jeutrip::marquer(signature,aventure,trip::horsJeu(t));
    if(!ferro_hud_commencer(d.commandes,etat.ecran,etat.avertissement,echelle,signature.data(),signature.size()))return d.image.pixels.data();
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
        ferro_hud_zone(d.commandes,{r,{action,valeur}});
    });
    ferro_hud_terminer(d.commandes,d.image.pixels.data(),d.image.pixels.size(),largeur,hauteur);
    return d.image.pixels.data();
}
}
