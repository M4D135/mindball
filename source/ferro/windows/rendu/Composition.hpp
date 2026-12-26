#pragma once
#include "essai/trip/ImageTrip.hpp"

namespace tripwin {
// TranseVolume dans Jeu.metal. Les deux passes partagent les mêmes repères.
// La coque du couloir reste plane près des ouvertures, même sans capsule.
struct VolumeCapsule {
    scene::V dose;
    std::array<float,16> sas;
};
static_assert(sizeof(VolumeCapsule)==5*sizeof(scene::V));

inline VolumeCapsule volumeCouloir(const scene::Scene& sc,const fx::Effets& effets,
                                   const trip::Etat& e,bool confort){
    VolumeCapsule volume{};
    const float dose=imagetrip::enTrip(e)?0.f:effets.doseCapsule(confort);
    if(dose>.001f||sc.reflet.pulsation.x>.001f||imagetrip::relief(e)){
        std::vector<std::pair<float,float>> repere;
        repere.reserve(sc.portes.size());
        for(const auto& o:sc.objets)if(o.porte>=0){
            const float z=o.pose.centre.z;
            repere.emplace_back(std::abs(z-sc.vue.oeil.z),z);
        }
        std::sort(repere.begin(),repere.end());
        const auto n=std::min(repere.size(),volume.sas.size());
        for(size_t i=0;i<n;++i)volume.sas[i]=repere[i].second;
        const int variante=fx::Effets::reliefCapsule(effets.capsuleSon,true);
        volume.dose={dose,effets.dureeVision*(1.f-effets.arcade),float(effets.motif+variante),float(n)};
    }
    return volume;
}
}
