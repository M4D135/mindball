#pragma once
#include "OptiqueVirage.hpp"

// Même tampon pour Composition.metal, sa traduction Direct3D et le garde-fou.
namespace optiquebilles { constexpr unsigned maximum=6; }
namespace optiqueecran {
using Rectangles=std::array<scene::V,4>;
struct Reglage {
    scene::V base,onde,bonus;
    std::array<scene::V,optiquebilles::maximum> billes;
    std::array<scene::V,2> cadres;
    Rectangles sas;
};
struct Entree {
    scene::V onde, optique, raquettes;
    float trajet, demi, temps, tempo, mesure, dose, variante;
    unsigned limite;
    int lumiere;
    bool confort, visible, active, jumelle;
};
static_assert(sizeof(Entree)==96 && offsetof(Entree, confort)==84);
static_assert(sizeof(Reglage)==240 && offsetof(Reglage, sas)==176);
static_assert(sizeof(scene::Dessin)==160 && offsetof(scene::Dessin,forme)==144);
static_assert(scene::Chrome==4 && FRicocheyOriginalArtSpec::PaddleDepth==.6f);
extern "C" void ferro_optique_ecran(const optiquevirage::Vue&,const Entree&,const scene::Dessin*,size_t,Reglage&);
extern "C" void ferro_optique_porte(const optiquevirage::Vue&,const float (&)[7],Rectangles&,unsigned&);

inline Reglage construire(const scene::Scene& s,const Partie& partie,const fx::Effets& effets,
                          bool confort, float tempo, float mesure, scene::V onde, scene::V optique,
                          bool visible=true, unsigned limite=optiquebilles::maximum, bool refraction=true){
    const auto& theme=partie.stage().Theme.Light;
    const int lumiere=partie.arcade()?3:partie.departClair()||theme=="bright"?1:theme=="dark"?2:0;
#ifdef RICOCHEY_TRIP
    if(imagetrip::enTrip(trip::courant()))visible=false;
#endif
    const auto vue=optiquevirage::vue(s.vue);
    const auto& e=partie.etat();
    const auto& p=e.Paddle;
    const auto& q=e.bTwinActive?e.TwinPaddle:p;
    const Entree entree{onde,optique,{float(p.X),float(p.Y),float(q.X),float(q.Y)},
        float(e.Travel),partie.demiRaquette(),partie.temps(),tempo,mesure,
        refraction?effets.doseCapsule(confort):0.f,float(fx::Effets::varianteOptique(effets.capsuleSon)),
        limite,lumiere,confort,visible,effets.capsuleActive(),e.bTwinActive};
    Reglage r{};
    ferro_optique_ecran(vue,entree,s.objets.data(),s.objets.size(),r);
    unsigned n=0;
    if(r.base.w>.001f)for(const auto& o:s.objets)if(o.porte>=0){
        const auto& g=s.portes[o.porte];
        for(const auto& h:g.trous){
            const float trou[]={h.X,h.Y,h.Width,h.Height,h.Rotation,o.pose.centre.z,g.epaisseur};
            ferro_optique_porte(vue,trou,r.sas,n);
        }
    }
    return r;
}
}
