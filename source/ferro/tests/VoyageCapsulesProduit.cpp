#include "Partie.hpp"
#include "RouteVoyage.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace routevoyage;
    constexpr uint64 graine=0x5ba9df300001ULL;
    Partie neuf;
    assert(orienter(false,EtatV3::Absent).principale==Action::CreerCapsules);
    assert(neuf.demarrerVoyageLoot(true,false,graine));
    const auto premier=*neuf.pointVoyageLoot();
    assert(premier.reprise==voyage::Reprise{.bareme=2});
    neuf.fenetre(1100,690);
    for(int i=0;i<20000&&!neuf.perdu()&&neuf.etat().Stage==0;++i){
        auto in=neuf.pilote();in.bAdvance=!neuf.etat().bBallStuck;in.bBoost=false;
        in.bLaunch=neuf.etat().bBallStuck;neuf.pas(in);
    }
    const auto p=neuf.pointVoyageLoot();
    assert(p&&p->reprise.section==1&&p->reprise.tick>0&&p->graine==graine&&p->reprise==neuf.sauvegardeVoyage());
    Partie relu;
    assert(relu.reprendreVoyageLoot(*p)&&relu.pointVoyageLoot()==p&&relu.etat().Stage==1&&relu.etat().Travel==0);
    voyage::Reprise ancien{.section=12,.score=812,.tick=8712,.bareme=2};
    assert(relu.reprendreVoyage(ancien)&&!relu.pointVoyageLoot()&&relu.sauvegardeVoyage()==ancien);
    assert(orienter(true,EtatV3::Invalide).secondaire==Action::Aucune);
    std::printf("Route moteur production sans RICOCHEY_QA : premier sas en %lld ticks, reprise V3 exacte, reprise V2 sans graines.\n",
                static_cast<long long>(p->reprise.tick));
}
