#pragma once
#include "Scene.hpp"
#ifdef RICOCHEY_VOYAGE_VIRAGE
#include "OptiqueVirage.hpp"
#endif
#include <numbers>
#include <optional>
#include <limits>

namespace optiquepassage {
inline constexpr unsigned maximum=4;
using Rectangles=std::array<scene::V,maximum>;
inline scene::V boite(float x0,float y0,float x1,float y1){
    return {.5f*(x0+x1),.5f*(y0+y1),.5f*(x1-x0),.5f*(y1-y0)};
}
inline std::optional<scene::V> projeter(const scene::Camera& c,const FRicocheyHoleData& h,float z,float epaisseur){
#ifdef RICOCHEY_VOYAGE_VIRAGE
    const float face=z;
#endif
    z-=c.oeil.z;
    if(z+epaisseur<=2.f||c.monde.y<=0.f||c.projection.x<=0.f||c.projection.y<=0.f)return {};
    // Même rotation et Y que le maillage porte. Projeter les 8 coins
    // du prisme englobant protège aussi le chambranle vu de biais.
    const float a=h.Rotation*std::numbers::pi_v<float>/180.f,co=std::abs(std::cos(a)),si=std::abs(std::sin(a));
    const float rx=.5f*(co*h.Width+si*h.Height)+12.f,ry=.5f*(si*h.Width+co*h.Height)+12.f;
    constexpr float inf=std::numeric_limits<float>::infinity();
    float x0=inf,y0=inf,x1=-inf,y1=-inf;
#ifdef RICOCHEY_VOYAGE_VIRAGE
    if(optiquevirage::actif(c,face+epaisseur)){
        const auto r=optiquevirage::cadre(c,h.X,h.Y,rx,ry,face,face+epaisseur);
        x0=r.x;y0=r.y;x1=r.z;y1=r.w;
    }else
#endif
    for(float d:{std::max(2.f,z),std::max(2.f,z+epaisseur)}){
        const float sy=.5f*c.projection.z/(c.monde.y*d),sx=sy*c.projection.y/c.projection.x;
        x0=std::min(x0,.5f+(h.X-rx-c.oeil.x)*sx);
        x1=std::max(x1,.5f+(h.X+rx-c.oeil.x)*sx);
        y0=std::min(y0,.5f+(h.Y-ry-c.oeil.y)*sy);
        y1=std::max(y1,.5f+(h.Y+ry-c.oeil.y)*sy);
    }
    if(x1<=0.f||x0>=1.f||y1<=0.f||y0>=1.f)return {};
    return boite(std::clamp(x0,0.f,1.f),std::clamp(y0,0.f,1.f),
                 std::clamp(x1,0.f,1.f),std::clamp(y1,0.f,1.f));
}
inline Rectangles construire(const scene::Scene& s){
    Rectangles out{};
    unsigned n=0;
    for(const auto& o:s.objets)if(o.porte>=0){
        const auto& g=s.portes[o.porte];
        for(const auto& h:g.trous)if(const auto p=projeter(s.vue,h,o.pose.centre.z,g.epaisseur)){
            const float dx=std::abs(p->x-.5f)+p->z,dy=std::abs(p->y-.5f)+p->w;
            // La zone fixe centrale laisse déjà une réserve de lecture.
            if(std::hypot(1.05f*dx,dy)<.245f)continue;
            if(n<maximum){out[n++]=*p;continue;}
            const auto v=out.back();
            out.back()=boite(std::min(v.x-v.z,p->x-p->z),std::min(v.y-v.w,p->y-p->w),
                             std::max(v.x+v.z,p->x+p->z),std::max(v.y+v.w,p->y+p->w));
        }
    }
    return out;
}
} // namespace optiquepassage
