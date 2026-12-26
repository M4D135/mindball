#pragma once
#include "RicocheyLevelData.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace volume_obstacle {
struct P {double x,y,z;};
enum class Forme {boite,pyramide,cone,cylindre,sphere};
inline P local(const FRicocheyObstacleData& b,FVector2D centre,double zCentre,P p){
    constexpr double rad=3.14159265358979323846/180.;
    const double ax=b.RotationX*rad,ay=b.RotationY*rad,az=b.Angle*rad;
    const double cx=std::cos(ax),sx=std::sin(ax),cy=std::cos(ay),sy=std::sin(ay),
        cz=std::cos(az),sz=std::sin(az);
    const double x=p.x-centre.X,y=p.y-centre.Y,z=p.z-zCentre;
    // Inverse de tourner() (Metal Rx puis Ry puis Rz), identique à la
    // transformation de navigation; la forme est ensuite dans son GLB normalisé.
    const double u=cz*x+sz*y,v=-sz*x+cz*y;
    return {(cy*u-sy*z)/b.Width,(cx*v+sx*(sy*u+cy*z))/b.Height,
            (-sx*v+cx*(sy*u+cy*z))/b.Depth};
}
inline bool coupe(Forme forme,P a,P b){
    constexpr double pi=3.14159265358979323846;
    double lo=0.,hi=1.;
    auto demiEspace=[&](P n,double d){
        const auto f=[&](P p){return n.x*p.x+n.y*p.y+n.z*p.z-d;};
        const auto gauche=f(a),droite=f(b);
        constexpr double eps=2e-6; // éliminer les flottements au bord du maillage
        const auto x=gauche+eps,y=droite+eps;
        if(x>0.&&y>0.)return false;
        if(x<=0.&&y<=0.)return true;
        const double t=x/(x-y);
        if(x>0.)lo=std::max(lo,t);else hi=std::min(hi,t);
        return lo<=hi;
    };
    if(forme==Forme::sphere){
        // Le GLB de la sphère a 48 bandes latitude et 96 secteurs. Chaque
        // carreau (deux triangles coplanaires) définit un plan du volume
        // convexe. Sphere externe/interne = raccourcis sûrs, seuls les
        // passages dans le mince intervalle consultent les facettes.
        const auto d=P{b.x-a.x,b.y-a.y,b.z-a.z};
        const double l2=d.x*d.x+d.y*d.y+d.z*d.z;
        const double t=l2>0.?std::clamp(-(a.x*d.x+a.y*d.y+a.z*d.z)/l2,0.,1.):0.;
        const auto q=P{a.x+t*d.x,a.y+t*d.y,a.z+t*d.z};
        const double r2=q.x*q.x+q.y*q.y+q.z*q.z;
        if(r2>=.25)return false;
        // La distance minimale des plans à l'origine excède 0,4994,
        // y compris près des pôles. Marge supérieure à l'epsilon.
        if(r2<.499*.499)return true;
        constexpr unsigned n=96,m=48;
        static const auto azimut=[](){
            std::array<P,n> out{};
            for(unsigned j=0;j<n;++j){
                const double angle=(j+.5)*2.*pi/n;
                out[j]={std::cos(angle),0.,std::sin(angle)};
            }
            return out;
        }();
        struct Bande{double inverseNorme,y,limite;};
        static const auto bandes=[](){
            std::array<Bande,m> out{};
            for(unsigned k=0;k<m;++k){
                const double a=(double(k)/m-.5)*pi,b=(double(k+1)/m-.5)*pi;
                const double y0=.5*std::sin(a),y1=.5*std::sin(b);
                const double cosSecteur=std::cos(pi/n);
                const double r0=.5*std::cos(a)*cosSecteur,r1=.5*std::cos(b)*cosSecteur;
                const double pente=(r1-r0)/(y1-y0);
                const double i=1./std::hypot(1.,pente);
                out[k]={i,-pente*i,(r0-pente*y0)*i};
            }
            return out;
        }();
        for(const auto& bande:bandes)for(const auto& dir:azimut)
            if(!demiEspace({dir.x*bande.inverseNorme,bande.y,dir.z*bande.inverseNorme},bande.limite))return false;
        return true;
    }
    for(const auto n:{P{1,0,0},P{-1,0,0},P{0,1,0},P{0,-1,0},P{0,0,1},P{0,0,-1}})
        if(!demiEspace(n,.5))return false;
    if(forme==Forme::boite)return true; // enveloppe, pas les détails de Brique/Bumper
    if(forme==Forme::pyramide){
        for(const auto n:{P{1,0,-.5},P{-1,0,-.5},P{0,1,-.5},P{0,-1,-.5}})
            if(!demiEspace(n,.25))return false;
        return true;
    }
    // Anneaux Cône/Cylindre des GLB : 48 sommets à rayon .5, plans
    // mesurés et verrouillés dans le test des ressources. Pointe du cône
    // à z=-.5, fond à +.5. Intersection de demi-espaces = segment exact.
    const double r=.5*std::cos(pi/48.);
    static const auto normales=[](){
        std::array<P,48> out{};
        for(unsigned i=0;i<out.size();++i){
            const auto theta=(i+.5)*2.*pi/out.size();
            out[i]={std::cos(theta),std::sin(theta),0.};
        }
        return out;
    }();
    for(auto n:normales){
        const bool cone=forme==Forme::cone;
        if(cone)n.z=-r;
        if(!demiEspace(n,cone?r*.5:r))return false;
    }
    return true;
}
}
