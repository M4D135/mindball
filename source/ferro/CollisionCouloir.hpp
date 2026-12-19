#pragma once
#include "RicocheyLevelData.h"
#include "TrajetCouloir.hpp"
#include <algorithm>
#include <optional>
#include <span>

namespace collision_couloir {
using trajet_couloir::Trajet;
struct P {double x{},y{},s{};};
struct Tranche {const FRicocheyStageData* stage;};
enum class Sorte { mur, porte, bloc };
struct Contact { double alpha; P centre; Sorte sorte; std::size_t section; int objet; };
struct Analyse { bool prisEnCharge=false; std::optional<Contact> contact; };
struct Pas { bool prisEnCharge=false; double cm=0, vitesse=0; std::optional<Contact> contact; };

inline bool valide(const FRicocheyStageData& q) {
    for(const auto& g:q.Gates){
        if(!std::isfinite(g.Z)||!std::isfinite(g.Thickness)||g.bBreakable||g.Holes.Num()>1)return false;
        for(const auto& h:g.Holes)
            if(h.Mode!="fixed"||!std::isfinite(h.X)||!std::isfinite(h.Y)||!std::isfinite(h.Width)||
               !std::isfinite(h.Height)||!std::isfinite(h.Rotation)||h.Width<=0||h.Height<=0||
               (h.Shape!="rect"&&h.Shape!="round"&&h.Shape!="triangle"&&h.Shape!="diamond"&&h.Shape!="losange"))return false;
    }
    for(const auto& b:q.Obstacles)
        if(b.Mode!="fixed"||b.Shape!="box"||b.RotationX!=0||b.RotationY!=0||b.bBreakable||
           !std::isfinite(b.X)||!std::isfinite(b.Y)||!std::isfinite(b.Z)||!std::isfinite(b.Angle)||
           !std::isfinite(b.Width)||!std::isfinite(b.Height)||!std::isfinite(b.Depth)||
           b.Width<=0||b.Height<=0||b.Depth<=0)return false;
    return true;
}
inline Analyse balayer(const Trajet& trajet,std::span<const Tranche> tranches,FVector2D monde,P a,P b,double rayon) {
    if(tranches.size()!=trajet.nombre()||tranches.empty()||!std::isfinite(rayon)||rayon<=0||
       !std::isfinite(a.x)||!std::isfinite(a.y)||!std::isfinite(a.s)||
       !std::isfinite(b.x)||!std::isfinite(b.y)||!std::isfinite(b.s)||
       !std::isfinite(monde.X)||!std::isfinite(monde.Y)||monde.X<=rayon||monde.Y<=rayon)
        return {};
    for(const auto& t:tranches)if(!t.stage||!valide(*t.stage))return {};
    Analyse sortie{true,{}};
    constexpr double eps=1e-10;
    auto pos=[&](double u){return P{std::lerp(a.x,b.x,u),std::lerp(a.y,b.y,u),std::lerp(a.s,b.s,u)};};
    auto propose=[&](double u,Sorte sorte,std::size_t section,int objet){
        if(!sortie.contact||u+eps<sortie.contact->alpha)
            sortie.contact=Contact{u,pos(u),sorte,section,objet};
    };
    auto coupe=[&](double p,double q,double min,double max,double& lo,double& hi){
        if(std::abs(q-p)<eps)return p>=min&&p<=max;
        auto t=(min-p)/(q-p),u=(max-p)/(q-p);
        if(t>u)std::swap(t,u);
        lo=std::max(lo,t);hi=std::min(hi,u);
        return lo<=hi;
    };
    // Le vaisseau et la bille emploient leurs vrais rayons locaux. Les
    // faces restent celles du modèle tube en coordonnées curvilignes.
    double lo=0.,hi=1.;
    if(!coupe(a.x,b.x,rayon-monde.X,monde.X-rayon,lo,hi)||
       !coupe(a.y,b.y,rayon-monde.Y,monde.Y-rayon,lo,hi)||lo>eps)propose(0.,Sorte::mur,0,-1);
    else if(hi<1.)propose(hi,Sorte::mur,0,-1);
    double depart=0.;
    for(std::size_t n=0;n<tranches.size();++n){
        const auto& q=*tranches[n].stage;
        for(int i=0;i<q.Gates.Num();++i){
            const auto& g=q.Gates[i];const double z=depart+g.Z;
            lo=0.;hi=1.;
            if(!coupe(a.s,b.s,z-rayon,z+std::clamp(g.Thickness,40.f,700.f)+rayon,lo,hi))continue;
            if(hi<=eps&&std::abs(a.s-b.s)>eps)continue; // contact antérieur que l'on quitte
            const auto o=g.Holes.IsEmpty()?std::optional<FRicocheyHoleData>{}:
                std::optional{FRicocheyLevelPack::AdaptOpeningToWorld(g.Holes[0],monde)};
            auto ouvert=[&](double f){
                if(!o)return false;
                const auto p=pos(f);
                return FRicocheyLevelPack::OpeningAdmits(*o,{p.x,p.y},float(rayon));
            };
            if(!ouvert(lo)){propose(lo,Sorte::porte,n,i);continue;}
            if(ouvert(hi))continue; // ensemble admissible convexe, segment entier admis
            for(int j=0;j<36;++j){const auto m=(lo+hi)*.5;if(ouvert(m))lo=m;else hi=m;}
            propose(hi,Sorte::porte,n,i);
        }
        for(int i=0;i<q.Obstacles.Num();++i){
            const auto& v=q.Obstacles[i];const double z=depart+v.Z;
            const auto centre=FRicocheyLevelPack::EffectiveObstacleCenter(v,0.f,monde);
            double ux=a.x-centre.X,uy=a.y-centre.Y,vx=b.x-centre.X,vy=b.y-centre.Y;
            if(v.Angle!=0){
                const auto phi=-double(v.Angle)*std::numbers::pi/180.;
                const auto c=std::cos(phi),s=std::sin(phi);
                const auto tourner=[&](double& x,double& y){const auto ox=x;x=x*c-y*s;y=ox*s+y*c;};
                tourner(ux,uy);tourner(vx,vy);
            }
            lo=0.;hi=1.;
            const double w=std::max(1.,v.Width*.5+rayon),h=std::max(1.,v.Height*.5+rayon);
            if(coupe(a.s,b.s,z-rayon,z+v.Depth+rayon,lo,hi)&&coupe(ux,vx,-w,w,lo,hi)&&
               coupe(uy,vy,-h,h,lo,hi)&&hi>eps)propose(lo,Sorte::bloc,n,i);
        }
        depart+=trajet.longueur(n);
    }
    return sortie;
}
inline Pas capCoque(const Trajet& t,std::span<const Tranche> q,FVector2D monde,
                    P origine,double vitesseProposee,double dt,double rayon=18.) {
    if(!std::isfinite(vitesseProposee)||vitesseProposee<0.||!std::isfinite(dt)||dt<=0.)return {};
    auto but=origine;
    const auto demande=vitesseProposee*dt;but.s+=demande;
    const auto bilan=balayer(t,q,monde,origine,but,rayon);
    if(!bilan.prisEnCharge)return {};
    // Même réserve de 2 cm que navigation() ; caller consomme seulement ce
    // budget, pas une deuxième StepFixed/accélération après le sas.
    const auto d=bilan.contact?std::max(0.,demande*bilan.contact->alpha-2.):demande;
    return {true,d,d/dt,bilan.contact};
}
}
