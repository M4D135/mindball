#pragma once
#include "VisionRust.hpp"

namespace ramuresas {
struct Filaments { std::array<scene::Pose,18> poses; size_t nombre=0; };
inline Filaments construire(const scene::Scene& s,const fx::Effets& e,bool confort){
    Filaments f{};
    if(e.capsuleSon!=ERicocheyPowerUpKind::RealiteRouge||e.doseCapsule(confort)<=.05f)return f;
    f.nombre=visionrust::ferro_ramure_sas(visionrust::motif(s,e,confort,true),f.poses.data());
    return f;
}
}
