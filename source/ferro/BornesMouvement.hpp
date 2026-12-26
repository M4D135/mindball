#pragma once
#include "VolumeObstacle.hpp"
#include <limits>
#include <optional>

namespace mouvement {
struct Bornes {double vitesse,erreur;};
inline std::optional<Bornes> allerRetour(const FRicocheyObstacleData& o,FVector2D monde,double tMax){
    // Bornes du même trajet que EffectiveObstacleCenter. Le clamp
    // d'une extrémité réduit son déplacement par axe; la dérivée de
    // SmoothStep est <= 1,5, nulle pendant les pauses et le trajet est
    // continu aux inversions comme à la reprise du cycle.
    const double echelle=o.Kind=="brique-prisme"?1.:monde.X/360.;
    const double travel=std::max(.1,double(o.TravelTime));
    const double pause=std::max(0.,double(o.PauseTime));
    const double cycle=2.*(travel+pause);
    if(!std::isfinite(o.Phase)||!std::isfinite(cycle)||cycle>std::numeric_limits<float>::max())return std::nullopt;
    const double corde=std::hypot(std::min(std::abs(double(o.X2)-o.X)*echelle,2.*monde.X),
                                  std::min(std::abs(double(o.Y2)-o.Y),2.*monde.Y));
    const double vMax=1.5*corde/travel;
    // Arrondi du temps + phase, des bornes du cycle et des centres.
    const double erreur=32.*std::numeric_limits<float>::epsilon()
        *(vMax*(1.+tMax+std::abs(o.Phase)+cycle)+monde.X+monde.Y+corde+1.);
    if(!std::isfinite(erreur))return std::nullopt;
    return Bornes{vMax,erreur};
}
}
