#pragma once
#include "essai/trip/Nom.hpp"
#include "Toile.hpp"
#include "Consignes.hpp"
#include <stdexcept>
#include <string>
#include <string_view>
namespace ui::toile {
struct Libelle {
    Rectangle cadre;
    double corps;
    float couleur[4];
    std::uint32_t largeur,hauteur;
};
static_assert(sizeof(Libelle)==64 && offsetof(Libelle,couleur)==40);
extern "C" bool trip_libelle(const Libelle&,const char*,std::size_t,bool,bool,std::uint8_t*,std::size_t,bool);

struct Mesure { double largeur,haut,bas; };
extern "C" Mesure ferro_mesure(const char*,std::size_t,double,bool);
extern "C" Mesure ferro_ligne(double,double,bool);
extern "C" std::size_t ferro_phrase(const char*,std::size_t,char*,std::size_t);
extern "C" float ferro_texte(const Libelle&,const char*,std::size_t,bool,bool,
                              std::uint8_t*,std::size_t,bool,bool,double,double);

inline std::string minusculesTrip(std::string_view s){
    std::string t(s.size(),'\0');
    auto n=ferro_phrase(s.data(),s.size(),t.data(),t.size());
    if(n>t.size()){
        t.resize(n);
        ferro_phrase(s.data(),s.size(),t.data(),n);
    }else t.resize(n);
    return t;
}

#ifdef TRIP_IMPRIMER_LIBELLES
void relever(const FString&,bool,double);
#endif

inline void FDrawCanvas::ecrire(Rectangle r,const FString& s,double taille,FLinearColor c,bool gras,bool centre){
    if(s.empty()||c.A<=0)return;
#ifdef TRIP_IMPRIMER_LIBELLES
    relever(s,gras,taille*k);return;
#endif
    const auto corps=std::clamp(std::round(taille*k*1.16),5.,256.)*ctx.dpi;
    const auto encre=srgb(c);
    const Libelle l{r,corps,{encre.R,encre.G,encre.B,encre.A},std::uint32_t(ctx.w),std::uint32_t(ctx.h)};
    if(trip_libelle(l,s.data(),s.size(),gras,centre,ctx.pixels.data(),ctx.pixels.size(),pause))return;
    if(ferro_texte(l,s.data(),s.size(),gras,centre,ctx.pixels.data(),ctx.pixels.size(),pause,true,1.,0.)<0.f)
        throw std::runtime_error(TRIP_NOM " : texte indisponible");
}

inline float paragrapheTrip(FDrawCanvas& c,float x,float y,float w,const char* texte,float taille,
                             FLinearColor couleur,bool gras,bool montrer,bool centre=false){
    const auto encre=srgb(couleur);
    const Libelle l{{x*c.sx,y*c.sy,w*c.sx,0.},taille*c.k*1.16,{encre.R,encre.G,encre.B,encre.A},
                    std::uint32_t(c.ctx.w),std::uint32_t(c.ctx.h)};
    auto& pixels=c.ctx.pixels;
    const auto h=ferro_texte(l,texte,std::char_traits<char>::length(texte),gras,centre,pixels.data(),pixels.size(),
                             false,montrer,c.ctx.dpi,c.sy);
    if(h<0.f)throw std::runtime_error(TRIP_NOM " : paragraphe indisponible");
    return h;
}
}
