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
    for(int k=0;k<131;++k){
        const auto v=p.etat();
        auto in=p.pilote();in.bAdvance=in.bBoost=true;if(v.bBallStuck)in.bLaunch=true;
        if(v.Travel>=g.Z-350&&v.Travel<g.Z+730){in.PaddleX=-1.f;in.PaddleY=-.65f;}
        assert(!in.bGodMode);
        p.pas(in);champraquette::lire(r,p,v,s,"Contre-exemple pilote 29");
        if(k==130){
            assert(v.BallDepthVelocity<0&&p.etat().Volleys==v.Volleys);
            for(const auto& e:p.evenements())assert(e.Type!=E::PaddleCatch);
        }
    }
    assert(r.vol==2&&r.avant==2&&r.opaque==0&&r.rebondsPorte==4);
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
    p.collerBilleQA();
    FRicocheyInputFrame in{};in.bPaddleAbsolute=in.bBoost=in.bAdvance=in.bLaunch=true;in.PaddleX=-1.f;
    auto prises=[&](){int n=0;for(auto e:p.evenements())n+=e.Type==E::PaddleCatch;return n;};
    for(int k=0;k<10;++k){p.pas(in);assert(p.etat().bBallStuck&&p.etat().Travel==z&&!prises());}
    const auto o=FRicocheyLevelPack::EffectiveOpening(s.Gates[0].Holes[0],p.temps(),p.monde());
    in.PaddleX=float(o.X/(p.monde().X-p.demiRaquette()));in.PaddleY=float(-o.Y/(p.monde().Y-p.demiRaquette()));
    p.pas(in);assert(p.etat().bBallStuck&&p.etat().Travel==z&&!prises());
    p.pas(in);assert(!p.etat().bBallStuck&&p.etat().Travel==z&&prises()==1&&p.etat().BallDepthVelocity>0.);
    puts("Aucun faux PaddleCatch; deux reprises légales avant le sas, vrais GateHit; relance collée au trou, jamais dans la matière.");
}
