#include "RicocheyOriginalArtSpec.h"
#include "ChampRaquetteAudit.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using E=ERicocheySimEvent;
    Partie p;
    p.fenetre(1100,690);assert(p.demarrer(ERicocheyRunMode::Episode1,0,1));
    FRicocheyStageData s;s.Span=8000;
    FRicocheyGateData g;g.Id="sas-excentre";g.Z=650;g.Thickness=700;
    FRicocheyHoleData h;h.X=170;h.Width=110;h.Height=150;g.Holes.Add(h);
    s.Gates.Add(g);p.sectionCoqueQA(s);
    champraquette::Resultat r;
    bool refus=false;
    for(int k=0;k<131;++k){
        const auto v=p.etat();
        auto in=p.pilote();in.bAdvance=in.bBoost=true;if(v.bBallStuck)in.bLaunch=true;
        if(v.Travel>=g.Z-350&&v.Travel<g.Z+730){in.PaddleX=-1.f;in.PaddleY=-.65f;}
        assert(!in.bGodMode);
        p.pas(in);champraquette::lire(r,p,v,s,"Contre-exemple pilote 29");
        if(p.etat().bServiceDiffere&&!refus){
            refus=true;
            assert(p.etat().Tick==102);
            assert(v.BallDepthVelocity<0&&p.etat().Volleys==v.Volleys);
            for(const auto& e:p.evenements())assert(e.Type!=E::PaddleCatch);
        }
    }
    assert(refus&&r.vol==1&&r.avant==1&&r.opaque==0&&r.rebondsPorte==3);
    // Bonus colle rendu par les mêmes règles et remise en jeu au
    // vrai trou après une demande refusée dans la matière.
    assert(p.demarrer(ERicocheyRunMode::Episode1,0,1));
    s.Gates[0].Holes[0].Width=160;s.Gates[0].Holes[0].Height=250;
    p.sectionCoqueQA(s);
    for(int k=0;k<200&&p.etat().Travel<850.;++k){
        auto in=p.pilote();in.bAdvance=in.bBoost=true;if(p.etat().bBallStuck)in.bLaunch=true;
        p.pas(in);
    }
    const auto z=p.etat().Travel;
    assert(z>=850&&z<g.Z+g.Thickness);
    const auto o=FRicocheyLevelPack::EffectiveOpening(s.Gates[0].Holes[0],p.temps(),p.monde());
    const auto raquette=FVector2D(o.X/(p.monde().X-p.demiRaquette()),-o.Y/(p.monde().Y-p.demiRaquette()));
    constexpr double rBille=FRicocheyOriginalArtSpec::BallGameplayRadius;
    const auto retenue=FVector2D(o.X/(p.monde().X-rBille),-o.Y/(p.monde().Y-rBille));
    // Le dispositif commence au vrai point libre, pas avec une
    // bille arbitrairement attachée au sein d'un mur.
    p.approcheRaquetteQA(retenue,raquette,1.f,0.f);
    p.collerBilleQA();
    FRicocheyInputFrame in{};in.bPaddleAbsolute=in.bBoost=in.bAdvance=in.bLaunch=true;in.PaddleX=-1.f;
    auto prises=[&](){int n=0;for(auto e:p.evenements())n+=e.Type==E::PaddleCatch;return n;};
    for(int k=0;k<10;++k){
        p.pas(in);
        assert(p.etat().bBallStuck&&p.etat().Travel==z&&!prises()&&p.etat().Ball==retenue);
    }
    in.PaddleX=float(raquette.X);in.PaddleY=float(raquette.Y);
    // La vraie bille n'est jamais entrée dans la matière : le premier
    // appui réaligné suffit, sans étape pour ressortir d'un mur.
    p.pas(in);
    assert(!p.etat().bBallStuck&&p.etat().Travel==z&&prises()==1&&p.etat().BallDepthVelocity>0.);
    puts("Aucun faux PaddleCatch; une reprise légale avant le sas, vrais GateHit; relance collée au trou, jamais dans la matière.");
}
