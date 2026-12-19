#include "Partie.hpp"
#include "RicocheyOriginalArtSpec.h"
#include <cassert>
#include <cstdio>

namespace {
using E=ERicocheySimEvent;
constexpr double r=FRicocheyOriginalArtSpec::BallGameplayRadius;
int catches(const Partie& p){
    int n=0;for(auto& evt:p.evenements())n+=evt.Type==E::PaddleCatch;return n;
}
FRicocheyInputFrame commande(const Partie& p,FVector2D q,bool pousse,bool lance){
    const auto m=p.monde();
    FRicocheyInputFrame in{};
    in.bPaddleAbsolute=true;
    in.PaddleX=float(q.X/std::max(40.,m.X-p.demiRaquette()));
    in.PaddleY=float(-q.Y/std::max(40.,m.Y-p.demiRaquette()));
    in.bAdvance=in.bBoost=pousse;in.bLaunch=lance;
    return in;
}
Partie vraiBonus(bool portrait,bool mur){
    Partie p{ERicocheyBareme::Ferro};
    p.fenetre(portrait?440:1100,portrait?680:690);
    assert(p.demarrer(ERicocheyRunMode::Episode1,0,1));
    FRicocheyStageData s;s.Span=8600.f;
    FRicocheyPowerUpData glue;glue.Kind="glue";glue.Id="qa-colle";glue.Z=899.f;glue.X=-165.f;
    s.PowerUps.Add(glue);
    if(mur){
        FRicocheyGateData g;g.Id="qa-deux-trous";g.Z=650.f;g.Thickness=600.f;
        for(float x:{-165.f,165.f}){
            FRicocheyHoleData h;h.Shape="rect";h.Width=160.f;h.Height=232.f;h.X=x;g.Holes.Add(h);
        }
        s.Gates.Add(g);
    }
    p.poseQA(900.,90.,4242,139);
    p.sectionCoqueQA(s);
    const auto i=commande(p,{-165.,0.},false,false);
    p.approcheRaquetteQA({-165./(p.monde().X-r),0.},{i.PaddleX,i.PaddleY},90.,-1440.);
    bool recu=false,colle=false;
    for(int k=0;k<20&&!colle;++k){
        p.pas(i);
        for(auto& evt:p.evenements())recu|=evt.Type==E::PowerUp&&evt.Aux==int(ERicocheyPowerUpKind::Glue);
        colle=p.etat().bBallStuck;
    }
    assert(recu&&colle&&p.etat().BallDepthVelocity==0.);
    return p;
}
void interstice(bool portrait){
    auto p=vraiBonus(portrait,true);const auto a=p.etat();
    // Saut de souris depuis la première ouverture vers la seconde :
    // les deux points sont libres, mais pas la matière entre les deux.
    const auto pousse=commande(p,{165.,0.},true,false);
    for(int k=0;k<260;++k){
        const auto v=p.etat();
        p.pas(pousse);
        const auto& e=p.etat();
        assert(e.Paddle.X==pousse.PaddleX); // on ne déplace pas la raquette
        assert(e.Tick==v.Tick+1&&e.Travel==a.Travel&&e.Speed==0.);
        assert(e.Ball==a.Ball&&e.BallDepthVelocity==0.&&e.bBallStuck);
        assert(e.Score==a.Score&&e.Lives==a.Lives&&!catches(p));
    }
    // Une demande explicite est refusée elle aussi.
    p.pas(commande(p,{165.,0.},true,true));
    assert(p.etat().bBallStuck&&!catches(p));
    // Sans rien changer au tir autorisé, recadrer dans le trou
    // d'origine suffit. Même jouabilité et mêmes vitesses que sans mur.
    auto reference=vraiBonus(portrait,false);
    const auto i=commande(p,{-165.,0.},true,true);
    p.pas(i);reference.pas(i);
    const auto& e=p.etat();const auto& v=reference.etat();
    assert(!e.bBallStuck&&catches(p)==1&&e.Travel==a.Travel&&v.Travel==e.Travel);
    assert(e.Ball==v.Ball&&e.BallDepth==v.BallDepth&&e.BallVelocity==v.BallVelocity);
    assert(e.BallDepthVelocity==v.BallDepthVelocity&&e.BallDepthVelocity>0.);
    printf("Colle %s : vrai bonus, 260 pas maintenus sans franchir le montant, relance légale exacte %.0f cm/s.\n",
           portrait?"portrait":"paysage",e.BallDepthVelocity);
}
}

int main(){
    interstice(false);interstice(true);
}
