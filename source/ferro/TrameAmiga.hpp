#pragma once
#include "RicocheyLevelData.h"

namespace trameamiga {
inline bool habillage(const FRicocheyGateData& porte){return porte.Cover=="amiga-dalle"||porte.Cover=="amiga-volets"||porte.Cover=="amiga-pilier";}
}
