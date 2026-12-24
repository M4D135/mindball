#include "Partie.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

// Rejouer depuis le départ les deux rebonds où le choix direct/miroir a
// divergé entre arm64 et x64. La raquette est à nouveau au bord au pas suivant.
int main(){
    for(bool rapide:{false,true}){
        Partie demo, infini{ERicocheyBareme::Ferro};
        demo.fenetre(1100,690);
        infini.fenetre(1100,690);
        assert(demo.demarrerPresentation(2,rapide));
        assert(infini.demarrerInfiniQA(Partie::grainePresentation,0,2));
        infini.croisiereRapide(rapide);
        const int rebond=rapide?12888:17668;
        for(int pas=1;pas<=rebond+1;++pas){
            const auto commande=demo.pilotePresentation();
            if(pas==rebond){
                const auto& e=demo.etat();
                assert(e.Stage+1==(rapide?10:12));
                assert(rapide?e.Ball.Y==.78f:e.Ball.X==-.92f);
                assert(std::abs(commande.PaddleX-(rapide?-.408505231f:-1.f))<1e-5f);
                assert(std::abs(commande.PaddleY-(rapide?.896628499f:-1.f))<1e-5f);
                std::printf("Démo rapide=%d, pas %d, visée %.9g %.9g\n",
                            int(rapide),pas,commande.PaddleX,commande.PaddleY);
            }
            if(pas==rebond+1)assert(rapide?commande.PaddleY==1.f:commande.PaddleX==-1.f);
            demo.pas(commande);
            infini.pas(commande);
            assert(demo.trajectoireQA()==infini.trajectoireQA());
        }
    }
}
