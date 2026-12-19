#pragma once
#include "LootEnVol.hpp"
#include <array>

namespace vitrinedemo {
// Un décor éditorial choisi lorsque la Démo démarre. Les positions restent
// fixes dans le tunnel : pas d’objet qui suit la bille ou change au resize.
struct Capsule { int section; const char* nom; const char* genre; float x,y,z; };
inline constexpr std::array<Capsule,3> capsules{{
    {5,"demo-vitrine-voile","fog",26.104f,-51.682f,4846.924f},
    {8,"demo-vitrine-prisme","x2",-8.140f,-116.396f,2730.051f},
    {11,"demo-vitrine-rouge","realite-rouge",175.505f,-6.877f,2985.723f},
}};
struct Position {float x,y,z;};
struct Coupe {int demiLargeur; std::array<Position,capsules.size()> positions;};
// Largeurs physiques discrètes du couloir, en cm, pas des dimensions écran
// codées en dur. Une même largeur de simulation donne la même composition.
inline constexpr std::array<Coupe,5> cadrages{{
    {403, {{{-52.441f,95.917f,6160.375f},{45.047f,-125.927f,5852.868f},{-54.572f,41.801f,2542.888f}}}},
    {407, {{{-78.218f,-139.754f,5898.708f},{-93.482f,-121.663f,7793.125f},{208.944f,82.075f,5571.312f}}}},
    {414, {{{142.794f,-155.846f,5922.879f},{-152.659f,-157.747f,6059.703f},{207.300f,12.121f,4636.559f}}}},
    {422, {{{-182.756f,-125.147f,3128.785f},{-174.477f,84.522f,4079.611f},{-208.488f,-53.560f,2680.736f}}}},
    {427, {{{-209.495f,-56.440f,6704.583f},{182.557f,-99.532f,5886.474f},{-188.258f,25.735f,2330.826f}}}},
}};
inline std::array<Capsule,capsules.size()> composition(int demiLargeur){
    auto plan=capsules;
    for(const auto& cadre:cadrages)if(demiLargeur==cadre.demiLargeur){
        for(std::size_t k=0;k<plan.size();++k){
            plan[k].x=cadre.positions[k].x;plan[k].y=cadre.positions[k].y;plan[k].z=cadre.positions[k].z;
        }
        break;
    }
    return plan;
}
inline void ajouter(FRicocheyStageData& stage,int section,int demiLargeur){
    for(const auto& repere:composition(demiLargeur)){
        if(repere.section!=section)continue;
        if(!lootvol::emplacementLibre(stage,{0,0,repere.z}))continue;
        FRicocheyPowerUpData objet;
        objet.Id=repere.nom;objet.Kind=repere.genre;
        objet.X=repere.x;objet.Y=repere.y;objet.Z=repere.z;
        stage.PowerUps.Add(objet);
    }
}
}
