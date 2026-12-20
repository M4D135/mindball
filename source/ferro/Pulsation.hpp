#pragma once
#include "Scene.hpp"
#include "Son.hpp"

// Ne lit que la dernière trame terminée. Les marqueurs de la file en
// préparation ne doivent pas annoncer la prochaine phrase à l'écran.
namespace musique {
struct Pulsation {
    scene::V niveau{};
    scene::V suivre(const son::PhaseMusicale& son,float dt,bool actif){
        if(!actif||!son.audible||!son.couches)return niveau={};
        const float pas=std::clamp(dt,0.f,1.f/30.f);
        const auto filtre=[&](float& x,float cible,float taux){
            x=std::lerp(x,cible,1.f-std::exp(-pas*taux));
        };
        // Attaque courte, extinction plus lente. Aucun saut lumineux au
        // passage d'une croche. Les trois dernières voies sont superposables.
        const float energie=4.f*son.basses/(1.f+3.f*son.basses);
        filtre(niveau.x,energie,energie>niveau.x?13.f:5.5f);
        filtre(niveau.y,(son.couches&2)?1.f:0.f,4.f);
        filtre(niveau.z,(son.couches&4)?1.f:0.f,4.f);
        filtre(niveau.w,(son.couches&8)?1.f:0.f,4.f);
        return niveau;
    }
};
}
