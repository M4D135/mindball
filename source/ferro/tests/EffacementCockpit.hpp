#pragma once
#include "Partie.hpp"

// La même salle C1 sur les deux plateformes, sans pose forcée ni profil.
namespace effacementcockpit {
struct Lecture {int reste;const char* texte[3];};
template<class Examiner> bool parcourir(Partie& jeu,int w,int h,Examiner examiner){
    constexpr Lecture libre{-1,{"","",""}};
    constexpr Lecture arrets[]{
        {4,{"Avance suspendue · 4 cibles à briser","Holding position · 4 targets left","Avance en pausa · 4 blancos restantes"}},
        {1,{"Avance suspendue · 1 cible à briser","Holding position · 1 target left","Avance en pausa · 1 blanco restante"}},
        {0,{"Ouverture du sas","Airlock opening","Abriendo la esclusa"}}
    };
    const auto lire=[&](const Lecture& l){
        const auto point=jeu.sauvegardeVoyage();
        return examiner(l)&&jeu.sauvegardeVoyage()==point;
    };
    jeu.fenetre(w,h);
    if(!jeu.demarrerVoyageLoot(true,false,0x5ba9df300001ULL)||!lire(libre))return false;
    int etape=0;
    int64 ouverture=-1;
    for(int i=0;i<60000&&!jeu.perdu()&&jeu.etat().Stage==0;++i){
        auto in=jeu.pilote();in.bAdvance=true;in.bBoost=false;in.bLaunch=jeu.etat().bBallStuck;
        jeu.pas(in);
        if(jeu.sortieArcade())return etape==3&&!jeu.avanceSuspendue()&&jeu.etat().Tick-ouverture==72&&lire(libre);
        if(!jeu.avanceSuspendue())continue;
        if(etape<3&&6-jeu.ciblesArcade()==arrets[etape].reste){
            if(!lire(arrets[etape]))return false;
            if(arrets[etape].reste==0)ouverture=jeu.etat().Tick;
            ++etape;
        }
    }
    return false;
}
}
