// La partie de l'essai : le moteur Rust joue, l'état du jeu le reflète pour la
// scène, les effets, le son et l'affichage existants.
#ifdef RICOCHEY_ESSAI
#include "../Partie.hpp"
#include "Semis.hpp"
#include "RicocheyOriginalArtSpec.h"
#include <limits>

namespace {
constexpr float R=FRicocheyOriginalArtSpec::BallGameplayRadius;
}

bool Partie::demarrerEssai(uint64 graine,unsigned salle){
    const unsigned aide=Essai?Essai->aide:0;
    Essai=std::make_shared<essai::Moteur>(graine,salle);
    Essai->aide=aide;
    PointVoyageLoot.reset();
    LootEnVol=VitrineDemoLoot=Presentation90=false;
    PositionInfini=salle;
    LevelPack=FRicocheyLevelPack{};
    LevelPack.Title="Essai";
    LevelPack.Stages.Add(essai::section(*Essai,salle));
    LevelPack.Stages.Add(essai::section(*Essai,salle+1));
    CurrentStageIndex=0;
    SalleArcade=SortieArcade=ChargeExpiree=false;OuvertureArcade=0;
    Boost=0;Victoire=false;PorteTouchee=ObstacleTouche=-1;ChocCoqueTick=0;
    ContactsVisuels.Reset();PoseForcee=false;
    dimensions({essai::demiLargeur,essai::demiHauteur});
    Simulation.SetDifficulty(1);
    Simulation.Reset("ESSAI",ERicocheyRunMode::Infinite,Bareme);
    Simulation.SetWorldHalfExtents(DemiMonde);
    Simulation.ResetStage(int(salle),false);
    ResetGateTraversalState();
    copierEssai();
    return true;
}

void Partie::copierEssai(){
    const auto& e=Essai->etat();
    auto& s=Simulation.etatEssai();
    const float w=float(DemiMonde.X),h=float(DemiMonde.Y),a=demiRaquette();
    const auto b=Essai->boule();
    s.Tick=e.tick;
    s.Travel=e.distance;
    s.Speed=std::min(1400.f,Essai->allure());
    s.StageTime=140.f;
    s.Paddle=FVector2D(e.vitre[0]/std::max(40.f,w-a),-e.vitre[1]/std::max(40.f,h-a));
    s.Ball=FVector2D(b[0]/(w-R),-b[1]/(h-R));
    s.BallVelocity=FVector2D(e.vitesse[0]/(w-R),-e.vitesse[1]/(h-R));
    s.BallDepth=b[2]-e.distance;
    s.BallDepthVelocity=e.vitesse[2];
    s.Score=int32(std::min<uint64_t>(e.score,std::numeric_limits<int32>::max()));
    s.Bounces=int32(e.renvois);s.Volleys=int32(e.renvois);
    s.Stage=int32(e.salle);
    s.Lives=e.vies;
    s.Combo=int32(e.serie);
    // La vitre tient la boule au service ; elle reste visible contre le verre.
    s.bBallStuck=false;
    s.bServiceDiffere=e.presence==0;
}

void Partie::pasEssai(const FRicocheyInputFrame& entree){
    auto& m=*Essai;
    auto v=Simulation.etatEssai().Paddle;
    if(entree.bPaddleAbsolute)v=FVector2D(entree.PaddleX,entree.PaddleY);
    else v=FVector2D(v.X+std::clamp(entree.PaddleX,-2.f,2.f)*(1.65f/120.f),
                     v.Y+std::clamp(entree.PaddleY,-2.f,2.f)*(1.65f/120.f));
    v=FVector2D(std::clamp(v.X,-1.,1.),std::clamp(v.Y,-1.,1.));
    const auto avant=m.etat();
    m.pas(float(v.X),float(v.Y),entree.bAdvance||entree.bBoost,entree.bLaunch,false);
    const auto& e=m.etat();
    if(e.salle!=avant.salle){
        // La section d'après devient la courante sans être reconstruite.
        CurrentStageIndex=1-CurrentStageIndex;
        PositionInfini=e.salle;
        LevelPack.Stage(1-CurrentStageIndex)=essai::section(m,e.salle+1);
        ResetGateTraversalState();
    }
    Boost=m.elan()*.92f;
    copierEssai();
    const float w=float(DemiMonde.X)-R,h=float(DemiMonde.Y)-R;
    const auto lieu=[&](const SemisEvenement& f){return FVector2D(f.p[0]/w,-f.p[1]/h);};
    const auto profondeur=[&](const SemisEvenement& f){return f.p[2]+essai::recul-e.distance;};
    using E=ERicocheySimEvent;
    bool casse=false,rebond=false;
    for(const auto& f:m.evenements()){
        const auto q=lieu(f);
        const float z=profondeur(f);
        switch(f.genre){
            case SemisParoi:
                if(f.axe<2)Simulation.emettreEssai(E::WallBounce,q,z,.5f,false,f.axe==0?1:2);
                else Simulation.emettreEssai(E::FarBounce,q,z,.55f,false,0);
                break;
            case SemisRebond:case SemisCasse:{
                bool& deja=f.genre==SemisCasse?casse:rebond;
                if(deja)break;
                deja=true;
                ContactVisuel c{f.genre==SemisCasse?ContactVisuel::Casse:ContactVisuel::Obstacle,
                                q,f.p[2]+essai::recul,f.p[2]+essai::recul,{}};
                ContactsVisuels.Add(c);
                Simulation.emettreEssai(E::ObstacleHit,q,z,f.genre==SemisCasse?1.f:.7f,false,0);
                break;
            }
            case SemisRenvoi:{
                const auto qualite=f.n<180?ERicocheyPaddleCatchQuality::CleanCenter:
                    f.n>860?ERicocheyPaddleCatchQuality::ClutchEdge:ERicocheyPaddleCatchQuality::Standard;
                Simulation.emettreEssai(E::PaddleCatch,q,0,.6f,qualite==ERicocheyPaddleCatchQuality::ClutchEdge,int32(qualite));
                break;
            }
            case SemisLancer:Simulation.emettreEssai(E::PaddleCatch,q,0,.6f,false,0);break;
            case SemisManquee:Simulation.emettreEssai(E::PaddleMiss,q,0,1.f,false,0);break;
            case SemisRecul:case SemisFente:
                ChocCoqueTick=std::max<int64>(1,e.tick);
                Simulation.emettreEssai(E::GateHit,Simulation.etatEssai().Paddle,0,f.genre==SemisFente?1.f:.6f,false,0);
                break;
            case SemisPorte:Simulation.emettreEssai(E::GatePass,q,z,1.f,false,0);break;
            default:break;
        }
    }
}
#endif
