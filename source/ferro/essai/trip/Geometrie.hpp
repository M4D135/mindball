#pragma once
#include <cmath>
#include <vector>
namespace jeutrip {
// Cube aux arêtes usinées. Chaque face parcourt le même quadrillage
// que sa voisine : les positions et les normales coïncident à la jointure.
template<class Sommet> std::vector<Sommet> blocBiseaute(){
    constexpr float r=.068f,plat=.5f-r;
    constexpr float grille[]={-.5f,-plat-.027f,-plat,plat,plat+.027f,.5f};
    std::vector<Sommet> m;m.reserve(900);
    for(int axe=0;axe<3;++axe)for(float signe:{-1.f,1.f}){
        auto point=[&](int a,int b){
            float v[3]{},p[3]{},n[3]{};
            v[axe]=.5f*signe;v[(axe+1)%3]=grille[a];v[(axe+2)%3]=grille[b];
            float norme=0;
            for(int i=0;i<3;i++){
                p[i]=v[i]<-plat?-plat:v[i]>plat?plat:v[i];
                n[i]=v[i]-p[i];norme+=n[i]*n[i];
            }
            norme=std::sqrt(norme);
            for(int i=0;i<3;i++){n[i]/=norme;p[i]+=r*n[i];}
            return Sommet{{p[0],p[1],p[2]},{n[0],n[1],n[2]}};
        };
        for(int i=0;i<5;i++)for(int j=0;j<5;j++){
            const auto a=point(i,j),b=point(i+1,j),c=point(i+1,j+1),d=point(i,j+1);
            if(signe>0.f)m.insert(m.end(),{a,b,c,a,c,d});
            else m.insert(m.end(),{a,c,b,a,d,c});
        }
    }
    return m;
}
}
