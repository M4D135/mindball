#include "Partie.hpp"
#include "RicocheyOriginalArtSpec.h"
#include <cassert>
#include <cstdio>

namespace {
using E=ERicocheySimEvent;
constexpr double rayon=FRicocheyOriginalArtSpec::BallGameplayRadius;
int events(const Partie& p,E type){
    int n=0;
    for(const auto& evt:p.evenements())n+=evt.Type==type;
    return n;
}
Partie depart(bool portrait,FRicocheyStageData aval){
    Partie p;
    p.fenetre(portrait?440:1100,portrait?680:690);
    assert(p.demarrer(ERicocheyRunMode::Episode1,0,1));
    FRicocheyStageData amont;
    amont.Name="RACCORD QA - AMONT";
    amont.Span=2000.f;
    p.poseQA(900.,1530.,1000,30);
    p.sectionCoqueQA(amont);
    assert(p.sectionSuivanteCoqueQA(aval));
    p.approcheRaquetteQA({},{},1530.f,1300.f);
    return p;
}
void sasMobile(bool portrait,bool libre){
    FRicocheyStageData aval;aval.Name="RACCORD QA - AVAL";aval.Span=8000.f;
    FRicocheyGateData g;g.Id="qa-sas-mobile-aval";g.Z=500.f;g.Thickness=138.f;
    FRicocheyHoleData h;h.Shape="rect";h.Mode="slider";h.Axis="y";
    h.Width=h.Height=220.f;h.Amplitude=75.f;h.Period=3.f;
    g.Holes.Add(h);
    aval.Gates.Add(g);
    auto p=depart(portrait,aval);const float t0=p.temps();
    // Commander seulement la raquette : le tir déjà lancé n'est pas
    // réorienté. Deux phases de la vraie ouverture mobile font office
    // de témoins au même plan. Le cycle se fige une fois le temps lancé.
    if(!libre){
        auto hres=FRicocheyLevelPack::EffectiveOpening(h,t0,p.monde());
        h.Y=(hres.Y>0.f?1.f:-1.f)*170.f;
    }else{
        const auto hres=FRicocheyLevelPack::EffectiveOpening(h,t0,p.monde());
        h.Y=-hres.Y;
    }
    aval.Gates[0].Holes[0]=h;
    assert(p.sectionSuivanteCoqueQA(aval));
    const auto init=p.etat();
    auto secLibre=aval;secLibre.Gates.Reset();
    auto reference=depart(portrait,secLibre);
    FRicocheyInputFrame in{};in.bPaddleAbsolute=true;in.bAdvance=true;
    const double front=2000.+g.Z;
    int hits=0,pass=0;
    double contact=-1;
    for(int i=0;i<35;++i){
        auto pre=p.etat();
        p.pas(in);reference.pas(in);
        const auto s=p.etat();
        const auto vue=p.vueSecurisee(),vueLibre=reference.vueSecurisee();
        assert(s.Speed==reference.etat().Speed&&s.Travel==reference.etat().Travel);
        assert(vue.x==vueLibre.x&&vue.y==vueLibre.y&&vue.z==vueLibre.z);
        assert(s.Stage==init.Stage&&s.Lives==init.Lives);
        assert(events(p,E::PaddleCatch)==0&&events(p,E::PaddleMiss)==0);
        const int impact=events(p,E::GateHit);
        hits+=impact;pass+=events(p,E::GatePass);
        assert(impact<=1);
        if(impact){
            const auto abs=pre.Travel+pre.BallDepth;
            assert(abs<front-rayon&&p.contactsVisuels().Num()==1);
            const auto& c=p.contactsVisuels()[0];
            assert(c.genre==ContactVisuel::Porte&&std::abs(c.surface-front)<.001);
            contact=c.profondeur;
            assert(std::abs(contact-(front-rayon-.5))<.001);
            assert(s.BallDepthVelocity==-1300.f);
            break;
        }
    }
    assert(libre?(hits==0&&pass==1):(hits==1&&pass==0));
    if(libre){
        // L’aller a marqué le sas avant la coque, une seule fois.
        // On suit ensuite le vrai pilote jusqu’au premier raccord.
        const auto score=p.etat().Score;const auto initial=p.etat().Stage;
        int nouveaux=0;
        for(int i=0;i<1000&&p.etat().Stage==initial&&!p.perdu();++i){
            auto ordre=p.pilote();ordre.bAdvance=true;p.pas(ordre);
            nouveaux+=events(p,E::GatePass);
        }
        assert(p.etat().Stage==initial+1&&p.etat().Score>=score&&nouveaux==0);
    }
    printf("Sas mobile d’aperçu %s %s : impact %d, passage %d, plan de contact %.4f, aucune double validation.\n",
           portrait?"portrait":"paysage",libre?"libre":"fermé",hits,pass,contact);
}
void casseApercu(){
    FRicocheyStageData aval;aval.Name="RACCORD QA - AVAL";aval.Span=8000.f;
    FRicocheyObstacleData o;o.Id="cible-raccord";o.Mode="fixed";o.Kind="block";o.Shape="box";
    o.Z=510.;o.Width=230.f;o.Height=190.f;o.Depth=140.f;o.bBreakable=true;o.HitPoints=1;
    aval.Obstacles.Add(o);
    FRicocheyGateData g;g.Id="sas-raccord-colle";g.Z=375.f;g.Thickness=40.f;
    FRicocheyHoleData vide;vide.Shape="rect";vide.Width=vide.Height=1500.f;
    g.Holes.Add(vide);aval.Gates.Add(g);
    FRicocheyPowerUpData glue;glue.Kind="glue";glue.Id="glue-raccord";glue.Z=18.f;
    aval.PowerUps.Add(glue);
    auto p=depart(false,aval);const int section=p.etat().Stage;
    p.approcheRaquetteQA({},{},1400.f,1300.f);
    FRicocheyInputFrame in{};in.bPaddleAbsolute=true;
    int impacts=0,effets=0,validations=0;
    for(int i=0;i<60&&!p.casse(0,true);++i){
        p.pas(in);
        impacts+=events(p,E::ObstacleHit);
        for(const auto& c:p.contactsVisuels())if(c.genre==ContactVisuel::Casse)++effets;
        validations+=events(p,E::GatePass);
    }
    assert(p.casse(0,true)&&!p.casse(0)&&p.etat().Stage==section);
    assert(impacts==1&&effets==1&&validations==1&&p.validationSasQA(0,true));
    for(int i=0;i<1000&&p.etat().Stage==section&&!p.perdu();++i){
        auto ordre=p.pilote();ordre.bAdvance=true;p.pas(ordre);
        impacts+=events(p,E::ObstacleHit);
    }
    assert(p.etat().Stage==section+1&&p.casse(0)&&impacts==1&&p.validationSasQA(0));
    bool prise=false,colle=false,relance=false;
    for(int i=0;i<1200&&!p.perdu()&&p.etat().Stage==section+1;++i){
        const auto avant=p.etat();
        auto ordre=p.pilote();ordre.bAdvance=true;
        if(avant.bBallStuck)ordre.bLaunch=true;
        p.pas(ordre);
        for(const auto& evt:p.evenements())
            prise|=evt.Type==E::PowerUp&&evt.Aux==int(ERicocheyPowerUpKind::Glue);
        colle|=!avant.bBallStuck&&p.etat().bBallStuck;
        relance|=avant.bBallStuck&&!p.etat().bBallStuck;
        assert(p.casse(0)&&p.validationSasQA(0)&&events(p,E::ObstacleHit)==0&&!events(p,E::GatePass));
        if(colle&&relance)break;
    }
    assert(prise&&colle&&relance);
    puts("Aperçu : cible cassée une fois, toujours cassée au raccord puis à la prise et à la relance de la colle réelle.");
}
}
int main(){
    for(const bool portrait:{false,true})for(const bool libre:{false,true})sasMobile(portrait,libre);
    casseApercu();
}
