#pragma once
#include "VolumeBrique.hpp"

// La corde est exprimée dans les axes de la caisse. Repasser en cm
// avant de mesurer les distances pour garder une bille sphérique.
namespace bille_tenue {
using namespace volume_brique;
extern "C" bool trip_bille_tenue(P a,P b,P taille,double rayon,const Face* faces);
inline bool longe(const FRicocheyObstacleData& o,P a,P b,double rayon){
    return trip_bille_tenue(a,b,{o.Width,o.Height,o.Depth},rayon,maillage().data());
}
}
