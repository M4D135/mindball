#pragma once
#include "Balayage.hpp"

namespace balayage {
// La silhouette du butoir est indépendante du champ Shape du niveau.
// Les solides sans forme analytique utilisent le maillage de la brique.
inline int forme3D(const FRicocheyObstacleData& o){
    using volume_obstacle::Forme;
    if(o.Kind.Equals("bumper",ESearchCase::IgnoreCase))return 6;
    if(o.Shape=="pyramid")return int(Forme::pyramide);
    if(o.Shape=="cone")return int(Forme::cone);
    if(o.Shape=="cylinder")return int(Forme::cylindre);
    if(o.Shape=="sphere")return int(Forme::sphere);
    return 5;
}
}
