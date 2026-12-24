#pragma once
#include "BalayageBilleMonde.hpp"
#include <limits>

namespace raquettecontinue {
using V=billemonde::V;
using volumecouloir::dot;
using volumecouloir::Repere;
using volumecouloir::avant;
struct Mesure { V centre,point;double distance; };
template<class Pose> Mesure mesurer(V p,const Pose& pose,double t,double demi){
    const auto f=pose(t);
    const auto rel=p-f.origine;
    const auto q=f.placer(std::clamp(dot(rel,f.x),-demi,demi),std::clamp(dot(rel,f.y),-demi,demi));
    return {p,q,std::sqrt(dot(p-q,p-q))};
}
struct Resultat {
    enum Statut { Libre, Contact, Incertain } statut=Libre;
    double avant{},apres{},t{};
    V centre{},point{},normale{};
};
// L borne |d(distance aux points du rectangle)/dt| : vitesse de la
// bille + vitesse maximale d'un point quelconque du rectangle mobile.
// L'intervalle est rejeté uniquement par une borne et non par sondage
// des deux poses. Un contact exige un échantillon de pénétration réel.
template<class Pose> Resultat balayer(V p,V v,double debut,double fin,double demi,double rayon,
                                      double L,const Pose& pose){
    if(!(L>0.)||!(fin>debut)||!(demi>0.)||!(rayon>0.))
        return {Resultat::Incertain};
    const auto a=mesurer(p,pose,debut,demi);
    // Plus fin que la résolution float du maillage à l'échelle de ce
    // corridor ; le booléen contact ne dépend jamais de cette quantité.
    constexpr double erreurCm=0.00005;
    const double pas=erreurCm/L;
    double premierPossible=std::numeric_limits<double>::infinity();
    double premierePreuve=std::numeric_limits<double>::infinity();
    unsigned noeuds=0;
    const auto margeNum=256.*std::numeric_limits<double>::epsilon()*
        std::max({1.,std::abs(p.x),std::abs(p.y),std::abs(p.z),rayon,L*(fin-debut)});
    auto visiter=[&](auto&& self,double g,double d)->void{
        if(std::isfinite(premierePreuve)||noeuds++>4096)return;
        const double milieu=(g+d)*.5;
        const double gap=mesurer(p+v*(milieu-debut),pose,milieu,demi).distance-rayon;
        if(gap>L*(d-g)*.5+margeNum)return;
        if(d-g<=pas){
            premierPossible=std::min(premierPossible,g);
            if(gap< -margeNum)premierePreuve=milieu;
            else if(mesurer(p+v*(d-debut),pose,d,demi).distance<rayon-margeNum)premierePreuve=d;
            return;
        }
        self(self,g,milieu);self(self,milieu,d);
    };
    if(a.distance<rayon-margeNum)return {Resultat::Incertain}; // ne pas avaler une reprise déjà pénétrante
    visiter(visiter,debut,fin);
    if(!std::isfinite(premierPossible)&&noeuds<=4096)return {};
    if(!std::isfinite(premierePreuve)||premierePreuve-premierPossible>16*pas||noeuds>4096)
        return {Resultat::Incertain,premierPossible,premierePreuve};
    // Affiner le premier passage du libre vers la matière sans
    // perdre la borne inférieure prouvée par la recherche précédente.
    double lo=premierPossible,hi=premierePreuve;
    for(int i=0;i<36;++i){
        const auto m=(lo+hi)*.5;
        if(mesurer(p+v*(m-debut),pose,m,demi).distance<rayon)hi=m;else lo=m;
    }
    const double t=lo; // dernier point extérieur pour réfléchir sans intersection
    const auto m=mesurer(p+v*(t-debut),pose,t,demi);
    return {Resultat::Contact,premierPossible,hi,t,m.centre,m.point,(m.centre-m.point)*(1./m.distance)};
}
}
