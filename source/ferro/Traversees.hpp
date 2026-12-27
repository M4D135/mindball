#pragma once
#include "Cordes.hpp"
#include <array>
#include "ObstacleTrip.hpp"

// L’hôte donne les contours et les états de départ. Le calcul du
// mouvement et les décisions de contact restent dans traversee.rs.
namespace traversee {
struct Impact {
    double distance;
    float vitesse;
    int32 vies;
    bool trip,perfore,ruee,cassable,revient,boss,extra,avance;
};
struct Degat {
    int32 vies;
    bool perce,brise,touche;
    uint8 etat;
};
static_assert(sizeof(Impact)==24 && offsetof(Impact,trip)==16);
static_assert(sizeof(Degat)==8 && offsetof(Degat,etat)==7);
static_assert(sizeof(std::array<double,2>)==2*sizeof(double));
extern "C" void trip_recaler_passages(uint8*,const std::array<double,2>*,int32,double,bool,bool);
extern "C" uint8 trip_origine(double,double,double,bool,uint8,bool);
extern "C" Degat trip_impact_obstacle(const Impact&);
struct Trajet {
    FVector2D depart,arrivee;
    double z0,z1;
    FVector2D echelle;
    int64 avant,apres;
    bool libre,extra;
};
struct Contact {
    double x,y,profondeur,surface,centre;
    uint8 etat;
    bool touche,fond;
};
struct Cible {
    double face,dos;
    float monde[2];
    bool apercu;
    uint8 etat;
    bool cassable;
};
struct Bord {
    FVector2D depart,arrivee,vitesse,effet,echelle;
    float monde[2],temps[2];
};
static_assert(sizeof(Trajet)==88 && offsetof(Trajet,libre)==80);
static_assert(sizeof(Contact)==48 && offsetof(Contact,etat)==40);
static_assert(sizeof(Cible)==32 && offsetof(Cible,etat)==25);
static_assert(sizeof(Bord)==96 && offsetof(Bord,temps)==88);
extern "C" bool trip_sans_sonde(const Trajet&,const Cible&,bool,uint8&);
extern "C" bool trip_bord(Bord&,const cordes::Trou*,std::size_t);
extern "C" Contact trip_porte(const Trajet&,const Cible&,const cordes::Trou*,std::size_t);
extern "C" Contact trip_bloc(const Trajet&,const Cible&,const obstacle_trip::Obstacle&,float,bool);
extern "C" bool trip_libre(const FVector2D&,const float*,float,const cordes::Trou*,std::size_t);
}
