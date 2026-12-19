#include "Partie.hpp"
#include <cassert>
#include <cstdio>
#include <set>

static void vitesseVol(){
    FRicocheySimulation normal, rapide;
    normal.Reset("CROISIERE",ERicocheyRunMode::Infinite);
    rapide=normal;
    rapide.SetCroisiereRapide(true);
    FRicocheyInputFrame in{};
    in.bAdvance=true;
    for(int i=0;i<80;++i){normal.StepFixed(in);rapide.StepFixed(in);}
    assert(normal.GetState().Speed==500.f&&rapide.GetState().Speed==525.f);
    in.bBoost=true;
    for(int i=0;i<85;++i){normal.StepFixed(in);rapide.StepFixed(in);}
    assert(normal.GetState().Speed==1400.f&&rapide.GetState().Speed==1400.f);
    for(bool rapide:{false,true}){
        FRicocheySimulation prise;
        prise.Reset("DUB",ERicocheyRunMode::Infinite);
        prise.SetCroisiereRapide(rapide);
        prise.SetQaState(25,810,0,139);
        auto sans=prise;
        prise.SetStagePayload({{ERicocheyPowerUpKind::Ganja,0,0,15,false}},{});
        FRicocheyInputFrame axe{};
        axe.bPaddleAbsolute=axe.bAdvance=true;
        prise.StepFixed(axe);sans.StepFixed(axe);
        assert(prise.IsPowerUpTaken(0));
        assert(std::abs(prise.GetState().BallDepthVelocity-.6f*sans.GetState().BallDepthVelocity)<.01f);
    }
    printf("Croisière volontaire 500/525 ; même cible turbo 1400 et même effet Dub ×0,6.\n");
}

int main(){
    vitesseVol();
    using E=ERicocheySimEvent;
    constexpr int ticks=120*Partie::secondesPresentation;
    for(const auto dims:{FVector2D(1376,774),FVector2D(800,600),FVector2D(440,680)}){
        Partie demo, temoin;
        demo.fenetre(dims.X,dims.Y);temoin.fenetre(dims.X,dims.Y);
        demo.croisiereRapide(true); // réglage d'une partie précédente
        assert(demo.demarrerPresentationTemoinQA()&&temoin.demarrerPresentationTemoinQA());
        unsigned lance=0,rebonds=0,bonus=0,raccords=0,contacts=0,poussees=0,serviceDiffere=0;
        std::set<int> identites; double maxVitesse=0;
        double premierVolume=demo.stage().Span;
        for(const auto& g:demo.stage().Gates)premierVolume=std::min(premierVolume,double(g.Z));
        for(const auto& o:demo.stage().Obstacles)
            premierVolume=std::min(premierVolume,o.Z+o.Depth*.5-.5*std::hypot(o.Width,o.Height,o.Depth));
        unsigned entreePlan=0,sortiePlan=0;
        const double profondeurInitiale=demo.etat().BallDepth;
        bool premierService=false;
        std::set<std::string> secteurs;
        for(int t=0;t<ticks;++t){
            const auto solide=demo.obstructionDemo();
            if(solide)fprintf(stderr,"Démo %gx%g : caméra bloquée par %d au pas %d, secteur %d.\n",
                               dims.X,dims.Y,solide,t,demo.etat().Stage);
            assert(!solide);
            const auto& e=demo.etat();
            const auto prochaine=e.Stage;
            secteurs.insert(demo.stage().Name.c_str());
            serviceDiffere+=e.bServiceDiffere;
            const bool collee=e.bBallStuck;
            const auto commande=demo.pilotePresentation();
            poussees+=commande.bBoost;
            assert(!commande.bBoost||(!e.bBallStuck&&commande.bAdvance));
            if(commande.bBoost){
                for(bool confort:{false,true}){
                    const auto oeil=demo.vueSecurisee(confort);
                    assert(oeil.x==0.&&oeil.y==0.);
                }
            }
            if(prochaine==0&&e.Travel>=72.&&entreePlan==0)entreePlan=t;
            if(prochaine==0&&e.Travel>=690.&&sortiePlan==0)sortiePlan=t;
            assert(!e.bBallStuck||(commande.bLaunch&&!commande.bAdvance));
            demo.pas(commande);temoin.pas(commande);
            assert(demo.trajectoireQA()==temoin.trajectoireQA());
            lance+=collee&&!e.bBallStuck;
            if(t<120&&e.BallDepth>profondeurInitiale)premierService=true;
            for(const auto& evt:demo.evenements()){
                rebonds+=evt.Type==E::WallBounce||evt.Type==E::PaddleCatch||evt.Type==E::FarBounce;
                bonus+=evt.Type==E::PowerUp;
                if(evt.Type==E::PowerUp)identites.insert(evt.Aux);
                contacts+=evt.Type==E::ObstacleHit||evt.Type==E::GateHit;
            }
            raccords+=e.Stage!=prochaine;
            maxVitesse=std::max(maxVitesse,double(e.Speed));
            assert(!demo.perdu()&&!demo.victoire()&&e.Tick==t+1);
        }
        printf("Présentation %gx%g : %u pas ; %u secteurs ; %u relances ; %u rebonds ; %u bonus ; %u contacts.\n",
               dims.X,dims.Y,ticks,raccords,lance,rebonds,bonus,contacts);
        printf("  Poussée %u pas ; %.2f cm/s max ; %zu types collectés :",poussees,maxVitesse,identites.size());
        for(auto i:identites)printf(" %d",i);
        putchar('\n');
        printf("  Premier volume physique à %.1f cm, tronçon 72–690 cm du pas %u au %u.\n",premierVolume,entreePlan,sortiePlan);
        assert(premierVolume>1000&&entreePlan&&sortiePlan>entreePlan);
        printf("  Service différé %u pas au total.\n",serviceDiffere);
        assert(serviceDiffere<=15); // pas de longue attente d'une balle invisible
        assert(raccords>=6&&premierService&&rebonds&&bonus&&contacts&&poussees>30&&maxVitesse>700&&identites.size()>=3);
    }
}
