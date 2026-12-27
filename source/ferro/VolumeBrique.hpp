#pragma once
#include "VolumeObstacle.hpp"
#include <array>

namespace volume_brique {
using volume_obstacle::P;
#include "VolumeBriqueDonnees.inl"

struct Face {P a,u,v;};
inline P moins(P a,P b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline const auto& maillage(){
    static const auto surface=[](){
        std::array<Face,std::size(Faces)> t{};
        const auto sommet=[](unsigned i){
            const auto& s=SommetsBruts[i];
            return P{s[0]*1.e-6,s[1]*1.e-6,s[2]*1.e-6};
        };
        for(unsigned i=0;i<t.size();++i){
            const auto& v=Faces[i];
            const auto a=sommet(v[0]);
            t[i]={a,moins(sommet(v[1]),a),moins(sommet(v[2]),a)};
        }
        return t;
    }();
    return surface;
}

// Les mêmes 756 triangles sont utilisés pour les tests de parité,
// la traversée du volume et le contact avec la boule tenue par la vitre.
static_assert(std::size(Faces)==756 && sizeof(Face)==72);
// Le rejet rapide de Rust s'appuie sur ces bornes du modèle en millionièmes.
static_assert([]{
    for(const auto& v:SommetsBruts)for(int c:v)
        if(c< -500000||c>500000)return false;
    return true;
}());
extern "C" bool trip_dans_brique(P p,const Face* faces);
extern "C" bool trip_coupe_brique(P a,P b,const Face* faces);
inline bool dedans(P p){
    return trip_dans_brique(p,maillage().data());
}
inline bool coupe(P a,P b){
    return trip_coupe_brique(a,b,maillage().data());
}
}
