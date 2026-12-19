#include "IllusionSol.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using B=ERicocheyPowerUpKind;
    vitrailvortex::Collecte c;
    scene::Camera vue{};
    vue.oeil.z=-220.f;
    fx::Effets e;
    for(auto b:{B::Slow,B::Pierce}){
        c.active=false;
        e={};e.bonus(b);e.avancer(.56f,false);
        assert(illusionsol::params(c,e,vue,false,.56f).w==0);
        c.active=true;c.genre=b;
        assert(illusionsol::params(c,e,vue,true,.56f).w==0);
        const auto p=illusionsol::params(c,e,vue,false,.56f);
        assert(p.x==610.f&&p.y>.9f&&p.z==.56f&&p.w==float(illusionsol::vision(b)));
        assert(illusionsol::params(c,e,vue,false,2.81f).w==0);
        auto approche=vue;approche.oeil.z=310.f;
        assert(illusionsol::params(c,e,approche,false,1.f).w==0);
        e={};e.accentArcade(b);e.avancer(.56f,false);
        assert(illusionsol::params(c,e,vue,false,.56f).w==0);
        e.bonus(B::Fast);e.avancer(.56f,false);
        assert(illusionsol::params(c,e,vue,false,.56f).w==0);
    }
    assert(illusionsol::vision(B::Fast)==0&&illusionsol::vision(B::X2)==0);
    std::puts("Illusions sol : deux capsules distinctes, pas d'accent, pas de Confort, attache fixe et une seule traversée.");
}
