#pragma once
#include "LootEnVol.hpp"
#include <array>

namespace vitrinedemo {
// Composition éditoriale de la Démo uniquement. Coordonnées communes aux
// formats paysage, 4:3 et portrait. Le pilote ordinaire doit les atteindre
// avec la bille, sans aide de trajectoire, ni événement préprogrammé.
struct Capsule { int section; const char* nom; const char* genre; float x,y,z; };
inline constexpr std::array<Capsule,3> capsules{{
    {5,"demo-vitrine-voile","fog",26.104f,-51.682f,4846.924f},
    {8,"demo-vitrine-prisme","x2",-8.140f,-116.396f,2730.051f},
    {11,"demo-vitrine-rouge","realite-rouge",175.505f,-6.877f,2985.723f},
}};
inline void ajouter(FRicocheyStageData& stage,int section){
    for(const auto& repere:capsules){
        if(repere.section!=section)continue;
        // Même marge longitudinale des portes, bords et obstacles que
        // l'Infini. Ce point fabriqué reste dans le plus étroit des trois
        // tunnels testés (pas de changement de XY selon le format).
        if(!lootvol::emplacementLibre(stage,{0,0,repere.z}))continue;
        FRicocheyPowerUpData objet;
        objet.Id=repere.nom;objet.Kind=repere.genre;
        objet.X=repere.x;objet.Y=repere.y;objet.Z=repere.z;
        stage.PowerUps.Add(objet);
    }
}
}
