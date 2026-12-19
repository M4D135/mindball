#pragma once
#include "RicocheyLevelData.h"
#include <algorithm>
#include <cmath>

namespace navetteouverture {
inline constexpr int premier=52,dernier=116;
inline constexpr double nez=118.,queue=113.,marge=145.;
inline bool format(double largeur,double hauteur,double pixelX,double pixelY){
    const auto egales=[](double a,double b){return std::isfinite(a)&&std::abs(a-b)<=1.;};
    if(!((egales(largeur,960.)&&egales(hauteur,540.))||(egales(largeur,1100.)&&egales(hauteur,690.))))return false;
    return (egales(pixelX,largeur)&&egales(pixelY,hauteur))||
           (egales(pixelX,2.*largeur)&&egales(pixelY,2.*hauteur));
}

inline bool libre(const FRicocheyStageData& s,double z){
    if(!std::isfinite(z)||z<0.||z+nez+marge>=s.Span)return false;
    const auto loin=[&](double devant,double derriere){
        return std::isfinite(devant)&&std::isfinite(derriere)&&
               (derriere<z-queue-marge||devant>z+nez+marge);
    };
    for(const auto& g:s.Gates)
        if(!loin(g.Z,g.Z+std::clamp(g.Thickness,40.f,700.f)))return false;
    for(const auto& o:s.Obstacles){
        // Sphère conservative déjà employée par la présentation : une
        // forme pivotée de n'importe quel côté ne reçoit pas de passe-droit.
        if(o.Mode.Equals("move_z",ESearchCase::IgnoreCase)||o.Mode.Equals("orbit",ESearchCase::IgnoreCase))
            return false;
        const double centre=o.Z+o.Depth*.5, rayon=.5*std::hypot(o.Width,o.Height,o.Depth);
        if(!loin(centre-rayon,centre+rayon))return false;
    }
    return true;
}
struct UnPlan{
    bool clos=true;
    void nouveau(){clos=false;}
    bool lire(bool presentation,bool compatible,bool libre,int64 tick){
        if(!presentation||!compatible||tick>dernier||(tick>=premier&&!libre))clos=true;
        return !clos&&tick>=premier;
    }
};
}
