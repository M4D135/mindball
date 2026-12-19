#pragma once
#include "VolumeCouloir.hpp"
#include <optional>
#include <span>

// Oracle CPU du banc: géométrie effectivement tessellée par volumecouloir,
// pas le tube analytique infini ni le collider des parties livrées.
namespace billemonde {
using V=volumecouloir::Point;
using volumecouloir::dot;
using volumecouloir::croix;
struct Triangle {V a,b,c;};
struct Impact {double t; V centre,point,normale;};
template<class F> void racines(double a,double b,double c,F f){
    if(a<=1e-20)return;
    const auto d=b*b-a*c;
    if(d<0.)return;
    const auto r=std::sqrt(d);
    // Quadratique dans la convention a*t^2+2*b*t+c.
    const auto stable=-b-std::copysign(r,b);
    if(stable==0.){f(-b/a);return;}
    f(stable/a);f(c/stable);
}
inline std::optional<Impact> balayer(V a,V b,double r,std::span<const Triangle> mesh){
    std::optional<Impact> contact;
    const V d=b-a;
    if(!std::isfinite(r)||r<=0.||dot(d,d)<=1e-20)return {};
    const auto retirer=[&](double u,V point){
        // Ne pas comptabiliser la même surface lorsque la bille s'en
        // éloigne au pas qui suit l'impact, ni un simple contact tangent.
        if(u<0.||u>1.||(contact&&u>=contact->t))return;
        const auto centre=a+d*u;
        const auto n=(centre-point)*(1./r);
        if(dot(d,n)>=-1e-9)return;
        contact=Impact{u,centre,point,n};
    };
    for(const auto& tri:mesh){
        const V p[]{tri.a,tri.b,tri.c};
        const auto normal=croix(p[1]-p[0],p[2]-p[0]);
        const auto aire=dot(normal,normal);
        if(aire<1e-16)continue;
        // Élagage sans approximation de la géométrie finale.
        const auto exclu=[&](auto coord){
            const auto v=coord(a),w=coord(b);
            return std::max(v,w)+r<std::min({coord(p[0]),coord(p[1]),coord(p[2])})||
                   std::min(v,w)-r>std::max({coord(p[0]),coord(p[1]),coord(p[2])});
        };
        if(exclu([](V v){return v.x;})||exclu([](V v){return v.y;})||exclu([](V v){return v.z;}))continue;
        const auto n=normal*(1./std::sqrt(aire));
        const auto v=dot(d,n);
        if(std::abs(v)>1e-12)for(double signe:{-1.,1.}){
            const double u=(signe*r-dot(a-p[0],n))/v;
            if(u<0.||u>1.||(contact&&u>=contact->t))continue;
            const auto q=a+d*u-n*(signe*r);
            bool face=true;
            for(int j=0;j<3;++j)face&=dot(croix(p[(j+1)%3]-p[j],q-p[j]),n)>=-1e-7;
            if(face)retirer(u,q);
        }
        for(int j=0;j<3;++j){
            const auto f=a-p[j],e=p[(j+1)%3]-p[j];
            const auto e2=dot(e,e);
            if(e2>1e-20){
                const auto f1=f-e*(dot(f,e)/e2),d1=d-e*(dot(d,e)/e2);
                racines(dot(d1,d1),dot(f1,d1),dot(f1,f1)-r*r,[&](double u){
                    const auto projection=dot(f+d*u,e)/e2;
                    if(projection>0.&&projection<1.)retirer(u,p[j]+e*projection);
                });
            }
            racines(dot(d,d),dot(f,d),dot(f,f)-r*r,[&](double u){retirer(u,p[j]);});
        }
    }
    return contact;
}
template<class S> void ajouter(std::vector<Triangle>& dest,const std::vector<S>& sommets){
    const auto p=[](const S& s){return V{s.p[0],s.p[1],s.p[2]};};
    for(size_t i=0;i+2<sommets.size();i+=3)
        dest.push_back({p(sommets[i]),p(sommets[i+1]),p(sommets[i+2])});
}
}
