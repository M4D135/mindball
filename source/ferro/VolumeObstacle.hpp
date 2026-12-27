#pragma once
#include "RicocheyLevelData.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace volume_obstacle {
struct P {double x,y,z;};
enum class Forme {boite,pyramide,cone,cylindre,sphere};
// Le moteur Rust travaille dans les coordonnées normalisées du maillage.
// Les angles du niveau sont en degrés et les dimensions en centimètres.
static_assert(sizeof(P)==24 && alignof(P)==alignof(double));
extern "C" P trip_local(P point,P centre,P taille,P angles);
extern "C" bool trip_volume(int forme,P a,P b);
inline P local(const FRicocheyObstacleData& b,FVector2D centre,double zCentre,P p){
    return trip_local(p,{centre.X,centre.Y,zCentre},{b.Width,b.Height,b.Depth},
                      {b.RotationX,b.RotationY,b.Angle});
}
inline bool coupe(Forme forme,P a,P b){
    return trip_volume(static_cast<int>(forme),a,b);
}
}
