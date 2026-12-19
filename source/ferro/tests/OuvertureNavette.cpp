#include "NavetteOuverture.hpp"
#include "Partie.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace navetteouverture;
    assert(format(960,540,960,540)&&format(1100,690,2200,1380));
    assert(!format(690,1100,690,1100)&&!format(960,540,1920,540)&&!format(1376,774,1376,774));
    UnPlan plan;
    assert(!plan.lire(false,true,true,80));
    plan.nouveau();
    assert(!plan.lire(true,true,true,51)&&plan.lire(true,true,true,52));
    assert(!plan.lire(true,false,true,78)&&!plan.lire(true,true,true,80));
    plan.nouveau();
    assert(plan.lire(true,true,true,52)&&!plan.lire(true,true,false,65));
    assert(!plan.lire(true,true,true,66));
    plan.nouveau();
    assert(!plan.lire(true,true,true,117)&&!plan.lire(true,true,true,52));
    plan.nouveau();
    assert(plan.lire(true,true,true,52)&&!plan.lire(false,true,true,54)&&!plan.lire(true,true,true,55));
    for(auto res:{FVector2D(960,540),FVector2D(1100,690)}){
        Partie p,q; p.fenetre(res.X,res.Y);q.fenetre(res.X,res.Y);
        assert(p.demarrerPresentationMiseEnSceneQA()&&q.demarrerPresentationMiseEnSceneQA());
        UnPlan camera;camera.nouveau();
        unsigned plans=0;
        double garde=1.e6;
        for(int tick=1;tick<=136;++tick){
            assert(!p.obstructionDemo()&&!q.obstructionDemo());
            p.pas(p.pilotePresentation());q.pas(q.pilotePresentation());
            const auto& e=p.etat();
            auto libreIci=libre(p.stage(),e.Travel)&&!p.obstructionDemo()&&
                p.chocCoque()<=.001f&&!e.bBallStuck;
            const auto dehors=camera.lire(e.Stage==0,true,libreIci,e.Tick);
            assert(p.trajectoireQA()==q.trajectoireQA());
            if(dehors){
                garde=std::min(garde,double(p.stage().Gates[0].Z)-e.Travel-nez);
                ++plans;
            }
            if(tick==52||tick==78||tick==100||tick==116||tick==118||tick==136)
                printf("%.0f×%.0f tick %d extérieur=%d z %.3f trame %016llx, bille %.3f\n",
                       res.X,res.Y,tick,int(dehors),e.Travel,(unsigned long long)p.trajectoireQA(),e.BallDepth);
        }
        assert(plans==65&&garde>400.);
        printf("Plan sûr %.0f×%.0f : %u pas consécutifs, nez à %.2f cm au moins du premier sas.\n",
               res.X,res.Y,plans,garde);
    }
}
