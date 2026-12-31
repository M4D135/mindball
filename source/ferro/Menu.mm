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
#ifdef RICOCHEY_ESSAI
#include "essai/Semis.hpp"
#endif
#ifdef RICOCHEY_TRIP
#include "essai/trip/ImageTrip.hpp"
#include "essai/trip/Avertissement.hpp"
#endif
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
bool Etat::disponible() const {
    return mode>=0&&mode<=4&&FRicocheyModeCatalog::CanStart(ERicocheyRunMode(mode),infini);
}

Clic Menu::clic(double x,double y) const {return chercher(x,y,nullptr);}
Clic Menu::presser(double x,double y){return chercher(x,y,&appui);}
// Navigation commune, sans conserver d'adresse de l'hôte dans Ferro.
static_assert(sizeof(Clic)==8 && int(Action::Sensibilite)==19 && int(Action::VoyageV3)==30);
#ifdef RICOCHEY_TRIP
static_assert(int(Action::Quitter)==34 && int(Action::Avertissement)==35);
constexpr bool menuTrip=true;
#else
constexpr bool menuTrip=false;
#endif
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
FString statutEffacement(const Partie& jeu,const Etat& vue,int detruites){
    if(vue.ecran!=Ecran::Jeu||vue.demo||!jeu.avanceSuspendue()||jeu.perdu())return {};
    const int n=6-detruites;
    if(!n)return traduction("Ouverture du sas","Airlock opening","Abriendo la esclusa");
    if(n==1)return traduction("Avance suspendue · 1 cible à briser","Holding position · 1 target left",
                              "Avance en pausa · 1 blanco restante");
    return FString::Printf(traduction("Avance suspendue · %d cibles à briser","Holding position · %d targets left",
                                      "Avance en pausa · %d blancos restantes"),n);
}
const char* titreVoyage(const Partie& jeu){
    if(bossvoyage::estBoss(jeu.stage()))return jeu.stage().Name.c_str();
    const int chapitre=jeu.chapitreVoyage(jeu.etat().Stage);
    if(!jeu.ancreVoyage(chapitre))
        return traduction("TRAVERSÉE","TRAVERSE","TRAVESÍA");
    switch(chapitre){
        case 0:return traduction("EFFACEMENT 6","WIPEOUT 6","BORRADO 6");
        case 1:return traduction("RÉSONANCE","RESONANCE","RESONANCIA");
        case 2:return traduction("ESSAIM","SWARM","ENJAMBRE");
        case 3:return traduction("OBSERVATOIRE","OBSERVATORY","OBSERVATORIO");
        case 4:return traduction("DÉPHASEUR","PHASE SHIFTER","DESFASADOR");
        case 5:return traduction("VORTEX","VORTEX","VÓRTICE");
        case 6:return traduction("HORIZON","HORIZON","HORIZONTE");
        default:return traduction("TRAVERSÉE","TRAVERSE","TRAVESÍA");
    }
}
FString format(const char* modele, std::initializer_list<FString> valeurs) {
    FString texte(modele);
    int i=0;
    for (const auto& v : valeurs) texte.ReplaceInline("{"+std::to_string(i++)+"}",v);
    return texte;
}
FString chiffre(int n) { return std::to_string(n); }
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

CGImageRef imageDuPont(){
    static const auto image=[]() -> CGImageRef {
        NSURL* url=[NSBundle.mainBundle URLForResource:@"Pont-R01" withExtension:@"jpg"];
        if(!url)return nullptr;
        auto src=CGImageSourceCreateWithURL((__bridge CFURLRef)url,nullptr);
        if(!src)return nullptr;
        auto img=CGImageSourceCreateImageAtIndex(src,0,nullptr);
        CFRelease(src);
        return img;
    }();
    return image;
}

// La couleur indirecte du pont vient de l'illustration embarquée. La
// miniature filtrée est calculée une fois, même sur un écran Retina.
void fondDuPont(FDrawCanvas& c,float w,float h){
    const auto rectangle=c.Rect(0,0,w,h);
    c.Box(0,0,w,h,{.003f,.008f,.025f,1.f});
    if(c.solide)return;
    static const auto diffusion=[]() -> CGImageRef {
        const auto source=imageDuPont();
        if(!source)return nullptr;
        auto espace=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        auto pixels=CGBitmapContextCreate(nullptr,18,12,8,0,espace,kCGImageAlphaPremultipliedLast);
        CGColorSpaceRelease(espace);
        if(!pixels)return nullptr;
        CGContextSetInterpolationQuality(pixels,kCGInterpolationHigh);
        CGContextDrawImage(pixels,CGRectMake(0,0,18,12),source);
        auto image=CGBitmapContextCreateImage(pixels);
        CGContextRelease(pixels);
        return image;
    }();
    if(diffusion){
        CGContextSaveGState(c.ctx);
        CGContextTranslateCTM(c.ctx,0,rectangle.size.height);
        CGContextScaleCTM(c.ctx,1,-1);
        CGContextSetInterpolationQuality(c.ctx,kCGInterpolationHigh);
        CGContextSetAlpha(c.ctx,.27);
        CGContextDrawImage(c.ctx,rectangle,diffusion);
        CGContextRestoreGState(c.ctx);
    }
    // Éclairage du pupitre. Il demeure visible même sans le JPEG facultatif.
    static auto espace=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto halo=[&](float x,float y,float rayon,CGFloat r,CGFloat g,CGFloat b,CGFloat a){
        const CGFloat couleurs[]{r,g,b,a, r,g,b,0};
        auto degrade=CGGradientCreateWithColorComponents(espace,couleurs,nullptr,2);
        auto centre=CGPointMake(x*rectangle.size.width,y*rectangle.size.height);
        CGContextDrawRadialGradient(c.ctx,degrade,centre,0,centre,rayon*std::max(rectangle.size.width,rectangle.size.height),0);
        CGGradientRelease(degrade);
    };
    halo(.02f,.63f,.44f,.04,.68,.77,.25);
    halo(.89f,.13f,.61f,.38,.28,.96,.32);
    halo(.59f,.99f,.64f,.005,.028,.095,.89);
}

struct IdentificationPont {
    FString version,build;
    FString plaque() const {
        if(version.empty()||build.empty())return {};
        return FString::Printf(traduction("VERSION %s  /  BUILD %s","VERSION %s  /  BUILD %s","VERSIÓN %s  /  BUILD %s"),
                              version.c_str(),build.c_str());
    }
};
static IdentificationPont identificationPont(NSBundle* bundle){
    const auto lire=[&](NSString* cle)->FString {
        id champ=[bundle objectForInfoDictionaryKey:cle];
        if(![champ isKindOfClass:NSString.class])return {};
        const char* valeur=[static_cast<NSString*>(champ) UTF8String];
        return valeur?FString(valeur):FString{};
    };
    return {lire(@"CFBundleShortVersionString"),lire(@"CFBundleVersion")};
}

// Dock de départ : une vraie verrière de vol enchâssée dans le pupitre,
// deux destinations sur le même bornier ; la démo appartient au service.
template<class Hit>
void titre(FDrawCanvas& c,bool portrait,const Etat& e,Hit hit){
    using C=FLinearColor;
    const float w=portrait?440:1280,h=portrait?956:720,m=portrait?24:42;
    const C nuit(.003f,.006f,.012f), acier(.025f,.042f,.060f), creux(.007f,.014f,.024f);
    const C fil(.075f,.13f,.18f), claire(.56f,.71f,.81f);
    const C aqua(.16f,.86f,.79f), ambre(1.f,.55f,.19f), froid(.56f,.71f,.79f);
    const float yService=portrait?774.f:603.f;
    fondDuPont(c,w,h);
    c.Verre(m-12,9,w-2*m+24,50,22,aqua,false,.48f);
    c.capsule(m+6,21,25,4,aqua);c.capsule(m+35,21,6,4,ambre);
#ifdef RICOCHEY_KIT_ISOLE
    c.Text(m+6,31,"QA  /  PROFIL TEST",portrait?12:14,claire,true);
#elif defined(RICOCHEY_CANDIDAT_VOYAGE)
    c.Text(m+6,31,"VOYAGE C1",portrait?13:14,claire,true);
#else
    c.Text(m+6,31,"FERRO   /   R-01",portrait?13:14,claire,true);
#endif

    // Les deux champs sont lus dans le bundle de l'app lancée, jamais
    // de la page de téléchargement ni d'un numéro compilé dans le rendu.
    static const auto identification=identificationPont(NSBundle.mainBundle);
    const auto version=identification.plaque();
    const float ox=w-m-(portrait?42.f:57.f);
    c.Centered(w*.5f+(portrait?-50.f:61.f),17,(portrait?191.f:336.f),30,version,portrait?13:15,froid,true);
    c.Verre(ox,17,w-m-ox,33,13,aqua);
    c.Text(ox+7,26,"D",10,claire,true);
    DrawLayoutSwitchIcon(c,ox+(portrait?19:31),23,portrait,aqua);
    hit(c.Rect(ox,17,w-m-ox,33),Action::Orientation,0);

    const float vx=portrait?m:543.f,vy=portrait?175.f:97.f;
    const float vw=w-vx-m,vh=portrait?244.f:473.f, coin=portrait?22.f:30.f;
    c.Verre(vx,vy,vw,vh,coin,aqua,false,.38f);
    const FVector2D v0(vx+7,vy+7),v1(vx+vw-7,vy+7),v2(vx+vw-7,vy+vh-7),v3(vx+7,vy+vh-7);
    CGContextSaveGState(c.ctx);
    const auto cadrePhoto=c.Rect(vx+7,vy+7,vw-14,vh-14);
    auto contour=CGPathCreateWithRoundedRect(cadrePhoto,(coin-6)*c.k,(coin-6)*c.k,nullptr);
    CGContextAddPath(c.ctx,contour);CGContextClip(c.ctx);
    if(const auto image=imageDuPont()){
        const auto place=c.Rect(vx+5,vy+7,vw-10,vh-14);
        const auto iw=double(CGImageGetWidth(image)),ih=double(CGImageGetHeight(image));
        const auto k=std::max(place.size.width/iw,place.size.height/ih);
        const auto iwVue=iw*k,ihVue=ih*k;
        const auto cadre=CGRectMake(CGRectGetMidX(place)-iwVue*.5,CGRectGetMidY(place)-ihVue*.49,iwVue,ihVue);
        CGContextSaveGState(c.ctx);
        CGContextTranslateCTM(c.ctx,0,2*cadre.origin.y+cadre.size.height);
        CGContextScaleCTM(c.ctx,1,-1); CGContextDrawImage(c.ctx,cadre,image);
        CGContextRestoreGState(c.ctx);
    }else{
        // Repli original sans ressource : facettes et liserés du sas,
        // sans ajouter une autre marque ou un environnement de vitrine.
        const FVector2D g(vx+vw*.54f,vy+vh*.53f);
        const FVector2D hl(vx,vy),hr(vx+vw,vy),br(vx+vw,vy+vh),bl(vx,vy+vh);
        auto vers=[&](FVector2D p,float u){return p+(g-p)*u;};
        c.QuadGradient(hl,hr,g,g,C(.032f,.070f,.13f),C(.058f,.031f,.090f),creux,creux);
        c.QuadGradient(hl,g,g,bl,C(.018f,.094f,.13f),creux,creux,C(.052f,.13f,.15f));
        c.QuadGradient(hr,br,g,g,C(.085f,.029f,.075f),C(.11f,.039f,.055f),creux,creux);
        c.QuadGradient(bl,g,g,br,acier,creux,creux,C(.092f,.063f,.09f));
        for(float u:{.04f,.28f,.47f,.61f,.72f,.81f,.89f,.94f}){
            const auto v=u+(1-u)*.06f;
            c.Quad(vers(hl,u),vers(hr,u),vers(hr,v),vers(hl,v),melange(fil,aqua,.14f*(1-u)));
            c.Quad(vers(hr,u),vers(br,u),vers(br,v),vers(hr,v),melange(fil,ambre,.22f*(1-u)));
            c.Line({vers(bl,u),vers(hl,u),vers(hr,u),vers(br,u)},melange(fil,aqua,.46f*(1-u)),1.6f);
            c.Line({vers(bl,u),vers(br,u)},melange(fil,ambre,.34f*(1-u)),1.2f);
        }
        DrawChromeOrb(c,g.X,g.Y,portrait?27.f:43.f,true);
    }
    c.QuadGradient(v0,v1,{v1.X,vy+40},{v0.X,vy+40},C(0,0,0,.40f),C(0,0,0,.40f),C(0,0,0,0),C(0,0,0,0));
    c.QuadGradient({vx,vy+vh-60},{vx+vw,vy+vh-60},v2,v3,C(0,0,0,0),C(0,0,0,0),C(0,0,0,.28f),C(0,0,0,.32f));
    CGContextRestoreGState(c.ctx);
    c.trait({.43f,.74f,.85f,.52f},.84);
    CGContextAddPath(c.ctx,contour);CGContextStrokePath(c.ctx);CGPathRelease(contour);

    c.Text(m-2,portrait?81:111,"RICOCHEY",portrait?53:69,Ink,true);
    c.capsule(m,portrait?151:200,33,3,aqua);c.capsule(m+37,portrait?151:200,12,3,ambre);
    const float x=m,cw=portrait?w-2*m:461.f,yo=portrait?442.f:239.f;
    c.Text(x,yo,traduction("DESTINATIONS","DESTINATIONS","DESTINOS"),portrait?15:16,claire,true);
    const float y=yo+34.f,pas=portrait?149.f:144.f,ch=portrait?134.f:130.f;
    // Le tunnel reste dans sa propre verrière, hors du matériau UI.
    const Vol choix=e.infini?e.vol:Vol::Voyage;
    auto destination=[&](float p,bool infini){
        using R=routevoyage::Action;
        using V3=routevoyage::EtatV3;
        const bool actif=choix==(infini?Vol::Infini:Vol::Voyage), moderne=!infini&&e.routeVoyageV3;
        const auto porte=e.porteVoyage();
        const bool jouable=infini?e.infini:!moderne||porte.principale!=R::Aucune;
        const int sas=moderne&&porte.principale==R::ReprendreCapsules?e.sasVoyageV3:e.repriseVoyage;
        const bool reprise=!infini&&sas>=0;
        const auto accent=infini?aqua:ambre;
        const float band=portrait?57.f:68.f,txt=x+band+14.f;
        c.Verre(x,p,cw,ch,22,accent,actif,.71f);
        c.Line({{x+band,p+12},{x+band,p+ch-12}},fil,1);
        c.Centered(x+7,p+13,band-11,19,infini?"02":"01",14,accent,true);
        const float px=x+band*.54f, py=p+ch*.60f;
        if(infini){
            // Deux lacets croisés, parcours génératif et rebouclé.
            c.Circle(px,py,15,28,fil,1);
            c.Line({{px-14,py},{px-8,py-6},{px-3,py-5},{px+4,py+5},{px+9,py+6},{px+14,py},
                    {px+9,py-6},{px+4,py-5},{px-3,py+5},{px-8,py+6},{px-14,py}},accent,1.7f);
        }else{
            // Trois sas en profondeur, distincts même en palette Confort.
            c.Border(px-14,py-12,28,24,accent,1.6f);
            c.Border(px-8,py-7,16,14,froid,1.2f);
            c.Box(px-2,py-1,4,2,accent);
        }
        c.Text(txt,p+8,infini?traduction("Infini","Endless","Infinito"):traduction("Voyage","Journey","Viaje"),portrait?31:35,Ink,true);
        c.Text(txt,p+56,infini?
            traduction("Parcours sans fin, généré à chaque vol","A new endless route on each flight","Ruta sin fin, distinta en cada vuelo"):
            moderne&&porte.capsules==V3::Invalide?
            FString(traduction("Sauvegarde capsules illisible","Capsule save unreadable","Guardado de cápsulas ilegible")):
            moderne&&porte.capsules==V3::Termine?
            FString(traduction("Voyage terminé · sauvegarde conservée","Journey complete · save kept","Viaje terminado · partida conservada")):
            reprise?FString::Printf(
                moderne&&porte.principale==R::ReprendreAncien?
                traduction("Ancien Voyage · sas %d / 160","Previous Journey · airlock %d / 160","Viaje anterior · esclusa %d / 160"):
                traduction("Reprise au sas %d / 160","Resume at airlock %d / 160","Continuar en esclusa %d / 160"),sas+1):
            FString(traduction("Campagne · 160 sections · 3 boss","Campaign · 160 stages · 3 bosses","Campaña · 160 tramos · 3 jefes")),portrait?14:15,claire);
        const float by=p+ch-38,bw=reprise?147.f:188.f;
        c.Verre(txt,by,bw,28,14,accent,actif&&jouable,.56f,1.f,actif&&jouable);
        const char* commande=jouable?(infini?traduction("DÉCOLLER","TAKE OFF","DESPEGAR"):reprise?
             traduction("REPRENDRE","CONTINUE","CONTINUAR"):
             moderne&&porte.principale==R::RecommencerCapsules?traduction("NOUVEAU","NEW RUN","NUEVA"):
             traduction("COMMENCER","BEGIN","EMPEZAR")):
            moderne?(porte.capsules==V3::Termine?traduction("TERMINÉ","COMPLETE","TERMINADO"):
            traduction("INDISPONIBLE","UNAVAILABLE","NO DISPONIBLE")):Str(T::Soon);
        c.Centered(txt+6,by,bw-12,28,commande,portrait?14:15,actif&&jouable?nuit:Ink,true);
        if(jouable)hit(c.Rect(x,p,cw,ch),infini?Action::Infini:Action::Arcade,moderne?int(porte.principale):0);
        if((!moderne&&reprise)||(moderne&&porte.secondaire!=R::Aucune)){
            const float bx=txt+bw+10,nbw=cw-(bx-x)-14;
            c.Verre(bx,by,nbw,28,13,accent);
            const auto texte=moderne&&porte.secondaire==R::ReprendreAncien?
                traduction("ANCIEN VOYAGE","PREVIOUS JOURNEY","VIAJE ANTERIOR"):
                traduction("NOUVEAU","NEW RUN","NUEVA");
            c.Centered(bx+4,by,nbw-8,28,texte,portrait?12:13,Ink,true);
            hit(c.Rect(bx,by,nbw,28),Action::NouveauVoyage,moderne?int(porte.secondaire):0);
        }
    };
    destination(y,false);destination(y+pas,true);

    c.Line({{m,yService},{w-m,yService}},fil,1);
    const float boutonY=yService+9.f, hauteur=portrait?68.f:44.f, demoW=portrait?177.f:269.f;
    auto borne=[&](float x,float largeur,const char* libelle,Action action){
        c.Verre(x,boutonY,largeur,hauteur,portrait?19:21,aqua);
        c.Centered(x+4,boutonY,largeur-8,hauteur,libelle,portrait?15:16,Ink,true);
        hit(c.Rect(x,boutonY,largeur,hauteur),action,0);
    };
    const float dx=m+9.f;
    c.Verre(dx,boutonY,demoW,hauteur,portrait?19:21,ambre);
    const float my=boutonY+hauteur*.5f;
    c.Quad({dx+14,my-6},{dx+24,my},{dx+14,my+6},{dx+14,my-6},ambre);
    const float libX=dx+35;
    c.Text(libX,boutonY+(portrait?10:3),traduction("Démo","Demo","Demo"),portrait?19:16,Ink,true);
    c.Text(libX,boutonY+(portrait?39:25),traduction("Vol automatique","Autopilot","Vuelo automático"),portrait?13:12,claire);
    hit(c.Rect(dx,boutonY,demoW,hauteur),Action::Demonstration,0);
    borne(dx+demoW+9,portrait?80.f:126.f,traduction("Aide","Help","Ayuda"),Action::Aide);
    borne(dx+demoW+(portrait?98.f:144.f),portrait?90.f:143.f,Str(T::FooterOptions),Action::Options);

#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(e.proposerVoyageV3){
        const float bx=portrait?m:755.f, by=portrait?851.f:603.f;
        const float bw=portrait?cw:445.f, bh=portrait?35.f:52.f;
        const auto reprendre=e.repriseVoyageV3>=0;
        const auto libelle=reprendre?FString::Printf(
            traduction("Reprendre les capsules · sas %d","Resume capsule trial · airlock %d","Retomar cápsulas · esclusa %d"),
            e.repriseVoyageV3+1):FString(traduction("Essai · capsules en vol","Trial · capsules in flight","Prueba · cápsulas en vuelo"));
        c.Verre(bx,by,bw,bh,13,froid);
        c.Centered(bx+8,by,bw-16,bh,libelle,portrait?15:16,Ink,true);
        hit(c.Rect(bx,by,bw,bh),Action::VoyageV3,e.repriseVoyageV3);
    }
#endif

    c.Text(m,portrait?885:684,traduction("TAB / CROIX : CHOISIR   ·   ENTRÉE / A : OUVRIR",
            "TAB / D-PAD: SELECT   ·   ENTER / A: OPEN","TAB / CRUCETA: ELEGIR   ·   INTRO / A: ABRIR"),portrait?12:12,claire,true);
    if(e.voyageNonSauve){
        const float ax=portrait?m:w-m-340,ay=portrait?912.f:672.f,aw=portrait?cw:340.f;
        c.Verre(ax,ay,aw,32,16,ambre,true);
        c.Centered(ax+8,ay,aw-16,32,
            traduction("Sauvegarde Voyage indisponible","Journey save unavailable","Guardado de viaje no disponible"),
            13,Ink,true);
    }
}

template<class Hit>
void carte(FDrawCanvas& C, const Etat& etat, Hit AddHit) {
    const int32 Cleared = std::clamp(etat.termines[0],0,50);
    const int32 BestEpisodeScore = etat.records[0];
    C.Centered(335,53,706,130,"RICOCHEY",77,Ink,true);
    C.capsule(640,175,63,5,Cyan);C.capsule(711,175,25,5,Orange);
    C.Verre(91,198,1194,697,32,Cyan,false,.72f);
    C.Centered(370.0f, 213.0f, 636.0f, 45.0f, Str(T::MapTitle), 32, Ink, true);
    const int32 NextStage = FMath::Min(Cleared, 49);
    const int32 SelectedChapter = NextStage / 4;
    C.Centered(430.0f, 258.0f, 516.0f, 20.0f,
        format(Str(T::MapStatsFormat), {chiffre(Cleared)}),
        13, FLinearColor(0.32f, 0.66f, 1.0f));
    C.capsule(112,284,1152,1,FLinearColor(.13f,.64f,.76f,.45f));
    const float CardW = 223.0f;
    const float CardH = 159.0f;
    auto CardPosition = [](const int32 Chapter)
    {
        const int32 Row = Chapter / 5;
        const int32 NaturalColumn = Chapter % 5;
        const int32 Column = Row % 2 == 1 ? 4 - NaturalColumn : NaturalColumn;
        return FVector2D(112.0f + Column * 232.0f, 293.0f + Row * 168.0f);
    };
    for (int32 Chapter = 0; Chapter < 12; ++Chapter)
    {
        const FVector2D Start = CardPosition(Chapter) + FVector2D(CardW * 0.5f, CardH * 0.5f);
        const FVector2D End = CardPosition(Chapter + 1) + FVector2D(CardW * 0.5f, CardH * 0.5f);
        const float Blend = static_cast<float>(Chapter) / 11.0f;
        const FLinearColor Path = melange(Cyan, Magenta, Blend);
        C.Line({Start, End}, FLinearColor(Path.R, Path.G, Path.B, 0.20f), 3.0f);
        C.Line({Start, End}, FLinearColor(Path.R, Path.G, Path.B, 0.42f), 1.0f);
    }
    for (int32 Chapter = 0; Chapter < 13; ++Chapter)
    {
        const FVector2D Position = CardPosition(Chapter);
        const float X = Position.X;
        const float Y = Position.Y;
        const int32 FirstIndex = Chapter * 4;
        const int32 LastIndex = FMath::Min(49, FirstIndex + 3);
        const int32 StageCount = LastIndex - FirstIndex + 1;
        const int32 ChapterCleared = FMath::Clamp(Cleared - FirstIndex, 0, StageCount);
        const bool bOpen = FirstIndex <= Cleared;
        const bool bSelected = Chapter == SelectedChapter;
        const FLinearColor Accent = bSelected ? Magenta : bOpen ? Green : FLinearColor(0.05f, 0.10f, 0.18f);
        C.Verre(X,Y,CardW,CardH,19,Accent,bSelected,.82f);
        C.Text(X + 11.0f, Y + 10.0f,
            format(Str(T::MapChapterFormat),
                {FString::Printf(TEXT("%02d"), Chapter + 1)}),
            21, bOpen ? Ink : FLinearColor(0.28f, 0.31f, 0.34f), true);
        C.Text(X + 11.0f, Y + 39.0f, FString::Printf(TEXT("S%d–%d"), FirstIndex + 1, LastIndex + 1), 13, bOpen ? Green : FLinearColor(0.09f, 0.14f, 0.20f));
        if (bOpen)
        {
            for (int32 Stage = 0; Stage < StageCount; ++Stage)
            {
                const float SX = X + 30.0f + Stage * 50.0f;
                const bool bStageCleared = FirstIndex + Stage < Cleared;
                const bool bStageNext = FirstIndex + Stage == NextStage;
                C.Centered(SX, Y + 83.0f, 35.0f, 18.0f, chiffre(FirstIndex + Stage + 1), 11,
                    bStageCleared
                        ? FLinearColor(0.38f, 0.90f, 0.55f)
                        : bStageNext ? Ink : FLinearColor(0.38f, 0.56f, 0.80f));
                C.Box(SX + 14.0f, Y + 104.0f, 7.0f, 7.0f,
                    bStageCleared
                        ? Orange
                        : bStageNext ? Cyan : FLinearColor(0.12f, 0.15f, 0.20f));
            }
            C.Centered(X + 70.0f, Y + 126.0f, 100.0f, 18.0f,
                FString::Printf(TEXT("%d/%d"), ChapterCleared, StageCount), 13,
                FLinearColor(0.54f, 0.66f, 0.83f), true);
            C.capsule(X + 9.0f, Y + 149.0f, CardW - 18.0f, 4.0f, FLinearColor(0.02f, 0.05f, 0.10f));
            C.capsule(X + 9.0f, Y + 149.0f, (CardW - 18.0f) * ChapterCleared / FMath::Max(1, StageCount), 4.0f, Accent);
        }
        else
        {
            C.Border(X + CardW - 33.0f, Y + 18.0f, 17.0f, 15.0f, FLinearColor(0.12f, 0.18f, 0.27f), 1.5f);
            C.Line({{X + CardW - 29.0f, Y + 18.0f}, {X + CardW - 29.0f, Y + 14.0f},
                {X + CardW - 20.0f, Y + 14.0f}, {X + CardW - 20.0f, Y + 18.0f}},
                FLinearColor(0.12f, 0.18f, 0.27f), 1.5f);
            C.Centered(X + 65.0f, Y + 126.0f, 100.0f, 18.0f,
                FString::Printf(TEXT("0/%d"), StageCount), 13, FLinearColor(0.15f, 0.22f, 0.32f), true);
        }
    }
    C.Centered(515.0f, 800.0f, 346.0f, 22.0f,
        format(Str(T::MapFooterFormat),
            {FString::Printf(TEXT("%02d"), SelectedChapter + 1), chiffre(NextStage + 1), chiffre(BestEpisodeScore)}),
        13, FLinearColor(0.58f, 0.74f, 0.92f));
    DrawFramedButton(C, 111.0f, 827.0f, 390.0f, 50.0f, Str(T::Close), FLinearColor(0.42f, 0.55f, 1.0f), 20);
    DrawFramedButton(C, 510.0f, 827.0f, 754.0f, 50.0f,
        format(Str(T::MapPlayFormat), {chiffre(NextStage + 1)}), Green, 20);
    AddHit(C.Rect(111.0f, 827.0f, 390.0f, 50.0f), Action::Retour);
    AddHit(C.Rect(510.0f, 827.0f, 754.0f, 50.0f), Action::CarteJouer, NextStage);
}

// Commandes des écrans secondaires : contrôle, état, sélection. Un seul bouton
// représente un réglage booléen ; tout son libellé est cliquable.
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
template<class Hit>
void options(FDrawCanvas& c,bool portrait,const Etat& e,Hit hit) {
    const float w=portrait?672:1280,h=portrait?1210:720;
    const float gx=portrait?32:60, cw=portrait?608:570, dx=portrait?gx:650;
    const FLinearColor ambre(.91f,.43f,.12f,1);
    fondDuPont(c,w,h);
    c.capsule(gx,23,25,4,PrismeUI);c.capsule(gx+29,23,6,4,ambre);
    c.Line({{gx,132},{w-gx,132}},RailUI,1.3f);
    c.Text(gx+45,17,traduction("FERRO   /   R-01   /   SERVICE","FERRO   /   R-01   /   SERVICE","FERRO   /   R-01   /   SERVICIO"),13,BaliseUI,true);
    c.Text(gx,54,Str(e.ecran==Ecran::Aide?T::FooterTutorial:T::OptionsTitle),portrait?40:48,Ink,true);
    boutonUI(c,hit,w-gx-154,53,154,43,traduction("RETOUR","BACK","VOLVER"),RailUI,14,Action::Retour);

    auto panneau=[&](float x,float y,float largeur,float haut,const char* titre,FLinearColor accent) {
        c.Verre(x,y,largeur,haut,22,accent,false,.72f);
        c.Text(x+16,y+11,titre,13,accent,true);
    };
    if(e.ecran==Ecran::Aide){
        const float ax=gx, aw=w-2*gx, ay=164, pas=portrait?107:74;
        panneau(ax,ay,aw,34+5*pas,traduction("COMMANDES DE VOL","FLIGHT CONTROLS","CONTROLES DE VUELO"),BaliseUI);
        const char* nom[]={
            traduction("Viser la bille","Aim at the ball","Apuntar a la bola"),
            traduction("Avancer / relancer","Drive / serve","Avanzar / lanzar"),
            traduction("Utiliser le turbo","Use boost","Usar el turbo"),
            traduction("Changer l’orientation","Switch orientation","Cambiar la orientación"),
            traduction("Mettre en pause","Pause the game","Pausar el juego")
        };
        const char* touche[]={
            traduction("SOURIS / STICK","MOUSE / STICK","RATÓN / STICK"),
            traduction("ESPACE / A / CLIC","SPACE / A / CLICK","ESPACIO / A / CLIC"),
            traduction("S / B / CLIC DROIT","S / B / RIGHT CLICK","S / B / CLIC DERECHO"),"D",
            traduction("ÉCHAP","ESC","ESC")
        };
        for(int i=0;i<5;++i){
            const float xx=ax+17, yy=ay+37+i*pas, ww=aw-34, tw=portrait?198:230;
            c.Verre(xx,yy,ww,pas-8,18,BaliseUI,false,.56f);
            c.Verre(xx+ww-tw-8,yy+12,tw,pas-32,15,BaliseUI,true,.58f);
            c.Text(xx+15,yy+(pas-8)*.29f,nom[i],portrait?17:20,Ink,true);
            c.Centered(xx+ww-tw-8,yy+4,tw,pas-16,touche[i],portrait?12:14,EtiquetteUI,true);
        }
        return;
    }
    const float yAff=152,yPilot=portrait?450:444,ySon=portrait?664:152,yLangue=portrait?974:444;
    panneau(gx,yAff,cw,277,traduction("AFFICHAGE & CONFORT","DISPLAY & COMFORT","PANTALLA Y COMODIDAD"),BaliseUI);
    panneau(gx,yPilot,cw,204,traduction("PILOTAGE","FLIGHT CONTROL","PILOTAJE"),ambre);
    panneau(dx,ySon,cw,portrait?284:277,traduction("AUDIO","AUDIO","AUDIO"),PrismeUI);
    panneau(dx,yLangue,cw,portrait?124:179,traduction("LANGUE","LANGUAGE","IDIOMA"),BaliseUI);

    auto interrupteur=[&](float x,float y,float largeur,int haut,const char* texte,const char* explication,
                           bool actif,Action action,FLinearColor voyant){
        c.Line({{x,y+haut},{x+largeur,y+haut}},{RailUI.R,RailUI.G,RailUI.B,.52f},.8f);
        c.Text(x+12,y+(explication?6:9),texte,16,Ink,true);
        if(explication)c.Text(x+12,y+27,explication,11,EtiquetteUI);
        const float tx=x+largeur-96, ty=y+(haut-22)*.5f;
        c.Verre(tx,ty,80,22,11,voyant,actif);
        c.capsule(tx+(actif?61:4),ty+4,14,14,actif?voyant:EtiquetteUI);
        const char* etat=actif?traduction("OUI","ON","SÍ"):traduction("NON","OFF","NO");
        c.Centered(tx+16,ty,48,22,etat,11,actif?voyant:EtiquetteUI,true);
        hit(c.Rect(x,y,largeur,haut),action,int(!actif));
    };
    const float xg=gx+16, xd=dx+16, largeur=cw-32;
    interrupteur(xg,yAff+37,largeur,52,traduction("Mode confort","Comfort mode","Modo cómodo"),
        traduction("Réduit les effets intenses et les distorsions.","Reduces intense effects and distortion.","Reduce los efectos intensos y la distorsión."),
        e.confort,Action::Confort,BaliseUI);
    interrupteur(xg,yAff+96,largeur,47,traduction("Contraste renforcé","High contrast","Contraste alto"),nullptr,
        e.palette,Action::Palette,BaliseUI);
    interrupteur(xg,yAff+149,largeur,47,traduction("Indicateurs agrandis","Larger HUD","Indicadores grandes"),nullptr,
        e.grandHUD,Action::GrandHUD,BaliseUI);
    interrupteur(xg,yAff+202,largeur,47,traduction("Plein écran","Full screen","Pantalla completa"),nullptr,
        e.pleinEcran,Action::PleinEcran,BaliseUI);

    auto curseur=[&](float x,float y,float ww,const char* legende,Action action,int valeur,int mini,int maxi,FLinearColor accent){
        const float fraction=std::clamp(float(valeur-mini)/(maxi-mini),0.f,1.f);
        const float sx=x+47, sw=ww-94, yy=y+26;
        c.Text(x,y,legende,13,Ink,true);
        c.Centered(x+ww-68,y-2,68,22,FString::Printf("%d %%",valeur),13,accent,true);
        c.capsule(sx,yy+13,sw,7,EncreUI);
        c.capsule(sx,yy+13,sw*fraction,7,accent);
        c.Verre(sx+sw*fraction-9,yy+7.5,18,18,9,accent,true,.95f,1.f,true);
        hit(c.Rect(sx,yy,sw,33),action,-1);
        boutonUI(c,hit,x,yy,37,33,"−",accent,17,action,std::max(mini,valeur-5));
        boutonUI(c,hit,x+ww-37,yy,37,33,"+",accent,17,action,std::min(maxi,valeur+5));
    };
    curseur(xg,yPilot+38,largeur,traduction("SENSIBILITÉ","SENSITIVITY","SENSIBILIDAD"),Action::Sensibilite,e.sensibilite,25,200,ambre);
    c.Text(xg,yPilot+105,traduction("DIFFICULTÉ","DIFFICULTY","DIFICULTAD"),12,EtiquetteUI,true);
    const char* niveau[]={traduction("Facile","Easy","Fácil"),traduction("Normal","Normal","Normal"),
                           traduction("Difficile","Hard","Difícil")};
    const float unit=(largeur-16)/3.f;
    for(int i=0;i<3;++i)
        boutonUI(c,hit,xg+i*(unit+8),yPilot+128,unit,36,niveau[i],ambre,14,Action::Difficulte,i,e.difficulte==i);

    interrupteur(xg,yPilot+169,largeur,30,
        traduction("Croisière rapide (+5 %)","Fast cruise (+5 %)","Crucero rápido (+5 %)"),
        nullptr,e.croisiereRapide,Action::CroisiereRapide,ambre);

    interrupteur(xd,ySon+37,largeur,34,traduction("Musique","Music","Música"),nullptr,e.musiqueActive,Action::MusiqueActive,PrismeUI);
    curseur(xd,ySon+82,largeur,traduction("VOLUME MUSICAL","MUSIC VOLUME","VOLUMEN DE MÚSICA"),Action::Musique,e.musique,0,100,PrismeUI);
    interrupteur(xd,ySon+153,largeur,34,traduction("Effets sonores","Sound effects","Efectos de sonido"),nullptr,e.sonActif,Action::SonActif,PrismeUI);
    curseur(xd,ySon+198,largeur,traduction("VOLUME DES EFFETS","EFFECTS VOLUME","VOLUMEN DE EFECTOS"),Action::Effets,e.effets,0,100,PrismeUI);
    const char* langues[]={"Français","English","Español"};
    for(int i=0;i<3;++i)
        boutonUI(c,hit,xd+i*(unit+8),yLangue+42,unit,39,langues[i],BaliseUI,15,Action::Langue,i,e.langue==i);
    if(!portrait)c.Text(xd,yLangue+104,traduction("Choisis la langue affichée dans le jeu.","Choose the language displayed in-game.",
                                               "Elige el idioma que se muestra en el juego."),12,EtiquetteUI);
    const float fy=portrait?1114:648;
    c.Text(gx,fy+13,traduction("TAB : PARCOURIR  ·  ENTRÉE : VALIDER",
        "TAB: BROWSE  ·  ENTER: SELECT","TAB: RECORRER  ·  INTRO: ELEGIR"),10,EtiquetteUI,true);
#if !defined(RICOCHEY_STORE_PREFLIGHT) && !defined(RICOCHEY_CANDIDAT_VOYAGE) && !defined(RICOCHEY_KIT_ISOLE)
    const float mw=portrait?292:300;
    boutonUI(c,hit,w-gx-mw,fy,mw,44,traduction("MISE À JOUR  [U]","CHECK FOR UPDATES  [U]","ACTUALIZACIONES  [U]"),
             BaliseUI,14,Action::MiseAJour,0,true);
#endif
}

template<class Hit>
void bilan(FDrawCanvas& c,bool portrait,const Etat& e,float w,float h,const FRicocheySimulationState& s,Hit hit,bool sas=false) {
    const bool pause=e.ecran==Ecran::Pause,victoire=e.ecran==Ecran::Victoire;
    const auto cadre=verreui::dialogue(portrait);
    const float pw=cadre.w,ph=cadre.h,px=cadre.x,py=cadre.y;
    const FLinearColor orClair(.95f,.65f,.15f,1), urgence(.91f,.21f,.31f,1);
    const auto accent=pause?BaliseUI:victoire?orClair:urgence;
    c.Box(0,0,w,h,{0,0,.02f,pause?.32f:.48f});
    c.Verre(px,py,pw,ph,cadre.rayon,accent,false,.62f);
    const char* repere=sas?traduction("SAS PRISME","PRISM AIRLOCK","ESCLUSA PRISMA"):
                           traduction("NAVETTE R-01","SHUTTLE R-01","NAVE R-01");
    c.Text(px+22,py+15,repere,10,accent,true);
    const char* titre=pause?Str(T::Pause):victoire?
        (sas?traduction("Traversée réussie","Passage complete","Travesía completada"):
             traduction("Mission accomplie","Mission complete","Misión cumplida")):
             traduction("Fin du vol","Flight ended","Fin del vuelo");
    c.Text(px+22,py+36,titre,portrait?25:32,Ink,true);
    c.Line({{px+22,py+87},{px+pw-22,py+87}},RailUI,1.25f);

    const auto section=FString::Printf("%s %d",traduction("SECTION","STAGE","SECCIÓN"),s.Stage+1);
    if(pause){
        c.Text(px+22,py+106,traduction("La partie est en attente.","Your run is paused.","La partida está en pausa."),portrait?16:18,Ink);
        c.Text(px+22,py+140,traduction("Reprends là où tu en étais.","Continue where you left off.","Continúa donde lo dejaste."),13,EtiquetteUI);
        c.Text(px+22,py+164,section,12,accent,true);
    }else{
        const auto score=FString::Printf("%03d",std::clamp(s.Score,0,9999999));
        c.Text(px+22,py+102,e.baremeScore==2?traduction("SCORE FERRO","FERRO SCORE","PUNTOS FERRO"):
            traduction("SCORE CLASSIQUE","CLASSIC SCORE","PUNTOS CLÁSICOS"),11,EtiquetteUI,true);
        const float taille=std::min(portrait?29.f:34.f,(pw*.49f)/(.88f*score.Len()));
        DrawLedDigits(c,px+22,py+125,score,taille,accent);
        if(!sas){
            const int record=e.records[std::clamp(e.mode,0,4)];
            const float col=px+pw*.58f;
            c.Text(col,py+102,e.nouveauRecord?Str(T::NewRecord):traduction("RECORD","BEST SCORE","RÉCORD"),portrait?10:12,accent,true);
            c.Text(col,py+125,FString::Printf("%d",record),21,Ink,true);
            c.Text(col,py+155,section,12,EtiquetteUI);
        }else{
            c.Text(px+pw*.55f,py+125,victoire?traduction("ROUTE VALIDÉE","ROUTE CLEARED","RUTA COMPLETADA"):
               section,portrait?11:13,EtiquetteUI,true);
        }
    }

    const float by=py+ph-64,bw=(pw-56)*.5f;
    boutonUI(c,hit,px+22,by,bw,43,Str(pause?T::Resume:T::Retry),accent,portrait?14:16,
             pause?Action::Reprendre:Action::Rejouer,0,true);
    if(pause)boutonUI(c,hit,px+pw-122,py+18,100,34,traduction("Aide","Help","Ayuda"),
                    RailUI,14,Action::Aide);
    boutonUI(c,hit,px+34+bw,by,bw,43,traduction("MENU PRINCIPAL","MAIN MENU","MENÚ PRINCIPAL"),
             RailUI,portrait?12:14,Action::Menu);
}
#ifdef RICOCHEY_ESSAI
#include "essai/Affichage.hpp"
#endif
#ifdef RICOCHEY_TRIP
#include "essai/trip/AffichageTrip.hpp"
#endif
} // namespace

#if defined(RICOCHEY_QA) && RICOCHEY_QA
void Menu::bandeauQA(CGContextRef ctx,double x,double y,double largeur,const char* libelle,const Etat& etat){
    if(largeur<28||!libelle)return;
    FDrawCanvas c(ctx,1,1,1,1);
    c.solide=etat.confort||etat.reduireTransparence;
    c.Verre(x,y,largeur,27,13.5,BaliseUI);
    c.Centered(x+9,y,largeur-18,27,libelle,12,Ink,true);
}
#endif

void Menu::tempsEffets(float dt){
    impact=std::max(0.f,impact-dt/.16f);
    danger=std::max(0.f,danger-dt/.30f);
    victoire=std::max(0.f,victoire-dt/.80f);
}

void Menu::pas(const Partie& jeu) {
    // Même courbe que les retours d'impact du pawn UE. Un évènement bref
    // reste visible même si le rendu regroupe plusieurs pas de simulation.
    if (jeu.etat().Tick <= 1) {
        impact=danger=victoire=0;
        debutParfait=-2;
    }
    tempsEffets(float(FRicocheySimulation::FixedDeltaSeconds));
    using E=ERicocheySimEvent;
    for(const auto& ev:jeu.evenements()) {
        switch(ev.Type) {
            case E::PaddleCatch:
                if(ev.bClutch || ev.Aux==int(ERicocheyPaddleCatchQuality::ClutchEdge))
                    debutParfait=jeu.etat().Tick*FRicocheySimulation::FixedDeltaSeconds;
                break;
            case E::PaddleMiss: danger=1.f; break;
            case E::Timeout: case E::GateHit: danger=std::max(danger,.85f); break;
            case E::GatePass: impact=std::max(impact,.55f); break;
            case E::PowerUp: impact=std::max(impact,.50f); break;
            case E::ShieldSave: impact=1.f; break;
            case E::Win: victoire=impact=1.f; break;
            default: break;
        }
    }
}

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
#ifdef RICOCHEY_TRIP
    if(jeu.enTrip()&&(etat.ecran==Ecran::Titre||etat.ecran==Ecran::Options)){
        const float w=bPortrait?440:956,h=bPortrait?956:440;
        FDrawCanvas c(ctx,largeur,hauteur,w,h);
        accueilTrip(c,bPortrait,w,h,etat,AddHit);
        dessinerFocus(ctx);return;
    }
#endif
    if(etat.ecran<=Ecran::Aide) {
        dernierStage=-1;
        if(!etat.aideEnPause)rappel={};
        dernierScore=dernierCombo=0;
        horloge=score=0;
        impact=danger=victoire=0;
        debutStage=debutScore=debutCombo=debutParfait=-2;
        if(etat.ecran==Ecran::Titre) {
            FDrawCanvas c(ctx,largeur,hauteur,bPortrait?440:1280,bPortrait?956:720);
            c.solide=etat.confort||etat.reduireTransparence;
            titre(c,bPortrait,etat,AddHit);
        } else if(etat.ecran==Ecran::Carte) {
            FDrawCanvas c(ctx,largeur,hauteur,1376,1032);
            c.solide=etat.confort||etat.reduireTransparence;
            fondDuPont(c,1376,1032);
            carte(c,etat,AddHit);
        } else {
            FDrawCanvas c(ctx,largeur,hauteur,bPortrait?672:1280,bPortrait?1210:720);
            c.solide=etat.confort||etat.reduireTransparence;
            options(c,bPortrait,etat,AddHit);
        }
        dessinerFocus(ctx);
        return;
    }

    const auto& State=jeu.etat();
    const float W=bPortrait?440:956, H=bPortrait?956:440;
    FDrawCanvas C(ctx,largeur,hauteur,W,H);
    C.solide=etat.confort||etat.reduireTransparence;
    auto badgeDemo=[&]{
        const float w=bPortrait?332.f:376.f,h=bPortrait?28.f:24.f,x=(W-w)*.5f,y=H-h-12.f;
        C.Verre(x,y,w,h,12,FLinearColor(.68f,.71f,.79f),false,.73f);
        C.Centered(x+5,y,w-10,h,traduction("DÉMO · Entrée / clic pour jouer · Échap pour quitter",
            "DEMO · Enter / click to play · Esc to exit","DEMO · Entrar / clic para jugar · Esc para salir"),bPortrait?13:11.5f,Ink,true);
    };
    if(etat.demo&&etat.planExterieurDemo){badgeDemo();return;}
    // Horloge de simulation : une pause gèle les effets de présentation.
    const PorteCockpit* cadrans=nullptr;
#ifdef RICOCHEY_ESSAI
    PorteCockpit porte{};
    if(const auto* m=jeu.essai()){
        const auto& s=m->etat();
        porte.metres=std::max(0,int((s.porte-s.distance)*.01f+.5f));
        for(int i=0;i<2;++i){
            const auto t=essai::teinte(int(s.file[i+1]));
            porte.suite[i]={t.r,t.g,t.b,1};
        }
        cadrans=&porte;
    }
#endif
    bool instruments=true;
#ifdef RICOCHEY_TRIP
    instruments=!jeu.enTrip();
    if(imagetrip::cockpit(jeu.enTrip()))
#endif
        ferro_cg_verriere(C,W,H,bPortrait,State.Speed,etat.boost,State.bShield,etat.confort,etat.palette,instruments,cadrans);
    auto consigne=[&](int code,const char* libelle){
        if(etat.ecran!=Ecran::Jeu||etat.demo)return;
        float alpha=rappel.lire(State.Stage,code,State.Tick,etat.confort);
        if(!libelle||alpha<=.002f)return;
        // Les deux instruments latéraux gardent leurs propres gabarits.
        // En portrait, le rappel s'arrête aux marges intérieures du cockpit.
        const float h=bPortrait?27.f:22.f, w=bPortrait?294.f:300.f;
        const float x=(W-w)*.5f,y=bPortrait?H-96.f:H-64.f-h;
        // La note cède devant la raquette rendue. Même projection que le
        // tunnel Metal ; ni déplacement de la visée, ni masque du verre.
#ifdef RICOCHEY_VOYAGE_VIRAGE
        const auto focaleAide=jeu.focale(jeu.voyageLong()||etat.confort);
        const auto oeil=jeu.voyageLong()?Partie::PointVue{0,0,State.Travel-focaleAide}:
            jeu.vueSecurisee(etat.confort);
#else
        const auto focaleAide=jeu.focale(etat.confort);
        const auto oeil=jeu.vueSecurisee(etat.confort);
#endif
        const auto monde=jeu.monde();
        const double z=State.Travel+FRicocheyOriginalArtSpec::PaddleDepth-oeil.z;
        if(z>2.){
            const auto demi=jeu.demiRaquette();
            const auto f=formatfenetre::focaleAffichee(focaleAide,largeur/hauteur,
                monde.X,monde.Y,oeil.x,oeil.y,z)/(2.*z);
            const auto sx=f*W/std::max(1.,monde.Y*largeur/hauteur);
            const auto sy=f*H/std::max(1.,monde.Y);
            const viragevoyage::Rappel rappelVue{
                oeil.x,oeil.y,oeil.z,State.Travel+FRicocheyOriginalArtSpec::PaddleDepth,
#ifdef RICOCHEY_VOYAGE_VIRAGE
                jeu.debutVirageVoyage(),
#else
                0.,
#endif
                monde.X,monde.Y,sx,sy,W,H,demi,x,y,w,h
            };
            const auto visible=[&](FVector2D p){
                return viragevoyage::ferro_visibilite_rappel(rappelVue,p.X,p.Y);
            };
            alpha*=visible(State.Paddle);
            if(State.bTwinActive)alpha*=visible(State.TwinPaddle);
        }
        if(alpha<=.002f)return;
        C.Verre(x,y,w,h,h*.49,BaliseUI,false,.79f,alpha);
        C.Centered(x+8,y,w-16,h,libelle,bPortrait?15:13,{Ink.R,Ink.G,Ink.B,alpha*.95f},true);
    };
#ifdef RICOCHEY_ESSAI
    if(jeu.essai()){
        dessinerEssai(C,bPortrait,W,H,etat,jeu,consigne,AddHit);
        dessinerFocus(ctx);
        return;
    }
#endif
#ifdef RICOCHEY_TRIP
    if(jeu.enTrip()){
        dessinerTrip(C,bPortrait,W,H,etat,jeu,AddHit);
        dessinerFocus(ctx);
        return;
    }
#endif
    if(jeu.arcade()){
        const float x=W*.5f-142.f,y=bPortrait?28.f:18.f;
        const FLinearColor accent(.98f,.38f,.70f);
        const int n=jeu.ciblesArcade();
        const int chapitre=jeu.chapitreVoyage(State.Stage);
        const bool ancre=jeu.ancreVoyage(chapitre);
        const bool boss=bossvoyage::estBoss(jeu.stage());
        const bool progression=boss||(ancre&&(chapitre==0||chapitre==2));
        const float haut=progression?48.f:26.f;
        // L’arrêt est une règle de la salle et dure parfois plus longtemps
        // que le rappel bas. Garder ce dernier libre pour le service.
        const auto statut=statutEffacement(jeu,etat,n);
        const bool retenue=!statut.empty();
        C.Verre(x,y,284,haut,13,accent,false,.80f);
        C.Centered(x,y+(retenue?1:3),284,retenue?19:21,titreVoyage(jeu),retenue?15:17,Ink,true);
        C.Centered(x+237,y+5,43,16,FString::Printf("%d / %d",State.Stage+1,jeu.nbStages()),9,Muted,true);
        if(retenue)C.Centered(x+8,y+27,268,18,statut,13,Ink,true);
        for(int k=0;k<6;++k){
            if(chapitre!=0||!ancre)break;
            const float ligne=y+(retenue?21:31);
            C.capsule(x+31+k*38,ligne,30,retenue?5:12,k<n?accent:FLinearColor(.11f,.065f,.21f,1.f));
            C.capsule(x+34+k*38,ligne+1,24,1,{.86f,.57f,.95f,.64f});
        }
        using P=consignevoyage::Phase;
        const int ciblesBoss=boss?jeu.noyauxDetruits():0,requisBoss=boss?bossvoyage::requis(jeu.stage()):0;
        bool passageBoss=false;
        if(boss)for(const auto& trou:jeu.stage().Gates[0].Holes){
            const auto h=FRicocheyLevelPack::EffectiveOpening(trou,jeu.temps(),jeu.monde());
            if(FRicocheyLevelPack::OpeningAdmits(h,FVector2D::ZeroVector,
                                                FRicocheyOriginalArtSpec::BallGameplayRadius))passageBoss=true;
        }
        const bool alternateur=cloisonbriques::prisme(jeu.stage());
        const float profondeurMur=alternateur?cloisonbriques::zPrisme:cloisonbriques::z;
        const bool mur=cloisonbriques::presente(jeu.stage())&&
            State.Travel>profondeurMur-2600.f&&State.Travel<profondeurMur+cloisonbriques::epaisseur;
        bool breche=false;
        if(mur){
            for(int i=0;i<jeu.stage().Obstacles.Num();++i)
                if(cloisonbriques::estBrique(jeu.stage().Obstacles[i])&&jeu.casse(i)){breche=true;break;}
        }
        const P phase=consignevoyage::lire({State.bBallStuck,chapitre==0&&ancre,
            jeu.sortieArcade(),boss,passageBoss,boss?ciblesBoss:n,State.Volleys,requisBoss,mur,breche});
        const char* aide=nullptr;
        switch(phase){
            case P::Viser:aide=traduction("Suis la bille · souris ou stick","Track the ball · mouse or stick","Sigue la bola · ratón o stick");break;
            case P::Renvoyer:aide=traduction("Renvoie la bille sur les cibles","Return the ball at the targets","Devuelve la bola a los blancos");break;
            case P::Relancer:aide=traduction("RELANCE · ESPACE OU A","SERVE · SPACE OR A","LANZA · ESPACIO O A");break;
            case P::Avancer:aide=boss?traduction("AVANCE · ESPACE OU A","DRIVE · SPACE OR A","AVANZA · ESPACIO O A"):
                traduction("SAS OUVERT · ESPACE OU A","AIRLOCK OPEN · SPACE OR A","ESCLUSA ABIERTA · ESPACIO O A");break;
            case P::SasInitial:
                if(!retenue)aide=traduction("Le sas s’ouvre","The airlock is opening","Se abre la esclusa");
                break;
            case P::Duel:aide=traduction("RENVOIE LA BILLE SUR LES MODULES","RETURN THE BALL AT THE MODULES","DEVUELVE LA BOLA A LOS MÓDULOS");break;
            case P::MurBriques:case P::Breche:
                if(alternateur){
                    aide=traduction("PASSE EN HAUT · BONUS SOUS LES BRIQUES","GO HIGH · BONUSES BELOW","PASA ARRIBA · BONOS ABAJO");
                    break;
                }
                if(phase==P::Breche){
                    aide=traduction("PASSE PAR LA BRÈCHE","THROUGH THE BREACH","CRUZA POR LA BRECHA");
                    break;
                }
                aide=traduction("CASSE LES BRIQUES","BREAK THE BRICKS","ROMPE LOS LADRILLOS");break;
            default:break;
        }
#ifdef RICOCHEY_VOYAGE_VIRAGE
        if(jeu.voyageLong()&&State.bServiceDiffere)aide=traduction("Déplace la raquette pour servir","Move the paddle to serve","Mueve la pala para sacar");
#endif
        const char* txt=!ancre?nullptr:
            chapitre==6?traduction("Vers la lumière","Into the light","Hacia la luz"):
            chapitre==5?traduction("Suis les anneaux","Thread the rings","Cruza los anillos"):
            chapitre==4?(jeu.polariteVoyage()<0?traduction("Voie azur","Azure route","Ruta azul"):
                jeu.polariteVoyage()>0?traduction("Voie ambre","Amber route","Ruta ámbar"):traduction("Voie neutre","Neutral route","Ruta neutra")):
            chapitre==3?traduction("Azur à gauche · Ambre à droite","Azure left · Amber right","Azul izq. · Ámbar der."):
            chapitre==2?(State.PierceTime>0?traduction("Percée active","Pierce active","Perforación activa"):
               (jeu.chargePrise()||jeu.chargeExpiree())?traduction("Franchis la formation","Through the formation","Cruza la formación"):
               traduction("Capte la charge avec la raquette","Catch the charge with the paddle","Captura la carga con la pala")):
            chapitre==1?traduction("Suis la bille","Follow the ball","Sigue la bola"):nullptr;
        if(ancre&&chapitre==2){
            C.capsule(x+30,y+33,224,6,{.13f,.23f,.28f,1.f});
            if(State.PierceTime>0)
                C.capsule(x+30,y+33,224.f*std::clamp(State.PierceTime/7.f,0.f,1.f),6,{.24f,1.f,.72f,1.f});
        }
        if(boss){
            const auto statut=passageBoss?FString(traduction("SAS OUVERT","AIRLOCK OPEN","ESCLUSA ABIERTA")):
                ciblesBoss==requisBoss?FString(traduction("OUVERTURE DU SAS","AIRLOCK OPENING","ABRIENDO LA ESCLUSA")):
                FString::Printf(traduction("MODULES  %d / %d","MODULES  %d / %d","MÓDULOS  %d / %d"),ciblesBoss,requisBoss);
            C.Centered(x,y+29,284,20,statut,14,passageBoss?Green:Ink,true);
        }
        const int valeur=chapitre==2?int(State.PierceTime>0)*2+int(jeu.chargePrise()||jeu.chargeExpiree()):0;
#ifdef RICOCHEY_VOYAGE_VIRAGE
        if(jeu.voyageLong()&&State.bServiceDiffere)consigne(90,aide);
        else
#endif
        consigne(aide?int(phase)+1:txt?50+chapitre*4+valeur:0,aide?aide:txt);
        if(etat.ecran==Ecran::Jeu&&!etat.demo){
            const float bx=bPortrait?186.f:W-90.f,by=bPortrait?782.f:18.f;
            boutonPause(C,bx,by,68,27);
            AddHit(C.Rect(bx-6,by-6,80,39),Action::Pause);
        }
        if(etat.ecran!=Ecran::Jeu)bilan(C,bPortrait,etat,W,H,State,AddHit,true);
        dessinerFocus(ctx);
        return;
    }
    const double maintenant=State.Tick*FRicocheySimulation::FixedDeltaSeconds;
    const double dt=std::clamp(maintenant-horloge,0.,.1);
    if (maintenant<horloge) {
        dernierStage=-1;
        dernierScore=dernierCombo=0;
        score=0;
        debutStage=debutScore=debutCombo=debutParfait=-2;
    }
    if(dernierStage>=0 && State.Stage!=dernierStage) {
        debutStage=maintenant;
        impact=std::max(.4f,impact);
    }
    if(State.Score>dernierScore) debutScore=maintenant;
    if(State.Combo>dernierCombo) debutCombo=maintenant;
    score=std::min(double(State.Score),score+((State.Score-score)*7+240)*dt);
    horloge=maintenant;
    dernierStage=State.Stage;
    dernierScore=State.Score;
    dernierCombo=State.Combo;
    auto pulse=[&](double debut,double duree) {return float(std::clamp(1.-(maintenant-debut)/duree,0.,1.));};
    const float ScorePulseT=etat.confort?0:pulse(debutScore,.30);
    const float ComboPulseT=etat.confort?0:pulse(debutCombo,.35);
    const float StageBannerT=pulse(debutStage,1.8),PerfectT=pulse(debutParfait,.9);
    const int BannerStage=State.Stage+1;
    const float SmoothedScore=score;
    const float HudScale=etat.grandHUD?1.20f:1.f;
    if(!etat.confort){
        // L'alerte n'altère ni l'exposition ni la couleur de la verrière.
        // Quatre courts traits sur la coque (moins de 1 % de l'image
        // au total), mêmes textures et repères du vaisseau.
        const float pulse=std::max({impact,danger,victoire});
        if(pulse>0.f){
            const auto c=danger>0.f?
                FLinearColor(1.f,etat.palette?.68f:.33f,.18f,.39f*pulse):
                victoire>0.f?FLinearColor(.47f,.88f,.72f,.32f*pulse):
                FLinearColor(.34f,.78f,1.f,.31f*pulse);
            for(float bord:{.18f,.73f}){
                C.Box(3.f,H*bord,3.f,H*.09f,c);
                C.Box(W-6.f,H*bord,3.f,H*.09f,c);
            }
        }
    }

    const float TopY = bPortrait ? 72.0f : 20.0f;
    const float LeftMargin = bPortrait ? 22.f : 47.f; // hors du bouton de retour au menu
    const int32 StageFont = FMath::RoundToInt((bPortrait ? 20.0f : 14.0f) * HudScale);

    const float LifeRadius = FMath::Min((bPortrait ? 15.0f : 9.0f) * HudScale, (bPortrait ? 96.f : 270.f) / (2.16f * FMath::Clamp(State.Lives,5,9)));
    const float LifeY = TopY + StageFont + (bPortrait ? 25.0f : 15.0f);
    const int32 ShownLives = FMath::Min(State.Lives, 9);
    const float blocVies=std::max(106.f,LifeRadius*2.16f*std::max(5,ShownLives)+10.f);
    C.Verre(LeftMargin-6,TopY-6,blocVies,LifeY-TopY+LifeRadius+12,14,BaliseUI,false,.72f);
    C.Centered(LeftMargin,TopY,blocVies-12,StageFont+3,format(Str(T::StageFormat),
        {chiffre(State.Stage+1)}),StageFont,Ink,true);
    for (int32 Life = 0; Life < FMath::Max(5, ShownLives); ++Life)
    {
        DrawChromeOrb(C, LeftMargin + LifeRadius + Life * LifeRadius * 2.16f, LifeY, LifeRadius, Life < ShownLives);
    }
    if (State.bShield)
    {
        const float ShieldWidth = FMath::Max(5, ShownLives) * LifeRadius * 2.16f + 6.0f;
        C.Border(LeftMargin - 4.0f, LifeY - LifeRadius - 4.0f, ShieldWidth,
            LifeRadius * 2.0f + 8.0f, FLinearColor(0.0f, 0.9f, 1.0f, 0.75f), 1.5f);
    }
    if (State.ScoreMultiplierTime > 0.0f)
    {
        const float BadgeY = LifeY + LifeRadius + 9.0f;
        C.Verre(LeftMargin,BadgeY,76,20,10,Orange);
        C.Centered(LeftMargin, BadgeY, 76.0f, 20.0f,
            format(Str(T::MultiplierFormat),
                {chiffre(FMath::CeilToInt(State.ScoreMultiplierTime))}), 10,
            FLinearColor(1.0f, 0.85f, 0.35f), true);
    }

    {
        const float LayoutX = bPortrait ? (W-54.f)*.5f : (W*.5f-112.f);
        const float LayoutY = bPortrait ? 15.f : 20.f;
        C.Verre(LayoutX,LayoutY,54,22,11,BaliseUI);
        C.Text(LayoutX + 8.0f, LayoutY + 5.0f, TEXT("D"), 8, Muted, true);
        DrawLayoutSwitchIcon(C, LayoutX + 33.0f, LayoutY + 4.0f, bPortrait, FLinearColor(0.0f, 0.72f, 0.65f, 0.72f));
        AddHit(C.Rect(LayoutX, LayoutY, 54.0f, 22.0f), Action::Orientation);
    }

    const FString Time = FString::Printf(TEXT("%03d"), FMath::Clamp(FMath::FloorToInt(State.StageTime), 0, 999));
    const float TimerHeight = (bPortrait ? 34.0f : 18.0f) * HudScale;
    const float TimerWidth = LedWidth(Time.Len(), TimerHeight);
    const bool bTimerUrgent = !etat.confort && State.StageTime < 10.0f;
    const float UrgentPulse = bTimerUrgent
        ? 0.5f + 0.5f * FMath::Sin(State.StageTime * 9.0f)
        : 0.0f;
    const FLinearColor TimerColor = bTimerUrgent
        ? melange(FLinearColor(1.0f, 0.28f, 0.02f), FLinearColor(1.0f, 0.02f, 0.02f), UrgentPulse)
        : FLinearColor(1.0f, 0.28f, 0.02f);

    const float RightMargin = bPortrait ? 22.0f : 26.0f;
    const float TimerX = W - RightMargin - TimerWidth;
    C.Verre(TimerX-8,TopY-(bPortrait?16:13),TimerWidth+16,TimerHeight+(bPortrait?25:22),13,Orange,false,.72f);
    C.Text(TimerX, TopY - (bPortrait ? 12.0f : 9.0f), traduction("TEMPS","TIME","TIEMPO"), bPortrait ? 9 : 8,
        FLinearColor(0.52f, 0.62f, 0.66f, 0.85f), true);
    DrawLedDigits(C, TimerX, TopY + 2.0f, Time, TimerHeight, TimerColor);
    if (State.Combo > 1)
    {
        const int32 ComboFont = FMath::RoundToInt(16.0f * (1.0f + 0.45f * ComboPulseT));
        const FLinearColor ComboColor = melange(Orange, FLinearColor(1.0f, 0.95f, 0.6f), ComboPulseT);
        C.Verre(W-87,TopY+TimerHeight+11,68,24,12,Orange,false,.72f);
        C.Centered(W-87,TopY+TimerHeight+11,68,24,FString::Printf(TEXT("×%d"),State.Combo),ComboFont,ComboColor,true);
    }

    const int32 ShownScore = FMath::Min(State.Score, FMath::RoundToInt(SmoothedScore));
    const FString Score = FString::Printf(TEXT("%03d"), FMath::Clamp(ShownScore, 0, 9999999));
    const float ScoreHeight = FMath::Min((bPortrait ? 26.0f : 18.0f) * HudScale * (1.0f + 0.09f * ScorePulseT), (bPortrait ? 149.f : 188.f)/(.88f * Score.Len()));
    const float ScoreWidth = LedWidth(Score.Len(), ScoreHeight);
    const float ScoreY = bPortrait ? 78.0f : 23.0f;

    const float ScoreX = bPortrait
        ? (W - ScoreWidth) * 0.5f
        : TimerX - ScoreWidth - 34.0f;
    const FLinearColor ScoreColor = State.Speed > 900.0f ? FLinearColor(1.0f, 0.42f, 0.0f) : FLinearColor(1.0f, 0.10f, 0.06f);

    const int32 BestSoFar = etat.records[std::clamp(etat.mode,0,4)];
    const bool bBeatingRecord = BestSoFar > 0 && State.Score > BestSoFar;
    const float panneauScore=std::max(ScoreWidth+15.f,80.f);
    const float gaucheScore=ScoreX+ScoreWidth*.5f-panneauScore*.5f;
    C.Verre(gaucheScore,ScoreY-(bPortrait?7:16),panneauScore,ScoreHeight+(bPortrait?14:22),14,Orange,false,.76f);
    if (!bPortrait)
    {
        C.Centered(gaucheScore, ScoreY-12.f, panneauScore,11.f,
            bBeatingRecord ? Str(T::NewRecord) : TEXT("SCORE"), 8,
            bBeatingRecord
                ? melange(FLinearColor(1.0f, 0.78f, 0.10f), FLinearColor(1.0f, 1.0f, 0.72f),
                      etat.confort?.5f:0.5f + 0.5f * FMath::Sin(State.StageTime * 6.0f))
                : FLinearColor(0.52f, 0.62f, 0.66f, 0.85f), true);
    }
    DrawLedDigits(C, ScoreX, ScoreY, Score, ScoreHeight, ScoreColor);
    if (PerfectT > 0.01f)
    {
        const float PerfectAlpha = FMath::Min(1.0f, PerfectT * 1.6f);
        C.Verre((W-260)*.5,bPortrait?H*.36:143,260,32,16,Orange,true,.72f,PerfectAlpha);
        C.Centered((W - 260.0f) * 0.5f, bPortrait ? H * 0.36f : 143.0f, 260.0f, 32.0f,
            Str(T::Perfect), etat.confort?24:FMath::RoundToInt(24.0f + 5.0f * PerfectT),
            FLinearColor(1.0f, 0.95f, 0.55f, PerfectAlpha), true);
    }
    if (StageBannerT > 0.01f)
    {
        const float BannerIn = FMath::Clamp((1.0f - StageBannerT) * 6.0f, 0.0f, 1.0f);
        const float BannerAlpha = FMath::Min(1.0f, StageBannerT * 2.6f) * BannerIn;
        const float BannerY = (bPortrait ? H * 0.27f : 96.0f) - (etat.confort?0.f:(1.0f - BannerIn) * 26.0f);
        C.Verre((W-340)*.5,BannerY,340,44,21,BaliseUI,false,.68f,BannerAlpha);
        C.Centered((W - 340.0f) * 0.5f, BannerY, 340.0f, 44.0f,
            format(Str(T::StageFormat), {chiffre(BannerStage)}), 34,
            FLinearColor(0.85f, 0.94f, 1.0f, BannerAlpha), true);
    }

    {
        float ChipX = State.ScoreMultiplierTime>0.f ? LeftMargin+84.f : 16.f;
        const float ChipY = bPortrait ? 150.0f : 76.0f;
        auto DrawChip = [&](const TCHAR* Label, const FLinearColor& ChipColor)
        {
            const float ChipWidth = 14.0f + 8.2f * std::strlen(Label);
            C.Verre(ChipX,ChipY,ChipWidth,22,11,ChipColor);
            C.Centered(ChipX, ChipY + 4.0f, ChipWidth, 14.0f, Label, 11, ChipColor, true);
            ChipX += ChipWidth + 8.0f;
        };
        if (State.GlueArmTime > 0.0f || State.bBallStuck)
        {
            DrawChip(Str(T::ChipGlue), FLinearColor(0.90f, 0.80f, 0.30f));
        }
        if (State.PierceTime > 0.0f)
        {
            DrawChip(Str(T::ChipPierce), FLinearColor(1.0f, 0.60f, 1.0f));
        }
        if (State.FastTime > 0.0f)
        {
            DrawChip(Str(T::ChipFast), FLinearColor(1.0f, 0.40f, 0.30f));
        }
        if (State.bTwinActive)
        {
            DrawChip(Str(T::ChipTwin), FLinearColor(1.0f, 0.72f, 0.35f));
        }
    }

    if(State.bServiceDiffere)
        consigne(100,traduction("Replace la raquette","Reposition the paddle","Recoloca la pala"));
    else if(State.bBallStuck)
        consigne(101,traduction("Relance · Espace ou A","Serve · Space or A","Lanza · Espacio o A"));
    else if(State.Stage==0&&etat.vol==Vol::Infini&&State.Tick<530)
        consigne(102,traduction("Viser : souris · Avancer : Espace","Aim: mouse · Drive: Space","Apuntar: ratón · Avanzar: Espacio"));
    else consigne(0,nullptr);

    if(!etat.demo){
        C.Verre(6,6,28,28,14,{1,.25f,.19f,1},true,.94f,1.f,true);
        C.Line({{14.72,14.72},{25.28,25.28}},{.035f,.010f,.012f,.96f},2);
        C.Line({{25.28,14.72},{14.72,25.28}},{.035f,.010f,.012f,.96f},2);
        AddHit(C.Rect(2,2,36,36),Action::Menu);
        const float px=bPortrait?186.f:442.f, py=bPortrait?782.f:16.f;
        const float pw=bPortrait?68.f:72.f, ph=bPortrait?26.f:32.f;
        boutonPause(C,px,py,pw,ph);
        AddHit(C.Rect(px-6,py-6,pw+12,ph+12),Action::Pause);
    }else badgeDemo();
    if(!etat.demo&&etat.ecran!=Ecran::Jeu){
        // Aucun clic ne peut traverser un écran de fin ou de pause.
        zones.clear();
        bilan(C,bPortrait,etat,W,H,State,AddHit);
    }
    dessinerFocus(ctx);
}
} // namespace ui
