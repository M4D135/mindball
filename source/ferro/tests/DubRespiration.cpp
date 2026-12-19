#include "Partie.hpp"
#include "Effets.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using E=ERicocheySimEvent;using K=ERicocheyPowerUpKind;
    Partie catalogue;assert(catalogue.demarrerVoyage());
    int occurrences=0;
    for(int s=0;s<catalogue.nbStages();++s)
        for(const auto& b:catalogue.sectionVoyageQA(s).PowerUps)if(b.Kind=="ganja"){
            ++occurrences;
            assert(s==5||s==26);
            assert(b.Id==(s==5?"capsule-ganja-respiration":"capsule-ganja"));
        }
    assert(occurrences==2);
    Partie heritage;assert(heritage.demarrer(ERicocheyRunMode::Episode1,5));
    for(const auto& b:heritage.stage().PowerUps)assert(b.Id!="capsule-ganja-respiration");

    for(const bool portrait:{false,true}){
        Partie p;assert(p.reprendreVoyage({.section=5,.vies=5,.bareme=2}));
        p.fenetre(portrait?440:1100,portrait?680:690);
        const auto& s=p.stage();
        int multi=0,ganja=0;
        for(const auto& b:s.PowerUps){
            multi+=b.Kind=="multi";ganja+=b.Kind=="ganja";
            if(b.Kind=="ganja"){
                unsigned suivant=0;
                for(const auto& g:s.Gates){
                    assert(g.Z+g.Thickness+360.f<b.Z||g.Z>b.Z+1900.f);
                    suivant+=g.Z>b.Z;
                }
                assert(suivant);
                for(const auto& o:s.Obstacles)assert(o.Z+o.Depth+360.f<b.Z||o.Z>b.Z+1900.f);
            }
        }
        assert(multi==1&&ganja==1);
        fx::Effets effets,confort;
        int nGanja=0,nMulti=0,prise=-1,derniereDose=-1;
        float maximum=0;
        for(int tick=0;tick<3600&&!p.perdu();++tick){
            const auto a=p.etat();
            auto i=p.pilote();i.bAdvance=true;i.bBoost=false;
            if(a.bBallStuck){i.bAdvance=false;i.bLaunch=true;}
            if(a.Stage==5&&a.Travel>6800&&a.Travel<7240&&!nGanja){
                i.PaddleX=.31f;i.PaddleY=63.f/float(p.monde().Y);
            }
            p.pas(i);
            for(const auto& evt:p.evenements())if(evt.Type==E::PowerUp){
                if(evt.Aux==int(K::Ganja)){
                    assert(a.Stage==5&&std::abs(a.BallDepthVelocity)>1.f);
                    assert(std::abs(p.etat().BallDepthVelocity/a.BallDepthVelocity-.60f)<.01f);
                    ++nGanja;prise=tick;
                }
                nMulti+=a.Stage==5&&evt.Aux==int(K::Multi);
            }
            effets.pas(p,{.4f,.8f,1,1},false);confort.pas(p,{.4f,.8f,1,1},true);
            assert(confort.deformationSon(true)==0.f&&confort.doseCapsule(true)==0.f);
            if(effets.capsuleSon==K::Ganja){
                const auto dose=effets.deformationSon(false);
                maximum=std::max(maximum,dose);
                if(dose>.005f)derniereDose=tick;
            }
        }
        assert(nGanja==1&&nMulti==1&&maximum>.33f&&derniereDose-prise>=1050&&derniereDose-prise<1080);
        assert(!p.perdu()&&p.etat().Stage>=6&&
            (effets.capsuleSon!=K::Ganja||effets.deformationSon(false)==0.f));
        printf("Respiration Dub %s : vrai Ganja ×0,60 une fois, Multi intact, dose sonore sur %.2f s et retour à zéro.\n",
            portrait?"portrait":"paysage",(derniereDose-prise)/120.f);
    }
}
