#pragma once
#include "ObstacleTrip.hpp"
#include "VolumeBrique.hpp"

namespace balayage {
using volume_obstacle::P;
using volume_brique::Face;

struct Noeud {
    int ax,ay,az,bx,by,bz;
    unsigned short premier,quantite,droite;
};
#include "VolumeBumperDonnees.inl"

struct Plan { double x,y,z,d; };
struct Tables {
    const Face* brique;
    const int (*sommets)[3];
    const unsigned short (*triangles)[3];
    const Noeud* arbre;
    const unsigned short* racines;
    const Plan* plans;
};
struct Requete {
    P a,b,angles;
    double mondeX,mondeY,centreZ,profondeur,t0,t1,debut,fin;
    obstacle_trip::Obstacle o;
    int forme;
};
struct Resultat {
    P point;
    double fraction,centre_x,centre_y;
    float temps;
    unsigned intervalles,parites,noeuds,triangles;
    bool contact,incertain,incomplet;
};
struct Compte {unsigned noeuds=0,triangles=0;bool incomplet=false;};
static_assert(std::size(Sommets)==2310 && std::size(Triangles)==4700);
static_assert(std::size(Arbre)==1917 && std::size(Racines)==3);
static_assert(sizeof(Noeud)==32 && offsetof(Noeud,droite)==28);
static_assert(sizeof(Tables)==48 && sizeof(Plan)==32);
static_assert(sizeof(Requete)==192 && offsetof(Requete,o)==136 && offsetof(Requete,forme)==188);
static_assert(sizeof(Resultat)==72 && offsetof(Resultat,temps)==48 && offsetof(Resultat,contact)==68);
static_assert(sizeof(Compte)==12 && offsetof(Compte,incomplet)==8);

inline const Tables& tables(){
    // Les plans ne rejettent que les cordes entièrement hors du maillage.
    // Les trois rayons du moteur confirment ensuite les contacts réels.
    static const auto plans=[](){
        std::array<Plan,26> p{};
        unsigned i=0;
        for(int x=-1;x<=1;++x)for(int y=-1;y<=1;++y)for(int z=-1;z<=1;++z){
            if(!x&&!y&&!z)continue;
            const double k=1./std::hypot(double(x),double(y),double(z));
            const P n{x*k,y*k,z*k};
            double d=-1.;
            for(const auto& v:volume_brique::SommetsBruts)
                d=std::max(d,n.x*(v[0]*1.e-6)+n.y*(v[1]*1.e-6)+n.z*(v[2]*1.e-6));
            p[i++]={n.x,n.y,n.z,d+4.e-6};
        }
        return p;
    }();
    static const Tables t{volume_brique::maillage().data(),Sommets,Triangles,Arbre,Racines,plans.data()};
    return t;
}

extern "C" Resultat trip_balayer(const Requete&,const Tables&);
inline Resultat chercher(const FRicocheyObstacleData& o,FVector2D monde,double centre,
                         P a,P b,double t0,double t1,double debut,double fin,int forme){
    const int mode=o.Mode=="fixed"?0:o.Mode=="move_ab"?1:o.Mode=="move_x"?2:o.Mode=="move_y"?3:-1;
    return trip_balayer({a,b,{o.RotationX,o.RotationY,o.Angle},monde.X,monde.Y,centre,o.Depth,
                          t0,t1,debut,fin,obstacle_trip::donnees(o,mode),forme},tables());
}
}
