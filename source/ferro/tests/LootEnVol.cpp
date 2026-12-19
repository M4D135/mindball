#include "Partie.hpp"
#include "LootEnVol.hpp"
#include "Effets.hpp"
#include <cassert>
#include <cstdio>
#include <array>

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
    using B=ERicocheyPowerUpKind;
    std::array<unsigned,3> repartition{};
    unsigned vieInchangee=0, sansCapsule=0;
    for(uint64_t j=0;j<128;++j)for(int k=0;k<36;++k){
        auto ancien=infini::secteur(k,j),a=ancien,b=ancien;
        placer(ancien,j,k);placerInfini(a,j,k);placerInfini(b,j,k);
        assert(a.PowerUps.Num()==b.PowerUps.Num()&&a.PowerUps.Num()<=1);
        if(k%3==0)assert(a.PowerUps.Num()==ancien.PowerUps.Num());
        if(k%3!=0&&k%6!=1)assert(a.PowerUps.IsEmpty());
        if(a.PowerUps.IsEmpty()){++sansCapsule;continue;}
        const auto& u=a.PowerUps[0];const auto& v=b.PowerUps[0];
        assert(u.Id==v.Id&&u.Kind==v.Kind&&u.X==v.X&&u.Y==v.Y&&u.Z==v.Z);
        assert(emplacementLibre(a,{u.X,u.Y,u.Z}));
        if(k%3==0){
            const auto& vie=ancien.PowerUps[0];
            assert(u.Id==vie.Id&&u.Kind==vie.Kind&&u.X==vie.X&&u.Y==vie.Y&&u.Z==vie.Z);
            ++vieInchangee;
        }else{
            const auto kind=fx::Effets::typeCapsule(u.Kind);
            assert(kind==B::Ganja||kind==B::Shield||kind==B::Fog);
            ++repartition[kind==B::Ganja?0:kind==B::Shield?1:2];
        }
    }
    assert(vieInchangee>1450&&sansCapsule>=2304);
    for(auto count:repartition)assert(count>200);
    printf("128 graines × 36 secteurs : %u vies inchangées ; %u dub, %u boucliers, %u brumes ; %u secteurs sans capsule.\n",
           vieInchangee,repartition[0],repartition[1],repartition[2],sansCapsule);
    // Vrais départs sur un secteur généré, une visée légale par graine et
    // classement par distance du plateau: au-delà de 16 cm + 0,6 cm,
    // une acquisition ne peut venir que de la bille.
    constexpr std::array<B,3> genres{B::Ganja,B::Shield,B::Fog};
    for(const auto format:{FVector2D{1100,690},FVector2D{440,680}})
    for(unsigned j=0;j<genres.size();++j){
        Partie p;p.fenetre(format.X,format.Y);
        assert(p.demarrerInfiniQA(j,1)&&p.collecteRaquette());
        const auto objet=p.stage().PowerUps[0];
        const auto kind=fx::Effets::typeCapsule(objet.Kind);
        assert(kind==genres[j]);
        const auto m=p.monde();
        fx::Effets fx;
        bool prise=false;
        for(int t=0;t<270&&!p.perdu()&&!prise;++t){
            FRicocheyInputFrame in;
            in.bPaddleAbsolute=true;
            in.PaddleX=float(objet.X/(m.X-p.demiRaquette()));
            in.PaddleY=float(-objet.Y/(m.Y-p.demiRaquette()));
            in.bAdvance=true;in.bLaunch=p.etat().bBallStuck;
            p.pas(in);fx.pas(p,{.2f,.7f,1.f,1.f},false);
            if(!p.pris(0))continue;
            unsigned prises=0;
            for(const auto& evt:p.evenements())if(evt.Type==ERicocheySimEvent::PowerUp){
                assert(evt.Aux==int(kind));++prises;
            }
            assert(prises==1&&fx.capsuleSon==kind&&fx.capsuleActive());
            const auto ecart=objet.Z-p.etat().Travel;
            const auto instant=p.etat().Tick;
            for(int age=0;age<40;++age){p.pas(in);fx.pas(p,{.2f,.7f,1.f,1.f},false);}
            assert(fx.doseCapsule(false)>0.f&&fx.doseCapsule(true)==0.f);
            assert((fx.deformationSon(false)>0.f)==(kind!=B::Shield)&&fx.deformationSon(true)==0.f);
            if(kind==B::Shield)assert(p.etat().bShield);
            if(kind==B::Fog)assert(p.etat().FogTime>0.f);

            if(format.X==440&&kind==B::Fog)assert(ecart>20.);
            printf("Visée %gx%g, graine %u : %s prise t%u, écart raquette %.3f cm.\n",
                   format.X,format.Y,j,objet.Kind.c_str(),unsigned(instant),ecart);
            prise=true;
        }
        assert(prise);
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
    { // Même brume, même lame et mêmes commandes. Seule la phase
      // détermine si la bille rencontre l'ouverture ou la matière.
      auto ouvrir=[&](bool libre){
          auto p=creer(1170.,0.,false);
          FRicocheyStageData s=p.stage();
          s.PowerUps[0].Kind="fog";
          FRicocheyGateData g;g.Id="lame-mobile-loot";g.Z=1020.f;g.Thickness=80.f;
          FRicocheyHoleData h;h.Shape="rect";h.Mode="slider";h.Axis="x";
          h.Width=320.f;h.Height=380.f;h.Amplitude=225.f;h.Period=4.f;
          h.Phase=float((libre?0.:PI*.5)-p.temps()*2.*PI/h.Period);
          g.Holes.Add(h);s.Gates.Add(g);
          p.sectionCoqueQA(s);
          p.approcheRaquetteQA({},{},60.f,2950.f);
          // La phase attendue doit être réellement appliquée dans
          // le même repère que celui du jeu au départ du tir.
          const auto pose=FRicocheyLevelPack::EffectiveOpening(h,p.temps(),p.monde());
          assert((std::abs(pose.X)<40.)==libre);
          return p;
      };
      auto ferme=ouvrir(false),ouvert=ouvrir(true);
      unsigned collisions=0, prises=0;
      for(int i=0;i<12;++i){
          ferme.pas({});ouvert.pas({});
          assert(!ferme.pris(0));
          for(const auto& evt:ferme.evenements())collisions+=evt.Type==ERicocheySimEvent::GateHit;
          for(const auto& evt:ouvert.evenements())prises+=evt.Type==ERicocheySimEvent::PowerUp;
      }
      assert(collisions==1&&prises==1&&ouvert.pris(0)&&ouvert.etat().FogTime>0.f);
      puts("Lame mobile : même tir, un impact opaque sans brume ; phase libre : une seule vraie prise.");
    }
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
