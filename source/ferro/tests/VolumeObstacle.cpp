#include "VolumeObstacle.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace volume_obstacle;
    FRicocheyObstacleData boite;
    boite.Width=200;boite.Height=160;boite.Depth=240;
    boite.RotationX=27;boite.RotationY=-19;boite.Angle=41;
    const FVector2D centre(23,42);const double zCentre=1250;
    auto monde=[&](P p){
        constexpr double rad=3.14159265358979323846/180.;
        const double a=boite.RotationX*rad,b=boite.RotationY*rad,c=boite.Angle*rad;
        p={p.x*boite.Width,p.y*boite.Height,p.z*boite.Depth};
        p={p.x,std::cos(a)*p.y-std::sin(a)*p.z,std::sin(a)*p.y+std::cos(a)*p.z};
        p={std::cos(b)*p.x+std::sin(b)*p.z,p.y,-std::sin(b)*p.x+std::cos(b)*p.z};
        return P{std::cos(c)*p.x-std::sin(c)*p.y+centre.X,std::sin(c)*p.x+std::cos(c)*p.y+centre.Y,p.z+zCentre};
    };
    auto ligne=[&](Forme f,P p,P q){return coupe(f,local(boite,centre,zCentre,monde(p)),local(boite,centre,zCentre,monde(q)));};
    assert(ligne(Forme::boite,{0.,0.,-.7},{0.,0.,.7}));
    assert(ligne(Forme::boite,{.499,0.,-.7},{.499,0.,.7}));
    assert(!ligne(Forme::boite,{.501,0.,-.7},{.501,0.,.7}));
    assert(ligne(Forme::pyramide,{.1,.1,.0},{.1,.1,.45}));
    assert(!ligne(Forme::pyramide,{.45,.45,-.1},{.45,.45,.3}));
    assert(ligne(Forme::cone,{.24,0.,.2},{.24,0.,.45}));
    assert(!ligne(Forme::cone,{.49,.31,-.5},{.49,.31,.5}));
    assert(ligne(Forme::cylindre,{.499,0.,-.7},{.499,0.,.7}));
    assert(!ligne(Forme::cylindre,{.49,.49,-.7},{.49,.49,.7}));
    assert(ligne(Forme::sphere,{0.,0.,-.7},{0.,0.,.7}));
    assert(ligne(Forme::sphere,{.499,0.,-.011},{.499,0.,.011}));
    assert(!ligne(Forme::sphere,{.45,.45,-.5},{.45,.45,.5}));
    // Frôlement vraiment « entre facette et sphère » par le milieu d'un
    // carreau : à l'intérieur de r=0,5, mais hors du maillage dessiné.
    const double a=PI/96.;
    const P n{std::cos(a)*std::cos(a),std::sin(a),std::cos(a)*std::sin(a)};
    const P point{.49978*n.x,.49978*n.y,.49978*n.z};
    const P tang{-std::sin(a),0.,std::cos(a)};
    const P frole{point.x+tang.x*.001,point.y,point.z+tang.z*.001};
    assert(ligne(Forme::boite,point,frole)&&!ligne(Forme::sphere,point,frole));
    const P matiere{.49910*n.x,.49910*n.y,.49910*n.z};
    assert(ligne(Forme::sphere,matiere,matiere));
    // Deux segments locaux authentiquement observés sur l32_o00 :
    // sortie légitime puis rebond dans le volume au tick suivant utile.
    assert(!ligne(Forme::sphere,{-.098343516,.493995979,-.212678110},{-.083363875,.489005989,-.194467283}));
    assert(ligne(Forme::sphere,{-.04169410,.48015281,-.15488551},{-.02597906,.47702282,-.13669949}));
    puts("Volume incliné : la boîte borne le balayage, pyramide/cône/cylindre/sphère conservent leurs coins vides; la sphère suit ses facettes.");
}
