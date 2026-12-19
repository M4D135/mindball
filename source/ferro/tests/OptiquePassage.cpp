#include "OptiquePassage.hpp"
#include <cassert>
#include <cstdio>

int main(){
    scene::Scene s;
    s.vue.projection={1100.f,690.f,510.f,0.f};
    s.vue.monde={420.f,260.f,0.f,0.f};
    FRicocheyHoleData h;h.X=160.f;h.Y=-85.f;h.Width=240.f;h.Height=180.f;h.Rotation=37.f;
    const auto b=optiquepassage::projeter(s.vue,h,680.f,200.f);
    assert(b&&b->x>.5f&&b->y<.5f&&b->z>.04f&&b->w>.06f);
    assert(!optiquepassage::projeter(s.vue,h,-400.f,200.f));
    const auto rendu=optiquepassage::projeter(s.vue,h,680.f,200.f,true);
    assert(rendu&&std::abs(rendu->y+b->y-1.f)<.00001f);
    // Une vraie ouverture latérale et les deux lèvres, à tous les angles.
    for(float z:{680.f,880.f})for(float x:{-120.f,120.f})for(float y:{-90.f,90.f}){
        const float ang=h.Rotation*std::numbers::pi_v<float>/180.f,co=std::cos(ang),si=std::sin(ang);
        const float px=.5f+(h.X+co*x-si*y)*.5f*s.vue.projection.z*s.vue.projection.y/(z*s.vue.monde.y*s.vue.projection.x);
        const float py=.5f+(h.Y+si*x+co*y)*.5f*s.vue.projection.z/(z*s.vue.monde.y);
        assert(std::abs(px-b->x)<b->z&&std::abs(py-b->y)<b->w);
        assert(std::abs(px-rendu->x)<rendu->z&&std::abs(1.f-py-rendu->y)<rendu->w);
    }
    for(int i=0;i<7;++i){
        s.poser(scene::Bloc,scene::Porte,{0.f,0.f,410.f+i*24.f,0.f},{1,1,1},{});
        s.objets.back().porte=i;
        auto& p=s.portes.emplace_back(scene::PorteActive{i,420,260,175,{}});
        h.Y=-100.f;h.X=(i%2?1.f:-1.f)*(180.f+i*13.f);p.trous.Add(h);
    }
    const auto masques=optiquepassage::construire(s);
    for(const auto& z:masques)assert(z.z>0.f&&z.w>0.f);
    assert(masques.back().z>.25f); // union conservatrice du surplus.
    puts("Apertures proches, inclinées, décalées, biseaux et dépassement des quatre masques : OK.");
}
