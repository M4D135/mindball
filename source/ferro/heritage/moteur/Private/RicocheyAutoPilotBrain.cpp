#include "RicocheyAutoPilotBrain.h"
#include "PiloteRust.hpp"

namespace PiloteRust {
static const FRicocheyStageData& niveau(const void* p){return *static_cast<const FRicocheyStageData*>(p);}
static Aimant aimant(const void* p,size_t i) {
    const auto& a=niveau(p).Magnets[i];
    return {a.X,a.Y,a.Z,a.Reach,a.Strength};
}
static Porte porte(const void* p,size_t i) {
    const auto& g=niveau(p).Gates[i];
    return {g.X,g.Y,g.Z,size_t(g.Holes.Num())};
}
static Trou trou(const void* p,size_t i,size_t j){return lire(niveau(p).Gates[i].Holes[j]);}
}

FRicocheyBrainInput FRicocheyAutoPilotBrain::ComputeInput(
    const FRicocheySimulationState& s,const FRicocheyStageData& n,
    const FVector2D& demi,const FVector2D& raquette,float dt)
{
    using namespace PiloteRust;
    const Etat etat={lire(s.Ball),lire(s.BallVelocity),s.Travel,s.Tick,s.BallDepth,s.BallDepthVelocity,
                     s.Speed,s.StageTime,s.PaddleBonusScale,s.Stage,s.Volleys,static_cast<uint8>(s.Mode)};
    const Lecture pack={&n,n.Span,size_t(n.Magnets.Num()),size_t(n.Gates.Num()),aimant,porte,trou};
    const auto r=ricochey_piloter(etat,pack,lire(demi),lire(raquette),dt);
    FRicocheyBrainInput entree;
    entree.PaddleX=r.x;entree.PaddleY=r.y;entree.bAdvance=r.avance;entree.bBoost=r.turbo;
    return entree;
}
