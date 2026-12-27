#pragma once
#include "../../CoreMinimal.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// La composition s'effectue, comme sur la toile Metal, dans l'espace sRGB.
// La couleur de chaque pixel est déjà multipliée par sa couverture.
namespace ui::toile {
struct Rectangle {
    double x{},y{},w{},h{};
    Rectangle interieur(double d) const { return {x+d,y+d,w-2*d,h-2*d}; }
    bool contient(double px,double py) const {
        return px>=x && px<x+w && py>=y && py<y+h;
    }
};
constexpr FLinearColor Ink(.88f,.96f,1.f,1.f), RailUI(.085f,.17f,.22f,.95f),
    EtiquetteUI(.45f,.61f,.72f,.96f), BaliseUI(.06f,.76f,.79f,1.f);
inline FLinearColor melange(FLinearColor a,FLinearColor b,double t){
    const float f=float(std::clamp(t,0.,1.));
    return {std::lerp(a.R,b.R,f),std::lerp(a.G,b.G,f),std::lerp(a.B,b.B,f),std::lerp(a.A,b.A,f)};
}
inline FLinearColor srgb(FLinearColor a){
    auto f=[](float v){return v<=.0031308f? v*12.92f:1.055f*std::pow(v,1.f/2.4f)-.055f;};
    return {f(a.R),f(a.G),f(a.B),a.A};
}
struct Image {
    int w{},h{};
    double dpi{1};
    std::vector<std::uint8_t> pixels;
    void ouvrir(int largeur,int hauteur,double echelle){
        w=largeur;h=hauteur;dpi=echelle;
        pixels.assign(std::size_t(w)*h*4,0);
    }
    void deposer(int x,int y,FLinearColor s,double couverture=1.){
        // Les distances signées dépassent 1 au milieu d'une jauge ou d'un
        // trait épais. Un pixel entièrement couvert garde l'alpha de l'encre.
        const int a=int(std::clamp(couverture,0.,1.)*std::clamp(s.A,0.f,1.f)*255.+.5);
        if(!a)return;
        auto p=pixels.data()+4*(std::size_t(y)*w+x);
        auto canal=[a](float c,unsigned d){return std::uint8_t(int(c*a+.5f)+(d*(255-a)+127)/255);};
        p[0]=canal(s.B,p[0]);p[1]=canal(s.G,p[1]);p[2]=canal(s.R,p[2]);p[3]=canal(1.f,p[3]);
    }
    // Les distances et l'anticrénelage sont évalués au centre des pixels de sortie.
    template<class Tracer>
    void region(Rectangle r,double marge,Tracer tracer){
        const int x0=std::max(0,int(std::floor(r.x-marge))),x1=std::min(w,int(std::ceil(r.x+r.w+marge)));
        const int y0=std::max(0,int(std::floor(r.y-marge))),y1=std::min(h,int(std::ceil(r.y+r.h+marge)));
        for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x)tracer(x,y);
    }
    template<class Tracer>
    void arrondi(Rectangle r,double rayon,double marge,Tracer tracer){
        rayon=std::min({rayon,r.w*.5,r.h*.5});
        region(r,marge+1,[&](int x,int y){
            const auto dx=std::abs(x+.5-r.x-r.w*.5)-r.w*.5+rayon,dy=std::abs(y+.5-r.y-r.h*.5)-r.h*.5+rayon;
            const auto distance=(dx>0 && dy>0?std::sqrt(dx*dx+dy*dy):std::max(dx,dy))-rayon;
            tracer(x,y,distance);
        });
    }
    void contour(Rectangle r,double rayon,double trait,FLinearColor couleur,FLinearColor fond={0,0,0,0}){
        arrondi(r,rayon,trait*.5,[&](int x,int y,double d){
            if(fond.A>0)deposer(x,y,fond,.5-d);
            deposer(x,y,couleur,.5+trait*.5-std::abs(d));
        });
    }
};
struct FDrawCanvas {
    Image& ctx;
    double sx,sy,k;
    bool solide=false,pause=false;
    FDrawCanvas(Image& i,double w,double h,double l,double t):ctx(i),sx(w/l),sy(h/t),k(std::min(sx,sy)){}
    Rectangle Rect(double x,double y,double w,double h) const {
        return {x*sx*ctx.dpi,y*sy*ctx.dpi,w*sx*ctx.dpi,h*sy*ctx.dpi};
    }
    void Box(double x,double y,double w,double h,FLinearColor c){
        const auto r=Rect(x,y,w,h);
        auto couleur=srgb(c);
        ctx.region(r,0,[&](int i,int j){ctx.deposer(i,j,couleur);});
    }
    void capsule(double x,double y,double w,double h,FLinearColor c){
        if(w<=0||h<=0)return;
        const auto r=Rect(x,y,w,h);
        auto couleur=srgb(c);
        ctx.arrondi(r,.5*std::min(r.w,r.h),0,[&](int i,int j,double d){ctx.deposer(i,j,couleur,.5-d);});
    }
    void Circle(double x,double y,double r,int,FLinearColor c,double e=1){
        const double rayon=r*k*ctx.dpi,trait=e*k*ctx.dpi;
        double cx=x*sx*ctx.dpi,cy=y*sy*ctx.dpi;
        ctx.contour({cx-rayon,cy-rayon,2*rayon,2*rayon},rayon,trait,srgb(c));
    }
    // Si les deux bords du trait traversent le même pixel, limiter la
    // couverture à la largeur du trait, même quand il passe au centre.
    static double couvertureTrait(double demi,double distance){
        return std::min(2*demi,demi+.5-distance);
    }
    void Line(std::initializer_list<FVector2D> p,FLinearColor c,double e=1.){
        if(p.size()<2)return;
        const auto couleur=srgb(c);
        const auto pt=[&](FVector2D f){return FVector2D{f.X*sx*ctx.dpi,f.Y*sy*ctx.dpi};};
        const double rayon=e*k*ctx.dpi*.5;
        for(auto i=p.begin()+1;i!=p.end();++i){
            const auto a=pt(*(i-1)),b=pt(*i),v=b-a;
            const auto longue=std::max(1e-8,v.SizeSquared());
            ctx.region({std::min(a.X,b.X),std::min(a.Y,b.Y),std::abs(v.X),std::abs(v.Y)},rayon+1,[&](int x,int y){
                const auto d=FVector2D{x+.5,y+.5}-a;
                const auto t=std::clamp((d.X*v.X+d.Y*v.Y)/longue,0.,1.);
                ctx.deposer(x,y,couleur,couvertureTrait(rayon,(d-v*t).Size()));
            });
        }
    }
    // Dégradés, tranche et reflet oblique du verre de Menu.mm, sans lecture de la scène.
    void Verre(double x,double y,double w,double h,double rayon,FLinearColor accent,
               bool actif=false,float alpha=.80f,float presence=1.f){
        if(w<=2||h<=2||presence<=0.f)return;
        const double fin=std::clamp(k*.92,.8,1.65)*ctx.dpi;
        auto r=Rect(x,y,w,h).interieur(fin*.6);
        if(r.w<1||r.h<1)return;
        rayon*=k*ctx.dpi;
        if(!solide&&h>44&&w>160)
            ctx.contour({r.x,r.y+2*k*ctx.dpi,r.w,r.h},rayon,3*k*ctx.dpi,{.002f,.013f,.047f,.22f*presence});
        const auto clair=srgb(melange({.026f,.066f,.115f,1},accent,actif?.18:.037));
        const auto base=melange({.003f,.012f,.032f,1},accent,actif?.032:.004);
        const auto sombre=srgb(base),pied=srgb(melange(base,accent,actif?.07:.016));
        auto bord=srgb(melange({.19f,.44f,.56f,1},accent,actif?.89:.34));
        bord.A=actif?.93f:.67f;
        auto bas=bord;bas.A=actif?.72f:.28f;
        constexpr FLinearColor debut{.94f,1,1,.94f};
        const FLinearColor finBord{.80f,.97f,1,actif?.91f:.64f};
        constexpr FLinearColor ref1{.88f,.99f,1,.16f},ref2{.86f,.96f,1,.028f},ref3{.65f,.93f,1,0};
        const double trait=fin*(actif?1.65:1),lx=.08*r.w,ly=.45*r.h;
        ctx.arrondi(r,rayon,trait*.5,[&](int i,int j,double d){
            const double a=i+.5-r.x,b=j+.5-r.y,v=b/r.h;
            if(d<.5){
                const double masque=presence*std::min(1.,.5-d);
                auto surface=v<.71?melange(clair,sombre,v/.71):melange(sombre,pied,(v-.71)/.29);
                surface.A=solide?1.f:alpha;
                ctx.deposer(i,j,surface,masque);
                const double t=(a*lx+b*ly)/(lx*lx+ly*ly);
                if(!solide&&t<1.)ctx.deposer(i,j,t<.36?melange(ref1,ref2,t/.36):melange(ref2,ref3,(t-.36)/.64),masque);
            }
            const double bordure=couvertureTrait(trait*.5,std::abs(d));
            if(bordure>0){
                const double t=(a*r.w+b*r.h)/(r.w*r.w+r.h*r.h);
                ctx.deposer(i,j,t<.24?melange(debut,bord,t/.24):t<.68?melange(bord,bas,(t-.24)/.44):melange(bas,finBord,(t-.68)/.32),presence*std::min(1.,bordure));
            }
        });
    }
    void ecrire(Rectangle r,const FString& s,double taille,FLinearColor c,bool gras,bool centre);
    void Centered(double x,double y,double w,double h,const FString& s,double taille,FLinearColor c,bool gras=false){
        ecrire(Rect(x,y,w,h),s,taille,c,gras,true);
    }
    void Text(double x,double y,const FString& s,double taille,FLinearColor c,bool gras=false){
        ecrire(Rect(x,y,0,0),s,taille,c,gras,false);
    }
};
}
