#pragma once
#include <algorithm>
#include <cmath>

namespace raccordneon {
inline constexpr float distance=720.f; // cm, aucun changement de vitesse/étape
inline float fondu(float z,float limite,bool sortie){
    const float d=std::clamp(.5f+(z-limite)/(2.f*distance),0.f,1.f);
    const float t=d*d*(3.f-2.f*d);
    return sortie?t:1.f-t;
}
}
