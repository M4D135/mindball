#include "ParcoursVisions.hpp"
#include <cassert>
#include <cmath>
#include <cstring>

#if defined(NDEBUG) || !RICOCHEY_QA
#error Le test ParcoursVisions exige les contrôles QA et les assertions.
#endif

namespace {
using B=ERicocheyPowerUpKind;
using E=ERicocheySimEvent;

void comparer(const Partie& p,const Partie& temoin){
    const auto& a=p.etat();
    const auto& b=temoin.etat();
    assert(p.trajectoireQA()==temoin.trajectoireQA());
    assert(a.Tick==b.Tick&&a.Stage==b.Stage&&a.Travel==b.Travel&&a.Speed==b.Speed&&
           a.Paddle==b.Paddle&&a.Ball==b.Ball&&a.BallDepth==b.BallDepth&&
           a.BallVelocity==b.BallVelocity&&a.BallDepthVelocity==b.BallDepthVelocity&&
           a.BallSpin==b.BallSpin&&a.Score==b.Score&&a.Lives==b.Lives&&a.Combo==b.Combo&&
           a.bBallStuck==b.bBallStuck&&a.bServiceDiffere==b.bServiceDiffere);
    assert(p.pointVoyageLoot()==temoin.pointVoyageLoot());
    assert(p.evenements().Num()==temoin.evenements().Num());
    for(int i=0;i<p.evenements().Num();++i){
        const auto& x=p.evenements()[i];
        const auto& y=temoin.evenements()[i];
        assert(x.Type==y.Type&&x.Aux==y.Aux&&x.Ball==y.Ball&&x.Depth==y.Depth&&x.Strength==y.Strength);
    }
}

// Horloge analytique, indépendante du compteur flottant des effets.
double rampe(double t){
    t=std::clamp(t,0.,1.);
    return t*t*(3.-2.*t);
}
struct Suivi {
    Partie temoin{ERicocheyBareme::Ferro};
    fx::Effets confort,bascule;
    int prises=0,renvois=0,finVisuelle=0,finSon=0,total=0;
    uint64 trace=0;
    void operator()(const visionsqa::detail::Rencontre& r,int k,int prise,
                    const FRicocheyInputFrame& in,const Partie& p,const fx::Effets& effets){
        if(!k){
            temoin.fenetre(1100,690);
            visionsqa::detail::reprendre(temoin,r.section);
            confort={};bascule={};
            prises=renvois=finVisuelle=finSon=0;
            trace=0;
        }
        const auto avant=temoin.etat();
        temoin.pas(in);
        const auto& a=p.etat();
        ++total;
        assert(a.Tick==98062+k&&a.Stage==r.section&&a.Lives==9);
        const bool dub=r.genre==B::Ganja;
        const int age=prise<0?-1:k-prise;
        for(const auto& evt:p.evenements()){
            if(evt.Type==E::PaddleCatch&&age>=0)++renvois;
            if(evt.Type!=E::PowerUp)continue;
            assert(age==0&&evt.Aux==int(r.genre));
            ++prises;
            if(dub){
                assert(p.pris(0)&&p.stage().PowerUps[0].Id=="capsule-ganja");
                assert(std::abs(avant.BallDepthVelocity)>1.f);
                assert(a.BallDepthVelocity==avant.BallDepthVelocity*.6f);
            }else{
                assert(p.pris(2)&&p.pris(3)&&a.BallDepthVelocity==avant.BallDepthVelocity);
            }
        }
        // Même partie témoin sans effets puis lecture en Confort permanent
        // et temporaire. Aucune commande ne dépend de la dose visuelle.
        comparer(p,temoin);
        const bool reduit=age>=420&&age<720;
        confort.pas(temoin,visionsqa::detail::neon,true);
        bascule.pas(temoin,visionsqa::detail::neon,reduit);
        comparer(p,temoin);
        trace=trace*1099511628211ULL+p.trajectoireQA();
        assert(confort.doseCapsule(true)==0&&confort.deformationSon(true)==0&&
               confort.intensiteArcade(1,true).x==0&&confort.nombre()==0);
        const auto dose=effets.doseCapsule(false),son=effets.deformationSon(false);
        assert(bascule.doseCapsule(reduit)==(reduit?0.f:dose));
        assert(bascule.deformationSon(reduit)==(reduit?0.f:son));
        assert(effets.doseCapsule(true)==0.f&&effets.deformationSon(true)==0.f);
        if(age<0){
            assert(!prises&&!effets.capsuleActive()&&dose==0&&son==0);
            return;
        }
        assert(prises==1&&effets.capsuleSon==r.genre&&effets.bonusVisuels==1);
        assert(effets.dureeVision==(dub?12.5f:13.5f));
        const double t=age/120.,radio=dub?9.:10.;
        const double attendu=rampe(t/.43)*rampe((radio+3.5-t)/3.2);
        const double modulation=(dub?.34:.32)*rampe(t/.28)*rampe((radio-t-.12)/.72);
        assert(std::abs(dose-attendu)<.001&&std::abs(son-modulation)<.001);
        if(dose>0)finVisuelle=age;
        if(son>0)finSon=age;
        if(!age)assert(effets.capsuleActive()&&dose==0&&son==0);
        if(age==1680){
            assert(!effets.capsuleActive()&&!confort.capsuleActive()&&!bascule.capsuleActive());
            assert(dose==0&&son==0&&effets.arcade==0&&renvois>0);
            assert(std::abs(finVisuelle-(dub?1500:1620))<=1);
            assert(std::abs(finSon-(dub?1065:1185))<=1);
            std::printf("VISION %s S%d pas=%d collecte=%d renvois=%d dernierVisuel=%d dernierSon=%d "
                        "trace=%016llx\n",r.nom,a.Stage+1,k+1,prise+1,renvois,finVisuelle,finSon,
                        static_cast<unsigned long long>(trace));
        }
    }
};
}

int main(){
    for(int w:{440,1100}){
        Partie p;
        p.fenetre(w,w==440?680:690);
        const auto m=p.monde();
        visionsqa::decor(p);
        assert(p.etat().Stage==1&&p.etat().Tick==98061&&p.monde()==m);
        assert(p.stage().Gates[0].Z-p.etat().Travel==520.);
        assert(p.etat().BallDepth>0&&p.etat().BallDepth+40<520.);
    }
    Suivi suivi;
    int images=0;
    const auto capture=[&](const char* nom,int ms,const Partie& p,const fx::Effets& effets){
        constexpr int instants[]{0,600,3500,6000,11500,14000};
        assert(images<18&&instants[images%6]==ms);
        assert(std::strcmp(nom,images<6?"bleue":images<12?"rouge":"dub")==0);
        assert(effets.capsuleActive()==(ms<14000));
        assert((effets.doseCapsule(false)>0)==(ms>0&&ms<14000));
        std::printf("%s %05d ms tick=%lld dose=%.6f son=%.6f\n",nom,ms,
                    static_cast<long long>(p.etat().Tick),effets.doseCapsule(false),effets.deformationSon(false));
        ++images;
    };
    visionsqa::parcourir(capture,suivi);
    assert(images==18);
    std::printf("ParcoursVisions %d états, %d pas à 120 Hz, Confort et simulation conformes.\n",images,suivi.total);
}
