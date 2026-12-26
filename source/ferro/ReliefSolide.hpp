#pragma once
#include "ReliefParoi.hpp"
#include <type_traits>
#include <algorithm>
#include <cmath>
#include <vector>

// Préparer une seule fois les formes du décor. Une arête est coupée au
// milieu selon sa longueur seule, donc les deux faces partagent la coupe.
// Les sommets, creux des briques, normales et UV viennent du modèle réel.
namespace reliefsolide {
template<class S>
std::vector<S> densifier(const S* sommets,size_t nombre){
    const auto milieu=[](const auto& a,const auto& b){
        return std::decay_t<decltype(a)>{(a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f,(a.w+b.w)*.5f};
    };
    const auto distance=[](const S& a,const S& b){
        const auto x=a.p.x-b.p.x,y=a.p.y-b.p.y,z=a.p.z-b.p.z;
        return x*x+y*y+z*z;
    };
    std::vector<S> resultat;
    const auto triangle=[&](auto& soi,const S& a,const S& b,const S& c,int niveau)->void{
        const float ab=distance(a,b),bc=distance(b,c),ca=distance(c,a);
        if(niveau<12&&std::max({ab,bc,ca})>.08f*.08f){
            const auto couper=[&](const S& x,const S& y,const S& z){
                const S m{milieu(x.p,y.p),milieu(x.n,y.n)};
                soi(soi,x,m,z,niveau+1);
                soi(soi,m,y,z,niveau+1);
            };
            if(ab>=bc&&ab>=ca)couper(a,b,c);
            else if(bc>=ca)couper(b,c,a);
            else couper(c,a,b);
        }else{
            resultat.push_back(a);resultat.push_back(b);resultat.push_back(c);
        }
    };
    for(size_t i=0;i+2<nombre;i+=3)triangle(triangle,sommets[i],sommets[i+1],sommets[i+2],0);
    return resultat;
}
template<class V>
bool atteint(const V& centre,const V& taille,const V& onde){
    if(onde.w<=.001f||onde.w>=1.001f)return false;
    const float d=std::hypot(centre.x-onde.x,centre.y-onde.y,centre.z-onde.z);
    const float r=.5f*std::hypot(taille.x,taille.y,taille.z);
    const float front=reliefparoi::rayon(onde.w-.001f);
    return d-r<front&&d+r>front-reliefparoi::train;
}
template<class V>
bool dalle(float z,float epaisseur,const V& onde){
    if(onde.w<=.001f||onde.w>=1.001f)return false;
    const float rayon=reliefparoi::rayon(onde.w-.001f);
    return z<onde.z+rayon&&z+epaisseur>onde.z-rayon;
}
}
