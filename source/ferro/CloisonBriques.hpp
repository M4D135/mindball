#pragma once
#include "RicocheyLevelData.h"

namespace cloisonbriques {
inline constexpr float z=3100.f;
inline constexpr float epaisseur=103.f;
inline constexpr float largeur=622.f;
inline constexpr float hauteur=468.f;
inline constexpr unsigned cases=9;
inline constexpr unsigned nbCapsules=2;
inline constexpr int cibleCapsule[]{4,1};
inline bool presente(const FRicocheyStageData& s){
    return s.Status=="cloison-briques"&&!s.Gates.IsEmpty()&&s.Gates.Last().Id=="dephaseur-sortie";
}
inline bool estBrique(const FRicocheyObstacleData& b){return b.Kind=="brique-prisme";}
inline int dependance(const FRicocheyStageData& s,int capsule){
    if(capsule<0||capsule>=int(nbCapsules)||!presente(s))return -1;
    return s.Obstacles.Num()-int(cases)+cibleCapsule[capsule];
}
inline void ajouter(FRicocheyStageData& s){
    s.Status="cloison-briques";
    auto& cadre=s.Gates.Last();
    cadre.Thickness=epaisseur;
    cadre.Holes[0].Width=largeur;cadre.Holes[0].Height=hauteur;
    const char* teintes[]{"8759bd","796ada","a771bd","5875bd","69d1ca","a776c8","5b77be","8970c2","aa775f"};
    constexpr float pasX=largeur/3.f,pasY=hauteur/3.f;
    for(unsigned i=0;i<cases;++i){
        FRicocheyObstacleData b;
        b.Id=FString::Printf("cellule-prisme-%u",i);
        b.Kind="brique-prisme";b.Shape="box";b.Mode="fixed";
        b.Color=teintes[i];b.bBreakable=true;b.HitPoints=i==1||i==7?2:1;
        b.X=(float(i%3)-1.f)*pasX;b.Y=(float(i/3)-1.f)*pasY;
        // Joints de 2 cm, uniquement visuels : une sphère de 80 cm
        // et le gabarit de l'œil ne peuvent pas passer dans les fentes.
        b.Width=pasX-2.f;b.Height=pasY-2.f;
        b.Z=z+5.f;b.Depth=epaisseur-10.f;
        s.Obstacles.Add(b);
    }
    for(unsigned i=0;i<nbCapsules;++i){
        FRicocheyPowerUpData p;
        p.Id=i?"cellule-capsule-multi":"cellule-capsule-bouclier";p.Kind=i?"multi":"shield";
        p.X=0.f;p.Y=(float(cibleCapsule[i]/3)-1.f)*pasY;
        p.Z=z+epaisseur+195.f+i*120.f;
        s.PowerUps.Add(p);
    }
}
}
