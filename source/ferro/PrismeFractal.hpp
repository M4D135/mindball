#pragma once
#include "Scene.hpp"
#include <numbers>

namespace prismefractal {
inline constexpr int profondeur=3;
inline constexpr int limite=8;
struct Point {float x,y,z;};
inline Point operator+(Point a,Point b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Point operator-(Point a,Point b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Point operator*(Point a,float k){return {a.x*k,a.y*k,a.z*k};}
inline Point produit(Point a,Point b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Point axe(Point a){return a*(1.f/std::max(.0001f,std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z)));}
inline Point enveloppe(Point a){a.x=std::clamp(a.x,0.f,.99f);return a;}
template<class Sommet>
std::vector<Sommet> maillage(){
    std::vector<Sommet> mesh;
    auto triangle=[&](Point a,Point b,Point c,float rang){
        const Point n=axe(produit(b-a,c-a));
        for(auto p:{a,b,c})mesh.push_back({{p.x,p.y,p.z,rang},{n.x,n.y,n.z,1.f}});
    };
    auto arbre=[&](auto&& suite,Point p,Point direction,int rang,float echelle)->void{
        const auto d=axe(direction);
        const auto a=axe(produit(d,Point{0.f,0.f,1.f})),b=axe(produit(d,a));
        constexpr int facettes=5;
        std::array<Point,facettes> pied{},anneau{};
        const auto milieu=p+d*(echelle*.59f);
        const auto pointe=enveloppe(p+d*echelle);
        for(int i=0;i<facettes;++i){
            const float t=float(i)*2.f*std::numbers::pi_v<float>/facettes;
            const auto r=a*std::cos(t)+b*std::sin(t);
            pied[i]=enveloppe(p+r*(echelle*.17f));
            anneau[i]=enveloppe(milieu+r*(echelle*.22f));
        }
        for(int i=0;i<facettes;++i){
            const int j=(i+1)%facettes;
            triangle(pied[i],pied[j],anneau[j],float(rang));
            triangle(pied[i],anneau[j],anneau[i],float(rang));
            triangle(anneau[i],anneau[j],pointe,float(rang));
        }
        if(rang==profondeur)return;
        // Trois directions appartenant toujours à la veine du parent.
        for(int k=-1;k<=1;++k){
            const auto survient=enveloppe(p+d*(echelle*(k==0?.79f:.52f)));
            const auto variation=k==0?b*.53f:a*(.69f*k)-b*.24f;
            suite(suite,survient,d+variation,rang+1,echelle*(k==0?.48f:.54f));
        }
    };
    arbre(arbre,{0,0,0},{.80f,-.41f,.34f},0,.75f);
    return mesh;
}
inline scene::Pose montage(float z,float cote,float hauteur,const scene::Camera& vue,float dose){
    scene::Pose p{};
    const float avant=z-vue.oeil.z;
    const float entree=std::clamp((avant-300.f)/380.f,0.f,1.f);
    const float fin=1.f-std::clamp((avant-2700.f)/950.f,0.f,1.f);
    p.centre={cote*vue.monde.x,hauteur*vue.monde.y,z,float(scene::Fer)};
    p.taille={.205f*vue.monde.x,.80f*vue.monde.y,355.f,0};
    p.angles.y=cote>0.f?180.f:0.f;
    p.teinte={.48f,1.f,.72f,.91f*dose*entree*entree*fin*fin};
    p.matiere={cote,0,0,-32.f};
    return p;
}
} // namespace prismefractal
