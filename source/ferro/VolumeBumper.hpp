#pragma once
#include "VolumeBrique.hpp"

namespace volume_bumper {
using volume_obstacle::P;
using volume_brique::Face;
struct Noeud {
    int ax,ay,az,bx,by,bz;
    unsigned short premier,quantite,droite;
};
#include "VolumeBumperDonnees.inl"

inline P sommet(unsigned i){
    const auto& s=Sommets[i];
    return {s[0]*1.e-6,s[1]*1.e-6,s[2]*1.e-6};
}

inline bool intervalle(const Noeud& n,P p,P d,double& lo,double& hi,double delta){
    const double mini[]{1.e-6*n.ax-delta,1.e-6*n.ay-delta,1.e-6*n.az-delta};
    const double maxi[]{1.e-6*n.bx+delta,1.e-6*n.by+delta,1.e-6*n.bz+delta};
    const double point[]{p.x,p.y,p.z}, vitesse[]{d.x,d.y,d.z};
    for(unsigned i=0;i<3;++i){
        if(std::abs(vitesse[i])<1.e-15){
            if(point[i]<mini[i]||point[i]>maxi[i])return false;
        }else{
            auto a=(mini[i]-point[i])/vitesse[i], b=(maxi[i]-point[i])/vitesse[i];
            if(a>b)std::swap(a,b);
            lo=std::max(lo,a);hi=std::min(hi,b);
            if(lo>hi)return false;
        }
    }
    return true;
}

inline bool peutContenir(P a,P b,double delta){
    const auto d=volume_brique::moins(b,a);
    for(const auto r:Racines){
        double lo=0.,hi=1.;
        if(intervalle(Arbre[r],a,d,lo,hi,delta+4.e-6))return true;
    }
    return false;
}

struct Compte {unsigned noeuds=0,triangles=0;bool incomplet=false;};
inline constexpr unsigned budgetNoeuds=4096,budgetTriangles=4096;
inline bool dedans(P p,Compte& compte){
    constexpr double marge=volume_brique::marge;
    for(const auto racine:Racines){
        double lo=0.,hi=0.;
        if(!intervalle(Arbre[racine],p,{0,0,0},lo,hi,4.e-6))continue;
        bool interieur=true;
        for(const auto d:{P{3.17,.239,.647},P{.281,4.812,.975},P{.581,.213,3.737}}){
            std::array<double,64> ts{};
            unsigned taille=0;
            const auto parcours=[&](const auto& soi,unsigned r)->bool{
                if(compte.noeuds>=budgetNoeuds){compte.incomplet=true;return false;}
                ++compte.noeuds;
                const auto& n=Arbre[r];
                double lo=-marge,hi=2.;
                if(!intervalle(n,p,d,lo,hi,4.e-6))return true;
                if(!n.quantite)return soi(soi,n.premier)&&soi(soi,n.droite);
                for(unsigned i=n.premier;i<unsigned(n.premier+n.quantite);++i){
                    if(compte.triangles>=budgetTriangles){compte.incomplet=true;return false;}
                    ++compte.triangles;
                    const auto& t=Triangles[i];
                    const auto a=sommet(t[0]);
                    const auto tRay=volume_brique::intersection(p,d,{a,volume_brique::moins(sommet(t[1]),a),volume_brique::moins(sommet(t[2]),a)});
                    if(tRay>-marge&&tRay<marge)return false;
                    if(!(tRay>=marge&&tRay<2.))continue;
                    if(taille==ts.size()){compte.incomplet=true;return false;}
                    ts[taille++]=tRay;
                }
                return true;
            };
            if(!parcours(parcours,racine)){interieur=false;break;}
            std::sort(ts.begin(),ts.begin()+taille);
            const auto fin=std::unique(ts.begin(),ts.begin()+taille,[](double a,double b){return b-a<1.e-7;});
            if((fin-ts.begin())%2==0){interieur=false;break;}
        }
        // Union, jamais XOR sur les trois coquilles : une seule preuve
        // d'intériorité suffit, une paroi sous une autre reste opaque.
        if(interieur)return true;
        if(compte.incomplet)return false;
    }
    return false;
}
}
