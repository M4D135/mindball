#pragma once
#include "RicocheySimulation.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace loot {
enum Silhouette { Gelule, Cachet, Pastille, Fiole, Cristal, Nombre };
struct Dessin { Silhouette forme; float x,y,z; };
inline Dessin dessinV37(ERicocheyPowerUpKind genre,bool capsule,bool temoin=false){
    using E=ERicocheyPowerUpKind;
    if(temoin)return capsule?Dessin{Gelule,130,113,130}:Dessin{Cachet,96,96,96};
    if(genre==E::Ganja)return {Gelule,75.f,74.f,75.f};
    if(genre==E::RealiteRouge)return {Pastille,80.f,80.f,80.f};
    if(genre==E::RealiteBleue)return {Gelule,87.f,80.f,80.f};
    const Silhouette forme=[&]{
        switch(genre){
        case E::Life: case E::X2: case E::Slow: return Cachet;
        case E::Smaller: case E::Glue: return Pastille;
        case E::Fog: case E::Twin: return Fiole;
        case E::Shield: case E::Pierce: case E::Multi: return Cristal;
        default: return Gelule;
        }
    }();
    // Diamètre/encombrement visuel uniquement. Aucun accès aux prises,
    // données de niveau ou à la simulation depuis ce catalogue.
    const float d=capsule?89.f:74.f;
    if(forme==Gelule)return capsule?Dessin{forme,104,89,104}:Dessin{forme,94,74,94};
    if(forme==Fiole)return {forme,d,d*1.03f,d};
    if(forme==Cristal)return {forme,d,d*1.03f,d};
    return {forme,d,d,d};
}

// Encombrement visuel uniquement, commun à Metal et Direct3D.
#if defined(RICOCHEY_QA) && RICOCHEY_QA
inline bool temoin=false;
inline bool temoinV43=false;
#endif

inline Dessin dessin(ERicocheyPowerUpKind genre,bool capsule,bool ancien=false){
    auto d=dessinV37(genre,capsule,ancien);
    float facteur=.59f;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(temoinV43)facteur=.82f;
#endif
    if(!ancien){ d.x*=facteur; d.y*=facteur; d.z*=facteur; }
    return d;
}

template<class Sommet> std::vector<Sommet> maillage(Silhouette forme){
    struct Anneau {float axe,rayon,nAxial,nRadial;};
    std::vector<Anneau> profil;
    if(forme==Gelule){
        for(int demi:{-1,1})for(int r=0;r<=6;++r){
            const float angle=PI*.5f*(float(r)/6.f+(demi<0?-1.f:0.f));
            const float t=std::sin(angle),u=std::cos(angle);
            profil.push_back({demi*.255f+.245f*t,.245f*std::max(0.f,u),t,u});
        }
    }else if(forme==Cachet||forme==Pastille){
        profil={{-.171f,0,-1,0},{-.171f,.376f,-1,0},{-.128f,.48f,-.63f,.7766f},
                {.128f,.48f,.63f,.7766f},{.171f,.376f,1,0},{.171f,0,1,0}};
    }else if(forme==Fiole){
        profil={{-.49f,0,-1,0},{-.49f,.24f,-1,0},{-.42f,.31f,-.7f,.714f},
                {.11f,.31f,0,1},{.20f,.24f,.68f,.733f},{.25f,.15f,.7f,.714f},
                {.33f,.15f,0,1},{.34f,.23f,-.7f,.714f},{.46f,.23f,0,1},
                {.49f,.189f,.6f,.8f},{.49f,0,1,0}};
    }else{
        profil={{-.49f,0,-1,0},{-.29f,.19f,-.65f,.760f},{-.08f,.36f,-.35f,.937f},
                {.08f,.36f,.25f,.968f},{.31f,.20f,.65f,.760f},{.49f,0,1,0}};
    }
    const int faces=forme==Pastille?6:forme==Cristal?5:28;
    const bool axial=forme!=Cachet&&forme!=Pastille;
    auto sommet=[&](size_t r,int i,float biais){
        const auto a=profil[r];
        const float g=i*(2.f*PI/faces),gn=(i+biais)*(2.f*PI/faces);
        const float x=a.rayon*std::cos(g),z=a.rayon*std::sin(g);
        const float nx=a.nRadial*std::cos(gn),nz=a.nRadial*std::sin(gn);
        if(axial)return Sommet{{x,a.axe,z,a.axe},{nx,a.nAxial,nz,x}};
        return Sommet{{x,z,a.axe,x},{nx,nz,a.nAxial,z}};
    };
    std::vector<Sommet> mesh;mesh.reserve((profil.size()-1)*faces*6);
    const bool facettes=forme==Pastille||forme==Cristal;
    for(size_t r=0;r+1<profil.size();++r)for(int i=0;i<faces;++i){
        const float biais=facettes?.5f:0.f;
        const auto a=sommet(r,i,biais),b=sommet(r,i+1,-biais),c=sommet(r+1,i+1,-biais),d=sommet(r+1,i,biais);
        mesh.insert(mesh.end(),{a,b,c,a,c,d});
    }
    return mesh;
}
}
