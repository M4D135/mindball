#include "CockpitMetal.hpp"
#include <cassert>
#include <cstdio>

int main(){
    struct Sommet {scene::V p,n;};
    const auto mesh=cockpitmetal::maillage<Sommet>();
    assert(!mesh.empty()&&mesh.size()%3==0&&mesh.size()<=1152);
    size_t matiere[4]{};
    for(size_t i=0;i<mesh.size();i+=3){
        const auto& a=mesh[i];
        assert(a.p.w>=0&&a.p.w<=3&&a.n.w>=.23f&&a.n.w<=.84f);
        const auto n=a.n.x*a.n.x+a.n.y*a.n.y+a.n.z*a.n.z;
        assert(std::abs(n-1.f)<.001f);
        const auto& b=mesh[i+1];const auto& c=mesh[i+2];
        assert(a.p.w==b.p.w&&b.p.w==c.p.w);
        const auto p=cockpitmetal::produit({b.p.x-a.p.x,b.p.y-a.p.y,b.p.z-a.p.z},
                                         {c.p.x-a.p.x,c.p.y-a.p.y,c.p.z-a.p.z});
        assert(p.x*p.x+p.y*p.y+p.z*p.z>.000001f);
        ++matiere[int(a.p.w)];
    }
    for(auto count:matiere)assert(count>0);

    auto image=[](const scene::Camera& vue,const scene::Pose& p,scene::V sommet){
        const float z=p.centre.z-vue.oeil.z+sommet.z*p.taille.z;
        const float x=p.centre.x-vue.oeil.x+sommet.x*p.taille.x;
        const float y=p.centre.y-vue.oeil.y+sommet.y*p.taille.y;
        const float ratio=vue.projection.x/vue.projection.y;
        return scene::V{x*vue.projection.z/(vue.monde.y*ratio*z),
                       y*vue.projection.z/(vue.monde.y*z),z};
    };
    float borne=2.f,disparite=0.f;
    for(const auto dims:{scene::V{1100,690,260,512},scene::V{440,680,480,500},
                        scene::V{1280,720,260,290},scene::V{400,720,480,205}}){
        for(float focale:{201.f,dims.w,630.f}){
            const scene::Camera vue={{dims.x,dims.y,focale},{420,dims.z},
                                     {},{},{0,0,12000}};
            auto virage=vue;virage.oeil={255,-196,12200};
            const auto nominal=cockpitmetal::montage(vue,false);
            const auto proche=cockpitmetal::montage(virage,false);
            const auto calme=cockpitmetal::montage(virage,true);
            float minDeplacement=1,maxDeplacement=0;
            for(const auto& a:mesh){
                const auto n=image(vue,nominal,a.p), p=image(virage,proche,a.p), q=image(virage,calme,a.p);
                assert(n.z>150&&p.z>=164&&p.z<=251);
                assert(n.y>.13&&n.y<.95f&&p.y>.13&&p.y<.95f);
                const float distance=std::min({std::abs(n.x),std::abs(p.x),std::abs(q.x)});
                // Large marge : les 73 % centraux restent libres même si
                // l'ouverture force la caméra à se décaler de plus de 2 m.
                assert(distance>.73f);
                borne=std::min(borne,distance);
                assert(std::abs(n.x-q.x)<.00001f&&std::abs(n.y-q.y)<.00001f);
                const auto mouvement=std::abs(p.x-n.x);
                assert(mouvement>.002f&&mouvement<.025f);
                minDeplacement=std::min(minDeplacement,mouvement);
                maxDeplacement=std::max(maxDeplacement,mouvement);
            }
            disparite=std::max(disparite,maxDeplacement-minDeplacement);
        }
    }
    assert(disparite>.005f);
    printf("Ferrures : %zu triangles / 1 dessin ; axe protégé ±%.3f NDC ; disparité de profondeur %.4f, nulle en Confort.\n",
           mesh.size()/3,borne,disparite);
}
