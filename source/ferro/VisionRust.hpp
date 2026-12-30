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

namespace visionrust {
struct Sas {
    Ouverture h;
    int forme;
    float coin,largeur,hauteur,epaisseur,distance,alpha,dose,age;
};
static_assert(sizeof(Sas)==60 && scene::Ligne==9);
extern "C" size_t ferro_oeil_sas(const Sas&,scene::Pose*);
extern "C" size_t ferro_ramure_sas(const Sas&,scene::Pose*);
inline Sas motif(const scene::Scene& s,const fx::Effets& e,bool confort,bool ramure){
    const scene::Dessin* sas=nullptr;
    for(const auto& o:s.objets)
        if(o.porte>=0&&(!ramure||s.portes[o.porte].cle%1000==1)&&
           s.portes[o.porte].trous.Num()==1&&o.pose.centre.z-s.vue.oeil.z>=450.f&&
           o.pose.centre.z-s.vue.oeil.z<=(ramure?2200.f:2100.f)&&
           (!sas||sas->pose.centre.z>o.pose.centre.z))sas=&o;
    if(!sas)return {};
    const auto& p=s.portes[sas->porte];
    const auto& h=p.trous[0];
    const auto z=sas->pose.centre.z;
    const auto forme=FRicocheyLevelPack::OpeningShape(h);
    return {lire(h,z),forme,forme?0.f:FRicocheyLevelPack::OpeningCornerRadius(h),
            p.largeur,p.hauteur,p.epaisseur,z-s.vue.oeil.z,sas->pose.teinte.w,
            e.doseCapsule(confort),(1.f-e.arcade)*e.dureeVision};
}
}
