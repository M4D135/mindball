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
// Dérivation claire en haut, quatre cellules physiques qui ferment la
// voie basse. Le cadre et sa traverse restent les mêmes après le rebond.
inline void ajouterPrisme(FRicocheyStageData& s){
    s.Name="ALTERNATEUR";s.Status="prisme-briques";
    s.Theme.Hue=.115f;s.Theme.Saturation=.71f;s.Theme.Light="dark";
    s.Theme.Wall="brushed_steel";s.Theme.Floor="grid";
    s.Gates.Reset();s.Obstacles.Reset();s.PowerUps.Reset();s.Magnets.Reset();s.Finishes.Reset();
    FRicocheyGateData cadre;cadre.Id="alternateur";cadre.Z=zPrisme;cadre.Thickness=epaisseur;
    FRicocheyHoleData haut;haut.Shape="rect";haut.Width=360;haut.Height=154;haut.Y=-125;
    FRicocheyHoleData bas;bas.Shape="rect";bas.Width=pasPrisme*casesPrisme;bas.Height=202;bas.Y=yPrisme;
    cadre.Holes.Add(haut);cadre.Holes.Add(bas);s.Gates.Add(cadre);
    for(int i=0;i<3;++i){
        FRicocheyGateData anneau;
        anneau.Id=FString::Printf("alternateur-diffuseur-%d",i);
        anneau.Z=4700.f+2270.f*i;anneau.Thickness=132.f;
        FRicocheyHoleData galbe;
        galbe.Shape="round";galbe.Width=694.f-26.f*i;galbe.Height=435.f+12.f*i;
        galbe.Y=(i-1)*32.f;
        anneau.Holes.Add(galbe);s.Gates.Add(anneau);
    }
    const char* teintes[]{"c05b34","e69357","f8ce77","e0873d"};
    for(int i=0;i<casesPrisme;++i){
        FRicocheyObstacleData b;
        b.Id=FString::Printf("cellule-alternateur-%d",i);
        b.Kind="brique-prisme";b.Shape="box";b.Mode="fixed";
        b.Color=teintes[i];b.bBreakable=true;b.HitPoints=i==0||i==3?2:1;
        b.X=(float(i)-1.5f)*pasPrisme;b.Y=yPrisme;
        b.Width=pasPrisme-2.f;b.Height=200.f;b.Z=zPrisme+5.f;b.Depth=epaisseur-10.f;
        s.Obstacles.Add(b);
    }
    for(unsigned i=0;i<nbCapsules;++i){
        FRicocheyPowerUpData p;
        p.Id=i?"alternateur-double":"alternateur-multi";p.Kind=i?"x2":"multi";
        p.X=(float(i)-.5f)*pasPrisme;p.Y=yPrisme;p.Z=zPrisme+epaisseur+195.f;
        s.PowerUps.Add(p);
    }
}
}
