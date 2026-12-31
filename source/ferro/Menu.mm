// Référence indépendante CoreGraphics du banc de parité. Non liée au jeu.
// Adaptation macOS des tracés de Private/UI/RicocheyMenuWidget.cpp (UE 5.8).
// Les dimensions virtuelles servent au dessin et aux zones de clic. Seule la
// toile FERRO applique le facteur d'échelle de l'écran Retina.
#include "Menu.hpp"
#include "FormatFenetre.hpp"
#include "VerreUI.hpp"
#include "Partie.hpp"
#include "VirageVoyage.hpp"
#include "BossVoyage.hpp"
#include "ConsigneVoyage.hpp"
#include "CloisonBriques.hpp"
#include "RicocheyOriginalArtSpec.h"
#include "essai/Semis.hpp"
#include "essai/trip/ImageTrip.hpp"
#include "essai/trip/Avertissement.hpp"
#include <CoreText/CoreText.h>
#include <ImageIO/ImageIO.h>
#import <Foundation/Foundation.h>
#include <cmath>
#include <iterator>

#ifndef UE_ARRAY_COUNT
#define UE_ARRAY_COUNT(x) std::size(x)
#endif
#include "heritage/moteur/Private/RicocheyStrings.cpp"

namespace ui {
Clic Menu::clic(double x,double y) const {return chercher(x,y,nullptr);}
Clic Menu::presser(double x,double y){return chercher(x,y,&appui);}
// Navigation commune, sans conserver d'adresse de l'hôte dans Ferro.
static_assert(sizeof(Clic)==8 && int(Action::Sensibilite)==19 && int(Action::VoyageV3)==30);
static_assert(int(Action::Quitter)==34 && int(Action::Avertissement)==35);
constexpr bool menuTrip=true;
struct ClicNatif {Action action;int valeur;};
extern "C" {
    ClicNatif ferro_menu_chercher(const void*,size_t,double,double,CGRect*);
    bool ferro_menu_tabuler(const void*,size_t,Ecran,Ecran,int,Vol,bool,int*);
    ClicNatif ferro_menu_confirmer(const void*,size_t,Ecran,Ecran,bool,int);
    void ferro_menu_focus(CGContextRef,CGRect,CGRect);
}
Clic Menu::chercher(double x,double y,CGRect* cible) const {
    static_assert(sizeof(Zone)==40 && offsetof(Zone,clic)==32);
    const auto c=ferro_menu_chercher(zones.data(),zones.size(),x,y,cible);
    return {c.action,c.valeur};
}
bool Menu::tabuler(Ecran courant,int direction,Vol vol){
    return ferro_menu_tabuler(zones.data(),zones.size(),ecranZones,courant,direction,vol,menuTrip,&focusIndex);
}
Clic Menu::confirmerFocus(Ecran courant) const {
    const auto c=ferro_menu_confirmer(zones.data(),zones.size(),ecranZones,courant,menuTrip,focusIndex);
    return {c.action,c.valeur};
}
void Menu::dessinerFocus(CGContextRef ctx) const {
    const bool actif=confirmerFocus(ecranZones).action!=Action::Aucune;
    ferro_menu_focus(ctx,appui,actif?zones[focusIndex].rect:CGRectZero);
}

namespace {
using T = ERicocheyText;
const char* Str(T cle) { return FRicocheyStrings::Get(cle); }
const char* traduction(const char* fr, const char* en, const char* es) {
    return FRicocheyUserSettings::LanguageIndex==1 ? en : FRicocheyUserSettings::LanguageIndex==2 ? es : fr;
}
FLinearColor melange(FLinearColor a, FLinearColor b, float t) {
    return {std::lerp(a.R,b.R,t),std::lerp(a.G,b.G,t),std::lerp(a.B,b.B,t),std::lerp(a.A,b.A,t)};
}
float melange(float a,float b,float t) { return std::lerp(a,b,t); }
const FLinearColor Ink(0.88f, 0.96f, 1.00f, 1.00f);
const FLinearColor Muted(0.42f, 0.57f, 0.72f, 1.00f);
const FLinearColor Cyan(0.00f, 0.88f, 1.00f, 1.00f);
const FLinearColor Green(0.05f, 0.96f, 0.28f, 1.00f);
const FLinearColor Orange(1.00f, 0.50f, 0.00f, 1.00f);
const FLinearColor Magenta(1.00f, 0.00f, 0.56f, 1.00f);
const FLinearColor Violet(0.45f, 0.24f, 1.00f, 1.00f);


// Les hôtes empruntent la même toile Ferro. Les coordonnées restent virtuelles.
struct FDrawCanvas;
struct PorteCockpit {int metres; FLinearColor suite[2];};
static_assert(sizeof(PorteCockpit)==36 && sizeof(FLinearColor)==16 && sizeof(FVector2D)==16);
extern "C" {
    void ferro_cg_encre(const FDrawCanvas&,FLinearColor);
    void ferro_cg_trait(const FDrawCanvas&,FLinearColor,double);
    void ferro_cg_boite(const FDrawCanvas&,double,double,double,double,FLinearColor);
    void ferro_cg_bordure(const FDrawCanvas&,double,double,double,double,FLinearColor,double);
    void ferro_cg_capsule(const FDrawCanvas&,double,double,double,double,FLinearColor);
    void ferro_cg_verre_menu(const FDrawCanvas&,double,double,double,double,double,FLinearColor,bool,float,float,bool);
    void ferro_cg_cercle(const FDrawCanvas&,double,double,double,FLinearColor,double);
    void ferro_cg_polyligne(const FDrawCanvas&,const FVector2D*,size_t,FLinearColor,double);
    void ferro_cg_quad(const FDrawCanvas&,FVector2D,FVector2D,FVector2D,FVector2D,FLinearColor);
    void ferro_cg_degrade(const FDrawCanvas&,FVector2D,FVector2D,FVector2D,FVector2D,FLinearColor,FLinearColor,FLinearColor,FLinearColor);
    void ferro_cg_texte_menu(const FDrawCanvas&,double,double,double,double,const char*,double,FLinearColor,bool,bool);
    void ferro_cg_cadre_menu(const FDrawCanvas&,float,float,float,float,const char*,FLinearColor,int);
    void ferro_cg_pause_menu(const FDrawCanvas&,float,float,float,float);
    float ferro_cg_largeur_led(int,float);
    void ferro_cg_chiffres_led(const FDrawCanvas&,float,float,const char*,float,FLinearColor);
    void ferro_cg_bille_menu(const FDrawCanvas&,float,float,float,bool);
    void ferro_cg_orientation_menu(const FDrawCanvas&,float,float,bool,FLinearColor);
    void ferro_cg_verriere(const FDrawCanvas&,float,float,bool,float,bool,bool,bool,bool,bool,const PorteCockpit*);
}
struct FDrawCanvas {
    CGContextRef ctx;
    double sx,sy,k;
    int langue=FRicocheyUserSettings::LanguageIndex;
    bool solide=false;
    FDrawCanvas(CGContextRef gc,double w,double h,double l,double t):
        ctx(gc),sx(w/l),sy(h/t),k(std::min(sx,sy)) {}
    CGRect Rect(double x,double y,double w,double h) const {return CGRectMake(x*sx,y*sy,w*sx,h*sy);}
    void encre(FLinearColor c){ferro_cg_encre(*this,c);}
    void trait(FLinearColor c,double e){ferro_cg_trait(*this,c,e);}
    void Box(double x,double y,double w,double h,FLinearColor c){ferro_cg_boite(*this,x,y,w,h,c);}
    void Border(double x,double y,double w,double h,FLinearColor c,double e=2){ferro_cg_bordure(*this,x,y,w,h,c,e);}
    void capsule(double x,double y,double w,double h,FLinearColor c){ferro_cg_capsule(*this,x,y,w,h,c);}
    void Verre(double x,double y,double w,double h,double r,FLinearColor c,bool actif=false,float alpha=.80f,float presence=1.f,bool lumineux=false){
        ferro_cg_verre_menu(*this,x,y,w,h,r,c,actif,alpha,presence,lumineux);
    }
    void Line(std::initializer_list<FVector2D> p,FLinearColor c,double e=1){ferro_cg_polyligne(*this,p.begin(),p.size(),c,e);}
    void Circle(double x,double y,double r,int,FLinearColor c,double e=1){ferro_cg_cercle(*this,x,y,r,c,e);}
    void Quad(FVector2D a,FVector2D b,FVector2D c,FVector2D d,FLinearColor couleur){ferro_cg_quad(*this,a,b,c,d,couleur);}
    void QuadGradient(FVector2D a,FVector2D b,FVector2D c,FVector2D d,FLinearColor ca,FLinearColor cb,FLinearColor cc,FLinearColor cd){
        ferro_cg_degrade(*this,a,b,c,d,ca,cb,cc,cd);
    }
    void Centered(double x,double y,double w,double h,const FString& s,double taille,FLinearColor c,bool gras=false){
        ferro_cg_texte_menu(*this,x,y,w,h,s.c_str(),taille,c,gras,true);
    }
    void Text(double x,double y,const FString& s,double taille,FLinearColor c,bool gras=false){
        ferro_cg_texte_menu(*this,x,y,0,0,s.c_str(),taille,c,gras,false);
    }
};
static_assert(sizeof(FDrawCanvas)==40 && offsetof(FDrawCanvas,solide)==36);
void DrawFramedButton(FDrawCanvas& c,float x,float y,float w,float h,const FString& s,FLinearColor t,int taille){
    ferro_cg_cadre_menu(c,x,y,w,h,s.c_str(),t,taille);
}
void DrawLedDigits(FDrawCanvas& c,float x,float y,const FString& s,float h,FLinearColor t){
    ferro_cg_chiffres_led(c,x,y,s.c_str(),h,t);
}


void boutonPause(FDrawCanvas& c,float x,float y,float w,float h){ferro_cg_pause_menu(c,x,y,w,h);}
void DrawChromeOrb(FDrawCanvas& c,float x,float y,float r,bool actif){ferro_cg_bille_menu(c,x,y,r,actif);}
void DrawLayoutSwitchIcon(FDrawCanvas& c,float x,float y,bool portrait,FLinearColor t){ferro_cg_orientation_menu(c,x,y,portrait,t);}
float LedWidth(int n,float h){return ferro_cg_largeur_led(n,h);}

const FLinearColor EncreUI(.004f,.010f,.022f,1);
const FLinearColor RailUI(.085f,.17f,.22f,.95f), EtiquetteUI(.45f,.61f,.72f,.96f);
const FLinearColor BaliseUI(.06f,.76f,.79f,1), PrismeUI(.91f,.40f,.68f,1);
template<class Hit>
void boutonUI(FDrawCanvas& c,Hit hit,float x,float y,float w,float h,const char* titre,
              FLinearColor accent,int taille,Action action,int valeur=0,bool premier=false) {
    c.Verre(x,y,w,h,std::min(16.f,h*.47f),accent,premier);
    c.Centered(x+5,y,w-10,h,titre,taille,Ink,true);
    hit(c.Rect(x,y,w,h),action,valeur);
}
#include "essai/trip/AffichageTrip.hpp"
} // namespace


void Menu::dessiner(CGContextRef ctx,double largeur,double hauteur,const Etat& etat,const Partie& jeu) {
    zones.clear();
    if(ecranZones!=etat.ecran){ecranZones=etat.ecran;effacerFocus();relacher();}
    if(!ctx || largeur<=0 || hauteur<=0) return;
    auto AddHit=[&](CGRect rect,Action action,int valeur=0) {
        if(action==Action::Confort) valeur=!valeur;
        zones.push_back({rect,{action,valeur}});
    };
    FRicocheyUserSettings::LanguageIndex=std::clamp(etat.langue,0,2);
    const bool bPortrait=hauteur>largeur;
    if(jeu.enTrip()&&(etat.ecran==Ecran::Titre||etat.ecran==Ecran::Options)){
        const float w=bPortrait?440:956,h=bPortrait?956:440;
        FDrawCanvas c(ctx,largeur,hauteur,w,h);
        accueilTrip(c,bPortrait,w,h,etat,AddHit);
        dessinerFocus(ctx);return;
    }
    const auto& State=jeu.etat();
    const float W=bPortrait?440:956, H=bPortrait?956:440;
    FDrawCanvas C(ctx,largeur,hauteur,W,H);
    C.solide=etat.confort||etat.reduireTransparence;
    if(imagetrip::cockpit(jeu.enTrip()))
        ferro_cg_verriere(C,W,H,bPortrait,State.Speed,etat.boost,State.bShield,etat.confort,etat.palette,false,nullptr);
    dessinerTrip(C,bPortrait,W,H,etat,jeu,AddHit);
    dessinerFocus(ctx);
}
}
