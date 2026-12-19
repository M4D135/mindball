#pragma once
#include "VitrailVortex.hpp"

// Une projection sur les dalles, non un objet de la simulation.
namespace illusionsol {
enum Famille { Aucune=0, Poursuite=1, Effacement=2 };
inline Famille vision(ERicocheyPowerUpKind genre) {
    using B=ERicocheyPowerUpKind;
    if(genre==B::Slow)return Poursuite;
    if(genre==B::Pierce)return Effacement;
    return Aucune;
}
inline scene::V params(const vitrailvortex::Collecte& c,const fx::Effets& f,
                       const scene::Camera& vue,bool confort,float secondes){
    const auto type=vision(c.genre);
    const float dose=c.dose(f,confort), base=c.base+610.f;
    if(type==Aucune||dose<=.001f||secondes>=2.80f||base-vue.oeil.z<315.f||base-vue.oeil.z>1720.f)
        return {};
    return {base,dose,std::clamp(secondes,0.f,30.f),float(type)};
}
}
