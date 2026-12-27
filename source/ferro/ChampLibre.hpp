#pragma once
#include "Balayage.hpp"

namespace balayage {
struct Trajet {
    Requete r;
    double tick0,debut,fin,rayon;
    int modeCentre;
    bool collee,stricte;
};
struct Verdict {double x,y; bool bloque,pousse;};
static_assert(sizeof(Trajet)==232 && offsetof(Trajet,modeCentre)==224 && offsetof(Trajet,collee)==228);
static_assert(sizeof(Verdict)==24 && offsetof(Verdict,bloque)==16 && offsetof(Verdict,pousse)==17);
extern "C" Verdict trip_champ_obstacle(const Trajet&,const Tables&);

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
