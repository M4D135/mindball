#include "OptiqueBilles.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace optiquebilles;
    for(const auto dims:{scene::V{1100,690,260,512},scene::V{440,680,480,500}}){
        scene::Scene s;
        const scene::Camera c={{dims.x,dims.y,dims.w},{420,dims.z},
                               {},{},{155,-125,12200}};
        s.vue=c;
        const float f=c.projection.z/c.monde.y, aspect=c.projection.x/c.projection.y;
        auto poser=[&](float u,float v,float z,float r,scene::Surface mat=scene::Chrome){
            return s.poser(scene::Bille,mat,
                {c.oeil.x+(2.f*u-1.f)*z*aspect/f,c.oeil.y+(2.f*v-1.f)*z/f,c.oeil.z+z},
                {2*r,2*r,2*r},{1,1,1,1});
        };
        poser(.5f,.5f,-600,27); // bille derrière nous
        poser(-.80f,1.51f,680,27); // hors champ
        poser(.3f,.6f,350,27,scene::Bonus); // pas un objet contrôlable
        for(unsigned i=0;i<maximum+1;++i)poser(.17f+i*.11f,.745f,250+i*82,27);
        const auto m=construire(s), premier=construire(s,1);
        assert(m.nombre==maximum&&premier.nombre==1);
        assert(std::abs(m.zones[0].x-.17f)<.00001f);
        assert(std::abs(m.zones[5].x-.72f)<.00001f);
        assert(m.zones[0].z>m.zones[5].z);

        // Rectangle projeté de chaque sphère : tous les sommets aux
        // extrémités doivent être compris dans le disque de protection.
        for(unsigned i=0;i<m.nombre;++i){
            const auto o=s.objets[i+3].pose;
            const auto masque=m.zones[i];
            for(float x:{-27.f,27.f})for(float y:{-27.f,27.f})for(float z:{-27.f,27.f}){
                const float d=o.centre.z-c.oeil.z+z;
                const float u=.5f+.5f*(o.centre.x-c.oeil.x+x)*f/aspect/d;
                const float v=.5f+.5f*(o.centre.y-c.oeil.y+y)*f/d;
                assert(std::hypot((u-masque.x)*EtirementX,v-masque.y)<masque.z);
            }
        }
        // Somme du décalage d'image et de la divergence prismatique :
        // la majoration de longueur reste sous la distance à la bille.
        static_assert(.38f*(1.f+.45f)*EtirementX<1.f);
        std::printf("%.0f × %.0f : six billes protégées, aucune cible parasite, réserve anti-écho.\n",dims.x,dims.y);
    }
}
