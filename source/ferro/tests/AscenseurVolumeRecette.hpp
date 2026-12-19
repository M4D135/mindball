#pragma once
#include "SasMobileMonde.hpp"
#include "Infini.hpp"
#include "RicocheyOriginalArtSpec.h"
#include "RicocheySimulation.h"

namespace ascenseurrecette {
inline constexpr double couture=900.;
inline constexpr uint64_t graine=0x47731ULL;
inline constexpr unsigned service=68,fin=116;
inline constexpr double rayon=FRicocheyOriginalArtSpec::BallGameplayRadius;
inline constexpr double dt=FRicocheySimulation::FixedDeltaSeconds;
inline constexpr double decalageRaquette=382.,vitesse=1120.,demiRaquette=105.;
inline FRicocheyGateData porte(){return infini::secteur(3,graine).Gates[0];}
enum class Phase { Libre, Fermee, Fermeture };
inline double origine(Phase variante,const sasmobilemonde::Ascenseur& asc){
    const auto& h=asc.porteOriginale();
    const double cibleAngle=variante==Phase::Libre?std::numbers::pi+.42:
        variante==Phase::Fermee?2.5*std::numbers::pi:2.*std::numbers::pi;
    const auto passage=(cibleAngle-h.Phase)*h.Period/(2.*std::numbers::pi);
    const auto departBille=decalageRaquette+rayon+service*dt*volumecouloir::vitesseBanc;
    return passage-(couture-departBille)/vitesse-service*dt;
}
inline FVector2D visee(const sasmobilemonde::Ascenseur& asc,float w,float h){
    const auto& b=asc.porteOriginale();
    const auto o=asc.ouverture((2.*std::numbers::pi-b.Phase)*b.Period/(2.*std::numbers::pi));
    return {o.X/(w-demiRaquette),-(o.Y-o.Height*.5+rayon)/(h-demiRaquette)};
}
inline FRicocheyInputFrame commande(const sasmobilemonde::Ascenseur& asc,unsigned tick,float w,float h){
    const auto p=visee(asc,w,h);
    FRicocheyInputFrame c;
    c.bPaddleAbsolute=true;c.bAdvance=tick<service;c.bLaunch=tick==service;
    c.PaddleX=tick>service?1.f:float(p.X);c.PaddleY=float(p.Y);
    return c;
}
}
