#pragma once
#include "OptiqueVirage.hpp"

// Les deux pilotes emploient les mêmes sommets et la même caméra.
namespace cockpitmetal {
struct SommetCommun { scene::V p,n; };
extern "C" size_t ferro_cockpit_maillage(void*,size_t);
extern "C" void ferro_cockpit_pose(const optiquevirage::Vue&,bool,scene::Pose&);
static_assert(int(scene::FerrureReserve)==15 && sizeof(scene::Pose)==144);
template<class Sommet>
std::vector<Sommet> maillage(){
    static_assert(sizeof(Sommet)==sizeof(SommetCommun) && alignof(Sommet)==16);
    std::vector<Sommet> mesh(ferro_cockpit_maillage(nullptr,0));
    ferro_cockpit_maillage(mesh.data(),mesh.size());
    return mesh;
}
inline scene::Pose montage(const scene::Camera& c,bool confort){
    scene::Pose p{};
    ferro_cockpit_pose(optiquevirage::vue(c),confort,p);
    return p;
}
}
