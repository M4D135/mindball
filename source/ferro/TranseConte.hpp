#pragma once
#include "VisionRust.hpp"
namespace transeconte {
template<class S>std::vector<S> maillage(bool rond=false){return accessoires::modele<S>(12+int(rond));}
inline scene::Pose montage(const scene::Dessin& objet,const scene::PorteActive& porte,
                           const scene::Camera& vue,float dose){
    scene::Pose p{};
    if(porte.trous.Num()!=1)return p;
    const auto& h=porte.trous[0];
    visionrust::ferro_pose_arche(p,visionrust::lire(h,objet.pose.centre.z),h.Shape=="round",
                                 vue.oeil.z,objet.pose.teinte.w,dose);
    return p;
}
}
