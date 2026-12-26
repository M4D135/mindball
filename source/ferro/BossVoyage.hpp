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

inline constexpr const char* nom(int variante){
    return variante==1?"NAUTILE":variante==2?"CŒUR SPECTRAL":"SENTINELLE";
}
inline bool estBoss(const FRicocheyStageData& stage){
    return stage.Gates.Num()==1&&stage.Gates[0].Id=="verrou-boss-voyage";
}
inline int requis(const FRicocheyStageData& stage){
    if(!estBoss(stage))return 0;
    int nombre=0;
    for(const auto& b:stage.Obstacles)if(b.bBreakable)++nombre;
    return nombre;
}
inline FRicocheyStageData fabriquer(int variante){
    variante=std::clamp(variante,0,variantes-1);
    FRicocheyStageData stage;
    stage.Name=nom(variante);
    stage.Status="voyage";
    stage.Span=longueurSecteur;
    stage.Theme.Light="dark";
    stage.Theme.Saturation=.72f;
    stage.Theme.ValueScale=.51f;
    FRicocheyGateData porte;
    porte.Id="verrou-boss-voyage";
    porte.Cover="plein"; porte.Z=positionPorte; porte.Thickness=epaisseurPorte;
    porte.bOpaque=true; porte.bBreakable=false;
    // Aucun trou caché : la géométrie et les collisions voient la même cloison.
    stage.Gates.Add(porte);

    auto cible=[&](const char* id,const char* forme,const char* ton,float x,float y,float z,float w,float h,float d,int coups,
                   const char* mode="fixed",float amplitude=0.f,float vitesse=1.f,float phase=0.f,bool noyau=false){
        FRicocheyObstacleData b;
        b.Id=id;b.Kind=noyau?"boss":"block";b.Shape=forme;b.Color=ton;
        b.Mode=mode;b.X=x;b.Y=y;b.Z=z;b.Width=w;b.Height=h;b.Depth=d;
        b.Amplitude=amplitude;b.Speed=vitesse;b.Phase=phase;
        b.bBreakable=true;b.HitPoints=coups;
        stage.Obstacles.Add(b);
    };
    auto ravitaillement=[&](const char* genre){
        FRicocheyPowerUpData item;
        item.Id="ravitaillement-boss";item.Kind=genre;item.Z=580.f;
        stage.PowerUps.Add(item);
    };
    if(variante==0){
        // SENTINELLE — deux émetteurs en opposition verticale, noyau horizontal
        // au fond. Les panneaux laissent toujours au moins un axe central.
        stage.Theme.Hue=.075f;stage.Theme.Wall="brushed_steel";stage.Theme.Floor="grid";
        stage.Gates[0].Color="ff935a";
        cible("sentinelle-aile-g","box","ff9863",-172,2,2280,126,150,82,1,"move_y",78,.94f,0);
        cible("sentinelle-aile-d","box","ffd571",172,2,2280,126,150,82,1,"move_y",78,.94f,PI);
        cible("sentinelle-noyau","sphere","fff2c7",0,0,2520,204,204,128,3,"move_x",78,.91f,0,true);
        ravitaillement("shield");
    }else if(variante==1){
        // NAUTILE — trois lobes lisibles à 120° en XY, chacun à une profondeur
        // propre pour que les trois volumes restent distincts en perspective.
        stage.Theme.Hue=.50f;stage.Theme.Wall="riveted_steel";stage.Theme.Floor="checker_grid";
        stage.Gates[0].Color="6cf5ed";
        cible("nautile-lobe-haut","cylinder","8cfff3",0,-116,2200,138,121,96,2,"move_x",70,1.30f,0);
        cible("nautile-lobe-g","sphere","6bb4ff",-165,98,2320,124,124,100,1,"move_x",44,1.11f,PI*.5f);
        cible("nautile-lobe-d","sphere","89ffcf",165,98,2320,124,124,100,1,"move_x",44,1.11f,-PI*.5f);
        cible("nautile-noyau","cylinder","d9ffff",0,18,2510,205,158,130,3,"move_y",72,.96f,0,true);
        ravitaillement("bigger");
    }else{
        // CŒUR SPECTRAL — deux noyaux de couleurs et pulsations distinctes,
        // protégés visuellement par deux petits relayeurs extérieurs.
        stage.Theme.Hue=.81f;stage.Theme.Wall="obsidian_mirror";stage.Theme.Floor="checker";
        stage.Gates[0].Color="e899ff";
        cible("spectral-relais-g","cone","ae8fff",-235,42,2190,112,126,90,1,"move_y",78,1.35f,PI*.5f);
        cible("spectral-relais-d","cone","ff9bcf",235,-42,2190,112,126,90,1,"move_y",78,1.35f,-PI*.5f);
        cible("spectral-noyau-froid","sphere","98dcff",-92,-54,2400,154,154,115,3,"move_y",61,1.33f,0,true);
        cible("spectral-noyau-chaud","sphere","ffbce9",92,54,2580,154,154,115,3,"move_y",61,1.14f,PI,true);
        ravitaillement("multi");
    }
    return stage;
}

// Temps d'ouverture compté à partir du dernier module détruit, normalisé
// à [0,1] par Partie. Le moteur conserve de vrais vantaux : on déforme le
// seul contour du trou, jamais un matériau pour faire disparaître un mur.
// Le mouvement prévisible des survivants est conservé en phase ; modifier
// une phase au choc déplacerait un obstacle entre deux pas de collision.
inline bool progression(FRicocheyStageData& stage,int detruits,float fraction,
                        FVector2D monde={624.f,480.f}){
    if(!estBoss(stage))return false;
    auto& porte=stage.Gates[0];
    const int nombre=requis(stage);
    if(nombre==0||detruits<nombre||!std::isfinite(fraction)||fraction<=0.f){
        porte.Holes.Reset();
        return false;
    }
    if(porte.Holes.IsEmpty()){
        FRicocheyHoleData h;
        h.Shape="rect";h.Mode="fixed";
        porte.Holes.Add(h);
    }
    const float t=std::clamp(fraction,0.f,1.f);
    const float ease=t*t*(3.f-2.f*t);
    const float x=std::isfinite(monde.X)?std::clamp(float(monde.X),40.f,624.f):624.f;
    const float y=std::isfinite(monde.Y)?std::clamp(float(monde.Y),40.f,480.f):480.f;
    // Une fois déverrouillé, le sas se retire derrière les parois, y
    // compris ses quatre arrondis : aucun coin invisible ne reste en jeu.
    constexpr float retrait=52.f;
    porte.Holes[0].Width=(2.f*x+retrait)*ease;
    porte.Holes[0].Height=2.f*y+retrait;
    return t>=1.f;
}
}
