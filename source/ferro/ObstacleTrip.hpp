#pragma once
#include "RicocheyLevelData.h"
#include <cstddef>
#include <algorithm>
#include <string_view>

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
// Les noms des packs sont des mots ASCII minuscules. Ne pas construire
// de chaîne temporaire lors de chaque essai d'ouverture ou de collision.
inline bool est(std::string_view valeur,std::string_view nom){
    return valeur.size()==nom.size() && (valeur==nom ||
        std::equal(valeur.begin(),valeur.end(),nom.begin(),[](unsigned char a,char b){
            return FString::Lower(a)==b;
        }));
}
inline int modeCentre(const FRicocheyObstacleData& b){
    return b.Mode=="fixed"?0:est(b.Mode,"move_ab")?1:est(b.Mode,"move_x")?2:est(b.Mode,"move_y")?3:0;
}
inline bool arrondi(const FRicocheyObstacleData& b){
    return est(b.Shape,"sphere")||est(b.Shape,"cylinder")||est(b.Shape,"cone");
}
inline int modeExact(const FRicocheyObstacleData& o){
    return o.Mode=="fixed"?0:o.Mode=="move_ab"?1:o.Mode=="move_x"?2:o.Mode=="move_y"?3:-1;
}
}
