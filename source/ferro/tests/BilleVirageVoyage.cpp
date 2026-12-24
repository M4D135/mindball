#include "Partie.hpp"
#include "VirageVoyage.hpp"
#include "RicocheyOriginalArtSpec.h"
#include <cassert>
#include <cstdio>
#include <cmath>
using namespace viragevoyage;
using E=ERicocheySimEvent;
constexpr double dt=FRicocheySimulation::FixedDeltaSeconds;

// Oracle de vol indépendant du calcul de temps d'impact. Chaque tangente
// vient de la pose au centre de la bille, jamais de la pose de la caméra.
struct EtatMonde {V p,v;double s;};
EtatMonde lire(const Partie& p){
    const auto& e=p.etat();
    const auto m=p.monde();
    const auto r=FRicocheyOriginalArtSpec::BallGameplayRadius;
    const auto s=e.Travel+e.BallDepth-p.debutVirageVoyage();
    const auto f=pose(s);
    return {f.monde(e.Ball.X*(m.X-r),e.Ball.Y*(m.Y-r)),
            f.droite*(e.BallVelocity.X*(m.X-r)*lateral)
            +f.haut*(e.BallVelocity.Y*(m.Y-r)*lateral)+f.avant*e.BallDepthVelocity,s};
}
void colle(Partie copie){
    const auto z=copie.etat().Travel;
    const auto avant=copie.pointVoyageLoot();
    copie.collerBilleQA();
    FRicocheyInputFrame in{};
    in.bAdvance=in.bBoost=in.bPaddleAbsolute=true;
    for(int k=0;k<120;++k){
        in.PaddleX=k%2?1.f:-1.f;
        in.PaddleY=k%3?1.f:-1.f;
        copie.pas(in);
        assert(copie.etat().bBallStuck&&copie.etat().Speed==0&&copie.etat().Travel==z&&
               copie.etat().Stage==1&&avant==copie.pointVoyageLoot());
        for(const auto& e:copie.evenements())assert(e.Type!=E::GatePass);
    }
    in.bLaunch=true;
    copie.pas(in);
    assert(copie.etat().Speed==0&&copie.etat().Travel==z&&avant==copie.pointVoyageLoot());
}
int main(){
    for(double s:{0.,400.,800.,1200.,1600.}){
        const auto f=pose(s);
        for(double x:{-415.,0.,415.})assert(std::abs(abscisse(f.monde(x,7.))-s)<1.e-8);
        assert((f.avant-pose(s-1.e-6).avant).norme()<1.e-8);
        assert((f.avant-pose(s+1.e-6).avant).norme()<1.e-8);
        for(double cote:{-1.,1.}){
            const auto v=f.droite*(cote*1200.);
            const auto p=f.monde(cote*345.,0.);
            const auto vol=avancer(p,v,dt,350.,220.);
            assert(vol.axes==1&&(vol.vitesse+v).norme()<1.e-6&&(vol.position-p).norme()<1.e-6);
        }
    }
    Partie p{ERicocheyBareme::Ferro};p.fenetre(1280,828);
    assert(p.demarrerVoyageLoot(true,false,0x5ba9df300001ULL));
    const auto apercu=p.debutVirageVoyage()-p.stage().Span;
    auto pas=[&](){
        auto in=p.pilote();
        in.bAdvance=!p.etat().bBallStuck;in.bBoost=false;in.bLaunch=p.etat().bBallStuck;
        p.pas(in);
    };
    for(int i=0;i<5000&&p.etat().Stage==0&&!p.perdu();++i)pas();
    assert(!p.perdu()&&p.etat().Stage==1&&std::abs(apercu-p.debutVirageVoyage())<1e-6);
    const auto entree=p.debutVirageVoyage();
    assert(entree>p.stage().Gates[1].Z+p.stage().Gates[1].Thickness+170.);
    assert(entree+longueur+170.<p.stage().Gates[2].Z);
    auto point=*p.pointVoyageLoot();
    assert(p.reprendreVoyageLoot(point));
    double maxP=0.,maxV=0.;
    int libres=0,raccords=0,tenues=0,incurves=0;
    for(int i=0;i<5000&&p.etat().Stage==1&&!p.perdu();++i){
        if(tenues<3&&p.etat().Travel>entree+tenues*800.-10.){colle(p);++tenues;}
        const auto a=lire(p);
        const bool enVol=!p.etat().bBallStuck&&!p.etat().bServiceDiffere;
        pas();
        if(p.etat().Stage!=1)break;
        const auto b=lire(p);
        if(!enVol||p.etat().bBallStuck||p.etat().bServiceDiffere||
           !p.contactsVisuels().IsEmpty())continue;
        bool choc=false;
        for(const auto& ev:p.evenements())choc|=ev.Type!=E::GatePass;
        if(choc)continue;
        const auto dp=(a.p+a.v*dt-b.p).norme(),dv=(a.v-b.v).norme();
        assert(std::isfinite(dp)&&std::isfinite(dv));
        maxP=std::max(maxP,dp);maxV=std::max(maxV,dv);
        ++libres;
        incurves+=b.s>0&&b.s<longueur;
        for(auto limite:{0.,demi,longueur})if(a.s<limite&&b.s>=limite)++raccords;
    }
    std::printf("S2 entree=%.6f libres=%d courbe=%d raccords=%d colles=%d ecartXYZ=%.9f cm ecartV=%.9f cm/s score=%d tick=%lld\n",
           entree,libres,incurves,raccords,tenues,maxP,maxV,p.etat().Score,(long long)p.etat().Tick);
    std::fflush(stdout);
    // Les profondeurs et vitesses longitudinales du jeu sont des float.
    assert(maxP<.0003&&maxV<.0003&&libres>1500&&incurves>120&&raccords>=3&&tenues==3);
    assert(p.etat().Stage==2&&!p.perdu()&&p.debutVirageVoyage()==0.);
    assert(p.demarrerInfiniQA(42)&&p.debutVirageVoyage()==0.);
}
