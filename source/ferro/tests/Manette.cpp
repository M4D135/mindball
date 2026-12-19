#include "RicocheyGamepadControls.h"
#include <cassert>
#include <cstdio>
int main(){
    using P=FRicocheyGamepadControls;
    assert(P::ShapeStick({.13,0})==FVector2D::ZeroVector);
    assert(!P::HasDirectionalIntent({.04,.04}));
    assert(P::HasDirectionalIntent({.05,.05}));
    assert(P::ShapeStick({1,1}).Size()<=1.000001);
    const auto b=P::ShapeStick({.3,.4});
    assert(std::abs(b.X/b.Y-.75)<1.e-8);
    FVector2D v{};
    for(int i=0;i<120;++i)v=P::SmoothStick(v,b,1.f/120);
    assert((v-b).Size()<1.e-5);
    for(int i=0;i<120;++i)v=P::SmoothStick(v,{},1.f/120);
    assert(v==FVector2D::ZeroVector);
    FRicocheyGamepadDriveState etat;
    etat.SetAdvance(true);etat.SetBoost(true);etat.Reset();
    assert(!etat.IsAdvanceHeld()&&!etat.IsBoostHeld());
    std::puts("Manette Unreal : zone morte, diagonale, accélération et retour au neutre vérifiés.");
}
