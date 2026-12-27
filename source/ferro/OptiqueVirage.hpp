#pragma once
#include "Scene.hpp"
#include "VirageVoyage.hpp"
#include <limits>

// Les protections de réfraction utilisent la même vue tangentielle que
// le sommet du tunnel. Conserver la projection habituelle dans les droites.
namespace optiquevirage {
inline bool actif(const scene::Camera& c,float fond){
    double longueur=viragevoyage::longueur;
#ifdef RICOCHEY_TRIP
    if(c.monde.w>=10.f)longueur=jeutrip::longueurCourbe;
#endif
    return c.oeil.w>0.f&&fond>c.oeil.w&&c.oeil.z<c.oeil.w+longueur;
}
struct XYZ {float x,y,z;};
inline XYZ relatif(const scene::Camera& c,float x,float y,float z){
    const int sens=int(c.monde.w*.1f);
    const float gain=sens?c.monde.w-sens*10.f:1.f;
    const float ax=sens<2?1.f:sens==3?-1.f:0.f,ay=sens==2?-1.f:sens==4?1.f:0.f;
    double r=viragevoyage::rayon,arc=viragevoyage::demi;
#ifdef RICOCHEY_TRIP
    if(sens){r=jeutrip::rayonCourbe;arc=jeutrip::longueurCourbe*.5;}
#endif
    const auto oeil=viragevoyage::pose(double(c.oeil.z)-c.oeil.w,r,arc);
    const auto objet=viragevoyage::pose(double(z)-c.oeil.w,r,arc);
    const float u=x*ax+y*ay,v=c.oeil.x*ax+c.oeil.y*ay;
    const auto delta=objet.monde(u,0.)-oeil.monde(v,0.);
    const float correction=gain*(float(delta.dot(oeil.droite))-(u-v));
    return {x-c.oeil.x+ax*correction,y-c.oeil.y+ay*correction,
            std::lerp(z-c.oeil.z,float(delta.dot(oeil.avant)),gain)};
}
// Les huit coins protègent les deux lèvres des sas et les bords de la
// raquette. La perspective n'est plus symétrique autour de leur centre.
struct Vue { scene::V projection, monde, oeil; };
static_assert(sizeof(Vue) == 48 && offsetof(Vue, oeil) == 32);
#ifdef RICOCHEY_TRIP
static_assert(viragevoyage::longueur == 1600. && viragevoyage::rayon == 4800.);
extern "C" void trip_cadre_virage(const Vue&,const float (&)[6],scene::V&);
#endif
inline scene::V cadre(const scene::Camera& c,float x,float y,float rx,float ry,float face,float dos){
#ifdef RICOCHEY_TRIP
    const float boite[]={x,y,rx,ry,face,dos};
    scene::V r;
    trip_cadre_virage({c.projection,c.monde,c.oeil},boite,r);
    return r;
#else
    constexpr float inf=std::numeric_limits<float>::infinity();
    float x0=inf,y0=inf,x1=-inf,y1=-inf;
    for(float z:{face,dos})for(float cote:{x-rx,x+rx})for(float haut:{y-ry,y+ry}){
        const auto p=relatif(c,cote,haut,z);
        const float sy=.5f*c.projection.z/(c.monde.y*std::max(2.f,p.z));
        const float u=.5f+p.x*sy*c.projection.y/c.projection.x;
        x0=std::min(x0,u);x1=std::max(x1,u);
        y0=std::min(y0,.5f+p.y*sy);
        y1=std::max(y1,.5f+p.y*sy);
    }
    return {x0,y0,x1,y1};
#endif
}
inline scene::V raquette(const scene::Camera& c,float x,float y,float a,float z){
    constexpr float demi=FRicocheyOriginalArtSpec::PaddleDepth*.5f;
    const auto r=cadre(c,x,y,a,a,z-demi,z+demi);
    return {.5f*(r.x+r.z),.5f*(r.y+r.w),.5f*(r.z-r.x),.5f*(r.w-r.y)};
}
}
