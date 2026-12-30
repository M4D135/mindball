#pragma once
// Le tracé, son inverse et les intersections avec la coque sont dans
// ferro-arcade/src/voyage.rs. Les sections libres sont dans ricochey::partie::trajet.
namespace viragevoyage {
constexpr double rayon=4800., demi=800., longueur=2.*demi, lateral=.63;
struct Bille {double x,y,vx,vy,sx,sy;float profondeur,vz;};
struct Pas {Bille bille;unsigned char axes;};
static_assert(sizeof(Bille)==56 && sizeof(Pas)==64);
extern "C" Pas ricochey_virage(Bille,double,double,double,double,double,double);
struct Rappel {
    double oeilX,oeilY,oeilZ,cadre,debut,mondeX,mondeY,sx,sy;
    float largeur,hauteur,demi,x,y,w,h;
};
static_assert(sizeof(Rappel)==104);
extern "C" float ferro_visibilite_rappel(const Rappel&,double,double);
}
