#pragma once
#include "VolumeObstacle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

namespace volume_brique {
using volume_obstacle::P;
#include "VolumeBriqueDonnees.inl"

struct Face {P a,u,v;};
inline P moins(P a,P b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline P croise(P a,P b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline double produit(P a,P b){return a.x*b.x+a.y*b.y+a.z*b.z;}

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

inline double intersection(P o,P direction,const Face& t){
    constexpr double erreur=1.e-8;
    constexpr double absent=std::numeric_limits<double>::quiet_NaN();
    const auto h=croise(direction,t.v);
    const auto det=produit(t.u,h);
    if(std::abs(det)<1.e-11)return absent;
    const auto s=moins(o,t.a);
    const double u=produit(s,h)/det;
    if(u< -erreur||u>1.+erreur)return absent;
    const auto q=croise(s,t.u);
    const double v=produit(direction,q)/det;
    return v>=-erreur&&u+v<=1.+erreur?produit(t.v,q)/det:absent;
}

inline constexpr double marge=2.e-6;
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
