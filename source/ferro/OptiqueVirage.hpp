#pragma once
#include "Scene.hpp"
#include "VirageVoyage.hpp"

namespace optiquevirage {
struct Vue { scene::V projection, monde, oeil; };
static_assert(sizeof(Vue) == 48 && offsetof(Vue, oeil) == 32);
static_assert(viragevoyage::longueur == 1600. && viragevoyage::rayon == 4800.);
extern "C" bool ferro_optique_actif(const Vue&, float);
extern "C" void ferro_optique_relatif(const Vue&, float, float, float, float (&)[3]);
inline Vue vue(const scene::Camera& c){
    Vue v{c.projection,c.monde,c.oeil};
#ifndef RICOCHEY_VOYAGE_VIRAGE
    v.oeil.w=0;
#endif
    return v;
}
inline bool actif(const scene::Camera& c,float fond){
    return ferro_optique_actif(vue(c),fond);
}
struct XYZ {float x,y,z;};
inline XYZ relatif(const scene::Camera& c,float x,float y,float z){
    float p[3]{};
    ferro_optique_relatif(vue(c),x,y,z,p);
    return {p[0],p[1],p[2]};
}
}
