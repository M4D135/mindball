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
inline std::vector<double> racines(P o,P d,double min,double max){
    std::vector<double> r;
    for(const auto& face:maillage())if(const auto t=intersection(o,d,face);t>min&&t<max)r.push_back(t);
    std::sort(r.begin(),r.end());
    r.erase(std::unique(r.begin(),r.end(),[](double a,double b){return b-a<1.e-7;}),r.end());
    return r;
}
inline bool dedans(P p){
    // Parités indépendantes d'un volume fermé, sans enveloppe convexe.
    // Un contact au bord ou une classification divergente ne suffit
    // pas à refuser un renvoi. La parité est insensible au winding.
    for(const auto d:{P{3.17,.239,.647},P{.281,4.812,.975},P{.581,.213,3.737}}){
        const auto r=racines(p,d,-marge,2.);
        if(r.empty()||r.front()<marge||r.size()%2==0)return false;
    }
    return true;
}
inline bool coupe(P a,P b){
    if(!volume_obstacle::coupe(volume_obstacle::Forme::boite,a,b))return false;
    if(dedans(a))return true;
    const auto d=moins(b,a);
    if(produit(d,d)<1.e-20)return false;
    if(dedans(b))return true;
    auto r=racines(a,d,0.,1.);
    // Chercher un intervalle réellement dans la matière, pas le simple
    // contact tangent à une arête, ni un crochet à travers le chanfrein.
    double gauche=0.;
    r.push_back(1.);
    for(const double droite:r){
        const auto t=(gauche+droite)*.5;
        if(droite-gauche>1.e-7&&dedans({a.x+t*d.x,a.y+t*d.y,a.z+t*d.z}))return true;
        gauche=droite;
    }
    return false;
}
}
