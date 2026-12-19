#pragma once
#include "Scene.hpp"

// Ferrures du poste pilotage, propres au rendu Metal natif.
// Ni volumes de jeu, ni ombres dans le tunnel : le reflet HDR est celui de
// l'aluminium brossé et les pièces restent fixées en périphérie de l'œil.
namespace cockpitmetal {
constexpr int surface = 15; // voir branche matière dans Jeu.metal
static_assert(int(scene::Vegetal)+1==surface);

struct Point {float x=0,y=0,z=0;};
inline Point soustraire(Point a,Point b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Point produit(Point a,Point b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Point normaliser(Point p){
    const auto d=std::sqrt(p.x*p.x+p.y*p.y+p.z*p.z);
    return d>.0001f?Point{p.x/d,p.y/d,p.z/d}:Point{0,0,-1};
}

// Les dimensions de construction sont des rapports tangents multipliés
// par une profondeur (cm). La projection du jeu et les normales restent
// 3D ; le cadre peut donc garder la même marge aux deux formats.
template<class Sommet>
std::vector<Sommet> maillage(){
    std::vector<Sommet> mesh;mesh.reserve(1152);
    auto tri=[&](Point a,Point b,Point c,float mat,float rugosite,bool dos=false){
        if(dos)std::swap(b,c);
        const auto n=normaliser(produit(soustraire(b,a),soustraire(c,a)));
        for(auto p:{a,b,c})mesh.push_back({{p.x,p.y,p.z,mat},{n.x,n.y,n.z,rugosite}});
    };
    auto quad=[&](Point a,Point b,Point c,Point d,float mat,float rugosite,bool dos=false){
        tri(a,b,c,mat,rugosite,dos);tri(a,c,d,mat,rugosite,dos);
    };
    for(float sens:{-1.f,1.f}){
        auto point=[&](float u,float v,float z){return Point{sens*u*z,v*z,z};};
        const bool droite=sens>0, inverse=sens<0;
        auto forme=[&](float u0,float u1,float v0,float v1,float biais,float coupe,float z){
            // Profil chanfreiné, fuyant vers la charnière haute.
            auto p=[&](float u,float v){return point(u+biais*(v1-v),v,z);};
            return std::array<Point,8>{p(u0+coupe,v0),p(u1-coupe,v0),
                p(u1,v0+coupe),p(u1,v1-coupe),p(u1-coupe,v1),p(u0+coupe,v1),
                p(u0,v1-coupe),p(u0,v0+coupe)};
        };
        auto peau=[&](const std::array<Point,8>& a,const std::array<Point,8>& b,float mat,float rough){
            for(int i=0;i<8;i++){const int j=(i+1)%8;quad(a[i],b[i],b[j],a[j],mat,rough,inverse);}
        };
        auto opercule=[&](const std::array<Point,8>& a,float mat,float rough){
            for(int i=1;i<7;i++)tri(a[0],a[i+1],a[i],mat,rough,inverse);
        };
        const auto dos=forme(.759f,1.067f,.183f,.851f,.124f,.033f,251);
        const auto ceinture=forme(.766f,1.064f,.214f,.837f,.121f,.029f,187);
        const auto tranche=forme(.781f,1.045f,.237f,.816f,.121f,.025f,180);
        const auto insert=forme(.793f,1.036f,.254f,.798f,.121f,.021f,179);
        peau(dos,ceinture,0,.53f);peau(ceinture,tranche,1,.29f);
        peau(tranche,insert,3,.75f);opercule(insert,0,.42f);

        // Pont étroit en alu clair, entièrement pris dans l'épaisseur de
        // la ferrure ; un décroché laisse lire son relief dans le reflet.
        const auto appui=forme(.804f,.970f,.335f,.650f,.079f,.020f,175);
        const auto face=forme(.818f,.956f,.351f,.635f,.079f,.015f,169);
        peau(appui,face,1,.36f);opercule(face,1,.49f);

        // Vis encastrées (chanfrein, tête et fente au niveau de la plaque).
        auto vis=[&](float u,float v,float r){
            constexpr int N=14;
            auto anneau=[&](int i,float facteur,float z){
                const float a=2.f*3.14159265358979323846f*i/N;
                return point(u+r*facteur*std::cos(a),v+1.4f*r*facteur*std::sin(a),z);
            };
            for(int i=0;i<N;i++){
                quad(anneau(i,1,169.2f),anneau(i,.79f,164.5f),
                     anneau(i+1,.79f,164.5f),anneau(i+1,1,169.2f),droite?2:1,.32f,inverse);
                tri(point(u,v,164.5f),anneau(i+1,.79f,164.5f),anneau(i,.79f,164.5f),droite?2:1,.41f,inverse);
            }
            const auto f1=point(u-r*.54f,v-r*.31f,164.30f),f2=point(u+r*.53f,v+r*.11f,164.30f);
            quad(f1,point(u-r*.57f,v-r*.12f,164.30f),point(u+r*.50f,v+r*.30f,164.30f),f2,3,.78f,inverse);
        };
        vis(.858f,.407f,.0157f);vis(.841f,.568f,.0157f);
        // Fente de service rappelant les pièces du pupitre, non émissive.
        for(int i=0;i<3;i++){
            const float v=.478f+i*.0148f;
            quad(point(.842f,v,168.8f),point(.917f,v-.008f,168.8f),
                 point(.917f,v-.013f,168.8f),point(.842f,v-.005f,168.8f),3,.77f,inverse);
        }
    }
    return mesh;
}
inline scene::Pose montage(const scene::Camera& vue,bool confort){
    const float aspect=vue.projection.x/std::max(1.f,vue.projection.y);
    const float y=vue.monde.y/std::max(1.f,vue.projection.z), x=y*aspect;
    // Le déport de la caméra dans un passage n'entraîne qu'un petit
    // parallaxe de la pièce physique. En Confort, la pièce reste centrée.
    auto decalage=[&](float oeil,float echelle){return confort?0.f:std::clamp(oeil*.032f,-3.65f*echelle,3.65f*echelle);};
    scene::Pose p{};
    p.centre={vue.oeil.x-decalage(vue.oeil.x,x),vue.oeil.y-decalage(vue.oeil.y,y),vue.oeil.z,float(surface)};
    p.taille={x*(aspect<1?1.047f:1.f),y,1,0};
    p.teinte={1,1,1,1};
    return p;
}
}
