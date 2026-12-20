#pragma once
#include "Partie.hpp"
#include "RicocheyOriginalArtSpec.h"
#include <cstdio>
#include <stdexcept>

// Réduction de PlaytestVoyage -20 compact, Voyage, section 38,
// caisse l36_o01. Seul l'état d'approche est placé par la recette.
template<class Observation,class Avancer>
void verifierCaisseVoyage(Partie& p,Observation observer,Avancer avancer){
    const auto verifier=[](bool ok,const char* message){
        if(!ok)throw std::runtime_error(message);
    };
    p.fenetre(440,680);
    verifier(p.reprendreVoyage({.section=37,.vies=8,.tick=98061,.bareme=2}),"Sas de la section 38 absent");
    const auto& o=p.stage().Obstacles[1];
    verifier(o.Id=="l36_o01"&&o.Mode=="move_ab"&&o.Shape=="box","Mauvaise caisse");
    constexpr double s=2352.93048;
    constexpr float r=FRicocheyOriginalArtSpec::BallGameplayRadius;
    verifier(o.Z<s-r&&o.Z+o.Depth>s+r,"Le service doit naitre a hauteur de la caisse");
    const auto m=p.monde();
    const FVector2D cible{-34.194,159.319};
    const auto touche=[&](float marge){return FRicocheyLevelPack::ObstacleContainsBall(o,cible,p.temps(),m,marge);};
    p.poseQA(s,4.f,1000,30.f);
    FRicocheyInputFrame in{};
    in.bPaddleAbsolute=true;
    in.PaddleX=float(cible.X/(m.X-p.demiRaquette()));
    in.PaddleY=float(-cible.Y/(m.Y-p.demiRaquette()));
    p.approcheRaquetteQA({.85,.69},{in.PaddleX,in.PaddleY},4.f,-1957.f);
    const auto& e=p.etat();
    unsigned pertes=0;
    const auto pas=[&]{
        avancer(in);
        for(const auto& evt:p.evenements()){
            pertes+=evt.Type==ERicocheySimEvent::PaddleMiss;
            verifier(evt.Type!=ERicocheySimEvent::PaddleCatch&&evt.Type!=ERicocheySimEvent::ObstacleHit,
                     "Faux renvoi ou faux impact au service");
        }
        verifier(pertes==1&&e.Lives==7&&e.Stage==37&&e.Travel==s,"Perte multiple ou franchissement");
    };
    for(int i=0;i<20;++i){
        pas();
        if(i==0||i==19)observer(i+1);
        verifier(!touche(0)&&touche(r),"Un centre libre avec rayon engage etait attendu");
        verifier(e.bServiceDiffere&&e.BallDepthVelocity==0,"La bille nait en contact avec la caisse");
    }
    in.PaddleX=.85f;
    pas();
    verifier(!e.bServiceDiffere&&e.BallDepth==1.&&e.BallDepthVelocity>0.,"Nouveau service libre attendu");
    verifier(!FRicocheyLevelPack::ObstacleContainsBall(o,{e.Ball.X*(m.X-r),-e.Ball.Y*(m.Y-r)},p.temps(),m,r),
             "Nouveau service a l'interieur de la caisse");
    observer(21);
}

template<class Observation>
void verifierCaisseVoyage(Partie& p,Observation observer){
    verifierCaisseVoyage(p,observer,[&](const FRicocheyInputFrame& in){p.pas(in);});
}
