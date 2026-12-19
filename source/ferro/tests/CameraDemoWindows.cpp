#include "windows/CameraDemo.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <limits>
#include <initializer_list>
int main(){
    using namespace windemo;
    const Point demi{430,320,0},ancre{150,-50,20},cible{-45,90,760};
    const auto fixeQA=fixe(ancre,cible,demi,true,true,false);
    const auto poursuiteQA=poursuite(cible,demi,true,true,false);
    assert(active(fixeQA.base)&&active(poursuiteQA.base));
    for(auto p:{fixeQA,poursuiteQA}){
        const auto u=xyz(p.base.droite),v=xyz(p.base.verticale),w=xyz(p.base.avant);
        for(float n:{scalaire(u,u),scalaire(v,v),scalaire(w,w),scalaire(croix(u,v),w)})
            assert(std::abs(n-1.f)<.00001f);
        for(float n:{scalaire(u,v),scalaire(u,w),scalaire(v,w)})assert(std::abs(n)<.00001f);
        const auto sur=clip(cible,ancre,1100,690,320,820,false,0,false,p);
        const auto historique=clip(cible,p.oeil,1100,690,320,820,false,0,false);
        assert(std::abs(sur.x)<.001f&&std::abs(sur.y)<.001f&&sur.w>0.f&&std::abs(historique.x)>.01f);
        auto derriere=p.oeil-(cible-p.oeil);
        assert(clip(derriere,ancre,440,680,320,820,false,0,false,p).w<0.f);
    }
    const auto angle=orienter(ancre,.28f,-.21f,690,demi,true,true,false);
    assert(active(angle.base)&&angle.focale==690.f&&angle.base.avant.x>0.f&&angle.base.avant.y<0.f);
    const auto direction=xyz(angle.base.avant);
    const auto centreAngle=clip({ancre.x+480*direction.x,ancre.y+480*direction.y,ancre.z+480*direction.z},
                                {},1100,690,320,820,false,0,false,angle);
    assert(std::abs(centreAngle.x)<.001f&&std::abs(centreAngle.y)<.001f&&std::abs(centreAngle.w-480)<.001f);
    for(auto p:{visee(ancre,{150,-50,600},demi,true,true,false),
                fixe(ancre,cible,demi,false,true,false),
                fixe(ancre,cible,demi,true,false,false),
                fixe(ancre,cible,demi,true,true,true),
                fixe({420,0,0},cible,demi,true,true,false),
                fixe(ancre,ancre,demi,true,true,false),
                fixe({std::numeric_limits<float>::quiet_NaN(),0,0},cible,demi,true,true,false)}){
        assert(!active(p.base));
        for(auto q:{Point{115,-50,94},Point{0,300,12000},Point{-79,51,2},cible})
            for(bool m:{false,true})for(bool confort:{false,true}){
                const auto ref=clip(q,ancre,409,606,320,820,m,317,confort);
                const auto x=clip(q,ancre,409,606,320,820,m,317,confort,p);
                assert(!std::memcmp(&x,&ref,sizeof x));
            }
    }
    for(bool confort:{false,true})for(bool miroir:{false,true})if(miroir||confort){
        const auto normal=clip(cible,ancre,1100,690,320,820,miroir,317,confort);
        const auto x=clip(cible,ancre,1100,690,320,820,miroir,317,confort,fixeQA);
        assert(!std::memcmp(&x,&normal,sizeof x));
    }
    puts("Caméra Windows QA : axe vraiment incliné, cible centrée et profondeur correcte ; identité, miroir, Confort et repli exacts pour le CPU.");
}
