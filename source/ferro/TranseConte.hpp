#pragma once
#include "Scene.hpp"
#include <numbers>

namespace transeconte {
struct Point {float x,y,z;};
inline Point operator+(Point a,Point b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Point operator-(Point a,Point b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Point operator*(Point p,float s){return {p.x*s,p.y*s,p.z*s};}
inline Point unitaire(Point p){
    const float r=std::sqrt(p.x*p.x+p.y*p.y+p.z*p.z);
    return p*(1.f/std::max(r,.0001f));
}
inline constexpr float pi=std::numbers::pi_v<float>;

template<class Sommet,class Ligne>
void tube(std::vector<Sommet>& m,int troncons,Ligne ligne,float rayon){
    constexpr int pans=8;
    auto sommet=[&](int i,int j){
        const float u=float(i)/troncons,t=float(j)*2.f*pi/pans;
        const Point c=ligne(u);
        const Point a=ligne(u+.001f)-ligne(u-.001f);
        const Point lat=unitaire({a.y,-a.x,0.f});
        const Point n=lat*std::cos(t)+Point{0,0,std::sin(t)};
        const Point p=c+n*(rayon*(.70f+.30f*std::sin(pi*u)));
        return Sommet{{p.x,p.y,p.z,u},{n.x,n.y,n.z,1.f}};
    };
    for(int i=0;i<troncons;++i)for(int j=0;j<pans;++j){
        const auto a=sommet(i,j),b=sommet(i+1,j),c=sommet(i+1,j+1),d=sommet(i,j+1);
        m.insert(m.end(),{a,b,c,a,c,d});
    }
}
template<class Sommet>
std::vector<Sommet> maillage(bool rond=false){
    std::vector<Sommet> m;
    // Arche sculptée asymétrique. Le rayon minimal entoure le rectangle
    // de sécurité, même lorsque celui-ci est incliné dans le vrai sas.
    auto arc=[&](float u,float ecart){
        const float t=-1.83f+3.46f*u,x=std::sin(t),y=-std::cos(t);
        // Une norme infinie exacte garantit le dégagement aux diagonales.
        const float degagement=rond?1.f:1.f/std::max(std::abs(x),std::abs(y));
        const float galbe=degagement+ecart+(rond?.048f:.104f)*std::sin(3.1f*t-.4f);
        return Point{x*galbe,y*galbe-(rond?.019f:.073f)*(1.f-u),-.18f-.64f*u*u+
                     .63f*std::sin(pi*u)};
    };
    tube(m,34,[&](float u){return arc(u,rond?.24f:.31f);},rond?.059f:.073f);
    tube(m,32,[&](float u){return arc(u,rond?.35f:.49f);},rond?.039f:.041f);
    // Volute suspendue au linteau, en vrai tube, hors de l’ouverture.
    tube(m,30,[&](float u){
        const float t=.55f+8.45f*u,r=.215f-.171f*u;
        return Point{1.405f+r*std::cos(t),-.27f+r*1.12f*std::sin(t),
                     -.57f+1.06f*u+.24f*std::cos(t)};
    },.047f);
    return m;
}
inline scene::Pose montage(const scene::Dessin& objet,const scene::PorteActive& porte,
                           const scene::Camera& vue,float dose){
    scene::Pose p{};
    if(porte.trous.Num()!=1||dose<=.001f)return p;
    const auto& h=porte.trous[0];
    const float angle=h.Rotation*(pi/180.f);
    const float c=std::abs(std::cos(angle)),s=std::abs(std::sin(angle));
    const bool rond=h.Shape=="round";
    const float rx=.5f*(rond?h.Width:h.Width*c+h.Height*s),ry=.5f*(rond?h.Height:h.Width*s+h.Height*c);
    if(rx<32.f||ry<40.f)return p;
    const float z=objet.pose.centre.z,avant=z-vue.oeil.z;
    if(avant<290.f||avant>4700.f)return p;
    const float entree=std::clamp((avant-290.f)/145.f,0.f,1.f);
    const float fin=1.f-std::clamp((avant-3650.f)/1050.f,0.f,1.f);
    p.centre={float(h.X),float(h.Y),z-14.f,float(scene::Fer)};
    p.taille={rx,ry,30.f,z};
    if(rond)p.angles.z=h.Rotation;
    p.teinte={.92f,.33f,.71f,.82f*dose*entree*entree*fin*fin*objet.pose.teinte.w};
    p.matiere.w=-31.f;
    return p;
}
} // namespace transeconte
