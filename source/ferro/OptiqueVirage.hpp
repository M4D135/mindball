#pragma once
#include "Scene.hpp"
#include "VirageVoyage.hpp"
#include <limits>

// Les protections de réfraction utilisent la même vue tangentielle que
// le sommet du tunnel. Conserver la projection habituelle dans les droites.
namespace optiquevirage {
inline bool actif(const scene::Camera& c,float fond){
    return c.oeil.w>0.f&&fond>c.oeil.w&&c.oeil.z<c.oeil.w+viragevoyage::longueur;
}
struct XZ {float x,z;};
inline XZ relatif(const scene::Camera& c,float x,float z){
    const auto oeil=viragevoyage::pose(double(c.oeil.z)-c.oeil.w);
    const auto objet=viragevoyage::pose(double(z)-c.oeil.w);
    const auto delta=objet.monde(x,0.)-oeil.monde(c.oeil.x,0.);
    return {float(delta.dot(oeil.droite)),float(delta.dot(oeil.avant))};
}
// Les huit coins protègent les deux lèvres des sas et les bords de la
// raquette. La perspective n'est plus symétrique autour de leur centre.
inline scene::V cadre(const scene::Camera& c,float x,float y,float rx,float ry,float face,float dos){
    constexpr float inf=std::numeric_limits<float>::infinity();
    float x0=inf,y0=inf,x1=-inf,y1=-inf;
    for(float z:{face,dos})for(float cote:{x-rx,x+rx}){
        const auto p=relatif(c,cote,z);
        const float sy=.5f*c.projection.z/(c.monde.y*std::max(2.f,p.z));
        const float u=.5f+p.x*sy*c.projection.y/c.projection.x;
        x0=std::min(x0,u);x1=std::max(x1,u);
        y0=std::min(y0,.5f+(y-ry-c.oeil.y)*sy);
        y1=std::max(y1,.5f+(y+ry-c.oeil.y)*sy);
    }
    return {x0,y0,x1,y1};
}
inline scene::V raquette(const scene::Camera& c,float x,float y,float a,float z){
    constexpr float demi=FRicocheyOriginalArtSpec::PaddleDepth*.5f;
    const auto r=cadre(c,x,y,a,a,z-demi,z+demi);
    return {.5f*(r.x+r.z),.5f*(r.y+r.w),.5f*(r.z-r.x),.5f*(r.w-r.y)};
}
}
