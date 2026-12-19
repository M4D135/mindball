#pragma once
#include "Scene.hpp"

struct Sommet {scene::V p,n;};
static std::vector<Sommet> cube(){
    std::vector<Sommet> m;
    for(int axe=0;axe<3;++axe) for(float s:{-1.f,1.f})for(int i:{0,1,2,0,2,3}){
        float p[3]{},n[3]{};
        p[axe]=.5f*s;n[axe]=s;
        p[(axe+1)%3]=(i==1||i==2)?.5f:-.5f; p[(axe+2)%3]=(i>=2)?.5f:-.5f;
        m.push_back({{p[0],p[1],p[2]},{n[0],n[1],n[2]}});
    }
    return m;
}
// Deux silhouettes originales lues à distance : gélule et comprimé
// biseauté. Le format de sommet existant porte le marquage de la surface.
static std::vector<Sommet> pilule(bool capsule){
    struct Anneau{float axe,rayon,nAxial,nRadial;};
    std::vector<Anneau> profil;
    if(capsule){
        for(int demi:{-1,1})for(int r=0;r<=6;++r){
            const float angle=PI*.5f*(float(r)/6.f+(demi<0?-1.f:0.f));
            const float t=std::sin(angle),u=std::cos(angle);
            profil.push_back({demi*.255f+.245f*t,.245f*std::max(0.f,u),t,u});
        }
    }else{
        profil={{-.171f,0,-1,0},{-.171f,.376f,-1,0},{-.128f,.48f,-.63f,.7766f},
                {.128f,.48f,.63f,.7766f},{.171f,.376f,1,0},{.171f,0,1,0}};
    }
    constexpr int faces=28;
    auto sommet=[&](size_t r,int i){
        const auto a=profil[r];
        const float g=i*(2.f*PI/faces),c=std::cos(g),s=std::sin(g);
        const float x=a.rayon*c,z=a.rayon*s,nx=a.nRadial*c,nz=a.nRadial*s;
        if(capsule)return Sommet{{x,a.axe,z,a.axe},{nx,a.nAxial,nz,x}};
        return Sommet{{x,z,a.axe,x},{nx,nz,a.nAxial,z}};
    };
    std::vector<Sommet> mesh;mesh.reserve((profil.size()-1)*faces*6);
    for(size_t r=0;r+1<profil.size();++r)for(int i=0;i<faces;++i){
        const auto a=sommet(r,i),b=sommet(r,i+1),c=sommet(r+1,i+1),d=sommet(r+1,i);
        mesh.insert(mesh.end(),{a,b,c,a,c,d});
    }
    return mesh;
}
