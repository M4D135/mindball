#pragma once
#include "NavetteAscenseur.hpp"

namespace navetterecette {
enum class Cas { Ouvert,Ferme,Pince };
inline constexpr unsigned arretPincement=125;
inline constexpr unsigned fin=300;
inline constexpr double cap=1040.;
inline double origine(Cas cas,const sasmobilemonde::Ascenseur& porte){
    const auto& h=porte.porteOriginale();
    const double angle=(cas==Cas::Ferme?.5:1.5)*std::numbers::pi;
    return (angle-h.Phase)*h.Period/(2.*std::numbers::pi)-94.*ascenseurrecette::dt;
}
inline FRicocheyInputFrame commande(Cas cas,unsigned tick){
    FRicocheyInputFrame in;
    in.bPaddleAbsolute=true;
    in.bAdvance=cas!=Cas::Pince||tick<arretPincement;
    in.bLaunch=tick==0;
    in.PaddleY=tick==0?0.f:80.f/155.f;
    return in;
}
}
