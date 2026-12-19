#pragma once
#include "Scene.hpp"
#include <numbers>

namespace ramuresas {
struct Filaments { std::array<scene::Pose,18> poses; size_t nombre=0; };
inline Filaments construire(const scene::Scene& s,const fx::Effets& e,bool confort){
    Filaments f{};
    if(e.capsuleSon!=ERicocheyPowerUpKind::RealiteRouge||e.doseCapsule(confort)<=.05f)return f;
    const scene::Dessin* sas=nullptr;
    for(const auto& o:s.objets)
        if(o.porte>=0&&s.portes[o.porte].cle%1000==1&&s.portes[o.porte].trous.Num()==1&&
            o.pose.centre.z-s.vue.oeil.z>=450.f&&o.pose.centre.z-s.vue.oeil.z<=2200.f&&
            (!sas||sas->pose.centre.z>o.pose.centre.z))sas=&o;
    if(!sas)return f;
    const auto& p=s.portes[sas->porte];
    const auto& h=p.trous[0];
    const auto z=sas->pose.centre.z;
    const float d=z-s.vue.oeil.z;
    const float dose=e.doseCapsule(confort)*fx::Effets::lisse((d-450.f)/225.f)*
        fx::Effets::lisse((2200.f-d)/550.f)*sas->pose.teinte.w;
    if(dose<.015f||h.Width<240.f||h.Height<220.f||p.epaisseur<40.f)return f;

    // Dix nœuds de lumière irréguliers : tronc, paires de branches
    // et croisillon au sommet, décalés vers l'épaule gauche du passage.
    // Les profondeurs inégales donnent du volume sans sculpture solide.
    struct N {float x,y,z;};
    constexpr N noeuds[]={{-.21f,-.21f,.31f},{-.21f,-.09f,.38f},{-.35f,-.05f,.24f},
        {-.08f,-.015f,.58f},{-.22f,.035f,.46f},{-.36f,.105f,.36f},{-.08f,.116f,.64f},
        {-.225f,.147f,.60f},{-.285f,.210f,.67f},{-.17f,.244f,.74f}};
    constexpr std::array<std::array<unsigned,2>,15> liens{{
        {0,1},{1,2},{1,3},{1,4},{2,5},{3,6},{2,4},{3,4},{4,5},{4,6},
        {4,7},{5,7},{6,7},{7,8},{7,9}
    }};
    const float cote=std::min({h.Width,h.Height,440.f});
    const auto xy=[&](auto n){
        return FVector2D(h.X,h.Y)+FVector2D(n.x*cote,n.y*cote).GetRotated(h.Rotation);
    };
    for(const auto& [a,b]:liens){
        const auto q=xy(noeuds[a]),r=xy(noeuds[b]);
        for(const auto& x:{q,r,(q+r)*.5})
            if(std::abs(x.X)>p.largeur-10.f||std::abs(x.Y)>p.hauteur-10.f||
                !FRicocheyLevelPack::OpeningAdmits(h,x,10.f))return {};
        const auto v=(r-q),c=(q+r)*.5;
        const float dz=(noeuds[b].z-noeuds[a].z)*p.epaisseur;
        const float l=float(std::hypot(v.Size(),double(dz)));
        auto& trait=f.poses[f.nombre++];
        trait.centre={float(c.X),float(-c.Y),z+(noeuds[a].z+noeuds[b].z)*p.epaisseur*.5f,float(scene::Ligne)};
        trait.taille={l+.75f,a==0||a==4?2.45f:1.55f,1.9f,0};
        trait.angles.y=float(-std::atan2(dz,v.Size())*(180./std::numbers::pi));
        trait.angles.z=float(-std::atan2(v.Y,v.X)*(180./std::numbers::pi));
        trait.teinte={.62f,.35f,.18f,dose*(a==0||a==4?.235f:.157f)};
    }
    return f;
}
}
