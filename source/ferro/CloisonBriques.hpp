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
inline constexpr int sectionPrisme=138;
inline constexpr float zPrisme=3200.f;
inline constexpr float yPrisme=119.f;
inline constexpr float pasPrisme=150.f;
inline constexpr int casesPrisme=4;
inline bool prisme(const FRicocheyStageData& s){
    return s.Status=="prisme-briques"&&!s.Gates.IsEmpty()&&s.Gates[0].Id=="alternateur";
}
inline bool presente(const FRicocheyStageData& s){
    return prisme(s)||(s.Status=="cloison-briques"&&!s.Gates.IsEmpty()&&s.Gates.Last().Id=="dephaseur-sortie");
}
inline bool estBrique(const FRicocheyObstacleData& b){return b.Kind=="brique-prisme";}
inline int dependance(const FRicocheyStageData& s,int capsule){
    if(capsule<0||capsule>=int(nbCapsules)||!presente(s))return -1;
    if(prisme(s))return s.Obstacles.Num()-casesPrisme+capsule+1;
    return s.Obstacles.Num()-int(cases)+cibleCapsule[capsule];
}
}
