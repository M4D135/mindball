#pragma once
#include "GalerieVitree.hpp"

namespace ateliermagnetique {
using galerievitree::Pt;

// Passage at projected error below one pixel in common 1100×690
// view; no switch to a billboard or a different decorative object.
inline bool simplifie(float zProche,float focale,float ecranH,float h){
    if(zProche<2200.f)return false;
    return (3.4f*focale*ecranH)/(2.f*h*zProche)<.72f;
}

template<class Sommet> std::vector<Sommet> maillage(bool mobile,bool loin=false){
    using P=Pt;
    constexpr float tau=6.28318530718f;
    std::vector<Sommet> m;
    auto sommet=[](P p,P n,float code){return Sommet{{p.x,p.y,p.z,code},{n.x,n.y,n.z,0.f}};};
    auto quad=[&](auto a,auto b,auto c,auto d){m.insert(m.end(),{a,b,c,c,b,d});};
    auto boite=[&](P p,P t,float code){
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
    auto tube=[&](auto point,int etapes,int flancs,float code){
        for(int i=0;i<etapes;++i)for(int j=0;j<flancs;++j){
            auto v=[&](int di,int dj){
                const float t=float(i+di)/float(etapes), a=tau*float(j+dj)/flancs;
                const auto [p,n]=point(t,std::cos(a),std::sin(a));return sommet(p,n,code);
            };
            quad(v(0,0),v(1,0),v(0,1),v(1,1));
        }
    };
    auto anneau=[&](float x,float r,float k,float code){
        tube([&](float t,float u,float v){
            const float a=t*tau,c=std::cos(a),s=std::sin(a);
            return std::pair{P{x+k*u,(r+k*v)*c,(r+k*v)*s},P{u,v*c,v*s}};
        },loin?12:20,loin?4:5,code);
    };
    if(mobile){
        // Solid pivot, two keyed levers and iron counterweights, not sprites.
        boite({0,0,0},{.58f,.096f,.09f},0.f);
        for(int s:{-1,1}){
            boite({.06f,s*.18f,0},{.13f,.24f,.069f},0.f);
            boite({.06f,s*.315f,0},{.27f,.115f,.179f},0.f);
            boite({-.079f,s*.315f,0},{.012f,.026f,.106f},3.f);
        }
        anneau(0,.071f,.021f,2.f);
        return m;
    }
    for(int s:{-1,1}){
        boite({.135f,s*.35f,0},{.36f,.044f,.53f},0.f);
        boite({.213f,0,s*.269f},{.16f,.74f,.042f},0.f);
        // Framed ceramic terminals, separated from conductive surfaces.
        tube([&](float t,float u,float v){
            const float xx=-.116f+.233f*t;
            // Each ceramic skirt is a continuous shed over an insulated
            // core, with a steep drip edge and a longer taper underneath.
            const float phase=t*5.f-std::floor(t*5.f);
            const float bord=std::clamp(std::min(phase*6.f,(1.f-phase)*1.45f),0.f,1.f);
            const float r=.017f+.020f*bord;
            const float pente=phase<.146f?-.52f:.19f;
            return std::pair{P{xx,s*.296f+u*r,.158f+v*r},P{pente,u,v}};
        },loin?15:25,loin?6:8,2.f);
        // Dark steel clamps at both ends of each porcelain core.
        for(int k:{-1,1})boite({k*.121f,s*.296f,.158f},{.025f,.045f,.045f},0.f);
        anneau(s*.226f,.196f,.026f,0.f);
        anneau(s*.253f,.193f,.012f,2.f);
    }
    // Continuous segmented copper ribbon, curving in three dimensions.
    tube([&](float t,float u,float v){
        const float a=t*tau*6,c=std::cos(a),s=std::sin(a),r=.192f+.024f*v;
        return std::pair{P{-.20f+.42f*t+.024f*u,r*c,r*s},P{u,v*c,v*s}};
    },loin?60:120,loin?4:6,1.f);
    // Sleeved supply cable drops into the rear terminal (behind the coil).
    tube([&](float t,float u,float v){
        const float x=.20f+.105f*t, y=-.296f+.356f*t*t,z=.158f+.185f*t;
        return std::pair{P{x+.018f*u,y+.019f*v,z-.026f*v*t},P{u,v,-.7f*v*t}};
    },loin?8:18,loin?4:5,4.f);
    return m;
}
}
