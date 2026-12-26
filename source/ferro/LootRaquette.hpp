#pragma once
#include "LootEnVol.hpp"
namespace lootvol {
inline P position(P a,P b,double t){
    return {std::lerp(a.x,b.x,t),std::lerp(a.y,b.y,t),std::lerp(a.z,b.z,t)};
}
inline P proche(P centre,P objet,P demi){
    return {std::clamp(objet.x,centre.x-demi.x,centre.x+demi.x),
            std::clamp(objet.y,centre.y-demi.y,centre.y+demi.y),
            std::clamp(objet.z,centre.z-demi.z,centre.z+demi.z)};
}
// Distance de la sphère au vrai rectangle épais, pas boîte du cercle
// agrandie d’un rayon à chaque axe (les coins doivent rester arrondis).
inline double contactRaquette(P a,P b,P item,P demi){
    auto d2=[&](double t){
        const auto q=proche(position(a,b,t),item,demi);
        const auto x=q.x-item.x,y=q.y-item.y,z=q.z-item.z;
        return x*x+y*y+z*z;
    };
    constexpr double r2=rayonObjet*rayonObjet;
    if(d2(0.)<=r2)return 0.;
    // Filtre AABB : moyen bon marché d'ignorer les prises lointaines.
    const auto tropLoin=[](double a,double b,double c,double h){
        return c<std::min(a,b)-h-rayonObjet||c>std::max(a,b)+h+rayonObjet;
    };
    if(tropLoin(a.x,b.x,item.x,demi.x)||tropLoin(a.y,b.y,item.y,demi.y)||
       tropLoin(a.z,b.z,item.z,demi.z))return std::numeric_limits<double>::infinity();
    // Distance convexe d'un point à une boîte en translation.
    double lo=0.,hi=1.;
    for(int i=0;i<32;++i){
        const auto x=std::lerp(lo,hi,1./3.),y=std::lerp(lo,hi,2./3.);
        if(d2(x)<=d2(y))hi=y;else lo=x;
    }
    const auto f=d2(1.)<d2((lo+hi)*.5)?1.:(lo+hi)*.5;
    if(d2(f)>r2+1.e-10)return std::numeric_limits<double>::infinity();
    lo=0.;hi=f;
    for(int i=0;i<36;++i){
        const auto mid=(lo+hi)*.5;
        if(d2(mid)<=r2+1.e-10)hi=mid;else lo=mid;
    }
    return hi;
}
}
