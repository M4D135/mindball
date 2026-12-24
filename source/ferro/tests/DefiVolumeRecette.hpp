#pragma once
#include "ChallengerCourbe.hpp"
#include <limits>
#include <optional>

namespace defirecette {
using D=volumecouloir::DirectionBanc;
struct Plan {
    unsigned service,arme,prise,rate;
    float eviterX,eviterY;
    double heure;
    // Le seuil de dérive est évalué sur l'axe du virage, sans
    // désavantager un virage vertical dans une recette d'image.
    bool vertical()const{return eviterX!=0.f;}
};
inline std::optional<Plan> plan(D d){
    if(d==D::gauche)return Plan{0,255,351,403,0,1,.004321248};
    if(d==D::droite)return Plan{0,255,351,401,0,1,.004321248};
    if(d==D::monte||d==D::descend)return Plan{840,1124,1232,1286,1,0,.003707752};
    return {};
}
inline FRicocheyInputFrame commandes(const Plan& p,unsigned tick,bool manquer){
    FRicocheyInputFrame in;
    in.bPaddleAbsolute=in.bAdvance=true;
    in.bLaunch=tick==p.service||tick>=p.arme;
    if(manquer&&tick>=p.arme){in.PaddleX=p.eviterX;in.PaddleY=p.eviterY;}
    return in;
}
inline double demiUlp(float x){
    const auto loin=std::numeric_limits<float>::infinity();
    return .5*std::max(double(std::nextafter(x,loin))-x,double(x)-std::nextafter(x,-loin));
}
inline double borneFlottant(float x,float y,float z){
    return std::hypot(demiUlp(x),demiUlp(y),demiUlp(z));
}
}
