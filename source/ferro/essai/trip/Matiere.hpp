#pragma once
#include "MursTrip.hpp"
#include <cstdint>

namespace matiere {
inline constexpr int taille = 3;
struct Bloc { float x, y, cote; };
extern "C" Bloc trip_pousse(std::uint32_t rang, float age, bool droite, bool bas);
extern "C" std::uint32_t trip_amas(std::uint32_t impact, std::uint32_t presents);

// Chercher une tranche vide dans la section courante, assez loin pour que
// le dernier bloc ait fini de pousser avant l'arrivée de la boule.
inline float emplacement(const FRicocheyStageData& section, float plan) {
    for (float z = plan + 980.f; z <= plan + 1750.f && z + 240.f < section.Span; z += 45.f) {
        bool libre = true;
        for (const auto& g : section.Gates)
            if (z + 220.f > g.Z && z < g.Z + g.Thickness + 120.f) libre = false;
        for (const auto& o : section.Obstacles)
            if (z + 170.f > o.Z && z < o.Z + o.Depth + 70.f) libre = false;
        if (libre) return z;
    }
    return -1.f;
}
}
