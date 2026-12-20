#include "Infini.hpp"
#include "Partie.hpp"
#include <cstdio>
#include <cassert>
int main(){
    int vols=0,perdus=0,salles=0,raccords=0;
    unsigned long long pas=0;
    for(int n=0;n<64;++n){
        uint64 graine=n?uint64(n-1):Partie::grainePresentation;
        for(int b=1;b<16;++b){
            if(infini::positionSyncope(b-1,graine)!=24||infini::positionSyncope(b,graine)!=0)continue;
            const int debut=b*32-9;
            for(int w:{1100,440}){
                Partie p{ERicocheyBareme::Ferro};
                p.fenetre(w,690);
                assert(p.demarrerInfiniQA(graine,debut));
                int rencontres=0;
                for(int i=debut;i<=debut+20;++i){
                    int traverses=0;
                    const auto* suivant=p.suivant();
                    for(int k=0;k<22000&&p.etat().Stage==i&&!p.perdu();++k){
                        auto cmd=p.pilote();
                        cmd.bBoost=false;
                        if(p.etat().bBallStuck){cmd.bAdvance=false;cmd.bLaunch=true;}
                        assert(!cmd.bGodMode);
                        p.pas(cmd);
                        for(const auto& ev:p.evenements())traverses+=ev.Type==ERicocheySimEvent::GatePass;
                    }
                    if(p.perdu()||p.etat().Stage!=i+1){++perdus;break;}
                    assert(&p.stage()==suivant);
                    if(infini::salleSyncope(i,graine)>=0){++rencontres;++salles;}
                    ++raccords;
                }
                ++vols;
                std::printf("graine=%llu S%d-S%d largeur=%d syncope=S%d+S%d traversees=%d arrivee=S%d vies=%d pas=%lld\n",
                    (unsigned long long)graine,debut+1,debut+21,w,debut+2,debut+18,rencontres,p.etat().Stage+1,p.etat().Lives,(long long)p.etat().Tick);
                pas+=p.etat().Tick;
            }
        }
    }
    std::printf("BILAN vols=%d incomplets=%d raccords=%d salles=%d pas=%llu\n",vols,perdus,raccords,salles,pas);
    return perdus>0||vols!=68||salles!=408||raccords!=1428;
}
