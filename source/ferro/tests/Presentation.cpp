#include "Partie.hpp"
#include <cassert>
#include <cstdio>
#include <set>

int main(){
    using E=ERicocheySimEvent;
    constexpr int ticks=120*Partie::secondesPresentation;
    for(const auto dims:{FVector2D(1376,774),FVector2D(800,600),FVector2D(440,680)}){
        Partie demo;
        demo.fenetre(dims.X,dims.Y);
        assert(demo.demarrerPresentation());
        unsigned lance=0,rebonds=0,bonus=0,raccords=0,contacts=0;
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
            const bool collee=e.bBallStuck;
            const auto commande=demo.pilotePresentation();
            assert(!commande.bBoost);
            assert(!e.bBallStuck||(commande.bLaunch&&!commande.bAdvance));
            demo.pas(commande);
            lance+=collee&&!e.bBallStuck;
            if(t<120&&e.BallDepth>profondeurInitiale)premierService=true;
            for(const auto& evt:demo.evenements()){
                rebonds+=evt.Type==E::WallBounce||evt.Type==E::PaddleCatch||evt.Type==E::FarBounce;
                bonus+=evt.Type==E::PowerUp;
                contacts+=evt.Type==E::ObstacleHit||evt.Type==E::GateHit;
            }
            raccords+=e.Stage!=prochaine;
            assert(!demo.perdu()&&!demo.victoire()&&e.Tick==t+1);
        }
        printf("Présentation %gx%g : %u pas ; %u secteurs ; %u relances ; %u rebonds ; %u bonus ; %u contacts.\n",
               dims.X,dims.Y,ticks,raccords,lance,rebonds,bonus,contacts);
        assert(raccords>=6&&premierService&&rebonds&&bonus&&contacts);
    }
}
