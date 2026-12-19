#pragma once
#include "GalerieVitree.hpp"
#include <utility>
namespace arcadefantome {
using galerievitree::Pt;
template<class S> std::vector<S> vitrine() {
    // All coordinates normalized before the scene's per-instance scale;
    // a cabinet is one draw with material identifications per face.
    std::vector<S> r;
    auto sommet=[](Pt p,Pt n,float code,float u=0.f,float v=0.f){
        return S{{p.x,p.y,p.z,code+u*.48f},{n.x,n.y,n.z,v}};
    };
    auto quad=[&](auto a,auto b,auto c,auto d){r.insert(r.end(),{a,b,c,c,b,d});};
    auto boite=[&](Pt p,Pt t,float code){
        const float a[]{p.x,p.y,p.z}, b[]{t.x/2,t.y/2,t.z/2};
        for(int axe=0;axe<3;++axe)for(int signe:{-1,1}){
            const int u=(axe+1)%3,v=(axe+2)%3;
            auto coin=[&](int i,int j){
                float q[]{a[0],a[1],a[2]},n[]{0,0,0};
                q[axe]+=signe*b[axe];q[u]+=i*b[u];q[v]+=j*b[v];n[axe]=float(signe);
                return sommet({q[0],q[1],q[2]},{n[0],n[1],n[2]},code);
            };
            quad(coin(-1,-signe),coin(1,-signe),coin(-1,signe),coin(1,signe));
        }
    };
    boite({.075f,0,0},{.60f,.91f,.86f},0.f); // dark heavy cabinet shell
    boite({-.014f,.34f,0},{.50f,.225f,.90f},0.f);
    boite({-.265f,.35f,0},{.052f,.13f,.61f},0.f); // locked service door
    for(int i=-2;i<=2;++i)boite({-.296f,.349f,i*.093f},{.012f,.026f,.069f},4.f);
    boite({-.04f,.46f,0},{.66f,.05f,1.f},0.f);
    boite({-.28f,.14f,0},{.30f,.065f,.83f},1.f); // full 3D control shelf
    boite({-.43f,.145f,0},{.021f,.034f,.78f},3.f);
    boite({-.362f,.063f,-.163f},{.054f,.115f,.047f},1.f);
    boite({-.362f,.013f,-.163f},{.073f,.032f,.070f},3.f);
    for(float z:{.05f,.148f,.248f})boite({-.328f,.096f,z},{.061f,.033f,.054f},3.f);
    // Recessed fascia; opaque bezel conceals the joins of the curved tube.
    for(float signe:{-1.f,1.f})boite({-.237f,-.145f,signe*.383f},{.068f,.46f,.094f},1.f);
    for(float cote:{-.364f,.071f})boite({-.237f,cote,0},{.068f,.053f,.69f},1.f);
    boite({-.228f,-.415f,0},{.070f,.082f,.843f},3.f); // backlit marquee
    auto tube=[&](int u,int v){
        const float a=float(u)/12.f,b=float(v)/8.f,A=2.f*a-1.f,B=2.f*b-1.f;
        const float souple=.083f*(A*A+.78f*B*B);
        return sommet({-.329f+souple,-.145f+.207f*B,.337f*A},{-1.f,.31f*B,.37f*A},2.f,a,b);
    };
    for(int u=0;u<12;++u)for(int v=0;v<8;++v)quad(tube(u,v),tube(u+1,v),tube(u,v+1),tube(u+1,v+1));
    return r;
}
}
