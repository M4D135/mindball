// Adaptation macOS des tracés de Private/UI/RicocheyMenuWidget.cpp (UE 5.8).
// Les dimensions virtuelles servent au dessin et aux zones de clic. Seule la
// toile FERRO applique le facteur d'échelle de l'écran Retina.
#include "Menu.hpp"
#include "FormatFenetre.hpp"
#include "VerreUI.hpp"
#include "Partie.hpp"
#ifdef RICOCHEY_VOYAGE_VIRAGE
#include "VirageVoyage.hpp"
#endif
#include "BossVoyage.hpp"
#include "ConsigneVoyage.hpp"
#include "CloisonBriques.hpp"
#include "RicocheyOriginalArtSpec.h"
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

Clic Menu::clic(double x, double y) const {
    for (auto it=zones.rbegin(); it!=zones.rend(); ++it) {
        if (!CGRectContainsPoint(it->rect, CGPointMake(x,y))) continue;
        Clic c = it->clic;
        if (c.valeur == -1 && (c.action == Action::Effets || c.action == Action::Musique || c.action == Action::Sensibilite)) {
            const double t=std::clamp((x-it->rect.origin.x)/it->rect.size.width,0.,1.);
            c.valeur=c.action==Action::Sensibilite?std::lround(25+t*175):std::lround(t*100);
        }
        return c;
    }
    return {};
}

bool Menu::clavier(const Clic& c) const {
    using A=Action;using E=Ecran;
    if(c.action==A::Aucune||(c.valeur==-1&&c.action!=A::VoyageV3))return false; // les boutons −/+ couvrent les curseurs
    switch(ecranZones){
    case E::Titre:return c.action==A::Arcade||c.action==A::NouveauVoyage||c.action==A::Infini||
                         c.action==A::Demonstration||c.action==A::Aide||c.action==A::Options||c.action==A::Orientation||c.action==A::VoyageV3;
    case E::Options:return true;
    case E::Aide:return c.action==A::Retour;
    case E::Carte:return c.action==A::Retour||c.action==A::CarteJouer;
    case E::Pause:
        if(c.action==A::Aide)return true;
        [[fallthrough]];
    case E::Fin:case E::Victoire:
        return c.action==A::Reprendre||c.action==A::Rejouer||c.action==A::Menu;
    case E::Jeu:return false;
    }
    return false;
}
bool Menu::tabuler(Ecran courant,int direction,Vol vol){
    if(courant!=ecranZones||direction==0)return false;
    std::vector<int> parcours;parcours.reserve(zones.size());
    for(int i=0;i<int(zones.size());++i)if(clavier(zones[i].clic))parcours.push_back(i);
    if(parcours.empty()){focusIndex=-1;return false;}
    auto rang=[&](int i){
        switch(zones[i].clic.action){
        case Action::Arcade:return 0;
        case Action::NouveauVoyage:return 1;
        case Action::Infini:return 2;
        case Action::Demonstration:return 3;
        case Action::Aide:return 4;
        case Action::Options:return 5;
        case Action::VoyageV3:return 7;
        default:return 6;
        }
    };
    if(courant==Ecran::Titre)std::stable_sort(parcours.begin(),parcours.end(),[&](int a,int b){return rang(a)<rang(b);});
    const auto it=std::find(parcours.begin(),parcours.end(),focusIndex);
    if(it==parcours.end()){
        focusIndex=direction<0?parcours.back():parcours.front();
        if(courant==Ecran::Titre&&direction>0&&vol==Vol::Infini){
            for(int i:parcours)if(zones[i].clic.action==Action::Infini){focusIndex=i;break;}
        }
    }else{
        const int n=int(parcours.size()),place=int(it-parcours.begin());
        focusIndex=parcours[(place+(direction>0?1:-1)+n)%n];
    }
    return true;
}
Clic Menu::confirmerFocus(Ecran courant) const {
    if(courant!=ecranZones||focusIndex<0||focusIndex>=int(zones.size()))return {};
    const auto c=zones[focusIndex].clic;
    return clavier(c)?c:Clic{};
}
void Menu::dessinerFocus(CGContextRef ctx) const {
    if(confirmerFocus(ecranZones).action==Action::Aucune)return;
    const auto r=zones[focusIndex].rect;
    if(r.size.width<8||r.size.height<8)return;
    // Un double trait statique : visible sur verre, clair ou foncé, peu
    // importe la palette. Ni variante clignotante ni changement de layout.
    CGContextSaveGState(ctx);
    CGContextSetRGBStrokeColor(ctx,.01,.025,.048,.96); CGContextSetLineWidth(ctx,5);
    const auto dedans=CGRectInset(r,3,3);
    const double rayon=std::min({11.,dedans.size.width*.25,dedans.size.height*.32});
    auto chemin=CGPathCreateWithRoundedRect(dedans,rayon,rayon,nullptr);
    CGContextAddPath(ctx,chemin);CGContextStrokePath(ctx);
    CGContextSetRGBStrokeColor(ctx,.93,1,.95,1); CGContextSetLineWidth(ctx,2);
    CGContextAddPath(ctx,chemin);CGContextStrokePath(ctx);
    CGPathRelease(chemin);
    CGContextRestoreGState(ctx);
}

namespace {
using T = ERicocheyText;
const char* Str(T cle) { return FRicocheyStrings::Get(cle); }
const char* traduction(const char* fr, const char* en, const char* es) {
    return FRicocheyUserSettings::LanguageIndex==1 ? en : FRicocheyUserSettings::LanguageIndex==2 ? es : fr;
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
const FLinearColor BlackPanel(0.002f, 0.008f, 0.015f, 0.94f);

// Le menu, le HUD, la bille de vie et les
// afficheurs sont dessinés avec les données de la simulation.
struct Polices {
    CTFontRef cache[2][257] = {};
    CTFontRef charger(double taille,bool gras) {
        const int indice = std::clamp(int(std::lround(taille)),5,256);
        auto& f = cache[gras][indice];
        if (!f) f = CTFontCreateWithName(gras?CFSTR("HelveticaNeue-Bold"):CFSTR("HelveticaNeue"),indice,nullptr);
        return f;
    }
    ~Polices() { for(auto& style:cache) for(auto f:style) if(f) CFRelease(f); }
};

// Les couleurs Slate sont linéaires, la cible CPU FERRO est en sRGB.
CGFloat srgb(float c) {
    c=std::clamp(c,0.f,1.f);
    return c<=.0031308f ? c*12.92f : 1.055f*std::pow(c,1.f/2.4f)-.055f;
}
struct FDrawCanvas {
    CGContextRef ctx;
    double sx,sy,k;
    bool solide=false;
    FDrawCanvas(CGContextRef gc, double w, double h, double l, double t):
        ctx(gc),sx(w/l),sy(h/t),k(std::min(sx,sy)) {}
    CGRect Rect(double x,double y,double w,double h) const {
        return CGRectMake(x*sx,y*sy,w*sx,h*sy);
    }
    void fondCarte(double w,double h) {
        // Fond de navigation dessiné en coordonnées locales : aucune image
        // externe. Discret pour laisser la carte et ses libellés lisibles.
        const FLinearColor bas(.006f,.012f,.026f,1),rideau(.019f,.029f,.054f,1);
        for(int i=0;i<24;++i){
            const float p=float(i)/23.f;
            const auto c=FLinearColor(std::lerp(rideau.R,bas.R,p),std::lerp(rideau.G,bas.G,p),
                                      std::lerp(rideau.B,bas.B,p),1);
            encre(c);
            CGContextFillRect(ctx,CGRectMake(0,i*h/24,w,h/24+1));
        }
    }
    void encre(FLinearColor c) {
        CGContextSetRGBFillColor(ctx,srgb(c.R),srgb(c.G),srgb(c.B),c.A);
    }
    void trait(FLinearColor c,double epaisseur) {
        CGContextSetRGBStrokeColor(ctx,srgb(c.R),srgb(c.G),srgb(c.B),c.A);
        CGContextSetLineWidth(ctx,epaisseur*k);
    }
    void Box(double x,double y,double w,double h,FLinearColor c) {
        if(w<=0 || h<=0) return;
        encre(c);
        CGContextFillRect(ctx,Rect(x,y,w,h));
    }
    void Border(double x,double y,double w,double h,FLinearColor c,double e=2) {
        trait(c,e);
        CGContextStrokeRect(ctx,CGRectInset(Rect(x,y,w,h),e*k/2,e*k/2));
    }
    void Verre(double x,double y,double w,double h,double rayon,FLinearColor accent,
               bool actif=false,float alpha=.80f){
        if(w<=2||h<=2)return;
        const auto r=Rect(x,y,w,h);
        rayon=std::min({rayon*k,r.size.width*.49,r.size.height*.49});
        auto p=CGPathCreateWithRoundedRect(CGRectInset(r,.6,.6),rayon,rayon,nullptr);
        CGContextSaveGState(ctx);
        CGContextAddPath(ctx,p);CGContextClip(ctx);
        const auto clair=melange({.028f,.052f,.084f,1},accent,actif?.18f:.055f);
        const auto sombre=melange({.006f,.012f,.026f,1},accent,actif?.065f:.012f);
        const auto a=solide?1.f:alpha;
        const CGFloat couleur[]{srgb(clair.R),srgb(clair.G),srgb(clair.B),a,
                            srgb(sombre.R),srgb(sombre.G),srgb(sombre.B),a};
        static auto espace=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        auto degrade=CGGradientCreateWithColorComponents(espace,couleur,nullptr,2);
        CGContextDrawLinearGradient(ctx,degrade,CGPointMake(CGRectGetMidX(r),CGRectGetMinY(r)),
                   CGPointMake(CGRectGetMidX(r),CGRectGetMaxY(r)),0);
        CGGradientRelease(degrade);
        // Une seule peau, une réflexion haute, pas de cadres empilés.
        if(!solide){
            const auto reflex=CGRectMake(r.origin.x,r.origin.y,r.size.width,r.size.height*.18);
            CGContextSetRGBFillColor(ctx,1.,1.,1.,actif?.085f:.042f);
            CGContextFillRect(ctx,reflex);
        }
        CGContextRestoreGState(ctx);
        const auto bord=melange({.26f,.39f,.49f,solide?.90f:.68f},accent,actif?.63f:.12f);
        trait(bord,actif?1.4:1.);
        CGContextAddPath(ctx,p);CGContextStrokePath(ctx);
        CGPathRelease(p);
    }
    void Line(std::initializer_list<FVector2D> p,FLinearColor c,double e=1) {
        trait(c,e);
        CGContextBeginPath(ctx);
        for(auto i=p.begin();i!=p.end();++i) {
            if(i==p.begin()) CGContextMoveToPoint(ctx,i->X*sx,i->Y*sy);
            else CGContextAddLineToPoint(ctx,i->X*sx,i->Y*sy);
        }
        CGContextStrokePath(ctx);
    }
    void Circle(double x,double y,double r,int,FLinearColor c,double e=1) {
        trait(c,e);
        CGContextStrokeEllipseInRect(ctx,CGRectMake(x*sx-r*k,y*sy-r*k,2*r*k,2*r*k));
    }
    void chemin(FVector2D a,FVector2D b,FVector2D c,FVector2D d) {
        CGContextBeginPath(ctx);
        CGContextMoveToPoint(ctx,a.X*sx,a.Y*sy);
        for(auto p:{b,c,d}) CGContextAddLineToPoint(ctx,p.X*sx,p.Y*sy);
        CGContextClosePath(ctx);
    }
    void Quad(FVector2D a,FVector2D b,FVector2D c,FVector2D d,FLinearColor couleur) {
        encre(couleur);
        chemin(a,b,c,d);
        CGContextFillPath(ctx);
    }
    void QuadGradient(FVector2D a,FVector2D b,FVector2D c,FVector2D d,
                      FLinearColor ca,FLinearColor cb,FLinearColor cc,FLinearColor cd) {
        // La casquette et les montants ont leurs sommets dans un ordre
        // différent. Interpoler sur la hauteur réelle de chaque facette.
        const auto teinte = [](FLinearColor v) { return v.R+v.G+v.B; };
        const bool croise = std::abs(teinte(ca)-teinte(cb))+std::abs(teinte(cc)-teinte(cd))
                          > std::abs(teinte(ca)-teinte(cd))+std::abs(teinte(cb)-teinte(cc));
        const auto debut = melange(ca,croise?cd:cb,.5f), fin = melange(cc,croise?cb:cd,.5f);
        const auto p = (a + (croise ? d : b))*.5, q = (c + (croise ? b : d))*.5;
        CGFloat couleurs[] = {srgb(debut.R),srgb(debut.G),srgb(debut.B),debut.A,
                              srgb(fin.R),srgb(fin.G),srgb(fin.B),fin.A};
        CGColorSpaceRef espace=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGGradientRef g=CGGradientCreateWithColorComponents(espace,couleurs,nullptr,2);
        CGColorSpaceRelease(espace);
        CGContextSaveGState(ctx);
        chemin(a,b,c,d);
        CGContextClip(ctx);
        CGContextDrawLinearGradient(ctx,g,CGPointMake(p.X*sx,p.Y*sy),CGPointMake(q.X*sx,q.Y*sy),
                                   kCGGradientDrawsBeforeStartLocation|kCGGradientDrawsAfterEndLocation);
        CGContextRestoreGState(ctx);
        CGGradientRelease(g);
    }
    void ecrire(CGRect r,const FString& s,double taille,FLinearColor c,bool gras,bool centre) {
        if(s.empty()) return;
        static Polices polices;
        CTFontRef f=polices.charger(taille*k*1.16,gras);
        CFStringRef chaine=CFStringCreateWithCString(nullptr,s.c_str(),kCFStringEncodingUTF8);
        if(!chaine) return;
        const void* cles[]={kCTFontAttributeName,kCTForegroundColorFromContextAttributeName};
        const void* valeurs[]={f,kCFBooleanTrue};
        CFDictionaryRef attributs=CFDictionaryCreate(nullptr,cles,valeurs,2,
            &kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
        CFAttributedStringRef texte=CFAttributedStringCreate(nullptr,chaine,attributs);
        CTLineRef ligne=CTLineCreateWithAttributedString(texte);
        CGFloat asc=0,desc=0;
        const double largeur=CTLineGetTypographicBounds(ligne,&asc,&desc,nullptr);
        const double e=centre?std::min({1.,r.size.width/std::max(1.,largeur),r.size.height/std::max(1.,asc+desc)}):1.;
        const double x=centre ? CGRectGetMidX(r)-e*largeur*.5 : r.origin.x;
        const double y=centre ? CGRectGetMidY(r)+(asc-desc)*e*.5 : r.origin.y+asc;
        CGContextSaveGState(ctx);
        encre(c);
        CGContextTranslateCTM(ctx,x,y);
        CGContextScaleCTM(ctx,e,-e);
        CGContextSetTextMatrix(ctx,CGAffineTransformIdentity);
        CGContextSetTextPosition(ctx,0,0);
        CTLineDraw(ligne,ctx);
        CGContextRestoreGState(ctx);
        CFRelease(ligne); CFRelease(texte); CFRelease(attributs); CFRelease(chaine);
    }
    void Centered(double x,double y,double w,double h,const FString& s,double taille,FLinearColor c,bool gras=false) {
        ecrire(Rect(x,y,w,h),s,taille,c,gras,true);
    }
    void Text(double x,double y,const FString& s,double taille,FLinearColor c,bool gras=false) {
        ecrire(Rect(x,y,0,0),s,taille,c,gras,false);
    }
};
void DrawFramedButton(
    FDrawCanvas& C,
    const float X,
    const float Y,
    const float W,
    const float H,
    const FString& Label,
    const FLinearColor& Accent,
    const int32 FontSize,
    const bool bSelected = false,
    const bool bEnabled = true)
{
    C.Box(X, Y, W, H, bSelected ? FLinearColor(Accent.R * 0.11f, Accent.G * 0.11f, Accent.B * 0.11f, 0.96f) : BlackPanel);
    C.Border(X, Y, W, H, bEnabled ? Accent : FLinearColor(0.16f, 0.20f, 0.25f, 1.0f), bSelected ? 3.0f : 1.5f);
    C.Box(X + 9.0f, Y + 5.0f, W - 18.0f, 1.0f, FLinearColor(0.72f, 0.84f, 0.94f, 0.55f));
    C.Centered(X, Y, W, H, Label, FontSize, bEnabled ? Ink : FLinearColor(0.35f, 0.38f, 0.40f), true);
}
// Grains natifs (sans asset généré ni chargement par frame). Les valeurs
// neutres sont mélangées à l’éclairage déjà dessiné, pas posées en aplat.
struct GrainsCockpit {
    CGImageRef brosse=nullptr, graphite=nullptr;
    static uint32_t grain(uint32_t x,uint32_t y){
        uint32_t n=x*0x85ebca6bu+y*0xc2b2ae35u+0x9e3779b9u;
        n=(n^(n>>15))*0x7feb352du; return n^(n>>16);
    }
    static CGImageRef texture(bool metal){
        constexpr int w=192,h=96;
        std::array<uint8_t,w*h*4> pixels{};
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            const auto v=int(grain(x,y)&31u)-15;
            const auto fil=int(grain(0,y)&63u)-31;
            const auto filLong=int(grain(x/48,y)&15u)-7;
            const auto trame=((x/3+y/3)%4<2?1:-1)*8;
            const unsigned char ton=static_cast<uint8_t>(128+(metal?fil+filLong+v/3:trame+v/2));
            const auto off=4*(y*w+x);pixels[off]=pixels[off+1]=pixels[off+2]=ton;pixels[off+3]=255;
        }
        auto data=CFDataCreate(nullptr,pixels.data(),pixels.size());
        if(!data)return nullptr;
        auto support=CGDataProviderCreateWithCFData(data);
        CFRelease(data);
        if(!support)return nullptr;
        auto espace=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        auto image=CGImageCreate(w,h,8,32,w*4,espace,kCGImageAlphaNoneSkipLast,support,nullptr,
                                false,kCGRenderingIntentDefault);
        CGColorSpaceRelease(espace);
        CGDataProviderRelease(support);
        return image;
    }
    GrainsCockpit():brosse(texture(true)),graphite(texture(false)){}
    ~GrainsCockpit(){if(brosse)CGImageRelease(brosse);if(graphite)CGImageRelease(graphite);}
};
void grainCockpit(FDrawCanvas& c,FVector2D a,FVector2D b,FVector2D d,FVector2D e,bool metal,float force){
    static const GrainsCockpit gris;
    const auto image=metal?gris.brosse:gris.graphite;
    if(!image)return;
    CGContextSaveGState(c.ctx);
    c.chemin(a,b,d,e);
    CGContextClip(c.ctx);
    CGContextSetAlpha(c.ctx,force);
    CGContextSetBlendMode(c.ctx,kCGBlendModeSoftLight);
    CGContextDrawTiledImage(c.ctx,CGRectMake(0,0,192*c.k,96*c.k),image);
    CGContextRestoreGState(c.ctx);
}
void visCockpit(FDrawCanvas& c,FVector2D pt,float r,bool cuivre=false){
    using C=FLinearColor;
    c.Circle(pt.X+.32f,pt.Y+.48f,r,16,C(.002f,.004f,.007f,.93f),r*.66f);
    c.Circle(pt.X,pt.Y,r*.98f,16,C(.10f,.13f,.16f),r*.39f);
    c.Circle(pt.X-.25f,pt.Y-.30f,r*.54f,12,
             cuivre?C(.46f,.34f,.23f):C(.34f,.39f,.42f),r*.48f);
    c.Line({{pt.X-r*.31f,pt.Y+r*.32f},{pt.X+r*.35f,pt.Y-r*.33f}},
           C(.014f,.024f,.03f),std::max(.7f,r*.28f));
}

// Assemblage de la verrière en aluminium anodisé. Aucune pièce nouvelle
// n'entre dans le rectangle central [0,20 ; 0,80] × [0,15 ; 0,85].
void dessinerCockpit(FDrawCanvas& c,float w,float h,bool portrait,
                      float speed,bool boost,bool shield,bool comfort,bool palette,bool structure,bool instruments)
{
    using C=FLinearColor;
    const C noir(.003f,.005f,.008f,.99f), graphite(.027f,.032f,.037f,.98f);
    const C anthracite(.012f,.018f,.024f,.99f), acier(.22f,.26f,.30f,1),
            levre(.41f,.47f,.49f,.95f), creux(.006f,.009f,.013f,.98f);
    const C reflet(.26f,.39f,.44f,.83f), refletChaud(.34f,.25f,.22f,.83f);
    const FLinearColor origine=palette?FLinearColor(.07f,.47f,.92f,.85f):FLinearColor(.025f,.76f,.72f,.94f);
    const FLinearColor froid=comfort?melange(origine,acier,.63f):origine;
    const FLinearColor cuivre=comfort?FLinearColor(.47f,.24f,.13f,.88f):FLinearColor(.98f,.32f,.048f,.94f);
    const FLinearColor armure=comfort?FLinearColor(.29f,.63f,.44f,1):FLinearColor(.12f,.84f,.34f,1);
    const FLinearColor encreLecture=comfort?FLinearColor(.48f,.68f,.71f,1):froid;
    const FLinearColor encreEtiquette=FLinearColor(.45f,.59f,.65f,.98f);
    const float y=h*(portrait?.93f:.94f), aile=w*(portrait?.15f:.17f);
    const float k=std::clamp(speed/1400.f,0.f,1.f);
    auto v=[](float x,float yy){return FVector2D(x,yy);};
    if(structure){
        c.QuadGradient(v(0,y),v(w,y),v(w,h),v(0,h),acier,acier,anthracite,anthracite);
        grainCockpit(c,v(0,y),v(w,y),v(w,h),v(0,h),true,.67f);
        c.QuadGradient(v(w*.14f,y+2),v(w*.86f,y+2),v(w*.81f,h-2),v(w*.19f,h-2),
                       graphite,graphite,noir,noir);
        grainCockpit(c,v(w*.14f,y+2),v(w*.86f,y+2),v(w*.81f,h-2),v(w*.19f,h-2),false,.53f);
        c.Line({v(0,y+1),v(w,y+1)},creux,2.1);
        c.Line({v(w*.15f,y+2.7f),v(w*.85f,y+2.7f)},levre,1.35);
        c.Line({v(w*.25f,y+5),v(w*.75f,y+5)},reflet,.85);
    }
    for(int sens:{-1,1}){
        auto x=[&](float a){return sens<0?a:w-a;};
        auto q=[&](float a,float b){return v(x(a),b);};
        if(structure){
            const auto rebord=sens<0?reflet:refletChaud;
            const auto gainage=sens<0?C(.080f,.105f,.126f):C(.104f,.091f,.081f);
            // Fût, ombre de joint et insert brossé suivent les mêmes lignes
            // d’assemblage, avec un reflet différent de chaque côté du verre.
            const auto s0=q(0,h*.45f),s1=q(aile*.17f,h*.65f),s2=q(aile,y),s3=q(0,y+4);
            c.QuadGradient(s0,s1,s2,s3,creux,gainage,acier,noir);
            grainCockpit(c,s0,s1,s2,s3,true,.72f);
            const auto i0=q(0,h*.64f),i1=q(aile*.26f,y-22),i2=q(aile*.80f,y+5),i3=q(0,y+7);
            c.QuadGradient(i0,i1,i2,i3,graphite,creux,gainage,noir);
            grainCockpit(c,i0,i1,i2,i3,false,.54f);
            c.QuadGradient(q(0,h*.60f),q(aile*.54f,y-44.f),q(aile*.40f,y-19.f),q(0,y-52.f),
                           anthracite,acier,rebord,noir);
            c.Line({q(1,h*.49f),q(aile*.19f,h*.68f),q(aile*.93f,y-1)},creux,3.8);
            c.Line({q(1,h*.49f),q(aile*.18f,h*.68f),q(aile*.90f,y-2)},levre,.96);
            c.Line({q(3,h*.61f),q(aile*.25f,h*.755f),q(aile*.53f,y-33.f)},rebord,1.15);
            c.Line({q(5,h*.70f),q(aile*.43f,y-4),q(aile*.62f,y-4)},melange(reflet,rebord,.57f),1.2);
            c.Line({q(3,h*.75f),q(aile*.34f,y-5),q(aile*.67f,y-2)},anthracite,1.7);
            const auto hg=q(0,0),hd=q(w*.19f,0),bd=q(w*.12f,h*.025f),bg=q(0,h*.13f);
            c.QuadGradient(hg,hd,bd,bg,acier,acier,graphite,noir);
            grainCockpit(c,hg,hd,bd,bg,true,.8f);
            c.QuadGradient(q(0,2),q(w*.116f,2),q(w*.081f,h*.033f),q(0,h*.093f),
                           graphite,rebord,creux,noir);
            c.Line({q(2,h*.103f),q(w*.12f,h*.021f),q(w*.173f,1)},creux,3.2);
            c.Line({q(2,h*.104f),q(w*.12f,h*.022f),q(w*.173f,1)},levre,1.05);
            // Petites lames de refroidissement : un creux noir et son arête
            // usinée, jamais de barres flottantes.
            for(int i=0;i<5;++i){
                const float xx=aile*.33f+i*4.8f, yy=y+9.f+(i%2)*2.f;
                c.Line({q(xx,yy),q(xx-2.f,yy+8.f)},creux,2.55f);
                c.Line({q(xx+.5f,yy),q(xx-1.5f,yy+8.f)},rebord,.75);
            }
            for(int i=0;i<3;++i){
                const float t=float(i+1)/4.f;
                const float gx=aile*(.19f+.35f*t),gy=h*.76f+t*(y-h*.76f-23.f);
                c.Line({q(gx-8.f,gy+4.f),q(gx+3.f,gy)},noir,3.8);
                c.Line({q(gx-8.f,gy+3.1f),q(gx+3.f,gy-.9f)},acier,1.15);
            }
            visCockpit(c,q(8,h*.098f),3.2f,sens>0);
            visCockpit(c,q(aile*.94f,y+8.f),3.45f);
            visCockpit(c,q(aile*.15f,h*.70f),2.65f);
            visCockpit(c,q(aile*.46f,y-23.f),2.8f,sens>0);
        }
        // Les deux instruments sont cadrés strictement dans les 14 % latéraux.
        // On n'éclaire que le texte et les diodes : aucun flash dans la verrière.
        const float iw=w*(portrait?.124f:.119f);
        const float ix=sens<0?w*.021f:w*.979f-iw;
        const float iy=y-(portrait?57.f:55.f), ih=portrait?48.f:42.f;
        if(structure){
            c.Box(ix+1,iy+4,iw+3,ih+2,creux); // ombre de la console sur le montant
            const auto cg=v(ix-1,iy),cd=v(ix+iw+1,iy),cb=v(ix+iw,iy+ih),ca=v(ix,iy+ih);
            c.QuadGradient(cg,cd,cb,ca,levre,acier,graphite,anthracite);
            grainCockpit(c,cg,cd,cb,ca,true,.57f);
            c.Box(ix+2,iy+3,iw-4,ih-6,creux); // joint noir, autour du verre
            c.QuadGradient(v(ix+4,iy+5),v(ix+iw-4,iy+5),v(ix+iw-4,iy+ih-5),v(ix+4,iy+ih-5),
                           C(.03f,.056f,.078f),C(.019f,.031f,.043f),noir,noir);
            c.Line({v(ix+5,iy+6),v(ix+iw-5,iy+6)},reflet,.72f);
            c.Line({v(ix+6,iy+ih-5),v(ix+iw-6,iy+ih-5)},C(.12f,.18f,.24f,.78f),.68f);
            visCockpit(c,v(ix+2.5f,iy+ih-3.f),1.6f);
            visCockpit(c,v(ix+iw-2.5f,iy+3.f),1.6f);
        }
        if(!instruments)continue;
        if(sens<0){
            c.Text(ix+7,iy+8,traduction("VITESSE","SPEED","VELOCIDAD"),portrait?7:8,encreEtiquette,true);
            c.Text(ix+7,iy+19,FString::Printf("%04d",std::clamp(int(speed+.5f),0,9999)),
                   16,encreLecture,true);
            if(!portrait)for(int j=0;j<4;++j)
                c.Box(ix+iw-17.f+j*3.f,iy+26.f-j*3.f,2.f,7.f+j*3.f,k>(j+1)*.18f?froid:acier);
        }else{
            c.Text(ix+7,iy+8,traduction("BOUCLIER","SHIELD","ESCUDO"),portrait?7:8,encreEtiquette,true);
            const char* statut=portrait?(shield?traduction("OUI","ON","SÍ"):traduction("NON","OFF","NO")):
                    (shield?traduction("ACTIF","ON","ACTIVO"):traduction("COUPÉ","OFF","INACTIVO"));
            c.Text(ix+7,iy+20,statut,portrait?14:13,shield?armure:encreEtiquette,true);
            if(!portrait){c.Box(ix+iw-14,iy+14,6,6,shield?armure:acier);c.Box(ix+iw-14,iy+26,6,3,froid);}
        }
    }

    const float cx=w*.5f, cw=w*(portrait?.50f:.36f);
    const float panelY=y+5.f, panneauH=portrait?29.f:19.f;
    const auto signal=boost?cuivre:froid;
    if(structure){
        c.QuadGradient(v(cx-cw*.5f-3,panelY),v(cx+cw*.5f+3,panelY),
                       v(cx+cw*.5f,panelY+panneauH),v(cx-cw*.5f,panelY+panneauH),graphite,acier,noir,noir);
        c.Line({v(cx-cw*.5f+1,panelY+1),v(cx+cw*.5f-1,panelY+1)},levre,.82);
        visCockpit(c,v(cx-cw*.5f-9,panelY+7.f),2.4f);
        visCockpit(c,v(cx+cw*.5f+9,panelY+7.f),2.4f,true);
        c.Box(cx-cw*.5f+5,panelY+3.f,cw-10,panneauH-5.f,noir);
    }
    if(!instruments)return;
    const float barre=cw*(portrait?.60f:.73f), debut=cx-cw*.5f+8.f;
    c.Box(debut,panelY+panneauH*.55f,barre,4.7f,anthracite);
    const float seg=barre/16.f;
    for(int n=0;n<16;++n)
        c.Box(debut+n*seg,panelY+panneauH*.55f,seg-2.f,4.4f,
              k>float(n)/16.f?signal:FLinearColor(.043f,.085f,.096f,.96f));
    c.Centered(debut+barre+3,panelY+2.f,cw-13.f-barre,panneauH-4.f,
               boost?traduction("TURBO","BOOST","TURBO"):traduction("POUSSÉE","THRUST","IMPULSO"),
               portrait?10:8,boost&&!comfort?cuivre:encreEtiquette,true);
}
// Le grain, la visserie et la verrière ne changent pas en vol. Le fond
// n'est rééchantillonné qu'au redimensionnement de la fenêtre.
// Trois bandes rognées préservent les pixels du centre et limitent le blit.
struct FondCockpit {
    struct Bande {CGImageRef image=nullptr;CGRect region=CGRectZero;};
    std::array<Bande,3> bandes{};
    int largeur=0,hauteur=0;
    bool portrait=false;
    void vider(){for(auto& b:bandes){if(b.image)CGImageRelease(b.image);b={};}}
    ~FondCockpit(){vider();}
    bool placer(FDrawCanvas& c,float w,float h,bool p){
        const int W=std::min(4096,std::max(1,int(std::lround(w*c.sx)))),
                  H=std::min(4096,std::max(1,int(std::lround(h*c.sy))));
        if(W!=largeur||H!=hauteur||p!=portrait){
            vider();
            largeur=W;hauteur=H;portrait=p;
            auto espace=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
            auto cache=CGBitmapContextCreate(nullptr,W,H,8,size_t(W)*4,espace,
                uint32_t(kCGBitmapByteOrder32Little)|kCGImageAlphaPremultipliedFirst);
            CGColorSpaceRelease(espace);
            if(!cache)return false;
            CGContextTranslateCTM(cache,0,H);
            CGContextScaleCTM(cache,1,-1);
            CGContextSetLineJoin(cache,kCGLineJoinRound);
            CGContextSetLineCap(cache,kCGLineCapRound);
            FDrawCanvas toile(cache,W,H,w,h);
            dessinerCockpit(toile,w,h,p,0,false,false,false,false,true,false);
            auto image=CGBitmapContextCreateImage(cache);
            CGContextRelease(cache);
            if(!image)return false;
            const auto ex=std::min<double>(W*.5,std::ceil(W*.202)), ey=std::ceil(H*.915);
            bandes[0].region=CGRectMake(0,0,ex,ey);
            bandes[1].region=CGRectMake(W-ex,0,ex,ey);
            bandes[2].region=CGRectMake(0,ey,W,H-ey);
            for(auto& b:bandes)if(!CGRectIsEmpty(b.region))b.image=CGImageCreateWithImageInRect(image,b.region);
            CGImageRelease(image);
        }
        // Pas de demi-verrière si une ressource CoreGraphics est indisponible.
        if(!bandes[0].image||!bandes[1].image||!bandes[2].image)return false;
        const double sx=w*c.sx/W,sy=h*c.sy/H;
        CGContextSaveGState(c.ctx);
        CGContextSetInterpolationQuality(c.ctx,kCGInterpolationNone);
        for(const auto& b:bandes){
            const auto r=b.region;
            const auto dst=CGRectMake(r.origin.x*sx,r.origin.y*sy,r.size.width*sx,r.size.height*sy);
            CGContextSaveGState(c.ctx);
            CGContextTranslateCTM(c.ctx,0,CGRectGetMinY(dst)+CGRectGetMaxY(dst));
            CGContextScaleCTM(c.ctx,1,-1);
            CGContextDrawImage(c.ctx,dst,b.image);
            CGContextRestoreGState(c.ctx);
        }
        CGContextRestoreGState(c.ctx);
        return true;
    }
};
void DrawCockpitFrame(FDrawCanvas& c,float w,float h,bool portrait,
                      float speed,bool boost,bool shield,bool comfort,bool palette)
{
    static thread_local FondCockpit fond;
    const bool cache=fond.placer(c,w,h,portrait);
    dessinerCockpit(c,w,h,portrait,speed,boost,shield,comfort,palette,!cache,true);
}
void DrawCockpitSwitch(
    FDrawCanvas& C,
    const float X,
    const float Y,
    const float W,
    const float H,
    const FString& Label,
    const FLinearColor& Accent,
    const int32 FontSize,
    const bool bEngaged = false)
{
    C.Verre(X,Y,W,H,std::min(16.f,H*.48f),Accent,bEngaged,.74f);
    C.Centered(X,Y,W,H,Label,FontSize,Ink,true);
}

void DrawRicocheyLogo(
    FDrawCanvas& C,
    const float X,
    const float Y,
    const float W,
    const float H,
    const int32 FontSize,
    const FLinearColor& CoreColor = Ink,
    const FLinearColor& StrokeColor = FLinearColor(0.0f, 0.73f, 1.0f, 0.96f),
    const FLinearColor& ShadowColor = FLinearColor(0.42f, 0.0f, 0.48f, 0.64f))
{
    C.Centered(X + 6.0f, Y + 5.0f, W, H, TEXT("RICOCHEY"), FontSize,
        ShadowColor, true);
    const FVector2D StrokeOffsets[] = {
        FVector2D(-3.0f, 0.0f), FVector2D(3.0f, 0.0f),
        FVector2D(0.0f, -3.0f), FVector2D(0.0f, 3.0f),
        FVector2D(-2.0f, -2.0f), FVector2D(2.0f, -2.0f),
        FVector2D(-2.0f, 2.0f), FVector2D(2.0f, 2.0f),
    };
    for (const FVector2D& Offset : StrokeOffsets)
    {
        C.Centered(X + Offset.X, Y + Offset.Y, W, H, TEXT("RICOCHEY"), FontSize,
            StrokeColor, true);
    }
    C.Centered(X, Y, W, H, TEXT("RICOCHEY"), FontSize, CoreColor, true);
}

float LedWidth(const int32 Digits, const float Height)
{
    return FMath::Max(1, Digits) * (Height * 0.58f + Height * 0.30f);
}

void DrawLedDigits(
    FDrawCanvas& C,
    const float X,
    const float Y,
    const FString& Value,
    const float Height,
    const FLinearColor& Color)
{
    static constexpr uint8 SegmentMasks[] = {63, 6, 91, 79, 102, 109, 125, 7, 127, 111};
    const float Width = Height * 0.58f;
    const float Gap = Height * 0.30f;
    const float Thickness = FMath::Max(1.25f, Height * 0.10f);
    float CursorX = X;
    for (const TCHAR Character : Value)
    {
        if (Character < TEXT('0') || Character > TEXT('9'))
        {
            CursorX += Width + Gap;
            continue;
        }
        const uint8 Mask = SegmentMasks[Character - TEXT('0')];
        const float MiddleY = Y + Height * 0.5f;
        const float BottomY = Y + Height;
        const FVector2D Starts[] = {
            FVector2D(CursorX, Y), FVector2D(CursorX + Width, Y), FVector2D(CursorX + Width, MiddleY),
            FVector2D(CursorX, BottomY), FVector2D(CursorX, MiddleY), FVector2D(CursorX, Y), FVector2D(CursorX, MiddleY)};
        const FVector2D Ends[] = {
            FVector2D(CursorX + Width, Y), FVector2D(CursorX + Width, MiddleY), FVector2D(CursorX + Width, BottomY),
            FVector2D(CursorX + Width, BottomY), FVector2D(CursorX, BottomY), FVector2D(CursorX, MiddleY), FVector2D(CursorX + Width, MiddleY)};
        for (int32 Segment = 0; Segment < 7; ++Segment)
        {
            const bool bOn = (Mask & (1 << Segment)) != 0;
            if (bOn)
            {
                C.Line({Starts[Segment], Ends[Segment]}, FLinearColor(Color.R, Color.G, Color.B, 0.14f), Thickness * 2.0f);
            }
            C.Line({Starts[Segment], Ends[Segment]}, bOn ? Color : FLinearColor(Color.R, Color.G, Color.B, 0.10f), Thickness);
        }
        CursorX += Width + Gap;
    }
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
void DrawLayoutSwitchIcon(FDrawCanvas& C, const float X, const float Y, const bool bPortrait, const FLinearColor& Color)
{
    if (bPortrait)
    {
        C.Border(X + 4.0f, Y, 9.0f, 18.0f, Color, 1.2f);
        C.Box(X + 6.0f, Y + 3.0f, 5.0f, 1.2f, Color);
        return;
    }
    C.Border(X, Y + 4.0f, 18.0f, 9.0f, Color, 1.2f);
    C.Box(X + 3.0f, Y + 6.0f, 1.2f, 5.0f, Color);
}

// Une pose native du jeu, décodée une fois. Le dessin procédural est
// le repli autonome si le fichier n'est pas livré (p. ex. banc sans bundle).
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
    const C fil(.075f,.13f,.18f), arete(.16f,.24f,.28f), claire(.48f,.63f,.73f);
    const C aqua(.16f,.86f,.79f), ambre(1.f,.55f,.19f), froid(.56f,.71f,.79f);
    const float yService=portrait?774.f:603.f;
    c.QuadGradient({0,0},{w,0},{w,h},{0,h},nuit,acier,nuit,nuit);
    c.Box(0,0,w,64,creux);c.Line({{m,64},{w-m,64}},fil,1);
    c.Box(m,22,25,4,aqua);c.Box(m+29,22,6,4,ambre);
#ifdef RICOCHEY_CANDIDAT_VOYAGE
    c.Text(m,34,"VOYAGE C1",portrait?13:14,claire,true);
#else
    c.Text(m,34,"FERRO   /   R-01",portrait?13:14,claire,true);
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
    const float vw=w-vx-m,vh=portrait?244.f:473.f, coin=portrait?20.f:38.f;
    const FVector2D a(vx+coin,vy),b(vx+vw,vy),d(vx,vy+vh),f(vx+vw-coin,vy+vh);
    c.QuadGradient(a,b,f,d,arete,acier,acier,arete);
    const FVector2D v0(vx+coin+6,vy+7),v1(vx+vw-9,vy+7),v2(vx+vw-coin-6,vy+vh-7),v3(vx+9,vy+vh-7);
    c.Quad(v0,v1,v2,v3,creux);
    CGContextSaveGState(c.ctx);
    c.chemin(v0,v1,v2,v3);CGContextClip(c.ctx);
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
    c.Line({v3,v0,v1},C(.28f,.51f,.54f,.75f),1.2f);
    c.Line({v1,v2,v3},C(.032f,.058f,.079f,.90f),1.8f);
    const float souffle=e.confort?.58f:.58f+.09f*std::sin(CFAbsoluteTimeGetCurrent()*1.25);
    for(int i=0;i<5;++i){
        c.Box(vx+coin+10+8*i,vy-5,4,2,C(aqua.R,aqua.G,aqua.B,souffle*(1.f-i*.12f)));
        c.Box(vx+vw-coin-10-8*i,vy+vh+3,4,2,C(ambre.R,ambre.G,ambre.B,.6f-i*.10f));
    }

    c.Text(m-2,portrait?81:111,"RICOCHEY",portrait?53:69,Ink,true);
    c.Box(m,portrait?151:200,33,3,aqua);c.Box(m+37,portrait?151:200,12,3,ambre);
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
        c.Verre(x,p,cw,ch,portrait?22:25,accent,actif,.87f);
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
        c.Text(txt,p+49,infini?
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
        if(actif&&jouable){
            auto place=c.Rect(txt,by,bw,28);
            auto forme=CGPathCreateWithRoundedRect(place,12*c.k,12*c.k,nullptr);
            c.encre(accent);CGContextAddPath(c.ctx,forme);CGContextFillPath(c.ctx);CGPathRelease(forme);
        }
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
    if(e.voyageNonSauve)c.Text(m,portrait?924:703,
        traduction("Sauvegarde Voyage indisponible","Journey save unavailable","Guardado de viaje no disponible"),
        portrait?13:12,ambre,true);
}

template<class Hit>
void carte(FDrawCanvas& C, const Etat& etat, Hit AddHit) {
    const int32 Cleared = std::clamp(etat.termines[0],0,50);
    const int32 BestEpisodeScore = etat.records[0];
    DrawRicocheyLogo(C, 335.0f, 53.0f, 706.0f, 130.0f, 77,
        FLinearColor(0.0f, 0.045f, 0.11f, 0.98f),
        FLinearColor(0.0f, 0.20f, 0.52f, 0.88f),
        FLinearColor(0.0f, 0.0f, 0.0f, 0.78f));
    C.Box(91.0f, 198.0f, 1194.0f, 697.0f, FLinearColor(0.0f, 0.0f, 0.0f, 0.95f));
    C.Border(97.0f, 205.0f, 1182.0f, 682.0f, Cyan, 2.0f);
    C.Centered(370.0f, 213.0f, 636.0f, 45.0f, Str(T::MapTitle), 32, Ink, true);
    const int32 NextStage = FMath::Min(Cleared, 49);
    const int32 SelectedChapter = NextStage / 4;
    C.Centered(430.0f, 258.0f, 516.0f, 20.0f,
        format(Str(T::MapStatsFormat), {chiffre(Cleared)}),
        13, FLinearColor(0.32f, 0.66f, 1.0f));
    C.Box(112.0f, 284.0f, 1152.0f, 1.0f, FLinearColor(0.78f, 0.0f, 0.40f, 0.65f));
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
        C.Box(X, Y, CardW, CardH, FLinearColor(0.0f, 0.005f, 0.01f, 0.92f));
        C.Border(X, Y, CardW, CardH, Accent, bSelected ? 3.0f : 1.5f);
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
            C.Box(X + 9.0f, Y + 149.0f, CardW - 18.0f, 4.0f, FLinearColor(0.02f, 0.05f, 0.10f));
            C.Box(X + 9.0f, Y + 149.0f, (CardW - 18.0f) * ChapterCleared / FMath::Max(1, StageCount), 4.0f, Accent);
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
const FLinearColor SurfaceUI(.018f,.033f,.050f,.99f), EncreUI(.004f,.010f,.022f,1);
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
    c.QuadGradient({0,0},{w,0},{w,h},{0,h},EncreUI,SurfaceUI,EncreUI,EncreUI);
    c.Box(0,0,w,124,EncreUI);
    c.Box(gx,23,25,4,PrismeUI);c.Box(gx+29,23,6,4,ambre);
    c.Line({{gx,132},{w-gx,132}},RailUI,1.3f);
    c.Text(gx+45,17,traduction("FERRO   /   R-01   /   SERVICE","FERRO   /   R-01   /   SERVICE","FERRO   /   R-01   /   SERVICIO"),13,BaliseUI,true);
    c.Text(gx,54,Str(e.ecran==Ecran::Aide?T::FooterTutorial:T::OptionsTitle),portrait?40:48,Ink,true);
    boutonUI(c,hit,w-gx-154,53,154,43,traduction("RETOUR","BACK","VOLVER"),RailUI,14,Action::Retour);

    auto panneau=[&](float x,float y,float largeur,float haut,const char* titre,FLinearColor accent) {
        c.Verre(x,y,largeur,haut,22,accent,false,.92f);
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
            c.Box(xx,yy,ww,pas-8,EncreUI);c.Border(xx,yy,ww,pas-8,RailUI,1);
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
        c.Circle(tx+(actif?68:11),ty+11,3.8,24,actif?voyant:EtiquetteUI,2.4);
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
        c.Box(sx,yy+13,sw,7,EncreUI);
        c.Box(sx,yy+13,sw*fraction,7,accent);
        c.Box(sx+sw*fraction-2,yy+8,4,17,Ink);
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
#if !defined(RICOCHEY_STORE_PREFLIGHT) && !defined(RICOCHEY_CANDIDAT_VOYAGE)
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
} // namespace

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
    if(ecranZones!=etat.ecran){ecranZones=etat.ecran;effacerFocus();}
    if(!ctx || largeur<=0 || hauteur<=0) return;
    auto AddHit=[&](CGRect rect,Action action,int valeur=0) {
        if(action==Action::Confort) valeur=!valeur;
        zones.push_back({rect,{action,valeur}});
    };
    FRicocheyUserSettings::LanguageIndex=std::clamp(etat.langue,0,2);
    const bool bPortrait=hauteur>largeur;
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
            c.fondCarte(largeur,hauteur);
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
        const float w=bPortrait?280.f:258.f,h=bPortrait?28.f:24.f,x=(W-w)*.5f,y=H-h-12.f;
        C.Verre(x,y,w,h,12,FLinearColor(.68f,.71f,.79f),false,.73f);
        C.Centered(x+5,y,w-10,h,traduction("DÉMO · Échap ou clic pour quitter",
            "DEMO · Esc or click to exit","DEMO · Esc o clic para salir"),bPortrait?14:12,Ink,true);
    };
    if(etat.demo&&etat.planExterieurDemo){badgeDemo();return;}
    // Horloge de simulation : une pause gèle les effets de présentation.
    DrawCockpitFrame(C,W,H,bPortrait,State.Speed,etat.boost,State.bShield,etat.confort,etat.palette);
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
            const auto visible=[&](FVector2D p){
#ifdef RICOCHEY_VOYAGE_VIRAGE
                if(const auto debut=jeu.debutVirageVoyage();debut>0.){
                    // Projeter les quatre coins dans le repère du rail
                    // comme le sommet de la raquette dans Jeu.metal.
                    const auto vue=viragevoyage::pose(oeil.z-debut);
                    const auto cadre=viragevoyage::pose(State.Travel+FRicocheyOriginalArtSpec::PaddleDepth-debut);
                    double gauche=1e9,droite=-1e9,haut=1e9,bas=-1e9;
                    for(int i:{-1,1})for(int j:{-1,1}){
                        const auto q=cadre.monde(p.X*std::max(40.,monde.X-demi)+i*demi,
                            -p.Y*std::max(40.,monde.Y-demi)+j*demi)-vue.centre;
                        const auto k=z/std::max(2.,q.dot(vue.avant));
                        const double X=W*.5+q.dot(vue.droite)*sx*k,Y=H*.5+q.y*sy*k;
                        gauche=std::min(gauche,X);droite=std::max(droite,X);
                        haut=std::min(haut,Y);bas=std::max(bas,Y);
                    }
                    const auto ecart=std::max({x-droite,gauche-(x+w),y-bas,haut-(y+h)});
                    const auto u=float(std::clamp((ecart-1.)/8.,0.,1.));
                    return u*u*(3.f-2.f*u);
                }
#endif
                const auto px=W*.5+(p.X*std::max(40.,monde.X-demi)-oeil.x)*sx;
                const auto py=H*.5+(-p.Y*std::max(40.,monde.Y-demi)-oeil.y)*sy;
                const auto dx=demi*sx+1.,dy=demi*sy+1.;
                const auto distance=std::max({x-(px+dx),px-dx-(x+w),y-(py+dy),py-dy-(y+h)});
                const auto douceur=float(std::clamp(distance/8.,0.,1.));
                return douceur*douceur*(3.f-2.f*douceur);
            };
            alpha*=visible(State.Paddle);
            if(State.bTwinActive)alpha*=visible(State.TwinPaddle);
        }
        if(alpha<=.002f)return;
        const auto place=C.Rect(x,y,w,h);
        auto capsule=CGPathCreateWithRoundedRect(place,h*C.k*.45,h*C.k*.45,nullptr);
        C.encre({.008f,.014f,.026f,alpha*(C.solide?.94f:.72f)});
        CGContextAddPath(C.ctx,capsule);CGContextFillPath(C.ctx);CGPathRelease(capsule);
        C.Centered(x+8,y,w-16,h,libelle,bPortrait?15:13,{Ink.R,Ink.G,Ink.B,alpha*.95f},true);
    };
    if(jeu.arcade()){
        const float x=W*.5f-142.f,y=bPortrait?28.f:18.f;
        const FLinearColor accent(.98f,.38f,.70f);
        const int n=jeu.ciblesArcade();
        const int chapitre=jeu.chapitreVoyage(State.Stage);
        const bool ancre=jeu.ancreVoyage(chapitre);
        const bool boss=bossvoyage::estBoss(jeu.stage());
        const bool progression=boss||(ancre&&(chapitre==0||chapitre==2));
        const float haut=progression?48.f:26.f;
        C.Box(x,y,284,haut,{.015f,.018f,.041f,etat.confort?.94f:.69f});
        C.Border(x,y,284,haut,{accent.R,accent.G,accent.B,.52f},1.f);
        C.Centered(x,y+3,284,21,titreVoyage(jeu),17,Ink,true);
        C.Centered(x+237,y+5,43,16,FString::Printf("%d / %d",State.Stage+1,jeu.nbStages()),9,Muted,true);
        for(int k=0;k<6;++k){
            if(chapitre!=0||!ancre)break;
            C.Box(x+31+k*38,y+31,30,13,k<n?accent:FLinearColor(.21f,.10f,.34f,1.f));
            C.Border(x+31+k*38,y+31,30,13,{.86f,.57f,.95f,.8f},1);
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
            case P::SasInitial:aide=traduction("Le sas s’ouvre","The airlock is opening","Se abre la esclusa");break;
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
            C.Box(x+30,y+33,224,6,{.13f,.23f,.28f,1.f});
            if(State.PierceTime>0)
                C.Box(x+30,y+33,224.f*std::clamp(State.PierceTime/7.f,0.f,1.f),6,{.24f,1.f,.72f,1.f});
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
            DrawCockpitSwitch(C,bx,by,68.f,27.f,"II",{.35f,.62f,1.f},10);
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
    const float LeftMargin = bPortrait
        ? 22.0f
        : 34.0f;
    const int32 StageFont = FMath::RoundToInt((bPortrait ? 20.0f : 14.0f) * HudScale);
    C.Text(LeftMargin, TopY, format(Str(T::StageFormat), {chiffre(State.Stage + 1)}), StageFont,
        bPortrait ? FLinearColor(0.85f, 0.87f, 0.95f) : FLinearColor(0.35f, 0.44f, 0.57f));
    const float LifeRadius = FMath::Min((bPortrait ? 15.0f : 9.0f) * HudScale, (bPortrait ? 96.f : 270.f) / (2.16f * FMath::Clamp(State.Lives,5,9)));
    const float LifeY = TopY + StageFont + (bPortrait ? 25.0f : 15.0f);
    const int32 ShownLives = FMath::Min(State.Lives, 9);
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
        const float BadgeY = LifeY + LifeRadius + 5.0f;
        C.Box(LeftMargin, BadgeY, 76.0f, 20.0f, FLinearColor(0.12f, 0.08f, 0.0f, 0.85f));
        C.Border(LeftMargin, BadgeY, 76.0f, 20.0f, FLinearColor(1.0f, 0.72f, 0.10f, 0.85f), 1.0f);
        C.Centered(LeftMargin, BadgeY, 76.0f, 20.0f,
            format(Str(T::MultiplierFormat),
                {chiffre(FMath::CeilToInt(State.ScoreMultiplierTime))}), 10,
            FLinearColor(1.0f, 0.85f, 0.35f), true);
    }

    {
        const float LayoutX = bPortrait ? (W-54.f)*.5f : (W*.5f-112.f);
        const float LayoutY = bPortrait ? 15.f : 20.f;
        C.Box(LayoutX, LayoutY, 54.0f, 22.0f, FLinearColor(0.01f, 0.01f, 0.06f, 0.56f));
        C.Border(LayoutX, LayoutY, 54.0f, 22.0f, FLinearColor(0.44f, 0.0f, 0.38f, 0.46f), 1.0f);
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
    C.Text(TimerX, TopY - (bPortrait ? 12.0f : 9.0f), traduction("TEMPS","TIME","TIEMPO"), bPortrait ? 9 : 8,
        FLinearColor(0.52f, 0.62f, 0.66f, 0.85f), true);
    DrawLedDigits(C, TimerX, TopY + 2.0f, Time, TimerHeight, TimerColor);
    if (State.Combo > 1)
    {
        const int32 ComboFont = FMath::RoundToInt(16.0f * (1.0f + 0.45f * ComboPulseT));
        const FLinearColor ComboColor = melange(Orange, FLinearColor(1.0f, 0.95f, 0.6f), ComboPulseT);
        C.Text(W - 88.0f, TopY + TimerHeight + 9.0f, FString::Printf(TEXT("×%d"), State.Combo), ComboFont, ComboColor, true);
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
    if (!bPortrait)
    {
        C.Centered(ScoreX-10.f, ScoreY-12.f, FMath::Max(ScoreWidth+15.f,80.f),11.f,
            bBeatingRecord ? Str(T::NewRecord) : TEXT("SCORE"), 8,
            bBeatingRecord
                ? melange(FLinearColor(1.0f, 0.78f, 0.10f), FLinearColor(1.0f, 1.0f, 0.72f),
                      0.5f + 0.5f * FMath::Sin(State.StageTime * 6.0f))
                : FLinearColor(0.52f, 0.62f, 0.66f, 0.85f), true);
    }
    DrawLedDigits(C, ScoreX, ScoreY, Score, ScoreHeight, ScoreColor);
    if (PerfectT > 0.01f)
    {
        const float PerfectAlpha = FMath::Min(1.0f, PerfectT * 1.6f);
        C.Centered((W - 260.0f) * 0.5f, bPortrait ? H * 0.36f : 130.0f, 260.0f, 30.0f,
            Str(T::Perfect), FMath::RoundToInt(24.0f + 5.0f * PerfectT),
            FLinearColor(1.0f, 0.95f, 0.55f, PerfectAlpha), true);
    }
    if (StageBannerT > 0.01f)
    {
        const float BannerIn = FMath::Clamp((1.0f - StageBannerT) * 6.0f, 0.0f, 1.0f);
        const float BannerAlpha = FMath::Min(1.0f, StageBannerT * 2.6f) * BannerIn;
        const float BannerY = (bPortrait ? H * 0.27f : 96.0f) - (1.0f - BannerIn) * 26.0f;
        C.Centered((W - 340.0f) * 0.5f, BannerY, 340.0f, 44.0f,
            format(Str(T::StageFormat), {chiffre(BannerStage)}), 34,
            FLinearColor(0.85f, 0.94f, 1.0f, BannerAlpha), true);
    }

    {
        float ChipX = State.ScoreMultiplierTime>0.f ? 115.f : 16.f;
        const float ChipY = bPortrait ? 150.0f : 76.0f;
        auto DrawChip = [&](const TCHAR* Label, const FLinearColor& ChipColor)
        {
            const float ChipWidth = 14.0f + 8.2f * std::strlen(Label);
            C.Box(ChipX, ChipY, ChipWidth, 22.0f, FLinearColor(0.0f, 0.0f, 0.0f, 0.62f));
            C.Border(ChipX, ChipY, ChipWidth, 22.0f, ChipColor, 1.4f);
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
        C.Circle(20,20,11,28,{.36f,.004f,.008f,.98f},4);
        C.Circle(20,20,6,28,{1,.18f,.16f,1},12.48f);
        C.Line({{14.72,14.72},{25.28,25.28}},{.035f,.010f,.012f,.96f},2);
        C.Line({{25.28,14.72},{14.72,25.28}},{.035f,.010f,.012f,.96f},2);
        AddHit(C.Rect(2,2,36,36),Action::Menu);
        const float px=bPortrait?186.f:442.f, py=bPortrait?782.f:16.f;
        const float pw=bPortrait?68.f:72.f, ph=bPortrait?26.f:32.f;
        DrawCockpitSwitch(C,px,py,pw,ph,"II",{.35f,.62f,1.f},10);
        AddHit(C.Rect(px-6,py-6,pw+12,ph+12),Action::Pause);
    }else badgeDemo();
    if(!etat.demo&&etat.ecran!=Ecran::Jeu){
        // Aucun clic ne peut traverser un écran de fin ou de pause.
        zones.clear();
        bilan(C,bPortrait,etat,W,H,State,AddHit);
        dessinerFocus(ctx);
    }
}
} // namespace ui
