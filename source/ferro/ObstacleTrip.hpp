#pragma once
#include "RicocheyLevelData.h"
#include <cstddef>

// Même convention que passages::Obstacle. Le lecteur des niveaux accepte
// aussi les variantes de casse, le balayage ne traite que les modes connus.
namespace obstacle_trip {
struct Obstacle {
    float x,y,x2,y2,largeur,hauteur,amplitude,vitesse,phase,trajet,pause;
    int mode;
    bool brique;
};
static_assert(sizeof(Obstacle)==52 && offsetof(Obstacle,brique)==48);
inline Obstacle donnees(const FRicocheyObstacleData& b,int mode){
    return {b.X,b.Y,b.X2,b.Y2,b.Width,b.Height,b.Amplitude,b.Speed,b.Phase,
            b.TravelTime,b.PauseTime,mode,b.Kind=="brique-prisme"};
}
}
