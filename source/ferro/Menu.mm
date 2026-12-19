// Adaptation macOS des tracés de Private/UI/RicocheyMenuWidget.cpp (UE 5.8).
// Les dimensions virtuelles servent au dessin et aux zones de clic. Seule la
// toile FERRO applique le facteur d'échelle de l'écran Retina.
#include "Menu.hpp"
#include "Partie.hpp"
#include "BossVoyage.hpp"
#include <CoreText/CoreText.h>
#include <ImageIO/ImageIO.h>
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

namespace {
using T = ERicocheyText;
const char* Str(T cle) { return FRicocheyStrings::Get(cle); }
const char* traduction(const char* fr, const char* en, const char* es) {
    return FRicocheyUserSettings::LanguageIndex==1 ? en : FRicocheyUserSettings::LanguageIndex==2 ? es : fr;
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

// Les deux écrans titres sont les PNG du jeu. Le HUD, bille de vie et
// afficheurs compris, est redessiné avec les données de la simulation.
struct Illustration {
    CGImageRef image = nullptr;
    explicit Illustration(CFStringRef nom) {
        CFURLRef url = CFBundleCopyResourceURL(CFBundleGetMainBundle(),nom,CFSTR("png"),nullptr);
        if (!url) return;
        CGImageSourceRef source = CGImageSourceCreateWithURL(url,nullptr);
        CFRelease(url);
        if (source) {
            image = CGImageSourceCreateImageAtIndex(source,0,nullptr);
            CFRelease(source);
        }
    }
    ~Illustration() { if(image) CGImageRelease(image); }
};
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
    FDrawCanvas(CGContextRef gc, double w, double h, double l, double t):
        ctx(gc),sx(w/l),sy(h/t),k(std::min(sx,sy)) {}
    CGRect Rect(double x,double y,double w,double h) const {
        return CGRectMake(x*sx,y*sy,w*sx,h*sy);
    }
    void fond(bool portrait,double w,double h,double ombre) {
        static const Illustration paysage(CFSTR("ricochey_title_wide")), vertical(CFSTR("ricochey_title_portrait"));
        const auto image = portrait ? vertical.image : paysage.image;
        CGContextSaveGState(ctx);
        if(image) {
            CGContextTranslateCTM(ctx,0,h);
            CGContextScaleCTM(ctx,1,-1);
            CGContextDrawImage(ctx,CGRectMake(0,0,w,h),image);
            CGContextSetRGBFillColor(ctx,0,0,0,ombre);
        } else CGContextSetRGBFillColor(ctx,.024,.018,.076,1);
        CGContextFillRect(ctx,CGRectMake(0,0,w,h));
        CGContextRestoreGState(ctx);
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
// Assemblage de la verrière en aluminium anodisé. Aucune pièce nouvelle
// n'entre dans le rectangle central [0,20 ; 0,80] × [0,15 ; 0,85].
void DrawCockpitFrame(FDrawCanvas& c,float w,float h,bool portrait,
                      float speed,bool boost,bool shield,bool comfort,bool palette)
{
    const FLinearColor noir(.003f,.006f,.011f,.99f), graphite(.022f,.038f,.050f,.98f);
    const FLinearColor anthracite(.012f,.026f,.036f,.99f), acier(.18f,.25f,.31f,1);
    const FLinearColor reflet(.35f,.48f,.55f,.83f);
    const FLinearColor origine=palette?FLinearColor(.07f,.47f,.92f,.85f):FLinearColor(.025f,.76f,.72f,.94f);
    const FLinearColor froid=comfort?melange(origine,acier,.63f):origine;
    const FLinearColor cuivre=comfort?FLinearColor(.47f,.24f,.13f,.88f):FLinearColor(.98f,.32f,.048f,.94f);
    const FLinearColor armure=comfort?FLinearColor(.11f,.39f,.21f,1):FLinearColor(.12f,.84f,.34f,1);
    const float y=h*(portrait?.93f:.94f), aile=w*(portrait?.15f:.17f);
    const float k=std::clamp(speed/1400.f,0.f,1.f);
    auto v=[](float x,float yy){return FVector2D(x,yy);};
    c.QuadGradient(v(0,y),v(w,y),v(w,h),v(0,h),acier,acier,noir,noir);
    c.QuadGradient(v(w*.14f,y+2),v(w*.86f,y+2),v(w*.81f,h-2),v(w*.19f,h-2),
                   graphite,graphite,noir,noir);
    c.Line({v(w*.15f,y+1),v(w*.85f,y+1)},reflet,1);
    c.Line({v(w*.25f,y+5),v(w*.75f,y+5)},FLinearColor(.02f,.21f,.27f,.86f),1);
    for(int sens:{-1,1}){
        auto x=[&](float a){return sens<0?a:w-a;};
        auto q=[&](float a,float b){return v(x(a),b);};
        // Vraies facettes de verrière, avec une sous-face et une bride rapportée.
        c.QuadGradient(q(0,h*.45f),q(aile*.17f,h*.65f),q(aile,y),q(0,y+4),
                       noir,acier,graphite,noir);
        c.Quad(q(0,h*.65f),q(aile*.29f,y-9),q(aile*.80f,y+5),q(0,y+7),graphite);
        c.QuadGradient(q(0,h*.60f),q(aile*.54f,y-44.f),q(aile*.40f,y-19.f),q(0,y-52.f),
                       anthracite,acier,graphite,noir);
        c.Line({q(1,h*.49f),q(aile*.19f,h*.68f),q(aile*.93f,y-1)},reflet,1.4);
        c.Line({q(5,h*.70f),q(aile*.43f,y-4),q(aile*.66f,y-4)},froid,1.6);
        c.Line({q(3,h*.75f),q(aile*.34f,y-5),q(aile*.67f,y-2)},anthracite,1.7);
        c.QuadGradient(q(0,0),q(w*.19f,0),q(w*.12f,h*.025f),q(0,h*.13f),
                       acier,graphite,noir,noir);
        c.Quad(q(0,2),q(w*.116f,2),q(w*.081f,h*.033f),q(0,h*.093f),anthracite);
        c.Line({q(2,h*.103f),q(w*.12f,h*.021f),q(w*.173f,1)},reflet,1.25);
        for(int i=0;i<5;++i){
            const float xx=aile*.33f+i*4.8f, yy=y+9.f+(i%2)*2.f;
            c.Line({q(xx,yy),q(xx-2.f,yy+8.f)},FLinearColor(.33f,.43f,.50f,.68f),1.25);
        }
        // Traverses sombres et écrous : les pièces gardent la lecture en vision périphérique.
        for(int i=0;i<3;++i){
            const float t=float(i+1)/4.f;
            const float gx=aile*(.19f+.35f*t),gy=h*.76f+t*(y-h*.76f-23.f);
            c.Line({q(gx-8.f,gy+4.f),q(gx+3.f,gy)},noir,3.8);
            c.Line({q(gx-8.f,gy+3.1f),q(gx+3.f,gy-.9f)},acier,1.15);
        }
        for(const auto& pt:{q(8,h*.098f),q(aile*.94f,y+8.f)}){
            c.Circle(pt.X,pt.Y,3.f,12,acier,1.55);
            c.Line({v(pt.X-1.6f,pt.Y+1.4f),v(pt.X+1.6f,pt.Y-1.4f)},reflet,.85);
        }

        // Les deux instruments sont cadrés strictement dans les 14 % latéraux.
        // On n'éclaire que le texte et les diodes : aucun flash dans la verrière.
        const float iw=w*(portrait?.124f:.119f);
        const float ix=sens<0?w*.021f:w*.979f-iw;
        const float iy=y-(portrait?52.f:55.f), ih=portrait?43.f:40.f;
        c.Box(ix+2,iy+4,iw,ih,noir); // ombre portée de la console
        c.QuadGradient(v(ix-2,iy),v(ix+iw+2,iy),v(ix+iw,iy+ih),v(ix,iy+ih),
                       acier,acier,noir,noir);
        c.Box(ix+3,iy+4,iw-6,ih-9,noir);
        c.Line({v(ix+5,iy+6),v(ix+iw-5,iy+6)},reflet,.8f);
        for(int ligne=0;ligne<5;++ligne){
            c.Box(ix+4,iy+9+4.f*ligne,iw-8,1,
                  FLinearColor(.14f,.22f,.30f,comfort?.09f:.15f));
        }
        if(sens<0){
            c.Text(ix+7,iy+8,traduction("VITESSE","SPEED","VELOCIDAD"),portrait?5:7,reflet,true);
            c.Text(ix+7,iy+17,FString::Printf("%04d",std::clamp(int(speed+.5f),0,9999)),
                   portrait?12:14,froid,true);
            if(!portrait)for(int j=0;j<4;++j)
                c.Box(ix+iw-17.f+j*3.f,iy+26.f-j*3.f,2.f,7.f+j*3.f,k>(j+1)*.18f?froid:acier);
        }else{
            c.Text(ix+7,iy+8,traduction("BOUCLIER","SHIELD","ESCUDO"),portrait?5:7,reflet,true);
            c.Text(ix+7,iy+17,shield?traduction("ACTIF","ON","ACTIVO"):traduction("COUPÉ","OFF","INACTIVO"),
                   portrait?9:13,shield?armure:reflet,true);
            if(!portrait){c.Box(ix+iw-14,iy+14,6,6,shield?armure:acier);c.Box(ix+iw-14,iy+26,6,3,froid);}
        }
    }

    const float cx=w*.5f, cw=w*(portrait?.50f:.36f);
    const float panelY=y+5.f, panneauH=portrait?29.f:19.f;
    const auto signal=boost?cuivre:froid;
    c.QuadGradient(v(cx-cw*.5f-3,panelY),v(cx+cw*.5f+3,panelY),
                   v(cx+cw*.5f,panelY+panneauH),v(cx-cw*.5f,panelY+panneauH),graphite,acier,noir,noir);
    c.Box(cx-cw*.5f+5,panelY+3.f,cw-10,panneauH-5.f,noir);
    const float barre=cw*(portrait?.60f:.73f), debut=cx-cw*.5f+8.f;
    c.Box(debut,panelY+panneauH*.55f,barre,4.7f,anthracite);
    const float seg=barre/16.f;
    for(int n=0;n<16;++n)
        c.Box(debut+n*seg,panelY+panneauH*.55f,seg-2.f,4.4f,
              k>float(n)/16.f?signal:FLinearColor(.043f,.085f,.096f,.96f));
    c.Centered(debut+barre+3,panelY+2.f,cw-13.f-barre,panneauH-4.f,
               boost?traduction("TURBO","BOOST","TURBO"):traduction("POUSSÉE","THRUST","IMPULSO"),
               portrait?8:7,boost?cuivre:reflet,true);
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
    const FLinearColor Socket(0.002f, 0.007f, 0.012f, 0.99f);
    const FLinearColor Face = bEngaged
        ? FLinearColor(Accent.R * 0.13f, Accent.G * 0.13f, Accent.B * 0.13f, 0.99f)
        : FLinearColor(0.020f, 0.040f, 0.057f, 0.99f);
    C.Box(X - 3.0f, Y - 3.0f, W + 6.0f, H + 6.0f, Socket);
    C.Quad(
        FVector2D(X, Y + 4.0f),
        FVector2D(X + 6.0f, Y),
        FVector2D(X + W - 6.0f, Y),
        FVector2D(X + W, Y + 4.0f),
        FLinearColor(0.18f, 0.21f, 0.22f, 0.98f));
    C.Box(X, Y + 4.0f, W, H - 8.0f, Face);
    C.Quad(
        FVector2D(X, Y + H - 4.0f),
        FVector2D(X + W, Y + H - 4.0f),
        FVector2D(X + W - 6.0f, Y + H),
        FVector2D(X + 6.0f, Y + H),
        FLinearColor(0.006f, 0.014f, 0.022f, 1.0f));
    C.Border(X + 2.0f, Y + 5.0f, W - 4.0f, H - 10.0f,
        FLinearColor(Accent.R, Accent.G, Accent.B, bEngaged ? 0.95f : 0.54f), 1.0f);
    C.Box(X + 7.0f, Y + 8.0f, 5.0f, 3.0f,
        bEngaged ? Accent : FLinearColor(Accent.R, Accent.G, Accent.B, 0.42f));
    C.Box(X + W - 12.0f, Y + 8.0f, 5.0f, 3.0f,
        bEngaged ? Accent : FLinearColor(0.24f, 0.31f, 0.37f, 0.80f));
    C.Centered(X, Y + 2.0f, W, H - 4.0f, Label, FontSize, Ink, true);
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

// Le sas de départ n'expose que les deux règles du jeu actuelles.
// Le nuancier, les chanfreins et le dessin fixe de la coursive partagent
// la même géométrie virtuelle que les commandes.
template<class Hit>
void titre(FDrawCanvas& c,bool portrait,const Etat& e,Hit hit){
    const float w=portrait?440:1280,h=portrait?956:720,m=portrait?24:60;
    const FLinearColor nuit(.006f,.010f,.019f,1), acier(.018f,.033f,.050f,.99f);
    const FLinearColor trait(.075f,.15f,.21f,.95f), calme(.43f,.62f,.72f,.95f);
    const FLinearColor turquoise(.09f,.76f,.79f,1), rose(.91f,.40f,.68f,1), ambre(.97f,.46f,.13f,.90f);
    c.QuadGradient({0,0},{w,0},{w,h},{0,h},nuit,acier,nuit,nuit);
    auto bouton=[&](float x,float y,float a,float b,const char* libelle,Action action){
        c.Box(x,y,a,b,nuit);c.Border(x,y,a,b,trait,1.2);
        c.Centered(x+5,y,a-10,b,libelle,portrait?11:13,Ink,true);hit(c.Rect(x,y,a,b),action,0);
    };

    const float ox=portrait?w-m-36:w-m-50,oy=portrait?11:22;
    c.Text(m,portrait?17:33,traduction("R-01   /   PONT DE DÉPART","R-01   /   DEPARTURE DECK","R-01   /   PUENTE DE SALIDA"),portrait?10:12,turquoise,true);
    c.Line({{m,portrait?40.f:62.f},{w-m,portrait?40.f:62.f}},trait,1.3);
    c.Border(ox,oy,portrait?36:50,25,trait,1);
    c.Text(ox+5,oy+6,"D",9,calme,true);
    DrawLayoutSwitchIcon(c,ox+(portrait?15:27),oy+3,portrait,turquoise);
    hit(c.Rect(ox,oy,portrait?36:50,25),Action::Orientation,0);
    c.Text(m,portrait?55:96,"RICOCHEY",portrait?52:92,Ink,true);
    c.Text(m,portrait?128:211,traduction("Un vaisseau éteint. Chaque ricochet le rallume.",
            "A dark ship. Every ricochet wakes it.","Una nave apagada. Cada rebote la despierta."),portrait?12:17,calme);

    // Dessin de coursive encastré dans le pont : statique, sans cube flottant.
    const float vx=portrait?m:725,vy=portrait?173:91,vw=w-vx-m,vh=portrait?187:238;
    c.Box(vx,vy,vw,vh,nuit);c.Border(vx,vy,vw,vh,trait,1.4);
    c.Text(vx+12,vy+9,traduction("HUBLOT 01  /  NEF","WINDOW 01  /  HALL","VENTANA 01  /  NAVE"),10,calme,true);
    c.Box(vx+vw-27,vy+13,12,2.4,turquoise);
    auto pt=[&](float x,float y){return FVector2D(vx+vw*x,vy+vh*y);};
    const auto centre=pt(.63f,.50f);
    auto rayon=[&](FVector2D p,float u){return p+(centre-p)*u;};
    const auto hg=pt(.029f,.17f),hd=pt(.971f,.17f),bg=pt(.029f,.92f),bd=pt(.971f,.92f);
    c.QuadGradient(hg,hd,rayon(hd,.97f),rayon(hg,.97f),acier,acier,nuit,nuit);
    c.QuadGradient(hg,rayon(hg,.97f),rayon(bg,.97f),bg,trait,nuit,nuit,acier);
    c.QuadGradient(hd,bd,rayon(bd,.97f),rayon(hd,.97f),acier,FLinearColor(.07f,.035f,.055f),nuit,nuit);
    c.QuadGradient(bg,rayon(bg,.97f),rayon(bd,.97f),bd,acier,nuit,nuit,acier);
    for(float t:{.06f,.30f,.50f,.655f,.76f,.84f,.90f,.945f,.97f}){
        const auto a=rayon(hg,t),b=rayon(hd,t),d=rayon(bd,t),g=rayon(bg,t);
        c.Line({g,a,b},melange(turquoise,trait,t*.60f),t<.67f?2.3f:1.15f);
        c.Line({b,d,g},melange(rose,trait,t*.72f),t<.67f?1.8f:1.05f);
    }
    for(float k:{.20f,.38f,.62f,.80f}){
        const auto pied=bg+(bd-bg)*k;c.Line({pied,rayon(pied,.97f)},trait,k>.6f?1.6f:.9f);
    }
    DrawChromeOrb(c,vx+vw*.59f,vy+vh*.646f,vh*(portrait?.116f:.135f),true);

    const float y=portrait?402:361,largeur=w-2*m,cw=portrait?largeur:(largeur-20)*.50f;
    const float ch=portrait?175:206;
    const Vol choix=e.infini?e.vol:Vol::Voyage;
    c.Text(m,y-25,traduction("CHOISIR SON VOL","CHOOSE A FLIGHT","ELIGE TU VUELO"),12,turquoise,true);
    c.Line({{m+(portrait?155.f:174.f),y-13},{w-m,y-13}},trait,1);
    auto route=[&](float x,float p,bool infinie){
        const Vol vol=infinie?Vol::Infini:Vol::Voyage;
        const bool actif=choix==vol,jouable=!infinie||e.infini;
        const bool reprise=!infinie&&e.repriseVoyage>=0;
        const auto accent=infinie?turquoise:rose;
        c.Box(x,p,cw,ch,actif?melange(acier,accent,.088f):acier);
        c.Border(x,p,cw,ch,actif?accent:trait,actif?2:1.2);
        c.Box(x,p,3,ch,actif?accent:trait);
        c.Text(x+16,p+13,infinie?traduction("PROCÉDURAL","PROCEDURAL","PROCEDIMENTAL"):
                traduction("PARCOURS CONÇU À LA MAIN","HANDCRAFTED ROUTE","RUTA ARTESANAL"),10,actif?accent:calme,true);
        c.Text(x+16,p+32,infinie?traduction("Infini","Endless","Infinito"):traduction("Voyage","Journey","Viaje"),
               portrait?28:34,Ink,true);
        c.Text(x+16,p+(portrait?70:82),infinie?
               traduction("Une trajectoire différente à chaque partie.","A different route every run.","Una ruta distinta en cada partida."):
               traduction("Traverse le vaisseau, de l’éveil à la sortie.","Cross the ship, from awakening to escape.","Cruza la nave, del despertar a la salida."),
               portrait?11:14,calme);
        if(!infinie){
            c.Text(x+16,p+(portrait?93:108),
                   reprise?FString::Printf(traduction("REPRISE AU SAS   %d / 160","RESUME AT AIRLOCK   %d / 160","REANUDAR EN ESCLUSA   %d / 160"),e.repriseVoyage+1):
                   FString(traduction("≈ 1 h sans turbo   ·   160 sections   ·   3 boss",
                              "≈ 1 h without boost   ·   160 stages   ·   3 bosses",
                              "≈ 1 h sin turbo   ·   160 secciones   ·   3 jefes")),
                   portrait?10:13,actif?accent:calme,true);
        }else {
            c.Text(x+16,p+(portrait?93:108),
                   traduction("Sas et obstacles générés   ·   Aucun trajet imposé",
                              "Generated gates and hazards   ·   No preset route",
                              "Esclusas y obstáculos generados   ·   Sin ruta fija"),
                   portrait?10:13,actif?accent:calme,true);
        }
        const float btnY=p+ch-50;
        const float btnW=portrait?(reprise?(cw-42)*.59f:cw-32):cw*.52f;
        c.Box(x+16,btnY,btnW,35,actif?melange(nuit,accent,.30f):nuit);
        c.Border(x+16,btnY,btnW,35,actif?accent:trait,1.25);
        const char* action=jouable? (infinie?traduction("DÉCOLLER","TAKE OFF","DESPEGAR"):
            reprise?traduction("REPRENDRE","CONTINUE","CONTINUAR"):traduction("COMMENCER","BEGIN","EMPEZAR")):Str(T::Soon);
        c.Centered(x+22,btnY,btnW-12,35,action,portrait?12:14,Ink,true);
        if(actif&&!portrait&&!reprise)c.Text(x+btnW+30,btnY+11,traduction("ENTRÉE / A","ENTER / A","INTRO / A"),10,accent,true);
        if(jouable)hit(c.Rect(x,p,cw,ch),infinie?Action::Infini:Action::Arcade,0);
        if(reprise){
            const float bx=x+26+btnW,bw=cw-42-btnW;
            c.Box(bx,btnY,bw,35,nuit);
            c.Border(bx,btnY,bw,35,trait,1.1);
            c.Centered(bx+4,btnY,bw-8,35,traduction("NOUVEAU","NEW RUN","NUEVA"),portrait?10:12,Ink,true);
            hit(c.Rect(bx,btnY,bw,35),Action::NouveauVoyage,0);
        }
    };
    route(m,y,false);
    route(portrait?m:m+cw+20,portrait?y+ch+15:y,true);
    const float bas=portrait?810:608;
    c.Line({{m,bas-16},{w-m,bas-16}},trait,1);
    const float tw=portrait?124:152;
    bouton(m,bas,tw,43,traduction("AIDE","HELP","AYUDA"),Action::Aide);
    bouton(m+tw+12,bas,tw,43,Str(T::FooterOptions),Action::Options);
    c.Text(m,portrait?870:676,traduction("FLÈCHES / CROIX : CHOISIR  ·  ENTRÉE / A : LANCER",
                                      "ARROWS / D-PAD: SELECT  ·  ENTER / A: START",
                                      "FLECHAS / CRUCETA: ELEGIR  ·  INTRO / A: INICIAR"),
           portrait?9:10,calme,true);
    c.Text(m,portrait?922:711,"RICOCHEY   /   FERRO",portrait?8:9,calme,true);
    if(e.voyageNonSauve)c.Text(m,portrait?896:693,
        traduction("Sauvegarde Voyage indisponible","Journey save unavailable","Guardado de viaje no disponible"),
        portrait?9:10,rose,true);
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
    c.Box(x,y,w,h,premier?melange(EncreUI,accent,.16f):EncreUI);
    c.Border(x,y,w,h,premier?accent:RailUI,premier?1.8:1.2);
    if(premier)c.Box(x,y,3,h,accent);
    c.Centered(x+5,y,w-10,h,titre,taille,Ink,true);
    hit(c.Rect(x,y,w,h),action,valeur);
}
template<class Hit>
void options(FDrawCanvas& c,bool portrait,const Etat& e,Hit hit) {
    const float w=portrait?672:1280,h=portrait?1210:720;
    const float gx=portrait?32:60, cw=portrait?608:570, dx=portrait?gx:650;
    const FLinearColor ambre(.91f,.43f,.12f,1);
    c.QuadGradient({0,0},{w,0},{w,h},{0,h},EncreUI,SurfaceUI,EncreUI,EncreUI);
    c.Line({{gx,132},{w-gx,132}},RailUI,1.3f);
    c.Text(gx,26,traduction("NAVETTE R-01   /   CONSOLE","SHUTTLE R-01   /   CONSOLE","NAVE R-01   /   CONSOLA"),12,BaliseUI,true);
    c.Text(gx,54,Str(e.ecran==Ecran::Aide?T::FooterTutorial:T::OptionsTitle),portrait?40:48,Ink,true);
    boutonUI(c,hit,w-gx-154,53,154,43,traduction("RETOUR","BACK","VOLVER"),RailUI,14,Action::Retour);

    auto panneau=[&](float x,float y,float largeur,float haut,const char* titre,FLinearColor accent) {
        c.Box(x,y,largeur,haut,SurfaceUI);c.Border(x,y,largeur,haut,RailUI,1.2f);
        c.Box(x,y,3,haut,accent);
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
            traduction("SOURIS","MOUSE","RATÓN"),traduction("CLIC / Q","CLICK / Q","CLIC / Q"),
            traduction("CLIC DROIT / S","RIGHT CLICK / S","CLIC DERECHO / S"),"D",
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
    const float yAff=152,yPilot=portrait?450:444,ySon=portrait?652:152,yLangue=portrait?964:444;
    panneau(gx,yAff,cw,277,traduction("AFFICHAGE & CONFORT","DISPLAY & COMFORT","PANTALLA Y COMODIDAD"),BaliseUI);
    panneau(gx,yPilot,cw,portrait?181:179,traduction("PILOTAGE","FLIGHT CONTROL","PILOTAJE"),ambre);
    panneau(dx,ySon,cw,portrait?284:277,traduction("AUDIO","AUDIO","AUDIO"),PrismeUI);
    panneau(dx,yLangue,cw,portrait?124:179,traduction("LANGUE","LANGUAGE","IDIOMA"),BaliseUI);

    auto interrupteur=[&](float x,float y,float largeur,int haut,const char* texte,const char* explication,
                           bool actif,Action action,FLinearColor voyant){
        c.Box(x,y,largeur,haut,EncreUI);c.Border(x,y,largeur,haut,RailUI,1);
        c.Text(x+12,y+(explication?6:9),texte,16,Ink,true);
        if(explication)c.Text(x+12,y+27,explication,11,EtiquetteUI);
        const float tx=x+largeur-96, ty=y+(haut-22)*.5f;
        c.Box(tx,ty,80,22,actif?melange(EncreUI,voyant,.16f):SurfaceUI);
        c.Border(tx,ty,80,22,actif?voyant:RailUI,1);
        c.Box(tx+(actif?66:7),ty+7,7,8,actif?voyant:EtiquetteUI);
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
    c.Text(gx,fy+13,"RICOCHEY   /   FERRO",12,EtiquetteUI,true);
    const float mw=portrait?292:300;
    boutonUI(c,hit,w-gx-mw,fy,mw,44,traduction("MISE À JOUR  [U]","CHECK FOR UPDATES  [U]","ACTUALIZACIONES  [U]"),
             BaliseUI,14,Action::MiseAJour,0,true);
}

template<class Hit>
void bilan(FDrawCanvas& c,bool portrait,const Etat& e,float w,float h,const FRicocheySimulationState& s,Hit hit,bool sas=false) {
    const bool pause=e.ecran==Ecran::Pause,victoire=e.ecran==Ecran::Victoire;
    const float pw=portrait?398:574, ph=portrait?292:266;
    const float px=(w-pw)*.5f,py=(h-ph)*.5f;
    const FLinearColor orClair(.95f,.65f,.15f,1), urgence(.91f,.21f,.31f,1);
    const auto accent=pause?BaliseUI:victoire?orClair:urgence;
    c.Box(0,0,w,h,{0,0,.02f,pause?.47f:.66f});
    c.Box(px+6,py+8,pw,ph,{0,0,.009f,.50f});
    c.Box(px,py,pw,ph,SurfaceUI);c.Border(px,py,pw,ph,RailUI,1.2);
    c.Box(px,py,4,ph,accent);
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
        c.Text(px+22,py+102,traduction("SCORE FINAL","FINAL SCORE","PUNTUACIÓN FINAL"),11,EtiquetteUI,true);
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
    if(!ctx || largeur<=0 || hauteur<=0) return;
    auto AddHit=[&](CGRect rect,Action action,int valeur=0) {
        if(action==Action::Confort) valeur=!valeur;
        zones.push_back({rect,{action,valeur}});
    };
    FRicocheyUserSettings::LanguageIndex=std::clamp(etat.langue,0,2);
    const bool bPortrait=hauteur>largeur;
    if(etat.ecran<=Ecran::Aide) {
        dernierStage=-1;
        dernierScore=dernierCombo=0;
        horloge=score=0;
        impact=danger=victoire=0;
        debutStage=debutScore=debutCombo=debutParfait=-2;
        if(etat.ecran==Ecran::Titre) {
            FDrawCanvas c(ctx,largeur,hauteur,bPortrait?440:1280,bPortrait?956:720);
            titre(c,bPortrait,etat,AddHit);
        } else if(etat.ecran==Ecran::Carte) {
            FDrawCanvas c(ctx,largeur,hauteur,1376,1032);
            c.fond(bPortrait,largeur,hauteur,.78);
            carte(c,etat,AddHit);
        } else {
            FDrawCanvas c(ctx,largeur,hauteur,bPortrait?672:1280,bPortrait?1210:720);
            options(c,bPortrait,etat,AddHit);
        }
        return;
    }

    const auto& State=jeu.etat();
    const float W=bPortrait?440:956, H=bPortrait?956:440;
    FDrawCanvas C(ctx,largeur,hauteur,W,H);
    // Horloge de simulation : une pause gèle les effets de présentation.
    DrawCockpitFrame(C,W,H,bPortrait,State.Speed,etat.boost,State.bShield,etat.confort,etat.palette);
    if(jeu.arcade()){
        const float x=W*.5f-142.f,y=bPortrait?28.f:18.f;
        const FLinearColor accent(.98f,.38f,.70f);
        const int n=jeu.ciblesArcade();
        const int chapitre=jeu.chapitreVoyage(State.Stage);
        const bool ancre=jeu.ancreVoyage(chapitre);
        const bool boss=bossvoyage::estBoss(jeu.stage());
        C.Box(x,y,284,84,{.036f,.010f,.062f,.93f});
        C.Border(x,y,284,84,accent,1.6f);
        const char* secteurs[]={"EFFACEMENT 6","RÉSONANCE","ESSAIM","OBSERVATOIRE","DÉPHASEUR","VORTEX","HORIZON"};
        C.Centered(x,y+3,284,21,(boss?jeu.stage().Name.c_str():secteurs[std::clamp(chapitre,0,6)]),17,Ink,true);
        C.Centered(x+237,y+5,43,16,FString::Printf("%d / %d",State.Stage+1,jeu.nbStages()),9,Muted,true);
        for(int k=0;k<6;++k){
            if(chapitre!=0||!ancre)break;
            C.Box(x+31+k*38,y+31,30,13,k<n?accent:FLinearColor(.21f,.10f,.34f,1.f));
            C.Border(x+31+k*38,y+31,30,13,{.86f,.57f,.95f,.8f},1);
        }
        const bool fr=etat.langue==0;
        const auto txt=!ancre?traduction("RAMÈNE LA BILLE · OUVRE LE PASSAGE","RETURN THE BALL · FIND THE OPENING","DEVUELVE LA BOLA · BUSCA EL PASO"):
            chapitre>=6?traduction("VERS LA LUMIÈRE","INTO THE LIGHT","HACIA LA LUZ"):
            chapitre==5?traduction("SUIS LES ANNEAUX RONDS ET OVALES","THREAD THE ROUND AND OVAL RINGS","CRUZA LOS ANILLOS CIRCULARES Y OVALES"):
            chapitre==4?(jeu.polariteVoyage()<0?traduction("VOIE AZUR","AZURE ROUTE","RUTA AZUL"):
                jeu.polariteVoyage()>0?traduction("VOIE AMBRE","AMBER ROUTE","RUTA ÁMBAR"):traduction("VOIE NEUTRE","NEUTRAL ROUTE","RUTA NEUTRA")):
            chapitre==3?traduction("AZUR À GAUCHE · AMBRE À DROITE","AZURE LEFT · AMBER RIGHT","AZUL IZQ. · ÁMBAR DER."):
            chapitre==2?(State.PierceTime>0?(fr?"PERCÉE ACTIVE":"PIERCE ACTIVE"):
            (jeu.chargePrise()||jeu.chargeExpiree())?(fr?"FRANCHIS LA FORMATION":"THROUGH THE FORMATION"):
                        (fr?"CAPTE LA CHARGE AVEC LA RAQUETTE":"CATCH THE CHARGE WITH THE PADDLE")):
            chapitre==1?(fr?"SUIS LA BILLE":"FOLLOW THE BALL"):jeu.sortieArcade()?(fr?"SAS OUVERT · AVANCE":"AIRLOCK OPEN · GO"):
            n==6?(fr?"OUVERTURE DU SAS":"AIRLOCK OPENING"):
            (fr?"BRISE LES SIX CIBLES":"BREAK ALL SIX TARGETS");
        if(ancre&&chapitre==2){
            C.Box(x+30,y+33,224,6,{.13f,.23f,.28f,1.f});
            if(State.PierceTime>0)
                C.Box(x+30,y+33,224.f*std::clamp(State.PierceTime/7.f,0.f,1.f),6,{.24f,1.f,.72f,1.f});
        }
        if(boss){
            const int a=jeu.noyauxDetruits(),b=bossvoyage::requis(jeu.stage());
            C.Centered(x,y+49,284,26,a==b?FString("SAS · OUVERTURE"):FString::Printf("MODULES NEUTRALISÉS  %d / %d",a,b),11,Ink,true);
        }else C.Centered(x,y+49,284,26,txt,State.Stage>=2?11:13,jeu.sortieArcade()?Green:Ink,true);
        if(etat.ecran!=Ecran::Jeu)bilan(C,bPortrait,etat,W,H,State,AddHit,true);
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
    if (impact>0) C.Box(0,0,W,H,{.45f,.62f,1,(etat.confort?.10f:.26f)*impact});
    if (danger>0) C.Box(0,0,W,H,{1,etat.palette?.55f:.06f,etat.palette?.05f:.10f,(etat.confort?.16f:.42f)*danger});
    if (victoire>0) C.Box(0,0,W,H,{.92f,.97f,1,(etat.confort?.22f:.48f)*victoire*victoire});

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

    C.Circle(20,20,11,28,{.36f,.004f,.008f,.98f},4);
    C.Circle(20,20,6,28,{1,.18f,.16f,1},12.48f);
    C.Line({{14.72,14.72},{25.28,25.28}},{.035f,.010f,.012f,.96f},2);
    C.Line({{25.28,14.72},{14.72,25.28}},{.035f,.010f,.012f,.96f},2);
    AddHit(C.Rect(2,2,36,36),Action::Menu);
    const float px=bPortrait?186.f:442.f, py=bPortrait?782.f:16.f;
    const float pw=bPortrait?68.f:72.f, ph=bPortrait?26.f:32.f;
    DrawCockpitSwitch(C,px,py,pw,ph,"II",{.35f,.62f,1.f},10);
    AddHit(C.Rect(px-6,py-6,pw+12,ph+12),Action::Pause);
    if(etat.demo) {
        const float intensite=etat.confort?.9f:.55f+.45f*std::sin(float(maintenant)*4.f);
        const float x=(W-320)*.5f, y=bPortrait?H*.145f:40.f;
        C.Box(x,y,320,62,{0,0,0,.55f});
        C.Border(x,y,320,62,{1,.84f,.2f,intensite},2);
        C.Centered(x,y+4,320,34,Str(T::Demo),28,{1,.84f,.2f,.35f+.65f*intensite},true);
        C.Centered(x,y+40,320,18,Str(T::DemoPressKey),11,Ink,true);
        zones.clear();
    } else if(etat.ecran!=Ecran::Jeu) {
        // Aucun clic ne peut traverser un écran de fin ou de pause.
        zones.clear();
        bilan(C,bPortrait,etat,W,H,State,AddHit);
    }
}
} // namespace ui
