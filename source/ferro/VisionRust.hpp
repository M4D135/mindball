#pragma once
#include "Scene.hpp"
#include "Accessoires.hpp"

namespace visionrust {
struct Ouverture {float x,y,w,h,rotation,z;};
static_assert(sizeof(Ouverture)==24 && sizeof(scene::Pose)==144 && scene::Fer==8 && scene::VitrailReserve==16);
inline Ouverture lire(const FRicocheyHoleData& h,float z){return {h.X,h.Y,h.Width,h.Height,h.Rotation,z};}
extern "C" {
void ferro_pose_arche(scene::Pose&,const Ouverture&,bool,float,float,float);
void ferro_pose_vitrail(scene::Pose&,const Ouverture&,int,float);
void ferro_pose_prisme(scene::Pose&,float,float,float,const scene::V&,float,float);
}
}
