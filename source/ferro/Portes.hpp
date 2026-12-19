#pragma once
#include "RicocheyLevelData.h"
#include <array>

namespace portes {
struct alignas(16) Sommet { std::array<float,4> p,n,t; };
static_assert(sizeof(Sommet)==48);
std::vector<Sommet> maillage(float demiLargeur,float demiHauteur,float epaisseur,
                            const TArray<FRicocheyHoleData>& ouvertures);
}
