#pragma once
#include "RicocheyLevelData.h"
#include <algorithm>
#include <cmath>

namespace bossvoyage {

inline constexpr int variantes = 3;
inline constexpr int dureeOuverture = 90; // 0,75 s à 120 Hz, pas un tempo de rendu
inline constexpr float butVol = 1480.f; // garde la raquette avant les modules, y compris au débrayage
inline constexpr float positionPorte = 3500.f;
inline constexpr float epaisseurPorte = 148.f;
inline constexpr float longueurSecteur = 4210.f;

struct Ouverture { float largeur,hauteur; int etat; };
struct Horloge { int64 debut; float fraction; int active; };
extern "C" const char* ricochey_boss_nom(int);
extern "C" Ouverture ricochey_boss_porte(int,int,float,double,double);
extern "C" double ricochey_boss_vol(int64,int64,double,double);
extern "C" Horloge ricochey_boss_temps(int64,int64,int,int);

inline const char* nom(int variante){ return ricochey_boss_nom(variante); }
inline bool estBoss(const FRicocheyStageData& stage){
    return stage.Gates.Num()==1&&stage.Gates[0].Id=="verrou-boss-voyage";
}
inline int requis(const FRicocheyStageData& stage){
    if(!estBoss(stage))return 0;
    int nombre=0;
    for(const auto& b:stage.Obstacles)if(b.bBreakable)++nombre;
    return nombre;
}
inline bool progression(FRicocheyStageData& stage,int detruits,float fraction,
                        FVector2D monde={624.f,480.f}){
    if(!estBoss(stage))return false;
    auto& porte=stage.Gates[0];
    const auto sas=ricochey_boss_porte(requis(stage),detruits,fraction,monde.X,monde.Y);
    if(!sas.etat){porte.Holes.Reset();return false;}
    if(porte.Holes.IsEmpty()){
        FRicocheyHoleData h;
        h.Shape="rect";h.Mode="fixed";
        porte.Holes.Add(h);
    }
    porte.Holes[0].Width=sas.largeur;
    porte.Holes[0].Height=sas.hauteur;
    return sas.etat==2;
}
}
