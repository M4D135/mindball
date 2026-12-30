#pragma once
#include "Partie.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace realisationdemo {
enum class Genre { Cockpit, Poursuite, Laterale, Passage, Baie };
struct Point {float x=0,y=0,z=0;};
struct Plan {
    Genre genre=Genre::Cockpit;
    Point oeil{};
    float lacet=0,tangage=0,focale=0;
    explicit operator bool() const{return genre!=Genre::Cockpit;}
};
// Adaptateur de lecture de la partie. Les tableaux ne quittent pas l'hôte.
using Stage=FRicocheyStageData;
struct Porte {float z,epaisseur;};
struct Bloc {float z,largeur,hauteur,profondeur,excursion;};
struct Decor {
    const Stage* niveau;float longueur;size_t portes,obstacles,aimants;
    Porte (*porte)(const Stage*,size_t);
    Bloc (*bloc)(const Stage*,size_t);
    float (*aimant)(const Stage*,size_t);
};
struct Bille {FVector2D p,v;float z,vz;FVector2D spin;};
struct Instant {
    int64 tick;double travel;float vitesse;int section;Bille bille;float choc;
    bool collee,differee,contact,demo90;FVector2D monde;float focale;bool baie;
};
struct Lecture {
    const Partie* partie;Instant instant;Decor decor;size_t evenements,capsules,extras;
    uint8 (*evenement)(const Partie*,size_t);
    bool (*capsule)(const Partie*,size_t,float&);
    Bille (*extra)(const Partie*,size_t);
};
inline Decor lire(const Stage& s){
    return {&s,s.Span,s.Gates.size(),s.Obstacles.size(),s.Magnets.size(),
        [](const Stage* s,size_t i)->Porte{const auto& g=s->Gates[i];return {g.Z,g.Thickness};},
        [](const Stage* s,size_t i)->Bloc{
            const auto& o=s->Obstacles[i];
            const bool mobile=o.Mode.Equals("move_z",ESearchCase::IgnoreCase)||o.Mode.Equals("orbit",ESearchCase::IgnoreCase);
            return {o.Z,o.Width,o.Height,o.Depth,mobile?o.Amplitude:0.f};
        },
        [](const Stage* s,size_t i){return s->Magnets[i].Z;}};
}
inline Bille bille(const auto& e){return {e.Ball,e.BallVelocity,e.BallDepth,e.BallDepthVelocity,e.BallSpin};}
inline Lecture lire(const Partie& p){
    const auto& e=p.etat();const auto& s=p.stage();
    return {&p,{e.Tick,e.Travel,e.Speed,e.Stage,bille(e),p.chocCoque(),e.bBallStuck,e.bServiceDiffere,
            !p.contactsVisuels().empty(),p.presentation90(),p.monde(),p.focale(false),s.Theme.BaieSpatiale},
        lire(s),p.evenements().size(),s.PowerUps.size(),e.ExtraBalls.size(),
        [](const Partie* p,size_t i){return uint8(p->evenements()[i].Type);},
        [](const Partie* p,size_t i,float& z){z=p->stage().PowerUps[i].Z;return !p->pris(int(i));},
        [](const Partie* p,size_t i){return bille(p->etat().ExtraBalls[i]);}};
}
struct Realisateur;
extern "C" {
    void ferro_demo_pas(Realisateur&,const Lecture&,bool,bool,double,double,bool);
    void ferro_demo_cockpit(Realisateur&,int64);
    void ferro_demo_debut(Realisateur&);
    bool ferro_demo_rebond(const Lecture&);
    bool ferro_demo_action(const Lecture&);
    bool ferro_demo_prevoir(const Lecture&,double);
    bool ferro_demo_volume(const Decor&,double,double);
    bool ferro_demo_cadre(const Plan&,double,float,float);
    bool ferro_demo_format(double,double);
    float ferro_demo_position(double);
    void ferro_demo_regarder(Genre,Point,Point,float,Plan&);
    void ferro_demo_interpoler(const Plan&,const Plan&,float,Plan&);
}
inline bool format(double w,double h){return ferro_demo_format(w,h);}
inline float positionNavette(const Partie& p){return ferro_demo_position(p.etat().Travel);}
inline Plan regarder(Genre g,Point o,Point c,float f){Plan q;ferro_demo_regarder(g,o,c,f,q);return q;}
inline bool navetteCadree(const Plan& p,double z,float a,float h){return ferro_demo_cadre(p,z,a,h);}
inline bool volumeLibre(const Stage& s,double a,double b){return ferro_demo_volume(lire(s),a,b);}
inline bool rebondPorteur(const Partie& p){return ferro_demo_rebond(lire(p));}
inline bool actionVisible(const Partie& p){return ferro_demo_action(lire(p));}
inline bool actionBientot(const Partie& p,double s){return ferro_demo_prevoir(lire(p),s);}

struct Realisateur {
    Plan plan{},planPrecedent{};
    float fondu=0;
    int64 debut=0,prochain=0,jusque=0;
    int section=0,index=0,cote=0;
    double borneFixe=0.;
    Realisateur(){nouveau();}
    void nouveau(){ferro_demo_debut(*this);}
    void cockpit(int64 t){ferro_demo_cockpit(*this,t);}
    static Plan interpoler(const Plan& a,const Plan& b,float u){
        Plan q;ferro_demo_interpoler(a,b,u,q);return q;
    }
    void pas(const Partie& p,bool demo,bool confort,double w,double h,bool vision){
        ferro_demo_pas(*this,lire(p),demo,confort,w,h,vision);
    }
};
static_assert(sizeof(Instant)==112 && offsetof(Instant,monde)==88);
static_assert(sizeof(Decor)==64 && offsetof(Decor,porte)==40);
static_assert(sizeof(Lecture)==232 && offsetof(Lecture,evenement)==208);
static_assert(sizeof(Plan)==28 && offsetof(Plan,lacet)==16);
static_assert(sizeof(Realisateur)==112 && offsetof(Realisateur,debut)==64 && offsetof(Realisateur,borneFixe)==104);
}
