#pragma once
#include "Partie.hpp"
#include "RicocheyOriginalArtSpec.h"
#include <cstdio>

namespace champraquette {
constexpr float rayon=FRicocheyOriginalArtSpec::BallGameplayRadius;
struct Resultat {
    int vol=0,avant=0,apres=0,ouverture=0,opaque=0,marge=0,opaqueConserve=0,
        ligneOpaque=0,ligneCorrigee=0,relances=0,catchesExtras=0,rebondsPorte=0;
};
inline FVector2D point(FVector2D n,FVector2D monde){
    return {n.X*std::max(40.,monde.X-rayon),-n.Y*std::max(40.,monde.Y-rayon)};
}
inline bool admet(const FRicocheyGateData& g,FVector2D p,FVector2D m,float instant,float r){
    for(const auto& h:g.Holes)
        if(FRicocheyLevelPack::OpeningAdmits(FRicocheyLevelPack::EffectiveOpening(h,instant,m),p,r))return true;
    return false;
}
inline void lire(Resultat& r,const Partie& p,const FRicocheySimulationState& avant,
                 const FRicocheyStageData& section,const char* nom){
    using E=ERicocheySimEvent;
    const auto& apres=p.etat();
    const float dt=float(FRicocheySimulation::FixedDeltaSeconds);
    const bool changement=apres.Stage!=avant.Stage;
    const double avance=changement
        ?avant.Travel+double(apres.Speed)*FRicocheySimulation::FixedDeltaSeconds:apres.Travel;
    bool gateHit=false;
    for(const auto& e:p.evenements())if(e.Type==E::GateHit){gateHit=true;++r.rebondsPorte;}
    for(const auto& e:p.evenements())if(e.Type==E::PaddleCatch){
        const bool extra=e.Strength==.45f;
        const bool relance=avant.bBallStuck&&!apres.bBallStuck;
        r.catchesExtras+=extra;r.relances+=relance;
        const double z=avance+e.Depth;
        const auto xy=point(e.Ball,p.monde());
        const float t=float(apres.Tick)*dt;
        const double z0=avant.Travel+avant.BallDepth;
        const auto xy0=point(avant.Ball,p.monde());
        bool opaque=false, marge=false, ouverture=false,devant=false,derriere=false, ligne=false;
        const FRicocheyGateData* trouve=nullptr;
        for(const auto& g:section.Gates){
            // Les portes cassables ne disent pas exactement à quel instant
            // toutes leurs briques ont disparu. Ne pas les accuser à tort.
            if(g.bBreakable&&g.Holes.IsEmpty())continue;
            const double a=g.Z,b=a+std::clamp(g.Thickness,40.f,700.f);
            if(z>=a&&z<=b){
                const bool libre=admet(g,xy,p.monde(),t,0.);
                opaque|=!libre;marge|=libre&&!admet(g,xy,p.monde(),t,rayon);
                ouverture|=admet(g,xy,p.monde(),t,rayon);
                if(!libre)trouve=&g;
            }else if(z<a&&z>=a-2*rayon)devant=true;
            else if(z>b&&z<=b+2*rayon)derriere=true;
            // Prouver aussi le chemin entrant éventuel, indépendamment
            // de la simple appartenance du point de renvoi.
            if(!extra&&!relance&&std::abs(z-z0)>1e-8){
                double k0=(a-z0)/(z-z0),k1=(b-z0)/(z-z0);
                if(k0>k1)std::swap(k0,k1);
                k0=std::max(0.,k0);k1=std::min(1.,k1);
                if(k0<=k1)for(double f:{k0,(k0+k1)*.5,k1}){
                    const auto q=xy0+(xy-xy0)*f;
                    if(!admet(g,q,p.monde(),float(avant.Tick+f)*dt,0.))ligne=true;
                }
            }
        }
        ++r.vol;r.avant+=devant;r.apres+=derriere;r.ouverture+=ouverture;r.marge+=marge;
        r.ligneOpaque+=ligne;r.ligneCorrigee+=ligne&&gateHit;
        if(opaque){
            ++r.opaque;
            // Un événement PaddleCatch peut être publié avant le test de
            // porte dans le même tick. Ne pas confondre feedback et renvoi final.
            const bool conserve=!extra&&!gateHit&&apres.BallDepthVelocity>0.0f&&
                (apres.Volleys>avant.Volleys||relance);
            r.opaqueConserve+=conserve;
            if(r.opaque<=4)printf("%s : tick %lld, secteur %d, sas %s, point (%.1f,%.1f,%.3f), front %.3f, vZ %.1f→%.1f, rattrapé=%d, volée=%d, relance=%d.\n",
                       nom,(long long)apres.Tick,avant.Stage+1,trouve->Id.c_str(),xy.X,xy.Y,z,trouve->Z,
                       avant.BallDepthVelocity,apres.BallDepthVelocity,int(gateHit),apres.Volleys-avant.Volleys,int(relance));
        }
    }
}
inline void resume(const Resultat& r,const char* nom){
    printf("%s : %d catches dont %d relances, %d extras ; %d avant / %d derrière / %d en ouverture ; "
           "%d points opaques (%d renvois conservés), %d marges, %d segments entrants opaques (%d avec correction GateHit) ; %d GateHit.\n",
           nom,r.vol,r.relances,r.catchesExtras,r.avant,r.apres,r.ouverture,r.opaque,r.opaqueConserve,
           r.marge,r.ligneOpaque,r.ligneCorrigee,r.rebondsPorte);
}
}
