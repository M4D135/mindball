#include "Partie.hpp"
#include "BossVoyage.hpp"
#include "RicocheyOriginalArtSpec.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

#if !defined(RICOCHEY_VOYAGE_VIRAGE) || !RICOCHEY_QA || defined(NDEBUG)
#error Les raccords exigent le candidat Voyage avec QA et assertions actives.
#endif

namespace {
using Etat=FRicocheySimulationState;
constexpr uint64 graine=0x5ba9df300001ULL;
constexpr double rayon=FRicocheyOriginalArtSpec::BallGameplayRadius;
constexpr double pas=1./120.;
static_assert(voyage::sections==160);

struct Bilan {
    int jonctions=0,extras=0,echecs=0;
    double trajet=0.,position=0.,vitesse=0.;
    void afficher(int largeur,int mode)const{
        std::printf("RACCORDS %d mode=%d passages=%d extras=%d erreurs=%d trajet=%.9g cm "
                    "XYZ=%.9g cm vitesse=%.9g cm/s\n",
                    largeur,mode,jonctions,extras,echecs,trajet,position,vitesse);
    }
};

// Aux deux extrémités de S2 les axes sont parallèles à ceux du couloir.
// La translation de la courbe est commune aux deux mesures et s'annule.
// L'accélération commandée s'applique AVANT le vol du pas. Convertir les
// deux représentations normalisées à la même vitesse effective du vaisseau.
double echelle(int section,double vitesse){
    return section==1?.63:.52+vitesse*.00022;
}
template<class Bille>
void vol(Bilan& bilan,const Bille& a,const Bille& b,const Etat& avant,const Etat& apres,
        double longueur,FVector2D monde,int indice,bool continu){
    assert(a.BallDepth>0.f&&b.BallDepth>0.f&&a.BallDepthVelocity!=0.f);
    const double x=monde.X-rayon,y=monde.Y-rayon;
    const auto u=echelle(avant.Stage,apres.Speed),v=echelle(apres.Stage,apres.Speed);
    // Le balayage est sans effet. Le passage continu S3-S4 historique a
    // encore un peu d'effet de raquette, appliqué avant le déplacement.
    auto vitesse=a.BallVelocity;
    if(!a.BallSpin.IsNearlyZero(.0001f)){
        assert(continu&&avant.Stage==2);
        vitesse+=a.BallSpin*pas;
    }
    const double vx=vitesse.X*x*u,vy=vitesse.Y*y*u;
    if(avant.Stage<=1)assert(std::abs(vx)>.01&&std::abs(vy)>.01);
    const double dx=(b.Ball.X-a.Ball.X)*x-vx*pas;
    const double dy=(b.Ball.Y-a.Ball.Y)*y-vy*pas;
    const double dz=avant.Travel+a.BallDepth+a.BallDepthVelocity*pas-longueur-apres.Travel-b.BallDepth;
    const double dp=std::hypot(dx,dy,dz);
    const double dvx=b.BallVelocity.X*x*v-vx,dvy=b.BallVelocity.Y*y*v-vy;
    const double dv=std::hypot(dvx,dvy,double(b.BallDepthVelocity)-a.BallDepthVelocity);
    const double dt=std::abs(avant.Travel+apres.Speed*pas-longueur-apres.Travel);
    assert(std::isfinite(dp+dv+dt));
    bilan.trajet=std::max(bilan.trajet,dt);
    bilan.position=std::max(bilan.position,dp);
    bilan.vitesse=std::max(bilan.vitesse,dv);
    bilan.echecs+=!(dp<.0003&&dv<.0003&&dt<1.e-8);
    if(continu||avant.Stage<=2)
        std::printf("S%d-S%d t=%lld bille=%d vitesse=%.7g vx=%.6g vy=%.6g "
                    "dx=%.9g dy=%.9g billeZ=%.9f dvx=%.9g dvy=%.9g reliquat=%.9f\n",
                    avant.Stage+1,apres.Stage+1,static_cast<long long>(apres.Tick),indice,apres.Speed,
                    vx,vy,dx,dy,dz,dvx,dvy,dt);
}
void verifier(Bilan& bilan,const Partie& p,const Etat& a,double longueur,bool continu=false){
    const auto& b=p.etat();
    assert(b.Stage==a.Stage+1&&a.Travel<longueur&&b.Tick==a.Tick+1&&b.Lives==a.Lives);
    assert(!p.perdu()&&p.pointVoyageLoot()&&p.pointVoyageLoot()->reprise.section==b.Stage);
    assert(!a.bBallStuck&&!b.bBallStuck&&!a.bServiceDiffere&&!b.bServiceDiffere);
    assert(p.contactsVisuels().IsEmpty()&&p.evenements().IsEmpty());
    assert(a.ExtraBalls.Num()==b.ExtraBalls.Num());
    vol(bilan,a,b,a,b,longueur,p.monde(),0,continu);
    ++bilan.jonctions;
    for(int i=0;i<a.ExtraBalls.Num();++i){
        vol(bilan,a.ExtraBalls[i],b.ExtraBalls[i],a,b,longueur,p.monde(),i+1,continu);
        ++bilan.extras;
    }
}

// Première salle et trois boss joués depuis leur début jusqu'à l'ouverture
// réelle. Les phases d'arrivée choisies donnent une traversée sans contact.
int phase(int s,int w,bool boost){
    if(s==52)return w==440?2734:1500;
    if(s==105)return w==440||boost?1500:300;
    if(s==158)return w==440?2270:1500;
    return 1470;
}
void passage(Bilan& bilan,int w,int s,bool boost){
    Partie p{ERicocheyBareme::Ferro};
    p.fenetre(w,w==440?680:690);
    if(!s)assert(p.demarrerVoyageLoot(true,false,graine));
    else assert(p.reprendreVoyageLoot({{s,0,200,9,phase(s,w,boost),false,2},graine}));
    const auto& n=p.stage();
    const double longueur=n.Span;
    const bool boss=bossvoyage::estBoss(n),duel=!s||boss;
    assert(p.nbStages()==voyage::sections&&p.etat().Stage==s);
    assert(boss==(s==52||s==105||s==158));
    if(!duel){
        // Départ à l'air libre dans la section courante. Une vraie prise
        // donne les deux composantes latérales. approcheRaquetteQA rétablit
        // la navigation et les collisions avant le premier pas.
        const double depart=longueur-267.35;
        for(const auto& g:n.Gates)assert(g.Z+std::clamp(g.Thickness,40.f,700.f)+rayon<depart);
        for(const auto& o:n.Obstacles)assert(o.Z+std::clamp(o.Depth,10.f,700.f)+rayon<depart);
        p.poseQA(depart,7.f,200,140.f);
        p.approcheRaquetteQA({.024,-.032},{},7.f,-1230.f);
    }
    for(int k=0;k<(duel?10000:180)&&!p.perdu();++k){
        const auto a=p.etat();
        auto in=duel?p.pilote():FRicocheyInputFrame{};
        in.bAdvance=!a.bBallStuck;
        in.bLaunch=a.bBallStuck;
        in.bBoost=boost&&in.bAdvance&&(s!=158||w!=440||a.Travel>1500.);
        p.pas(in);
        if(!duel&&!k)assert(p.etat().Volleys==a.Volleys+1);
        if(p.etat().Stage==s)continue;
        assert(boost?p.etat().Speed>1000.f:p.etat().Speed==500.f);
        verifier(bilan,p,a,longueur);
        return;
    }
    std::fprintf(stderr,"S%d non franchie, largeur %d boost %d\n",s+1,w,int(boost));
    assert(false);
}

// Reproduction sans pose QA de la perte de 2,992847919 cm en sortie
// de S3. Même conduite que la sonde d'origine, boost alterné tous les 90 pas.
void campagne(Bilan& bilan){
    Partie p{ERicocheyBareme::Ferro};
    p.fenetre(1280,828);
    assert(p.demarrerVoyageLoot(true,false,graine));
    for(int n=0;n<10000&&p.etat().Stage<3&&!p.perdu();++n){
        const auto a=p.etat();
        const double longueur=p.stage().Span;
        auto in=p.pilote();
        in.bAdvance=!a.bBallStuck;
        in.bLaunch=a.bBallStuck;
        in.bBoost=in.bAdvance&&n%180<90;
        p.pas(in);
        if(p.etat().Stage!=a.Stage){
            if(a.Stage==1)assert(a.ExtraBalls.Num()==2);
            verifier(bilan,p,a,longueur,true);
        }
    }
    assert(p.etat().Stage==3&&bilan.jonctions==3&&bilan.extras>=2);
}
}
int main(){
    std::setvbuf(stdout,nullptr,_IONBF,0);
    Bilan continu;
    campagne(continu);
    continu.afficher(1280,2);
    int echecs=continu.echecs;
    for(int w:{440,1100})for(bool boost:{false,true}){
        Bilan bilan;
        for(int s=0;s<voyage::sections-1;++s)passage(bilan,w,s,boost);
        assert(bilan.jonctions==voyage::sections-1);
        bilan.afficher(w,int(boost));
        echecs+=bilan.echecs;
    }
    return echecs!=0;
}
