#pragma once
#include "../OptiquePassage.hpp"
#include "../OptiqueBilles.hpp"

namespace win {
struct Refraction {
    scene::V profil{},signature{};
    std::array<scene::V,optiquebilles::maximum> billes{};
    std::array<scene::V,2> cadres{};
    optiquepassage::Rectangles sas{};
};
static_assert(sizeof(Refraction)==14*sizeof(scene::V));

inline Refraction refraction(const scene::Scene& plan,const Partie& jeu,const fx::Effets& e,bool confort,bool forte=true){
    Refraction r{};
    const float dose=e.doseCapsule(confort);
    if(dose<=.001f)return r;
    const auto& c=plan.vue;
    if(c.monde.y<=0.f||c.projection.x<=0.f||c.projection.y<=0.f)return r;
    const auto masques=optiquebilles::construire(plan);
    using Type=ERicocheyPowerUpKind;
    const int variante=forte?(e.capsuleSon==Type::Glue?8:e.capsuleSon==Type::Fog?16:0):0;
    r.profil={dose,float(jeu.temps()),float(e.motif+variante),float(masques.nombre)};
    r.signature={e.signatureVision.x,e.signatureVision.y,e.signatureVision.z,e.signatureVision.w};
    r.billes=masques.zones;
    r.sas=optiquepassage::construire(plan);
    const auto& simulation=jeu.etat();
    const float a=jeu.demiRaquette();
    const float d=float(simulation.Travel)+FRicocheyOriginalArtSpec::PaddleDepth-c.oeil.z;
    if(d>2.f){
        const float h=.5f*c.projection.z/(c.monde.y*d),l=h*c.projection.y/c.projection.x;
        const auto projeter=[&](FVector2D p){
            const auto x=float(p.X)*std::max(40.f,c.monde.x-a);
            const auto y=-float(p.Y)*std::max(40.f,c.monde.y-a);
#ifdef RICOCHEY_VOYAGE_VIRAGE
            constexpr float profondeur=FRicocheyOriginalArtSpec::PaddleDepth;
            const float z=float(simulation.Travel)+profondeur;
            if(optiquevirage::actif(c,z+profondeur*.5f))
                return optiquevirage::raquette(c,x,y,a,z);
#endif
            return scene::V{.5f+(x-c.oeil.x)*l,.5f+(y-c.oeil.y)*h,a*l,a*h};
        };
        r.cadres[0]=projeter(simulation.Paddle);
        if(simulation.bTwinActive)r.cadres[1]=projeter(simulation.TwinPaddle);
    }
    return r;
}
}
