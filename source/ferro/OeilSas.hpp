#pragma once
#include "Scene.hpp"
#include <numbers>

namespace oeilsas {
inline constexpr size_t Maximum=20;
// Volige optique : deux bords de réfraction supérieur/inférieur et une
// pupille en quatre éclats. Pas de dalle ni de contour sur la porte.
struct Motif { std::array<scene::Pose,Maximum> traits; size_t nombre=0; };
inline bool active(const fx::Effets& e,bool confort){
    return e.capsuleSon==ERicocheyPowerUpKind::RealiteBleue&&e.doseCapsule(confort)>.05f;
}
inline Motif construire(const scene::Scene& s,const fx::Effets& e,bool confort){
    Motif m{};
    if(!active(e,confort))return m;
    const scene::Dessin* sas=nullptr;
    for(const auto& o:s.objets)
        if(o.porte>=0&&o.pose.centre.z-s.vue.oeil.z>=450.f&&
            o.pose.centre.z-s.vue.oeil.z<=2100.f&&s.portes[o.porte].trous.Num()==1&&
            (!sas||sas->pose.centre.z>o.pose.centre.z))sas=&o;
    if(!sas)return m;
    const auto& porte=s.portes[sas->porte];
    const auto& h=porte.trous[0];
    const auto z=sas->pose.centre.z;
    const float d=z-s.vue.oeil.z;
    const float age=(1.f-e.arcade)*e.dureeVision;
    const float enveloppe=e.doseCapsule(confort)*fx::Effets::lisse((d-450.f)/220.f)*
        fx::Effets::lisse((2100.f-d)/470.f)*(.92f+.08f*std::sin(age*2.35f));
    const float amplitude=.22f*enveloppe*sas->pose.teinte.w;
    if(amplitude<.003f)return m;

    // Toutes les pièces doivent tenir avec marge dans l'ouverture
    // physique calculée, y compris si elle glisse ou tourne. On ne
    // plaque jamais le symbole sur une cloison ni sur le pare-brise.
    const float largeur=std::min(103.f,h.Width*.23f);
    const float demiHauteur=std::min(27.f,h.Height*.085f);
    const float hauteur=std::min(70.f,h.Height*.19f);
    if(largeur<43.f||demiHauteur<11.f||porte.epaisseur<40.f)return m;
    auto relatif=[&](float x,float y){return FVector2D(h.X,h.Y)+FVector2D(x,y).GetRotated(h.Rotation);};
    for(float x:{-largeur,0.f,largeur})for(float y:{hauteur-demiHauteur,hauteur+demiHauteur}){
        const auto p=relatif(x,y);
        if(std::abs(p.X)>porte.largeur-10.f||std::abs(p.Y)>porte.hauteur-10.f||
            !FRicocheyLevelPack::OpeningAdmits(h,p,9.f))return m;
    }
    const auto tracer=[&](FVector2D a,FVector2D b,float profondeur,float force,float ep){
        const auto delta=b-a;
        auto& p=m.traits[m.nombre++];
        p.centre={float((a.X+b.X)*.5),float(-(a.Y+b.Y)*.5),z+profondeur,float(scene::Ligne)};
        p.taille={float(delta.Size())+.7f,ep,2.4f,0};
        p.angles.z=float(-std::atan2(delta.Y,delta.X)*(180./std::numbers::pi));
        // Bleu ardoise et vert minéral, pas de lueur blanche/stroboscope.
        p.teinte={.19f,.43f,.48f,amplitude*force};
    };
    for(int k=0;k<8;++k){
        const float u=float(k)/8.f,v=float(k+1)/8.f;
        const float x=-largeur+2*largeur*u,x2=-largeur+2*largeur*v;
        const float arc=std::sin(std::numbers::pi_v<float>*u),arc2=std::sin(std::numbers::pi_v<float>*v);
        const float phase=(arc+arc2)*.5f;
        const float retrait=porte.epaisseur*(.23f+.28f*phase);
        tracer(relatif(x,hauteur+arc*demiHauteur),relatif(x2,hauteur+arc2*demiHauteur),retrait,1.f,2.9f);
        tracer(relatif(x,hauteur-arc*demiHauteur*.77f),relatif(x2,hauteur-arc2*demiHauteur*.77f),retrait+7.f,.66f,2.1f);
    }
    const float j=demiHauteur*.46f;
    const FVector2D iris[]={relatif(-j*.69f,hauteur),relatif(0,hauteur+j),
        relatif(j*.69f,hauteur),relatif(0,hauteur-j)};
    for(int i=0;i<4;++i)
        tracer(iris[i],iris[(i+1)%4],porte.epaisseur*.71f,.72f,2.f);
    return m;
}
}
