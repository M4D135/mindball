#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace galerievitree {
// The theme does not consume any draws from the gameplay RNG.
constexpr bool bassin(std::uint64_t index,std::uint64_t graine) {
    return index>=8 && index%11==8u+graine%3u;
}
constexpr bool atelier(std::uint64_t index,std::uint64_t graine) {
    return index>=13 && index%11==2u+((graine/3u)%2u);
}
constexpr bool fantome(std::uint64_t index,std::uint64_t graine) {
    return index>=16 && index%11==5u+((graine/6u)%2u);
}
inline constexpr float retrait=465.f;
struct Pt {float x,y,z;};
enum Element {Vitres,Fond,Traverse,Lisere,Meduse,Bobine,Masselotte,BorneFantome};
struct Objet {Element type;Pt p,t;float nuance;};
inline std::uint32_t hachage(std::uint32_t x){
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; return x^(x>>16);
}
template<class Ajouter> void cellule(bool magnetique,float w,float h,float base,float span,float proche,float loin,
                                   std::uint32_t graine,Ajouter ajouter,bool arcade=false){
    const auto place=[&](Element e,Pt p,Pt t,float n=0.f){
        if(p.z+t.z*.5f>=proche && p.z-t.z*.5f<=loin)ajouter(Objet{e,p,t,n});
    };
    for(int s:{-1,1}){
        const auto x=[&](float d){return s*(w+d);};
        const float milieu=base+span*.5f;
        place(Vitres,{x(3),0,milieu},{2,2*h-12,span});
        place(Fond,{x(retrait+1),0,milieu},{5,2*h,span},0.f);
        place(Fond,{x(retrait*.5f),h+1,milieu},{retrait,4,span},.6f);
        place(Fond,{x(retrait*.5f),-h-1,milieu},{retrait,4,span},1.f);
        for(float bout:{base+4,base+span-4})
            place(Traverse,{x(retrait*.5f),0,bout},{retrait,2*h,8});
        // Opaque mounting only behind the glass and clear of flight.
        for(int dessus:{-1,1}){
            place(Traverse,{x(14),dessus*(h-5),milieu},{22,11,span});
            place(Lisere,{x(27),dessus*(h-11),milieu},{2.5f,3.8f,span},float(dessus==1));
        }
        if(arcade){
            const int n=std::clamp(int(span/1760.f),3,6);
            for(int i=0;i<n;++i){
                const auto v=hachage(graine+std::uint32_t(i)*1597u+(s<0?1721u:9919u));
                const float f=float(v&255u)/255.f;
                const float z=base+(i+.39f+.205f*f)*(span/n);
                if(z-240.f>proche+4470.f)continue;
                const float k=.87f+.18f*f;
                const float hauteur=h*1.52f*k;
                place(BorneFantome,{x(194.f+55.f*f),h-hauteur*.485f-2.f,z},{279.f*k,hauteur,361.f*k},f);
            }
            continue;
        }
        if(magnetique){
            const int n=std::clamp(int(span/1600.f),3,8);
            for(int i=0;i<n;++i){
                const auto v=hachage(graine+std::uint32_t(i)*1597u+(s<0?1721u:9919u));
                const float f=float(v&255u)/255.f;
                const float z=base+(i+.39f+.18f*f)*(span/n);
                if(z-240.f>proche+4700.f)continue;
                const float k=.84f+.22f*f, x0=x(171+73*f);
                place(Bobine,{x0,h*.025f,z},{293*k,400*k,464*k},f);
                place(Masselotte,{x0,h*.025f,z},{293*k,400*k,464*k},f);
            }
            continue;
        }
        const int n=std::clamp(int(span/1050.f),4,12);
        const float intervalle=span/n;
        for(int i=0;i<n;++i){
            const auto v=hachage(graine+std::uint32_t(i)*1597u+(s<0?1721u:9919u));
            const float p=float((v>>8)&255u)/255.f;
            const float z=base+(i+.36f+.27f*p)*intervalle;
            if(z-240.f>proche+5850.f)continue;
            const float taille=.75f+float(v&31u)/70.f;
            const float y=(float((v>>20)&255u)/255.f-.5f)*h*.88f;
            place(Meduse,{x(108+248*p),y,z},{139*taille,202*taille,139*taille},p);
            if(i%3==1 && z-240.f<proche+3600.f)
                place(Meduse,{x(231+142*(1-p)),y+h*.16f,z+244},{76*taille,108*taille,76*taille},1-p);
        }
    }
}

template<class Ajouter> void bassin(float w,float h,float base,float span,float proche,float loin,
                                   std::uint32_t graine,Ajouter ajouter){
    cellule(false,w,h,base,span,proche,loin,graine,ajouter);
}
template<class Sommet> std::vector<Sommet> meduse(){
    // Five rings define a translucent-looking bell without sorting faces.
    constexpr int n=20;
    constexpr float tau=6.28318530718f;
    constexpr std::array<float,5> r{.035f,.25f,.40f,.48f,.456f}, y{-.43f,-.41f,-.32f,-.15f,-.077f};
    std::vector<Sommet> m;
    auto sommet=[](Pt p,Pt normale,float code,float shade){
        return Sommet{{p.x,p.y,p.z,code},{normale.x,normale.y,normale.z,shade}};
    };
    auto bell=[&](int i,int j){
        const float a=tau*j/n;
        const float lobe=1.f+.038f*std::cos(a*8.f)*float(i)*.25f;
        const float u=std::cos(a),v=std::sin(a), f=float(i)*.25f;
        return sommet({u*r[i]*lobe,y[i],v*r[i]*lobe},{u*f,-1.f+.88f*f,v*f},0.f,float(j)/n);
    };
    for(int j=0;j<n;++j)for(int i=0;i<4;++i){
        auto a=bell(i,j),b=bell(i+1,j),c=bell(i,j+1),d=bell(i+1,j+1);
        m.insert(m.end(),{a,b,c,c,b,d});
    }
    for(int j=0;j<n;++j)m.insert(m.end(),{
        sommet({0,-.431f,0},{0,-1,0},0,0),bell(0,j),bell(0,j+1)});
    for(int k=0;k<8;++k){
        const float a=tau*(k+.28f)/8.f, u=std::cos(a),v=std::sin(a);
        auto point=[&](int i,int j){
            const float t=float(i)/7.f, phi=tau*j/3.f;
            const float off=.023f*(1.f-t*.84f), r=.275f+.067f*std::sin(t*5.f+k);
            return sommet({u*r+std::cos(phi)*off,-.11f+t*(.49f+.09f*std::sin(float(k))),
                           v*r+std::sin(t*6.f+k)*.052f+std::sin(phi)*off},
                           {std::cos(phi),.05f,std::sin(phi)},1.f,t);
        };
        for(int i=0;i<7;++i)for(int j=0;j<3;++j){
            const auto a=point(i,j),b=point(i+1,j),c=point(i,j+1),d=point(i+1,j+1);
            m.insert(m.end(),{a,b,c,c,b,d});
        }
    }
    return m;
}
}
