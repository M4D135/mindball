#include "OptiquePassage.hpp"
#include "Portes.hpp"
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
    // Une vraie ouverture latérale et les deux lèvres, à tous les angles.
    for(float z:{680.f,880.f})for(float x:{-120.f,120.f})for(float y:{-90.f,90.f}){
        const float ang=h.Rotation*std::numbers::pi_v<float>/180.f,co=std::cos(ang),si=std::sin(ang);
        const float px=.5f+(h.X+co*x-si*y)*.5f*s.vue.projection.z*s.vue.projection.y/(z*s.vue.monde.y*s.vue.projection.x);
        const float py=.5f+(h.Y+si*x+co*y)*.5f*s.vue.projection.z/(z*s.vue.monde.y);
        assert(std::abs(px-b->x)<b->z&&std::abs(py-b->y)<b->w);
    }
    // Les formulaires Unreal et le maillage FERRO traversent deux
    // conventions Y. Ne pas calculer le témoin depuis h.Y : projeter
    // les vraies lèvres avec le clip et le plein écran de Direct3D.
    for(float signe : {-1.f,1.f}){
        FRicocheyHoleData decentre;
        decentre.Shape="rect";decentre.X=-116.f;decentre.Y=signe*141.f;
        decentre.Width=128.f;decentre.Height=84.f;decentre.Rotation=signe*24.f;
        for(bool portrait : {false,true}){
            auto c=s.vue;
            if(portrait)c.projection={440.f,680.f,510.f,0.f};
            c.oeil={-19.f,13.f,-32.f,0.f};
            constexpr float depart=750.f,epaisseur=178.f;
            const auto m=portes::maillage(c.monde.x,c.monde.y,epaisseur,{decentre});
            const auto rect=optiquepassage::projeter(c,decentre,depart,epaisseur);
            auto inversion=decentre;inversion.Y=-inversion.Y;
            const auto faux=optiquepassage::projeter(c,inversion,depart,epaisseur);
            assert(rect&&faux);
            unsigned avant=0,arriere=0;
            for(const auto& v:m)if(v.t[3]>.5f){
                const float f=c.projection.z/c.monde.y,aspect=c.projection.x/c.projection.y;
                const float w=depart+v.p[2]-c.oeil.z;
                const float clipX=(v.p[0]-c.oeil.x)*f/aspect,clipY=-(v.p[1]-c.oeil.y)*f;
                const float u=(1.f+clipX/w)*.5f,y=(1.f-clipY/w)*.5f;
                assert(signe*(y-.5f)>0.f);
                assert(std::abs(u-rect->x)<rect->z&&std::abs(y-rect->y)<rect->w);
                assert(std::abs(y-faux->y)>faux->w);
                avant+=v.p[2]==0.f;arriere+=v.p[2]==epaisseur;
            }
            assert(avant>=4&&arriere>=4);
        }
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
