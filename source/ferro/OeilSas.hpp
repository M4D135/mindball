#pragma once
#include "VisionRust.hpp"

namespace oeilsas {
inline constexpr size_t Maximum=20;
// Volige optique : deux bords de réfraction supérieur/inférieur et une
// pupille en quatre éclats. Pas de dalle ni de contour sur la porte.
struct Motif { std::array<scene::Pose,Maximum> traits; size_t nombre=0; };
inline bool active(const fx::Effets& e,bool confort){
    return e.capsuleSon==ERicocheyPowerUpKind::RealiteBleue&&e.doseCapsule(confort)>.05f;
}
inline Motif construire(const scene::Scene& s,const fx::Effets& e,bool confort){
    Motif m{};
    if(!active(e,confort))return m;
    m.nombre=visionrust::ferro_oeil_sas(visionrust::motif(s,e,confort,false),m.traits.data());
    return m;
}
}
