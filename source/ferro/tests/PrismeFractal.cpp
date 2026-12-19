#include "PrismeFractal.hpp"
#include <cassert>
#include <cstdio>

int main(){
    struct Sommet {scene::V p,n;};
    const auto mesh=prismefractal::maillage<Sommet>();
    size_t branches[4]{};
    float avant=0,derriere=0;
    for(size_t i=0;i<mesh.size();i+=3){
        const auto rang=size_t(mesh[i].p.w);
        assert(rang<4);
        ++branches[rang];
        for(size_t j=0;j<3;++j){
            const auto v=mesh[i+j];
            assert(v.p.x>=0&&v.p.x<=.99f&&v.p.w==float(rang));
            avant=std::min(avant,v.p.z);derriere=std::max(derriere,v.p.z);
        }
    }
    assert(branches[0]==15&&branches[1]==45&&branches[2]==135&&branches[3]==405);
    assert(derriere-avant>.35f);
    assert(mesh.size()/3*prismefractal::limite<=4800);
    scene::Camera vue{};
    vue.monde={450,350,0,0};
    for(float cote:{-1.f,1.f}){
        const auto p=prismefractal::montage(1200,cote,.2f,vue,1.f);
        assert(p.teinte.w>.75f);
        assert(std::abs(p.centre.x)-p.taille.x>=.79f*vue.monde.x);
        assert(prismefractal::montage(1200,cote,.2f,vue,0.f).teinte.w==0.f);
    }
    printf("PRISME : %zu triangles et %d groupes au plus ; centre libre.\n",
           mesh.size()/3,prismefractal::limite);
}
