#pragma once
#include "VisionRust.hpp"
namespace prismefractal {
inline constexpr int profondeur=3,limite=8;
static_assert(scene::Paroi==0 && sizeof(scene::Dessin)==160);
extern "C" size_t ferro_veines_prisme(const scene::Dessin*,size_t,const scene::V&,float,
                                     const float*,size_t,float,scene::Pose*);
struct Groupes {std::array<scene::Pose,limite> poses{};int n=0;};
inline Groupes parois(const scene::Scene& s,const std::array<float,16>& sas,int n,float dose){
    Groupes g;
    g.n=int(ferro_veines_prisme(s.objets.data(),s.objets.size(),s.vue.monde,s.vue.oeil.z,
                                sas.data(),size_t(n),dose,g.poses.data()));
    return g;
}
template<class S>std::vector<S> maillage(){return accessoires::modele<S>(11);}
inline scene::Pose montage(float z,float cote,float hauteur,const scene::Camera& vue,float dose){
    scene::Pose p{};
    visionrust::ferro_pose_prisme(p,z,cote,hauteur,vue.monde,vue.oeil.z,dose);
    return p;
}
}
