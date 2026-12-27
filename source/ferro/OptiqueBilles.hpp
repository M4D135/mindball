#pragma once
#include "Scene.hpp"
#ifdef RICOCHEY_VOYAGE_VIRAGE
#include "OptiqueVirage.hpp"
#endif
#include <optional>

// Corridors de lisibilité pour les billes visibles, dans le même espace
// elliptique que le masque de Composition.metal.
namespace optiquebilles {
constexpr unsigned maximum=6; // plafond total de RicocheySimulation
constexpr float RayonMinimal=.075f, Pourtour=.117f, EtirementX=1.15f;
struct Masques {std::array<scene::V,maximum> zones{};unsigned nombre=0;};
inline std::optional<scene::V> projeter(const scene::Camera& c,const scene::Pose& balle){
    float z=balle.centre.z-c.oeil.z,dx=balle.centre.x-c.oeil.x,dy=balle.centre.y-c.oeil.y;
#ifdef RICOCHEY_VOYAGE_VIRAGE
    if(optiquevirage::actif(c,balle.centre.z)){
        const auto p=optiquevirage::relatif(c,balle.centre.x,balle.centre.y,balle.centre.z);
        z=p.z;dx=p.x;dy=p.y;
    }
#endif
    if(z<=2.f||c.projection.x<=0.f||c.projection.y<=0.f||c.monde.y<=0.f)return {};
    const float echelle=c.projection.z/c.monde.y;
    const float aspect=c.projection.y/c.projection.x;
    const float x=.5f+.5f*dx*echelle*aspect/z,y=.5f+.5f*dy*echelle/z;
    const float rayonMonde=.5f*std::max({balle.taille.x,balle.taille.y,balle.taille.z});
    // Cercle qui englobe même le rectangle projeté des points extrêmes :
    // côté proche, déport hors axe et petite réserve de rééchantillonnage.
    const float rayonProjete=.5f*echelle*rayonMonde/std::max(2.f,z-rayonMonde);
    const float rayon=std::max(RayonMinimal, rayonProjete*
        std::hypot((1.f+std::abs(dx)/z)*aspect*EtirementX,1.f+std::abs(dy)/z)+.012f);
    if(x+rayon/EtirementX<0.f||x-rayon/EtirementX>1.f||y+rayon<0.f||y-rayon>1.f)return {};
    return scene::V{x,y,rayon,0};
}
inline Masques construire(const scene::Scene& s,unsigned limite=maximum){
    Masques masques;
    for(const auto& objet:s.objets){
        if(masques.nombre==std::min(limite,maximum))break;
        if(int(objet.pose.centre.w)!=scene::Chrome)continue;
        if(auto p=projeter(s.vue,objet.pose))masques.zones[masques.nombre++]=*p;
    }
    return masques;
}
}
