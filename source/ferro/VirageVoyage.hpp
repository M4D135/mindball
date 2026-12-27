#pragma once
#include "TrajetCouloir.hpp"

// La zone sans cloisons entre l01_g01 et l01_g02 est assez longue pour
// deux arcs tangents. S est toujours une longueur parcourue en cm.
// Les deux plans de porte, ainsi que leurs tests de collision, restent droits.
namespace viragevoyage {
using trajet_couloir::V;
using trajet_couloir::Repere;
constexpr double rayon=4800., demi=800., longueur=2.*demi;
constexpr double lateral=.63; // 0.52 + 500 x 0.00022, indépendant du turbo
inline V centre(double s,double r=rayon){
    return {r*(1.-std::cos(s/r)),0.,r*std::sin(s/r)};
}
inline Repere pose(double s,double r=rayon,double arc=demi){
    const double longueur=2.*arc;
    const double u=std::clamp(std::min(s,longueur-s),0.,arc);
    const auto a=u/r;
    const auto c=s<=arc?centre(u,r):centre(arc,r)*2.-centre(u,r);
    return {c+V{0.,0.,s-std::clamp(s,0.,longueur)},
            {std::cos(a),0.,-std::sin(a)},{0.,1.,0.},{std::sin(a),0.,std::cos(a)}};
}
// Inverse exact sur les deux arcs et leurs prolongements. La séparation
// médiane est le plan NORMAL à la tangente, pas un plan Z constant.
inline double abscisse(V p){
    const auto m=pose(demi);
    const bool suite=(p-m.centre).dot(m.avant)>0.;
    if(suite)p=m.centre*2.-p;
    const double s=p.z<=0.?p.z:rayon*std::atan2(p.z,rayon-p.x);
    return suite?longueur-s:s;
}
struct Vol {
    V position,vitesse;
    int axes=0;
};
// Les deux parois latérales sont des portions de cylindres. Intersection
// de la droite monde avec chaque portion, y compris un contact rasant
// dont les deux extrémités du pas sont à l'intérieur. Le sol est plan.
inline Vol avancer(V p,V v,double dt,double w,double h){
    int axes=0;
    const auto m=pose(demi);
    const auto fin=m.centre*2.;
    // À 120 Hz le déplacement est inférieur au diamètre de la bille.
    // Deux contacts peuvent coïncider à l'arête sol/paroi.
    for(int n=0;n<4&&dt>0.;++n){
        auto temps=dt;
        V normale{};
        int axe=0;
        auto essayer=[&](double t,V normaleInterieure,int k){
            if(t>=-1e-9&&t<=temps&&v.dot(normaleInterieure)<-1e-8){
                temps=std::max(0.,t);normale=normaleInterieure;axe=k;
            }
        };
        if(v.y!=0.)essayer((std::copysign(h,v.y)-p.y)/v.y,{0.,v.y>0.?-1.:1.,0.},2);
        for(const double signe:{-1.,1.}){
            if(v.x!=0.){
                const auto t0=(signe*w-p.x)/v.x,t1=(fin.x+signe*w-p.x)/v.x;
                if(p.z+v.z*t0<=0.)essayer(t0,{-signe,0.,0.},1);
                if(p.z+v.z*t1>=fin.z)essayer(t1,{-signe,0.,0.},1);
            }
            const auto a=v.x*v.x+v.z*v.z;
            if(a==0.)continue;
            for(bool suite:{false,true}){
                const V origine=suite?fin-V{rayon,0,0}:V{rayon,0,0};
                const double r=rayon+(suite?signe:-signe)*w;
                const auto delta=p-origine;
                const auto b=delta.x*v.x+delta.z*v.z;
                const auto d=b*b-a*(delta.x*delta.x+delta.z*delta.z-r*r);
                if(d<=0.)continue;
                const double sens=suite?signe:-signe;
                const double t=(-b+sens*std::sqrt(d))/a;
                if(t< -1e-9||t>temps)continue;
                const auto q=p+v*t;
                if(q.z<0.||q.z>fin.z||((q-m.centre).dot(m.avant)>0.)!=suite)continue;
                essayer(t,V{q.x-origine.x,0.,q.z-origine.z}*(-sens/r),1);
            }
        }
        p=p+v*temps;
        if(!axe)break;
        dt-=temps;
        v=v-normale*(2.*v.dot(normale));axes|=axe;
    }
    return {p,v,axes};
}
}
