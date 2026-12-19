#include "Partie.hpp"
#include "LootEnVol.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace lootvol;
    constexpr uint64_t seed=0x47731ULL;
    int positions=0,differentes=0;
    for(uint64_t j=0;j<128;++j)for(int k=0;k<8;++k){
        auto a=infini::secteur(k,j), b=a, c=a;
        placer(a,j,k);placer(b,j,k);placer(c,j+1000,k);
        assert(a.PowerUps.Num()==b.PowerUps.Num());
        for(int i=0;i<a.PowerUps.Num();++i){
            const auto v=a.PowerUps[i];const auto u=b.PowerUps[i];
            assert(v.X==u.X&&v.Y==u.Y&&v.Z==u.Z);
            assert(emplacementLibre(a,{v.X,v.Y,v.Z}));++positions;
            if(c.PowerUps.IsValidIndex(i)){const auto x=c.PowerUps[i];differentes+=v.X!=x.X||v.Y!=x.Y||v.Z!=x.Z;}
        }
    }
    assert(positions>=384&&differentes>=384);
    for(int k=0;k<8;++k){
        Partie avant,reprise;
        assert(avant.demarrerInfiniQA(seed,k)&&reprise.demarrerInfiniQA(seed,k+1));
        const auto& a=avant.suivant()->PowerUps; const auto& b=reprise.stage().PowerUps;
        assert(a.Num()==b.Num());
        for(int i=0;i<a.Num();++i)assert(a[i].X==b[i].X&&a[i].Y==b[i].Y&&a[i].Z==b[i].Z);
    }
    assert(std::abs(premierContact({0,0,0},{0,0,300},{0,0,150},56.)-94./300.)<.00001);
    assert(!std::isfinite(premierContact({0,0,0},{0,0,300},{57.,0,150},56.)));
    auto creer=[&](double z,double x,bool mur){
        Partie p; assert(p.demarrerInfiniQA(seed,0));assert(p.lootEnVol());
        p.fenetre(1100,690);
        FRicocheyStageData s;s.Span=6000.f;
        FRicocheyPowerUpData objet;objet.X=x;objet.Z=z;objet.Id="loot-test";objet.Kind="shield";
        s.PowerUps.Add(objet);
        if(mur){
            FRicocheyGateData g;g.Z=1020.f;g.Thickness=80.f;g.Id="mur-avant-loot";
            FRicocheyHoleData h;h.X=253.f;h.Width=160.f;h.Height=200.f;g.Holes.Add(h);
            s.Gates.Add(g);
        }
        p.poseQA(900.,80.f,0,30.f);p.sectionCoqueQA(s);
        return p;
    };
    { auto p=creer(890.,0.,false);
      p.approcheRaquetteQA({.8,.7},{},250.f,1120.f);
      p.pas({});assert(p.pris(0)); }
    { auto p=creer(927.,0.,false);
      p.approcheRaquetteQA({},{},1.f,0.);
      p.collerBilleQA();
      p.pas({});assert(!p.pris(0)&&p.etat().bBallStuck); }
    { auto p=creer(1040.,0.,false);
      p.approcheRaquetteQA({},{},70.f,2950.f);
      assert(!p.pris(0));
      p.pas({});assert(p.pris(0)&&p.etat().bShield);
      const auto score=p.etat().Score;p.pas({});assert(p.etat().Score==score); }
    { auto p=creer(1170.,0.,true);
      p.approcheRaquetteQA({},{},60.f,2950.f);
      unsigned hits=0;
      for(int i=0;i<8;++i){p.pas({});for(auto& e:p.evenements())hits+=e.Type==ERicocheySimEvent::GateHit;assert(!p.pris(0));}
      assert(hits>0); }
    { auto p=creer(860.,0.,true);
      p.poseQA(700.,250.f,0,30.f);
      p.approcheRaquetteQA({},{},250.f,2950.f);
      bool rebond=false;
      for(int i=0;i<24&&!p.pris(0);++i){
          p.pas({});
          bool touche=false;
          for(auto& e:p.evenements())touche|=e.Type==ERicocheySimEvent::GateHit;
          if(touche)assert(!p.pris(0));
          rebond|=touche;
      }
      assert(rebond&&p.pris(0)&&p.etat().BallDepthVelocity<0.);
      puts("Dalle: aucun loot par le saut de résolution; la bille le prend sur le vrai retour après impact.");
    }
    {
      Partie p;assert(p.demarrerInfiniQA(seed,0));p.fenetre(1100,690);
      FRicocheyStageData s;s.Span=6000.f;
      FRicocheyObstacleData b;b.Id="vraie-brique";b.Z=1020.f;b.Depth=80.f;
      b.Width=b.Height=264.f;b.Shape="box";b.Mode="fixed";b.Kind="block";
      b.bBreakable=true;b.HitPoints=1;s.Obstacles.Add(b);
      FRicocheyPowerUpData objet;objet.Id="loot-derriere-brique";
      objet.Kind="shield";objet.Z=1160.f;s.PowerUps.Add(objet);
      p.poseQA(900.,60.,0,30.f);p.sectionCoqueQA(s);
      p.approcheRaquetteQA({},{},60.f,2950.f);
      bool casse=false,renvoi=false;int casseTick=-1;
      for(int i=0;i<180&&!p.pris(0);++i){
          auto ordre=p.pilote();ordre.bAdvance=ordre.bBoost=false;
          p.pas(ordre);
          if(p.casse(0)&&!casse){assert(!p.pris(0));casse=true;casseTick=i;}
          if(!casse)assert(!p.pris(0));
          for(auto e:p.evenements())if(e.Type==ERicocheySimEvent::PaddleCatch)renvoi=true;
          if(p.pris(0))assert(casse&&renvoi&&i>casseTick);
      }
      assert(casse&&renvoi&&p.pris(0));
      puts("Brique : pas de prise au choc de casse ; vrai renvoi puis collecte derrière la brique détruite.");
    }
    { Partie demo;assert(demo.demarrerPresentationTemoinQA()&&!demo.lootEnVol()); }
    {
      Partie p;assert(p.demarrerInfiniQA(seed,0));p.fenetre(1100,690);
      FRicocheyStageData s;s.Span=6000.f;
      FRicocheyPowerUpData m;m.Id="vrai-multi";m.Kind="multi";m.Z=1040.f;s.PowerUps.Add(m);
      FRicocheyPowerUpData a;a.Id=a.Kind="realite-bleue";a.Z=1180.f;s.PowerUps.Add(a);
      a.Id=a.Kind="realite-rouge";a.X=170.f;s.PowerUps.Add(a);
      p.poseQA(900.,80.f,0,30.f);p.sectionCoqueQA(s);
      p.approcheRaquetteQA({},{},70.f,2950.f);
      p.pas({});assert(p.pris(0)&&p.etat().ExtraBalls.Num()==2);
      p.approcheRaquetteQA({.88,0.},{},260.f,1120.f);
      unsigned prises=0;
      for(int i=0;i<24&&!p.pris(1);++i){
          p.pas({});
          for(const auto& evt:p.evenements())prises+=evt.Type==ERicocheySimEvent::PowerUp;
      }
      assert(p.pris(1)&&p.pris(2)&&prises==1&&p.etat().ExtraBalls.Num()==2);
      puts("Bille supplémentaire : une seule récompense sur deux réalités exclusives ; la primaire reste à l'écart.");
    }
    printf("Infini : %d placements sûrs, %d variations inter-graines ; vrai contact raquette accepté, colle seule refusée, vol rapide et sas testés.\n",positions,differentes);
}
