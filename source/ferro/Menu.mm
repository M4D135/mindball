// Adaptation macOS des tracés de Private/UI/RicocheyMenuWidget.cpp (UE 5.8).
// Les dimensions virtuelles servent au dessin et aux zones de clic. Seule la
// toile FERRO applique le facteur d'échelle de l'écran Retina.
#include "Menu.hpp"
#include "Partie.hpp"
#include <CoreText/CoreText.h>
#include <ImageIO/ImageIO.h>
#include <cmath>
#include <iterator>

#ifndef UE_ARRAY_COUNT
#define UE_ARRAY_COUNT(x) std::size(x)
#endif
#include "../unreal/Source/Ricochey/Private/RicocheyStrings.cpp"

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
struct FRicocheyCockpitBonus
{
    bool bShield = false;
    float ScoreMultiplierTime = 0.0f;
    float PierceTime = 0.0f;
    float FastTime = 0.0f;
    float TwinTime = 0.0f;
    bool bTwinActive = false;
    int32 MultiBalls = 0;
};
void DrawCockpitFrame(
    FDrawCanvas& C,
    const float W,
    const float H,
    const bool bPortrait,
    const bool bAdvanceLeftActive,
    const bool bBoostActive,
    const bool bAdvanceRightActive,
    const float Speed,
    const bool bShield,
    const int32 Lives,
    const float StageTime,
    const int32 Combo,
    const float GateDistance,
    const FRicocheyCockpitBonus& Bonus)
{
    const FLinearColor HullBlack(0.004f, 0.006f, 0.009f, 0.99f);
    const FLinearColor HullDeep(0.013f, 0.018f, 0.023f, 0.99f);
    const FLinearColor HullDark(0.030f, 0.039f, 0.046f, 0.99f);
    const FLinearColor HullMid(0.085f, 0.100f, 0.108f, 0.99f);
    const FLinearColor Steel(0.28f, 0.32f, 0.34f, 0.96f);
    const FLinearColor Titanium(0.52f, 0.57f, 0.58f, 0.88f);
    const FLinearColor Edge(0.02f, 0.62f, 0.72f, 0.88f);
    const FLinearColor EdgeSoft(0.03f, 0.30f, 0.36f, 0.52f);
    const FLinearColor Hot(1.00f, 0.25f, 0.04f, 0.92f);
    const FLinearColor Amber(1.00f, 0.57f, 0.08f, 0.90f);
    const float Top = bPortrait ? 50.0f : 4.0f;
    const float TopH = bPortrait ? 74.0f : 52.0f;
    const float ConsoleTop = bPortrait ? 858.0f : 392.0f;
    const float GlassStart = Top + TopH + (bPortrait ? 10.0f : 7.0f);
    const float CowlTop = ConsoleTop - (bPortrait ? 40.0f : 34.0f);

    const float Shoulder = bPortrait ? 40.0f : 96.0f;
    const float LowerInset = bPortrait ? 48.0f : 98.0f;

    C.QuadGradient(
        FVector2D(0.0f, Top),
        FVector2D(W, Top),
        FVector2D(W - 18.0f, Top + TopH),
        FVector2D(18.0f, Top + TopH),
        HullMid, HullMid, HullBlack, HullBlack);
    C.QuadGradient(
        FVector2D(8.0f, Top + 7.0f),
        FVector2D(W - 8.0f, Top + 7.0f),
        FVector2D(W - 28.0f, Top + TopH - 9.0f),
        FVector2D(28.0f, Top + TopH - 9.0f),
        HullDark, HullDark, HullDeep, HullDeep);
    C.Box(18.0f, Top + 10.0f, W - 36.0f, 2.0f, Titanium);
    C.Box(22.0f, Top + 13.0f, W - 44.0f, 4.0f, HullMid);
    C.Box(24.0f, Top + 20.0f, W - 48.0f, TopH - 38.0f, HullDeep);
    C.Border(24.0f, Top + 20.0f, W - 48.0f, TopH - 38.0f, EdgeSoft, 1.2f);
    for (int32 Groove = 0; Groove < 5; ++Groove)
    {
        const float GrooveX = 34.0f + Groove * (W - 68.0f) / 5.0f;
        C.Box(GrooveX, Top + 14.0f, (W - 68.0f) / 10.0f, 1.0f,
            FLinearColor(0.68f, 0.72f, 0.72f, 0.16f));
    }
    const float SplitLeft = bPortrait ? 137.0f : 338.0f;
    const float SplitRight = bPortrait ? 303.0f : 708.0f;
    C.Box(SplitLeft, Top + 23.0f, 2.0f, TopH - 44.0f, Steel);
    C.Box(SplitRight, Top + 23.0f, 2.0f, TopH - 44.0f, Steel);
    for (int32 Screw = 0; Screw < 4; ++Screw)
    {
        const float ScrewX = Screw < 2 ? 12.0f + Screw * 14.0f : W - 26.0f + (Screw - 2) * 14.0f;
        C.Box(ScrewX, Top + 9.0f, 4.0f, 4.0f, Steel);
    }

    C.QuadGradient(
        FVector2D(0.0f, Top + TopH - 13.0f),
        FVector2D(W, Top + TopH - 13.0f),
        FVector2D(W - Shoulder, GlassStart),
        FVector2D(Shoulder, GlassStart),
        Steel, Steel, HullDeep, HullDeep);
    C.Line({
        FVector2D(3.0f, Top + TopH - 11.0f),
        FVector2D(W - 3.0f, Top + TopH - 11.0f)},
        Titanium, 1.0f);
    C.Line({
        FVector2D(8.0f, Top + TopH - 10.0f),
        FVector2D(Shoulder + 4.0f, GlassStart - 3.0f),
        FVector2D(W - Shoulder - 4.0f, GlassStart - 3.0f),
        FVector2D(W - 8.0f, Top + TopH - 10.0f)},
        EdgeSoft, 3.0f);
    C.Line({
        FVector2D(Shoulder + 4.0f, GlassStart - 3.0f),
        FVector2D(W - Shoulder - 4.0f, GlassStart - 3.0f)},
        Edge, 1.0f);

    C.QuadGradient(
        FVector2D(0.0f, Top + TopH - 10.0f),
        FVector2D(Shoulder, GlassStart),
        FVector2D(LowerInset, CowlTop + 3.0f),
        FVector2D(0.0f, ConsoleTop + 12.0f),
        HullMid, HullDark, HullDeep, HullBlack);
    C.QuadGradient(
        FVector2D(W, Top + TopH - 10.0f),
        FVector2D(W, ConsoleTop + 12.0f),
        FVector2D(W - LowerInset, CowlTop + 3.0f),
        FVector2D(W - Shoulder, GlassStart),
        HullMid, HullBlack, HullDeep, HullDark);
    C.QuadGradient(
        FVector2D(Shoulder - 9.0f, GlassStart),
        FVector2D(Shoulder, GlassStart),
        FVector2D(LowerInset, CowlTop + 3.0f),
        FVector2D(LowerInset - 10.0f, CowlTop + 12.0f),
        Titanium, Steel, HullDark, HullDeep);
    C.QuadGradient(
        FVector2D(W - Shoulder, GlassStart),
        FVector2D(W - Shoulder + 9.0f, GlassStart),
        FVector2D(W - LowerInset + 10.0f, CowlTop + 12.0f),
        FVector2D(W - LowerInset, CowlTop + 3.0f),
        Steel, Titanium, HullDeep, HullDark);
    C.Line({
        FVector2D(Shoulder + 1.0f, GlassStart + 2.0f),
        FVector2D(LowerInset + 1.0f, CowlTop)},
        Edge, 1.1f);
    C.Line({
        FVector2D(W - Shoulder - 1.0f, GlassStart + 2.0f),
        FVector2D(W - LowerInset - 1.0f, CowlTop)},
        Edge, 1.1f);
    for (int32 Brace = 0; Brace < 3; ++Brace)
    {
        const float T = (Brace + 1.0f) * 0.24f;
        const float Y = melange(GlassStart, CowlTop, T);
        const float InnerX = melange(Shoulder, LowerInset, T);
        C.Line({FVector2D(2.0f, Y - 8.0f), FVector2D(InnerX - 3.0f, Y + 7.0f)}, HullBlack, 7.0f);
        C.Line({FVector2D(W - 2.0f, Y - 8.0f), FVector2D(W - InnerX + 3.0f, Y + 7.0f)}, HullBlack, 7.0f);
        C.Line({FVector2D(4.0f, Y - 7.0f), FVector2D(InnerX - 5.0f, Y + 5.0f)}, Titanium, 1.4f);
        C.Line({FVector2D(W - 4.0f, Y - 7.0f), FVector2D(W - InnerX + 5.0f, Y + 5.0f)}, Titanium, 1.4f);
    }

    C.Line({
        FVector2D(Shoulder + 18.0f, GlassStart + 26.0f),
        FVector2D(LowerInset + 42.0f, CowlTop - 24.0f)},
        FLinearColor(0.55f, 0.94f, 1.0f, 0.10f), 1.0f);
    C.Line({
        FVector2D(W - Shoulder - 34.0f, GlassStart + 72.0f),
        FVector2D(W - LowerInset - 18.0f, CowlTop - 80.0f)},
        FLinearColor(0.55f, 0.94f, 1.0f, 0.08f), 1.0f);

    C.Box(0.0f, ConsoleTop, W, H - ConsoleTop, HullBlack);
    C.Box(8.0f, ConsoleTop + 12.0f, W - 16.0f, H - ConsoleTop - 12.0f, HullDeep);
    C.QuadGradient(
        FVector2D(0.0f, ConsoleTop + 12.0f),
        FVector2D(LowerInset, CowlTop),
        FVector2D(W - LowerInset, CowlTop),
        FVector2D(W, ConsoleTop + 12.0f),
        HullBlack, Steel, Steel, HullBlack);
    C.QuadGradient(
        FVector2D(9.0f, ConsoleTop + 8.0f),
        FVector2D(LowerInset + 10.0f, CowlTop + 9.0f),
        FVector2D(W - LowerInset - 10.0f, CowlTop + 9.0f),
        FVector2D(W - 9.0f, ConsoleTop + 8.0f),
        HullDeep, HullDark, HullDark, HullDeep);
    C.Line({
        FVector2D(4.0f, ConsoleTop + 7.0f),
        FVector2D(LowerInset + 8.0f, CowlTop + 6.0f),
        FVector2D(W - LowerInset - 8.0f, CowlTop + 6.0f),
        FVector2D(W - 4.0f, ConsoleTop + 7.0f)},
        Titanium, 1.5f);
    C.Line({
        FVector2D(LowerInset + 12.0f, CowlTop + 8.0f),
        FVector2D(W - LowerInset - 12.0f, CowlTop + 8.0f)},
        Edge, 1.0f);
    const float Center = W * 0.5f;
    const float ShroudHalf = bPortrait ? 62.0f : 106.0f;
    C.QuadGradient(
        FVector2D(Center - ShroudHalf, CowlTop + 8.0f),
        FVector2D(Center + ShroudHalf, CowlTop + 8.0f),
        FVector2D(Center + ShroudHalf * 0.78f, ConsoleTop + 10.0f),
        FVector2D(Center - ShroudHalf * 0.78f, ConsoleTop + 10.0f),
        HullDark, HullDark, HullBlack, HullBlack);
    C.Line({
        FVector2D(Center - ShroudHalf + 8.0f, CowlTop + 12.0f),
        FVector2D(Center + ShroudHalf - 8.0f, CowlTop + 12.0f)},
        Amber, 1.4f);
    const float Speed01 = FMath::Clamp(Speed / 1400.0f, 0.0f, 1.0f);
    const float Life01 = FMath::Clamp(static_cast<float>(Lives) / 5.0f, 0.0f, 1.0f);

    if (bPortrait)
    {
        C.Box(11.0f, 714.0f, W - 22.0f, 42.0f, HullBlack);
        C.Border(11.0f, 714.0f, W - 22.0f, 42.0f, Steel, 1.0f);
        C.Text(24.0f, 724.0f, TEXT("FLIGHT"), 7, Titanium, true);
        C.Text(67.0f, 722.0f, FString::Printf(TEXT("%04d"), FMath::RoundToInt(Speed)), 10,
            Speed01 > 0.68f ? Amber : Edge, true);
        for (int32 Led = 0; Led < 3; ++Led)
        {
            C.Box(24.0f + Led * 13.0f, 744.0f, 8.0f, 3.0f,
                Led <= FMath::RoundToInt(Speed01 * 2.0f) ? Edge : FLinearColor(0.16f, 0.20f, 0.21f));
        }
        C.Text(273.0f, 724.0f, bShield ? TEXT("SHIELD") : TEXT("ARMOR"), 7, Titanium, true);
        C.Text(323.0f, 722.0f, bShield ? TEXT("ON") : TEXT("OK"), 9,
            bShield ? Green : Amber, true);
        C.Box(273.0f, 744.0f, 68.0f, 3.0f, FLinearColor(0.10f, 0.14f, 0.15f));
        C.Box(273.0f, 744.0f, 68.0f * FMath::Max(0.12f, Life01), 3.0f,
            Life01 < 0.4f ? Hot : bShield ? Green : Amber);
    }
    else
    {
        C.Quad(
            FVector2D(0.0f, ConsoleTop + 15.0f),
            FVector2D(24.0f, ConsoleTop + 4.0f),
            FVector2D(206.0f, ConsoleTop + 4.0f),
            FVector2D(242.0f, H),
            HullDark);
        C.Quad(
            FVector2D(W, ConsoleTop + 15.0f),
            FVector2D(W - 242.0f, H),
            FVector2D(W - 206.0f, ConsoleTop + 4.0f),
            FVector2D(W - 24.0f, ConsoleTop + 4.0f),
            HullDark);
        C.Quad(
            FVector2D(360.0f, H),
            FVector2D(388.0f, ConsoleTop + 4.0f),
            FVector2D(W - 388.0f, ConsoleTop + 4.0f),
            FVector2D(W - 360.0f, H),
            FLinearColor(0.018f, 0.040f, 0.058f, 0.98f));

        {
            struct FBonusSlot { const TCHAR* Label; float Remaining; float Total; bool bOn; };
            const FBonusSlot Slots[6] = {
                {TEXT("SHIELD"), Bonus.bShield ? 1.0f : 0.0f, 1.0f,  Bonus.bShield},
                {TEXT("SCORE X2"), Bonus.ScoreMultiplierTime, 12.0f,   Bonus.ScoreMultiplierTime > 0.0f},
                {TEXT("PIERCE"),    Bonus.PierceTime,           8.0f,   Bonus.PierceTime > 0.0f},
                {TEXT("FAST"),   Bonus.FastTime,             8.0f,   Bonus.FastTime > 0.0f},
                {TEXT("TWIN"),  Bonus.TwinTime,            14.0f,   Bonus.bTwinActive},
                {TEXT("MULTI"),    Bonus.MultiBalls > 0 ? 1.0f : 0.0f, 1.0f, Bonus.MultiBalls > 0},
            };

            const float SlotBayW = bPortrait ? 120.0f : 180.0f;
            const float SlotBayX0 = bPortrait ? 9.0f : 20.0f;
            const float SlotBayY = bPortrait ? 792.0f : 338.0f;
            const float SlotBayH = bPortrait ? 150.0f : 96.0f;

            const float GapL = SlotBayX0 + SlotBayW + (bPortrait ? 4.0f : 8.0f);
            const float GapR = (W + SlotBayW) * 0.5f + (bPortrait ? 4.0f : 8.0f);
            const float GapW = (W - SlotBayW) * 0.5f - SlotBayW - SlotBayX0 - (bPortrait ? 8.0f : 16.0f);
            const float CellH = (SlotBayH - 10.0f) / 3.0f;
            for (int32 Slot = 0; Slot < 6; ++Slot)
            {
                const FBonusSlot& B = Slots[Slot];
                const bool bRightSide = Slot >= 3;
                const float CX = (bRightSide ? GapR : GapL);
                const float CY = SlotBayY + 5.0f + (Slot % 3) * CellH;
                const FLinearColor Live = Slot == 0 ? Green : Slot == 1 ? Amber : Edge;

                C.Box(CX, CY, GapW, CellH - 4.0f,
                    B.bOn ? FLinearColor(Live.R * 0.14f, Live.G * 0.14f, Live.B * 0.14f, 0.97f)
                          : FLinearColor(0.008f, 0.014f, 0.018f, 0.94f));
                C.Border(CX, CY, GapW, CellH - 4.0f,
                    B.bOn ? Live : FLinearColor(0.12f, 0.16f, 0.19f), B.bOn ? 1.5f : 1.0f);

                C.Box(CX + 5.0f, CY + CellH * 0.5f - 5.0f, 5.0f, 5.0f,
                    B.bOn ? Live : FLinearColor(0.18f, 0.22f, 0.25f));
                C.Text(CX + 15.0f, CY + CellH * 0.5f - 8.0f, B.Label, bPortrait ? 7 : 8,
                    B.bOn ? Live : FLinearColor(0.28f, 0.33f, 0.36f), true);

                if (B.bOn && B.Total > 1.5f)
                {
                    const float Fill = FMath::Clamp(B.Remaining / B.Total, 0.0f, 1.0f);

                    C.Box(CX + 3.0f, CY + CellH - 9.0f, GapW - 6.0f, 4.0f,
                        FLinearColor(0.02f, 0.03f, 0.04f, 0.9f));
                    C.Box(CX + 3.0f, CY + CellH - 9.0f, (GapW - 6.0f) * Fill, 4.0f, Live);
                }
            }
        }
    }

    {
        const int32 HullScars = FMath::Clamp(5 - Lives, 0, 5);

        const float Wear = static_cast<float>(HullScars) / 5.0f;
        if (Wear > 0.0f)
        {
            const float Soot = 0.10f + Wear * 0.34f;
            C.Box(0.0f, 0.0f, W, bPortrait ? 26.0f : 18.0f,
                FLinearColor(0.05f, 0.01f, 0.0f, Soot * 0.55f));
            C.Box(0.0f, bPortrait ? 12.0f : 8.0f, bPortrait ? 30.0f : 22.0f, H,
                FLinearColor(0.06f, 0.01f, 0.0f, Soot * 0.45f));
            C.Box(W - (bPortrait ? 30.0f : 22.0f), bPortrait ? 12.0f : 8.0f,
                bPortrait ? 30.0f : 22.0f, H,
                FLinearColor(0.06f, 0.01f, 0.0f, Soot * 0.45f));
        }
        if (HullScars >= 3)
        {
            const float Pulse = 0.5f + 0.5f * FMath::Sin(StageTime * (2.2f + Wear * 4.5f));
            const float Alarm = (0.10f + 0.26f * Wear) * Pulse;
            C.Border(2.0f, 2.0f, W - 4.0f, H - 4.0f,
                FLinearColor(1.0f, 0.12f, 0.06f, Alarm), 3.0f + 3.0f * Wear);
        }
        for (int32 Scar = 0; Scar < HullScars; ++Scar)
        {
            const bool bLeft = (Scar % 2) == 0;
            const float ScarY = (bPortrait ? 250.0f : 130.0f) + Scar * (bPortrait ? 72.0f : 44.0f);
            const float ScarW = bPortrait ? 28.0f : 52.0f;
            const float ScarX = bLeft ? (bPortrait ? 10.0f : 22.0f) : W - ScarW - (bPortrait ? 10.0f : 22.0f);
            C.Line({
                FVector2D(ScarX, ScarY),
                FVector2D(ScarX + ScarW * 0.42f, ScarY + 7.0f),
                FVector2D(ScarX + ScarW * 0.68f, ScarY + 1.0f),
                FVector2D(ScarX + ScarW, ScarY + 9.0f)},
                FLinearColor(0.60f, 0.09f, 0.05f, 0.92f), 2.2f);
            C.Line({
                FVector2D(ScarX + 2.0f, ScarY + 2.5f),
                FVector2D(ScarX + ScarW * 0.44f, ScarY + 9.0f)},
                FLinearColor(1.0f, 0.40f, 0.14f, 0.50f), 1.0f);
        }
        if (HullScars >= 4)
        {
            C.Centered(0.0f, bPortrait ? 210.0f : 104.0f, W, 16.0f,
                TEXT("HULL CRITICAL"), bPortrait ? 11 : 12,
                FLinearColor(1.0f, 0.24f, 0.16f, 0.90f), true);
        }
    }

    const float BayY = bPortrait ? 792.0f : 338.0f;
    const float BayH = bPortrait ? 150.0f : 96.0f;
    const float BayW = bPortrait ? 120.0f : 180.0f;
    const float BayX[3] = {
        bPortrait ? 9.0f : 20.0f,
        (W - BayW) * 0.5f,
        W - BayW - (bPortrait ? 9.0f : 20.0f),
    };
    const bool ActiveBays[3] = {
        bAdvanceLeftActive,
        bBoostActive,
        bAdvanceRightActive,
    };
    for (int32 Bay = 0; Bay < 3; ++Bay)
    {
        constexpr bool bSelected = false;
        const bool bBayActive = ActiveBays[Bay];
        const float X = BayX[Bay];
        C.QuadGradient(
            FVector2D(X, BayY + 10.0f),
            FVector2D(X + 10.0f, BayY),
            FVector2D(X + BayW - 10.0f, BayY),
            FVector2D(X + BayW, BayY + 10.0f),
            bSelected ? EdgeSoft : Titanium,
            bSelected ? EdgeSoft : Titanium,
            bSelected ? HullDark : HullMid,
            bSelected ? HullDark : HullMid);
        C.QuadGradient(
            FVector2D(X, BayY + 10.0f),
            FVector2D(X + BayW, BayY + 10.0f),
            FVector2D(X + BayW, BayY + BayH),
            FVector2D(X, BayY + BayH),
            bSelected ? FLinearColor(0.010f, 0.045f, 0.054f, 0.99f) : HullDeep,
            bSelected ? FLinearColor(0.010f, 0.045f, 0.054f, 0.99f) : HullDeep,
            HullBlack,
            HullBlack);
        C.Border(X + 3.0f, BayY + 12.0f, BayW - 6.0f, BayH - 15.0f,
            bBayActive ? (Bay == 1 ? Hot : Edge)
                    : bSelected ? EdgeSoft : FLinearColor(0.24f, 0.28f, 0.29f, 0.82f),
            bBayActive ? 2.2f : bSelected ? 1.4f : 1.0f);
        C.Box(X + 13.0f, BayY + 15.0f, BayW - 26.0f, 2.0f,
            bBayActive
                ? Bay == 1 ? Hot : Edge
                : FLinearColor(0.42f, 0.47f, 0.48f, 0.44f));
        if (!bSelected)
        {
            const float LabelY = BayY + (bPortrait ? 21.0f : 17.0f);

            const float ContentTop = BayY + (bPortrait ? 34.0f : 28.0f);
            const float ContentBottom = BayY + BayH - 13.0f;
            if (Bay == 0)
            {
                C.Centered(X, LabelY, BayW, 14.0f, TEXT("SHIP STATUS"), bPortrait ? 7 : 8, Titanium, true);

                const float Combo01 = FMath::Clamp(static_cast<float>(Combo) / 20.0f, 0.0f, 1.0f);
                const float Time01 = FMath::Clamp(StageTime / 120.0f, 0.0f, 1.0f);
                const TCHAR* MeterLabels[4] = {TEXT("HULL"), TEXT("SHLD"), TEXT("COMBO"), TEXT("TIME")};
                const float MeterValues[4] = {
                    Life01,
                    bShield ? 1.0f : 0.08f,
                    Combo01,
                    Time01,
                };
                const float MeterStep = bPortrait ? 19.0f : 12.0f;
                const float BarX = X + (bPortrait ? 43.0f : 54.0f);
                const float BarW = X + BayW - 14.0f - BarX;
                for (int32 Meter = 0; Meter < 4; ++Meter)
                {
                    const float MeterY = ContentTop + Meter * MeterStep;
                    C.Text(X + 11.0f, MeterY - 3.0f, MeterLabels[Meter], bPortrait ? 7 : 8,
                        FLinearColor(0.48f, 0.57f, 0.59f, 0.88f), true);
                    C.Box(BarX, MeterY, BarW, 5.0f, FLinearColor(0.018f, 0.035f, 0.040f, 1.0f));
                    const FLinearColor MeterColor = Meter == 1 && bShield
                        ? FLinearColor(0.12f, 0.88f, 0.68f)
                        : Meter == 0 && MeterValues[Meter] < 0.4f ? Hot
                        : Meter == 2 ? Amber : Edge;
                    C.Box(BarX, MeterY, BarW * MeterValues[Meter], 5.0f, MeterColor);
                    C.Box(X + BayW - 10.0f, MeterY + 1.0f, 2.0f, 3.0f,
                        MeterValues[Meter] > 0.42f ? Green : Hot);
                }

                const int32 Damage = FMath::Clamp(5 - Lives, 0, 5);
                for (int32 Breach = 0; Breach < Damage; ++Breach)
                {
                    const float BreachX = BarX + BarW * (1.0f - (Breach + 0.5f) / 5.0f);
                    C.Box(BreachX - 2.0f, ContentTop - 1.0f, 4.0f, 7.0f,
                        FLinearColor(1.00f, 0.16f, 0.06f, 0.95f));
                    C.Line({
                        FVector2D(BreachX - 3.0f, ContentTop - 2.0f),
                        FVector2D(BreachX + 3.0f, ContentTop + 6.0f)},
                        FLinearColor(1.00f, 0.42f, 0.10f, 0.85f), 1.0f);
                }
                C.Centered(X, ContentBottom - 8.0f, BayW, 10.0f,
                    Damage > 0
                        ? FString::Printf(TEXT("L%02d  HULL -%d"), Lives, Damage)
                        : FString::Printf(TEXT("L%02d  %s"), Lives, bShield ? TEXT("SHIELD") : TEXT("ARMOR")),
                    bPortrait ? 7 : 8,
                    Damage > 0
                        ? FLinearColor(1.00f, 0.38f, 0.16f, 0.92f)
                        : FLinearColor(0.50f, 0.61f, 0.63f, 0.78f));
            }
            else if (Bay == 1)
            {
                C.Centered(X, LabelY, BayW, 14.0f, TEXT("APPROACH"), bPortrait ? 7 : 8, Titanium, true);
                const float GaugeX = X + 14.0f;
                const float GaugeW = BayW - 28.0f;

                const float GaugeY = ContentTop + (bPortrait ? 6.0f : 2.0f);
                const float GaugeH = bPortrait ? 12.0f : 9.0f;

                const float Approach01 = GateDistance <= 0 ? 1.f : FMath::Clamp(GateDistance / 3000.0f, 0.0f, 1.0f);
                const bool bImminent = Approach01 < 0.22f;
                C.Box(GaugeX, GaugeY, GaugeW, GaugeH, FLinearColor(0.014f, 0.030f, 0.035f, 1.0f));
                C.Box(GaugeX, GaugeY, GaugeW * (1.0f - Approach01), GaugeH,
                    bImminent ? Hot : Approach01 < 0.5f ? Amber : Edge);
                C.Border(GaugeX, GaugeY, GaugeW, GaugeH, EdgeSoft, 1.0f);
                C.Centered(X, GaugeY + GaugeH + (bPortrait ? 4.0f : 2.0f), BayW, 15.0f,
                    GateDistance > 0.0f
                        ? FString::Printf(TEXT("%04d"), FMath::RoundToInt(GateDistance))
                        : FString(TEXT("----")),
                    bPortrait ? 11 : 12, bImminent ? Hot : Ink, true);
                C.Centered(X, ContentBottom - 9.0f, BayW, 11.0f,
                    bImminent ? TEXT("WALL AHEAD") : TEXT("CLEAR"),
                    bPortrait ? 7 : 8,
                    bImminent ? Hot : FLinearColor(0.50f, 0.61f, 0.63f, 0.78f));
            }
            else
            {
                C.Centered(X, LabelY, BayW, 14.0f, TEXT("PROPULSION"), bPortrait ? 7 : 8, Titanium, true);
                C.Centered(X, ContentTop - 3.0f, BayW, 18.0f,
                    FString::Printf(TEXT("%04d"), FMath::RoundToInt(Speed)),
                    bPortrait ? 12 : 13, Speed01 > 0.68f ? Amber : Ink, true);
                constexpr int32 Segments = 7;
                const int32 ActiveSegments = FMath::CeilToInt(Speed01 * Segments);
                const float MeterTop = ContentTop + (bPortrait ? 24.0f : 20.0f);
                const float SegGap = bPortrait ? 5.0f : 3.0f;
                const float SegH = (ContentBottom - MeterTop - (Segments - 1) * SegGap) / Segments;
                for (int32 Segment = 0; Segment < Segments; ++Segment)
                {
                    const int32 FromBottom = Segments - Segment;
                    const bool bActive = FromBottom <= ActiveSegments;
                    const float SegmentY = MeterTop + Segment * (SegH + SegGap);
                    const FLinearColor SegmentColor = Segment < 2 ? Hot : Segment < 4 ? Amber : Edge;
                    const float SegmentInset = static_cast<float>(Segment) * (bPortrait ? 1.8f : 2.6f);
                    C.Box(X + 22.0f + SegmentInset, SegmentY, BayW - 44.0f - SegmentInset * 2.0f, SegH,
                        bActive
                            ? FLinearColor(SegmentColor.R, SegmentColor.G, SegmentColor.B, 0.88f)
                            : FLinearColor(SegmentColor.R, SegmentColor.G, SegmentColor.B, 0.08f));
                }
                C.Centered(X, ContentBottom - 11.0f, BayW, 10.0f,
                    Speed01 > 0.68f ? TEXT("BOOST ENVELOPE") : TEXT("THRUST NOMINAL"),
                    bPortrait ? 6 : 7, Speed01 > 0.68f ? Hot : EdgeSoft, true);
            }
        }
        C.Box(X + 5.0f, BayY + 13.0f, 3.0f, 3.0f, Steel);
        C.Box(X + BayW - 8.0f, BayY + 13.0f, 3.0f, 3.0f, Steel);
        C.Box(X + 5.0f, BayY + BayH - 8.0f, 3.0f, 3.0f, Steel);
        C.Box(X + BayW - 8.0f, BayY + BayH - 8.0f, 3.0f, 3.0f, Steel);
    }

    const float LampY = bPortrait ? 944.0f : 430.0f;
    for (int32 Lamp = 0; Lamp < 7; ++Lamp)
    {
        C.Box(
            W * 0.5f - 42.0f + Lamp * 14.0f,
            LampY,
            7.0f,
            3.0f,
            Lamp == 0 && bShield
                ? Green
                : Lamp == 3 ? Amber : FLinearColor(0.00f, 0.72f, 0.90f, 0.64f));
    }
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

// Même géométrie de carrousel que DrawTitleParity, deux repères virtuels.
template<class Hit>
void titre(FDrawCanvas& C, bool bPortrait, const Etat& etat, Hit AddHit) {
    constexpr int ModeCount=4;
    constexpr FLinearColor teintes[]={{.10f,.92f,1.f},{.42f,1.f,.28f},{1.f,.52f,.12f},{.82f,.30f,1.f}};
    const int SelectedModeIndex = etat.mode == 4 ? 0 : std::clamp(etat.mode,0,3);
    const auto Selected=static_cast<ERicocheyRunMode>(std::clamp(etat.mode,0,4));
    const auto Accent=teintes[SelectedModeIndex];
    const bool bCanStart = etat.disponible();
    const int fin = std::clamp(etat.termines[0],0,50);
    const int record = *std::max_element(etat.records.begin(),etat.records.begin()+4);
    const auto StatsLine1=format(Str(T::RecordFormat),{chiffre(record)});
    const auto StatsLine2=format(Str(T::TitleStatsFormat),{chiffre(fin),chiffre(etat.records[3])});
    const auto HubKicker=FRicocheyStrings::ModeKicker(Selected);
    const auto HubTitle=FRicocheyStrings::ModeLabel(Selected);
    const auto HubDetail = etat.mode==4 ? format(Str(T::RecordFormat),{chiffre(etat.records[4])}) : SelectedModeIndex == 3
        ? (!bCanStart ? FString(Str(T::DetailFullGameOnly)) : etat.records[3] > 0
            ? format(Str(T::DetailInfiniteRecordFormat),{chiffre(etat.records[3])}) : FString(Str(T::DetailInfinite)))
        : SelectedModeIndex > 0 ? FString(Str(T::DetailInPreparation))
        : fin > 0 ? format(Str(T::DetailResumeFormat),{chiffre(std::min(50,fin+1))}) : FString(Str(T::DetailAimOpenings));
    const float Progress = etat.mode == 0 ? fin / 50.f : -1.f;
    const auto ProgressLabel = FString::Printf("%d / 50",fin);
    const char* RicocheyBuildLabel = "RICOCHEY   ·   FERRO   ·   macOS";
    const FLinearColor PanelFill(0.012f, 0.0f, 0.028f, 0.82f);
    const FLinearColor ArrowFill(0.012f, 0.0f, 0.032f, 0.72f);
    const FLinearColor LockedText(0.478f, 0.161f, 1.0f, 0.75f);
    const FLinearColor MutedBuild(0.22f, 0.33f, 0.48f);
    auto DrawChevron = [](FDrawCanvas& C, const float X, const float Y, const float W,
        const float H, const bool bLeft, const FLinearColor& Color)
    {
        const float TipX = bLeft ? X + W * 0.36f : X + W * 0.64f;
        const float BaseX = bLeft ? X + W * 0.62f : X + W * 0.38f;
        C.Line({
            FVector2D(BaseX, Y + H * 0.28f),
            FVector2D(TipX, Y + H * 0.50f),
            FVector2D(BaseX, Y + H * 0.72f)}, Color, 3.0f);
    };

    auto DrawCarousel = [&](FDrawCanvas& C, const float CenterX,
        const float ArrowLeftX, const float ArrowY, const float ArrowW, const float ArrowH,
        const float PanelX, const float PanelY, const float PanelW, const float PanelH,
        const int32 TitleFont, const float BadgeY)
    {
        C.Box(ArrowLeftX, ArrowY, ArrowW, ArrowH, ArrowFill);
        C.Border(ArrowLeftX, ArrowY, ArrowW, ArrowH, FLinearColor(0.0f, 0.88f, 1.0f, 0.70f), 2.0f);
        DrawChevron(C, ArrowLeftX, ArrowY, ArrowW, ArrowH, true, Cyan);
        AddHit(C.Rect(ArrowLeftX, ArrowY, ArrowW, ArrowH), Action::Mode, (SelectedModeIndex+3)%4);

        const float ArrowRightX = 2.0f * CenterX - ArrowLeftX - ArrowW;
        C.Box(ArrowRightX, ArrowY, ArrowW, ArrowH, ArrowFill);
        C.Border(ArrowRightX, ArrowY, ArrowW, ArrowH, FLinearColor(0.0f, 0.88f, 1.0f, 0.70f), 2.0f);
        DrawChevron(C, ArrowRightX, ArrowY, ArrowW, ArrowH, false, Cyan);
        AddHit(C.Rect(ArrowRightX, ArrowY, ArrowW, ArrowH), Action::Mode, (SelectedModeIndex+1)%4);

        C.Box(PanelX, PanelY, PanelW, PanelH, PanelFill);
        C.Border(PanelX, PanelY, PanelW, PanelH,
            bCanStart ? Accent : FLinearColor(0.478f, 0.161f, 1.0f, 0.55f), 2.0f);
        C.Centered(PanelX, PanelY, PanelW, PanelH, HubTitle, TitleFont,
            bCanStart ? Ink : LockedText, true);
        if (!bCanStart)
        {
            const float BadgeW = PanelW * 0.55f;
            const float BadgeX = CenterX - BadgeW * 0.5f;
            C.Box(BadgeX, BadgeY, BadgeW, 20.0f, FLinearColor(0.10f, 0.0f, 0.19f, 0.92f));
            C.Border(BadgeX, BadgeY, BadgeW, 20.0f, FLinearColor(1.0f, 0.50f, 0.0f, 0.60f), 1.0f);
            C.Centered(BadgeX, BadgeY, BadgeW, 20.0f, Str(T::Soon), 10, Orange, true);
        }
    };

    auto DrawDots = [&](FDrawCanvas& C, const float CenterX, const float Y)
    {
        const float Spacing = 28.0f;
        const float FirstCenter = CenterX - Spacing * (ModeCount - 1) * 0.5f;
        for (int32 Index = 0; Index < ModeCount; ++Index)
        {
            const float DotCenter = FirstCenter + Index * Spacing;
            const bool bActive = Index == SelectedModeIndex;
            if (bActive)
            {
                C.Box(DotCenter - 7.0f, Y - 2.0f, 14.0f, 14.0f,
                    FLinearColor(Accent.R, Accent.G, Accent.B, 0.30f));
                C.Box(DotCenter - 5.0f, Y, 10.0f, 10.0f, Accent);
            }
            else
            {
                C.Box(DotCenter - 5.0f, Y, 10.0f, 10.0f, FLinearColor(0.02f, 0.01f, 0.06f, 0.85f));
                C.Border(DotCenter - 5.0f, Y, 10.0f, 10.0f, FLinearColor(0.85f, 0.90f, 1.0f, 0.45f), 1.0f);
            }
            AddHit(C.Rect(DotCenter - 13.0f, Y - 8.0f, 26.0f, 26.0f), Action::Mode,
                Index);
        }
    };

    auto DrawCta = [&](FDrawCanvas& C, const float X, const float Y, const float W,
        const float H, const int32 FontSize)
    {
        if (bCanStart)
        {
            C.Box(X - 6.0f, Y - 6.0f, W + 12.0f, H + 12.0f,
                FLinearColor(Accent.R, Accent.G, Accent.B, 0.32f));
            C.Box(X, Y, W, H,
                FLinearColor(Accent.R * 0.16f, Accent.G * 0.16f, Accent.B * 0.16f, 0.97f));
            C.Border(X, Y, W, H, Accent, 2.5f);
            C.Border(X + 4.0f, Y + 4.0f, W - 8.0f, H - 8.0f, FLinearColor(1.0f, 1.0f, 1.0f, 0.22f), 1.0f);
            C.Centered(X, Y, W, H, Str(T::Play), FontSize, Ink, true);
        }
        else
        {
            C.Box(X, Y, W, H, FLinearColor(0.078f, 0.031f, 0.125f, 0.90f));
            C.Border(X, Y, W, H, FLinearColor(0.478f, 0.161f, 1.0f, 0.50f), 2.0f);
            C.Centered(X, Y, W, H, Str(T::Soon), FMath::Max(10, FontSize - 4), Orange, true);
        }

        if (bCanStart)
        {
            AddHit(C.Rect(X, Y, W, H), Action::Jouer);
        }
    };

    auto DrawDetailBlock = [&](FDrawCanvas& C, const float CenterX, const float KickerY,
        const float DetailY, const float TrackY, const float TrackW, const float LabelY,
        const int32 KickerFont, const int32 DetailFont, const float ScrimW, const float ScrimBottom)
    {
        const float ScrimY = KickerY - 10.0f;
        C.Box(CenterX - ScrimW * 0.5f, ScrimY, ScrimW, ScrimBottom - ScrimY,
            FLinearColor(0.006f, 0.002f, 0.020f, 0.78f));
        C.Border(CenterX - ScrimW * 0.5f, ScrimY, ScrimW, ScrimBottom - ScrimY,
            FLinearColor(0.478f, 0.161f, 1.0f, 0.28f), 1.0f);
        C.Centered(CenterX - 400.0f, KickerY, 800.0f, 18.0f, HubKicker, KickerFont, Magenta, true);
        C.Centered(CenterX - 400.0f, DetailY, 800.0f, 24.0f, HubDetail, DetailFont,
            FLinearColor(0.91f, 0.94f, 1.0f));
        if (!bCanStart)
        {
            C.Centered(CenterX - 400.0f, TrackY, 800.0f, 18.0f,
                Str(T::AvailableSoon), DetailFont, Orange, true);
        }
        else if (Progress >= 0.0f)
        {
            const float TrackX = CenterX - TrackW * 0.5f;
            C.Box(TrackX, TrackY, TrackW, 12.0f, FLinearColor(0.07f, 0.03f, 0.16f, 0.9f));
            C.Border(TrackX, TrackY, TrackW, 12.0f, FLinearColor(0.478f, 0.161f, 1.0f, 0.45f), 1.0f);
            if (Progress > 0.0f)
            {
                C.Box(TrackX + 2.0f, TrackY + 2.0f,
                    FMath::Max(2.0f, (TrackW - 4.0f) * Progress), 8.0f, Accent);
            }
            C.Centered(CenterX - 400.0f, LabelY, 800.0f, 18.0f, ProgressLabel, 13,
                FLinearColor(0.91f, 0.94f, 1.0f, 0.85f));
        }
    };

    auto DrawFooter = [&](FDrawCanvas& C, const float CenterX, const float Y,
        const float Width, const float Gap, const float Height, const int32 FontSize)
    {
        const TCHAR* Labels[] = {Str(T::FooterTutorial), Str(T::FooterMap),
            Str(T::FooterOptions)};
        const FLinearColor Colors[] = {FLinearColor(0.95f, 0.86f, 0.0f), Green, FLinearColor(0.48f, 0.58f, 1.0f)};
        constexpr int32 Count = 3;
        const float StartX = CenterX - (Count * Width + (Count - 1) * Gap) * 0.5f;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const float X = StartX + Index * (Width + Gap);

            DrawFramedButton(C, X, Y, Width, Height, Labels[Index], Colors[Index], FontSize);
            AddHit(C.Rect(X,Y,Width,Height),Index==0?Action::Aide:Index==1?Action::Carte:Action::Options);
        }
    };

    auto DrawArcade=[&](float x,float y,float w,float h,int taille){
        DrawFramedButton(C,x,y,w,h,"SAS PRISME   /   EFFACEMENT 6",{1.f,.39f,.66f},taille);
        AddHit(C.Rect(x,y,w,h),Action::Arcade);
    };
    if (bPortrait)
    {
        DrawRicocheyLogo(C, 40.0f, 96.0f, 360.0f, 78.0f, 48);
        C.Line({FVector2D(100.0f, 183.0f), FVector2D(340.0f, 183.0f)}, FLinearColor(0.478f, 0.161f, 1.0f, 0.55f), 2.0f);
        C.Line({FVector2D(130.0f, 190.0f), FVector2D(310.0f, 190.0f)}, FLinearColor(1.0f, 0.50f, 0.0f, 0.40f), 1.0f);
        C.Centered(20.0f, 208.0f, 400.0f, 20.0f, StatsLine1, 14, FLinearColor(0.91f, 0.94f, 1.0f, 0.92f));
        C.Centered(20.0f, 230.0f, 400.0f, 18.0f, StatsLine2, 12, Orange);

        {
            C.Box(358.0f, 254.0f, 64.0f, 24.0f, FLinearColor(0.0f, 0.02f, 0.04f, 0.72f));
            C.Border(358.0f, 254.0f, 64.0f, 24.0f, FLinearColor(0.55f, 0.0f, 0.42f, 0.52f), 1.0f);
            C.Text(365.0f, 258.0f, TEXT("D"), 9, Muted, true);
            DrawLayoutSwitchIcon(C, 398.0f, 257.0f, true, FLinearColor(0.0f, 0.82f, 0.72f, 0.75f));
            AddHit(C.Rect(358.0f, 254.0f, 64.0f, 24.0f), Action::Orientation);
        }

        DrawCarousel(C, 220.0f,
            8.0f, 322.0f, 72.0f, 80.0f,
            92.0f, 314.0f, 256.0f, 96.0f,
            24, 296.0f);
        DrawDetailBlock(C, 220.0f, 432.0f, 454.0f, 488.0f, 300.0f, 510.0f, 11, 13, 396.0f, 572.0f);
        DrawDots(C, 220.0f, 548.0f);
        DrawCta(C, 40.0f, 600.0f, 360.0f, 72.0f, 28);
        DrawArcade(40,720,360,54,18);
        DrawFooter(C, 220.0f, 830.0f, 96.0f, 8.0f, 48.0f, 12);
        C.Centered(0.0f, 920.0f, 440.0f, 14.0f, RicocheyBuildLabel, 10, MutedBuild);
        return;
    }
    DrawRicocheyLogo(C, 350.0f, 22.0f, 580.0f, 96.0f, 72);
    C.Line({FVector2D(460.0f, 127.0f), FVector2D(820.0f, 127.0f)}, FLinearColor(0.478f, 0.161f, 1.0f, 0.55f), 2.0f);
    C.Line({FVector2D(520.0f, 134.0f), FVector2D(760.0f, 134.0f)}, FLinearColor(1.0f, 0.50f, 0.0f, 0.40f), 1.0f);
    C.Centered(140.0f, 152.0f, 1000.0f, 22.0f, StatsLine1, 16, FLinearColor(0.91f, 0.94f, 1.0f, 0.92f));
    C.Centered(140.0f, 176.0f, 1000.0f, 20.0f, StatsLine2, 14, Orange);

    {
        C.Box(1196.0f, 91.0f, 52.0f, 23.0f, FLinearColor(0.0f, 0.02f, 0.04f, 0.75f));
        C.Border(1196.0f, 91.0f, 52.0f, 23.0f, FLinearColor(0.45f, 0.0f, 0.35f, 0.58f), 1.0f);
        C.Text(1204.0f, 96.0f, TEXT("D"), 9, Muted, true);
        DrawLayoutSwitchIcon(C, 1228.0f, 94.0f, false, FLinearColor(0.0f, 0.75f, 0.72f, 0.76f));
        AddHit(C.Rect(1196.0f, 91.0f, 52.0f, 23.0f), Action::Orientation);
    }

    DrawCarousel(C, 640.0f,
        300.0f, 260.0f, 84.0f, 84.0f,
        404.0f, 254.0f, 472.0f, 96.0f,
        34, 236.0f);
    DrawDetailBlock(C, 640.0f, 368.0f, 392.0f, 428.0f, 400.0f, 450.0f, 12, 18, 640.0f, 508.0f);
    DrawDots(C, 640.0f, 484.0f);
    DrawCta(C, 392.0f, 520.0f, 496.0f, 68.0f, 30);
    DrawFooter(C, 640.0f, 620.0f, 180.0f, 16.0f, 48.0f, 14);
    DrawArcade(920,532,300,44,15);
    C.Centered(0.0f, 688.0f, 1280.0f, 16.0f, RicocheyBuildLabel, 11, MutedBuild);
    return;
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

template<class Hit>
void options(FDrawCanvas& c, bool portrait,const Etat& e, Hit hit) {
    // Les rangées sont communes aux deux orientations, la colonne de
    // réglage audio passe sous celle des commandes en fenêtre verticale.
    const float x=portrait?34:200,y=portrait?260:140,w=portrait?604:880,h=portrait?840:500;
    DrawRicocheyLogo(c,portrait?22:350,portrait?80:18,portrait?628:580,portrait?140:108,portrait?80:88);
    c.Box(x,y,w,h,{0,.004f,.01f,.98f});
    c.Border(x,y,w,h,{.34f,.46f,1.f},2);
    c.Centered(x,y+18,w,40,e.ecran==Ecran::Aide?Str(T::FooterTutorial):Str(T::OptionsTitle),28,Ink,true);
    auto bouton=[&](float bx,float by,float bw,float bh,const char* texte,FLinearColor col,
                    int taille,Action action,int valeur=0,bool actif=false) {
        DrawFramedButton(c,bx,by,bw,bh,texte,col,taille,actif);
        hit(c.Rect(bx,by,bw,bh),action,valeur);
    };
    if (e.ecran==Ecran::Aide) {
        const char* textes[] = {
            traduction("SOURIS   ·   VISE LA BILLE", "MOUSE   ·   AIM FOR THE BALL", "RATON   ·   APUNTA A LA BOLA"),
            traduction("CLIC OU Q   ·   AVANCE", "CLICK OR Q   ·   DRIVE", "CLIC O Q   ·   AVANZA"),
            traduction("CLIC DROIT OU S   ·   BOOST", "RIGHT CLICK OR S   ·   BOOST", "CLIC DERECHO O S   ·   TURBO"),
            traduction("D   ·   PAYSAGE / PORTRAIT", "D   ·   LANDSCAPE / PORTRAIT", "D   ·   HORIZONTAL / VERTICAL"),
            "P   ·   PAUSE"
        };
        for(int i=0;i<5;++i)
            c.Centered(x+14,y+90+i*(portrait?120:58),w-28,44,textes[i],20,i==0?Cyan:Ink,true);
        bouton(x+18,y+h-80,w-36,52,Str(T::Close),Violet,18,Action::Retour);
        return;
    }
    const float lx=x+(portrait?41:18);
    bouton(lx,y+70,255,42,traduction("PLEIN ECRAN","FULL SCREEN","PANTALLA COMPLETA"),Orange,14,
           Action::PleinEcran,!e.pleinEcran,e.pleinEcran);
    bouton(lx+267,y+70,255,42,Str(T::TabExit),Magenta,14,Action::Retour);
    bouton(lx,y+128,255,46,Str(e.sonActif?T::SoundOn:T::SoundOff),Green,14,Action::SonActif,!e.sonActif,e.sonActif);
    bouton(lx+267,y+128,255,46,Str(e.musiqueActive?T::MusicOn:T::MusicOff),Green,14,Action::MusiqueActive,!e.musiqueActive,e.musiqueActive);
    auto choix=[&](float dy,const char* a,const char* b,bool actif,FLinearColor ca,FLinearColor cb,Action action) {
        bouton(lx,y+dy,255,46,a,ca,15,action,0,!actif);
        bouton(lx+267,y+dy,255,46,b,cb,15,action,1,actif);
    };
    choix(185,Str(T::ColorStandardLong),Str(T::ColorAssistLong),e.palette,Cyan,Orange,Action::Palette);
    choix(242,Str(T::FxComfort),Str(T::FxNeon),!e.confort,Magenta,Magenta,Action::Confort);
    choix(299,Str(T::HudNormal),Str(T::HudLarge),e.grandHUD,Cyan,Cyan,Action::GrandHUD);
    const T dif[]={T::DifficultyCool,T::DifficultyNormal,T::DifficultyHard};
    for(int i=0;i<3;++i) bouton(lx+i*179,y+373,166,50,Str(dif[i]),Violet,16,Action::Difficulte,i,e.difficulte==i);
    const float rx=portrait?lx:x+560, ry=y+(portrait?466:128), rw=portrait?522:302;
    if (!portrait) c.Box(x+551,y+70,1,408,{.34f,.46f,1,.35f});
    auto volume=[&](float vy,T titre,Action action,int valeur,int mini=0,int maxi=100){
        const float fraction=float(valeur-mini)/(maxi-mini);
        const float tx=rx+42,ty=vy+28,tw=rw-84;
        c.Text(rx,vy,Str(titre),12,Ink,true);
        c.Centered(rx+rw-76,vy,76,18,FString::Printf("%d %%",valeur),12,Cyan,true);
        c.Box(tx,ty+8,tw,7,{.03f,.07f,.1f});
        c.Box(tx,ty+8,tw*fraction,7,Cyan);
        c.Box(tx+tw*fraction-2,ty+3,4,17,Ink);
        hit(c.Rect(tx,ty-5,tw,34),action,-1);
        bouton(rx,ty-5,32,34,"−",Violet,17,action,std::max(mini,valeur-5));
        bouton(rx+rw-32,ty-5,32,34,"+",Violet,17,action,std::min(maxi,valeur+5));
    };
    volume(ry,T::SliderMusic,Action::Musique,e.musique);
    volume(ry+81,T::SliderSfx,Action::Effets,e.effets);
    volume(ry+162,T::SliderSensitivity,Action::Sensibilite,e.sensibilite,25,200);
    c.Text(rx,ry+243,Str(T::LanguageLabel),13,Ink,true);
    const T langues[]={T::LanguageFrench,T::LanguageEnglish,T::LanguageSpanish};
    for(int i=0;i<3;++i)
        bouton(rx+i*(rw+7)/3,ry+270,(rw-14)/3,44,Str(langues[i]),Orange,portrait?14:10,Action::Langue,i,e.langue==i);
}

template<class Hit>
void bilan(FDrawCanvas& c,bool portrait,const Etat& e,float w,float h,const FRicocheySimulationState& s,Hit hit,bool sas=false) {
    const bool pause=e.ecran==Ecran::Pause,victoire=e.ecran==Ecran::Victoire;
    const float pw=victoire?(portrait?396:560):(portrait?384:520);
    const float ph=victoire?(portrait?340:300):(portrait?320:288);
    const float px=(w-pw)*.5f,py=(h-ph)*(victoire?(portrait?.40f:.44f):(portrait?.42f:.46f));
    const FLinearColor orClair(1,.85f,.25f);
    const auto accent=pause?Cyan:victoire?orClair:FLinearColor(1,.05f,.3f);
    c.Box(0,0,w,h,{0,0,.02f,pause?.55f:.84f});
    if(victoire) c.Box(px-6,py-6,pw+12,ph+12,{1,.85f,.25f,.25f});
    c.Box(px,py,pw,ph,victoire?FLinearColor(.03f,.02f,0,.97f):FLinearColor(.008f,.004f,.03f,.97f));
    c.Border(px,py,pw,ph,accent,2.5);
    c.Centered(px,py+20,pw,40,
        sas&&victoire?(e.langue==0?"TRAVERSÉE RÉUSSIE":"PASSAGE COMPLETE"):Str(pause?T::Pause:victoire?T::VictoryTitle:T::GameOver),
        victoire?30:34,accent,true);
    const bool defi=s.Mode==ERicocheyRunMode::Daily;
    c.Centered(px,py+(victoire?64:78),pw,22,sas?FString("SAS PRISME") : victoire
        ? FString(Str(defi?T::KickerDaily:T::VictorySubtitle))
        : format(Str(T::StageFormat),{chiffre(s.Stage+1)}),14,{.62f,.76f,.92f},true);
    const auto score=FString::Printf("%03d",std::clamp(s.Score,0,9999999));
    const float hauteur=victoire?38:36;
    DrawLedDigits(c,px+(pw-LedWidth(score.Len(),hauteur))*.5f,py+(victoire?98:108),
                  score,hauteur,victoire?orClair:FLinearColor(1,.10f,.06f));
    const int record=sas?0:e.records[std::clamp(e.mode,0,4)];
    if(!sas||victoire)c.Centered(px,py+156,pw,20,e.nouveauRecord && !pause ? FString(Str(T::NewRecord))
        : victoire ? FString(Str(T::WellDone)) : format(Str(T::RecordFormat),{chiffre(record)}),
        13,victoire||e.nouveauRecord?orClair:Muted,true);
    const float by=py+ph-74,bw=(pw-54)*.5f;
    DrawFramedButton(c,px+18,by,bw,52,Str(pause?T::Resume:T::Retry),Green,18);
    DrawFramedButton(c,px+pw-bw-18,by,bw,52,Str(T::Menu),{.42f,.55f,1},18);
    hit(c.Rect(px+18,by,bw,52),pause?Action::Reprendre:Action::Rejouer);
    hit(c.Rect(px+pw-bw-18,by,bw,52),Action::Menu);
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
            c.fond(bPortrait,largeur,hauteur,bPortrait?.14:.18);
            titre(c,bPortrait,etat,AddHit);
        } else if(etat.ecran==Ecran::Carte) {
            FDrawCanvas c(ctx,largeur,hauteur,1376,1032);
            c.fond(bPortrait,largeur,hauteur,.78);
            carte(c,etat,AddHit);
        } else {
            FDrawCanvas c(ctx,largeur,hauteur,bPortrait?672:1280,bPortrait?1210:720);
            c.fond(bPortrait,largeur,hauteur,.16);
            options(c,bPortrait,etat,AddHit);
        }
        return;
    }

    const auto& State=jeu.etat();
    const float W=bPortrait?440:956, H=bPortrait?956:440;
    FDrawCanvas C(ctx,largeur,hauteur,W,H);
    // Horloge de simulation : une pause gèle les effets de présentation.
    if(jeu.arcade()){
        const float x=W*.5f-142.f,y=bPortrait?28.f:18.f;
        const FLinearColor accent(.98f,.38f,.70f);
        const int n=jeu.ciblesArcade();
        C.Box(x,y,284,84,{.036f,.010f,.062f,.93f});
        C.Border(x,y,284,84,accent,1.6f);
        C.Centered(x,y+3,284,21,State.Stage==0?"EFFACEMENT 6":State.Stage==1?"RÉSONANCE":"ESSAIM",17,Ink,true);
        for(int k=0;k<6;++k){
            if(State.Stage>=2)break;
            C.Box(x+31+k*38,y+31,30,13,k<n?accent:FLinearColor(.21f,.10f,.34f,1.f));
            C.Border(x+31+k*38,y+31,30,13,{.86f,.57f,.95f,.8f},1);
        }
        const bool fr=etat.langue==0;
        const auto txt=State.Stage>=2?(State.PierceTime>0?(fr?"PERCÉE ACTIVE":"PIERCE ACTIVE"):
            (jeu.chargePrise()||jeu.chargeExpiree())?(fr?"FRANCHIS LA FORMATION":"THROUGH THE FORMATION"):
                        (fr?"CAPTE LA CHARGE AVEC LA RAQUETTE":"CATCH THE CHARGE WITH THE PADDLE")):
            State.Stage==1?(fr?"SUIS LA BILLE":"FOLLOW THE BALL"):jeu.sortieArcade()?(fr?"SAS OUVERT · AVANCE":"AIRLOCK OPEN · GO"):
            n==6?(fr?"OUVERTURE DU SAS":"AIRLOCK OPENING"):
            (fr?"BRISE LES SIX CIBLES":"BREAK ALL SIX TARGETS");
        if(State.Stage>=2){
            C.Box(x+30,y+33,224,6,{.13f,.23f,.28f,1.f});
            if(State.PierceTime>0)
                C.Box(x+30,y+33,224.f*std::clamp(State.PierceTime/7.f,0.f,1.f),6,{.24f,1.f,.72f,1.f});
        }
        C.Centered(x,y+49,284,26,txt,State.Stage>=2?11:13,jeu.sortieArcade()?Green:Ink,true);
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
    float CockpitGateDistance=-1;
    for(const auto& porte:jeu.stage().Gates) {
        if(porte.Z>State.Travel) { CockpitGateDistance=float(porte.Z-State.Travel); break; }
    }
    if (impact>0) C.Box(0,0,W,H,{.45f,.62f,1,(etat.confort?.10f:.26f)*impact});
    if (danger>0) C.Box(0,0,W,H,{1,etat.palette?.55f:.06f,etat.palette?.05f:.10f,(etat.confort?.16f:.42f)*danger});
    if (victoire>0) C.Box(0,0,W,H,{.92f,.97f,1,(etat.confort?.22f:.48f)*victoire*victoire});
    FRicocheyCockpitBonus CockpitBonus;
    CockpitBonus.bShield = State.bShield;
    CockpitBonus.ScoreMultiplierTime = State.ScoreMultiplierTime;
    CockpitBonus.PierceTime = State.PierceTime;
    CockpitBonus.FastTime = State.FastTime;
    CockpitBonus.TwinTime = State.TwinTime;
    CockpitBonus.bTwinActive = State.bTwinActive;
    CockpitBonus.MultiBalls = State.ExtraBalls.Num();
    DrawCockpitFrame(
        C,
        W,
        H,
        bPortrait,
        etat.avance,
        etat.boost,
        etat.avance,
        State.Speed,
        State.bShield,
        State.Lives,
        State.StageTime,
        State.Combo,
        CockpitGateDistance,
        CockpitBonus);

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
    C.Text(TimerX, TopY - (bPortrait ? 12.0f : 9.0f), TEXT("TIME"), bPortrait ? 9 : 8,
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
