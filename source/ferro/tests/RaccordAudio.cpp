#include "Partie.hpp"
#include "Son.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <thread>

namespace {
using E=ERicocheySimEvent;
Partie depart(bool aval,bool mur,const char* bonus){
    Partie p;p.fenetre(1100,690);
    assert(p.demarrer(ERicocheyRunMode::Episode1,0,1));
    FRicocheyStageData a,b;
    a.Span=aval?2000.:8000.;b.Span=8000.;
    const bool multiple=bonus&&std::string_view(bonus)=="multi";
    const float z=(aval?500.f:2500.f)+(multiple?590.f:0.f);
    auto& niveau=aval?b:a;
    if(mur){
        FRicocheyGateData g;g.Id="raccord-audio-sas";g.Z=z;g.Thickness=138.f;
        niveau.Gates.Add(g);
    }else{
        FRicocheyObstacleData o;o.Id="raccord-audio-obstacle";o.Z=z;o.Mode="fixed";
        o.Kind="block";o.Shape="box";o.Width=230.f;o.Height=190.f;o.Depth=140.f;
        o.bBreakable=true;o.HitPoints=1;
        if(multiple){o.X=72.f;o.Y=-59.f;o.Width=30.f;o.Height=48.f;}
        niveau.Obstacles.Add(o);
    }
    if(bonus){
        FRicocheyPowerUpData capsule;capsule.Kind=bonus;capsule.Id="capsule-audio-raccord";capsule.Z=4.f;
        a.PowerUps.Add(capsule);
    }
    p.poseQA(900.,1530.,1000,30);
    p.sectionCoqueQA(a);
    assert(p.sectionSuivanteCoqueQA(b));
    p.approcheRaquetteQA({},{},1530.f,1300.f);
    return p;
}
void leMemePas(){
    Partie p;p.fenetre(1100,690);assert(p.demarrer(ERicocheyRunMode::Episode1,0,1));
    FRicocheyStageData a,b;a.Span=2000.f;b.Span=8000.f;b.Theme.Wall="brushed_steel";
    FRicocheyGateData g;g.Z=2345.f-a.Span;g.Thickness=138.f;b.Gates.Add(g);
    p.poseQA(1999.99,300.f,1000,30);p.sectionCoqueQA(a);
    assert(p.sectionSuivanteCoqueQA(b));p.approcheRaquetteQA({},{},300.f,1300.f);
    FRicocheyInputFrame in{};in.bPaddleAbsolute=true;in.bAdvance=true;
    const auto secteur=p.etat().Stage;
    p.pas(in);
    assert(p.etat().Stage==secteur+1&&p.etat().BallDepthVelocity==-1300.f);
    assert(p.impactPorte()==-1&&p.contactsVisuels().Num()==1);
    const auto& c=p.contactsVisuels()[0];
    assert(c.surface==2345.f&&c.origine.secteur==secteur+1&&c.origine.matiere=="brushed_steel");
    son::volumes(.70f,0.f);son::detail::demarrer();
    son::pas(p,false,false);
    assert(son::detail::impactsDirectsQA()==1);
    for(int k=0;k<200&&!son::detail::voixPreteQA();++k)std::this_thread::sleep_for(std::chrono::milliseconds(2));
    std::array<float,4096> pcm{};
    son::detail::melanger(pcm.data(),pcm.size()/2);son::detail::arreter();
    float pointe=0.f;
    for(const auto x:pcm)pointe=std::max(pointe,std::abs(x));
    assert(pointe>.001f);
    printf("Indice effacé au vrai raccord mais un seul son du sas aval à 2345 cm, PCM %.7f.\n",pointe);
}
bool entendre(bool aval,bool mur,const char* bonus=nullptr){
    Partie p=depart(aval,mur,bonus);
    bool prise=false;
    const bool perce=bonus&&std::string_view(bonus)=="pierce";
    const bool multiple=bonus&&std::string_view(bonus)=="multi";
    FRicocheyInputFrame in{};in.bPaddleAbsolute=true;
    for(int i=0;i<(multiple?120:35);++i){
        const auto pre=p.etat();
        p.pas(in);
        for(const auto& evt:p.evenements())prise|=evt.Type==E::PowerUp;
        const auto& c=p.contactsVisuels();
        if(c.IsEmpty())continue;
        assert(c.Num()==1&&(mur?c[0].genre==ContactVisuel::Porte:c[0].genre==ContactVisuel::Casse));
        assert(c[0].surface==(multiple?3090.f:2500.f)&&prise==(bonus!=nullptr));
        if(perce){
            assert(p.etat().PierceTime>0.f&&p.casse(0,aval)&&
                   p.etat().Score-pre.Score==100&&p.etat().BallDepthVelocity==1300.f);
            for(const auto& evt:p.evenements())assert(evt.Type!=E::ObstacleHit);
        }else if(!bonus)assert(p.etat().BallDepthVelocity==-1300.f);
        if(multiple){
            assert(p.etat().BallDepthVelocity==1300.f&&p.casse(0,aval)&&p.etat().Score-pre.Score==100);
            bool rebond=false;
            for(const auto& extra:p.etat().ExtraBalls)rebond|=extra.BallDepthVelocity<0.f;
            assert(rebond);
            for(const auto& evt:p.evenements())assert(evt.Type!=E::ObstacleHit);
        }
        son::volumes(.70f,0.f);
        son::detail::demarrer();
        son::pas(p,false,false);
        const auto soumises=son::detail::impactsDirectsQA();
        assert(soumises==1);
        for(int k=0;k<200&&!son::detail::voixPreteQA();++k)std::this_thread::sleep_for(std::chrono::milliseconds(2));
        std::array<float,4096> pcm{};
        son::detail::melanger(pcm.data(),pcm.size()/2);
        // Une seule occurrence doit avoir produit une voix physique. La
        // couche musicale est coupée ; un simple accent ne peut réussir.
        float pointe=0.f;
        for(const auto x:pcm)pointe=std::max(pointe,std::abs(x));
        son::detail::arreter();
        printf("%s %s au plan %.0f: indices %d/%d, PCM crête %.7f.\n",
               aval?"aperçu":"actif",bonus?bonus:mur?"sas":"brique",c[0].surface,
               p.impactPorte(),p.impactObstacle(),pointe);
        return pointe>.001f;
    }
    assert(false);
    return false;
}
}
int main(){
    bool ok=true;
    for(const bool mur:{true,false})for(const bool aval:{false,true})
        ok=entendre(aval,mur)&&ok;
    ok=entendre(true,false,"pierce")&&ok;
    ok=entendre(true,false,"multi")&&ok;
    leMemePas();
    return ok?0:1;
}
