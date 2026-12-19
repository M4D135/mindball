#include "LootRaquette.hpp"
#include "Partie.hpp"
#include <cassert>
#include <cstdio>

using E=ERicocheySimEvent;
static FRicocheyPowerUpData objet(float x,float y,float z,const char* nom="capsule-contact"){
    FRicocheyPowerUpData o;o.X=x;o.Y=y;o.Z=z;o.Id=nom;o.Kind="shield";return o;
}
static Partie construire(FRicocheyStageData s,FVector2D pad={},double profondeur=200.){
    Partie p{ERicocheyBareme::Ferro};
    assert(p.demarrerInfiniQA(314)&&p.collecteRaquette());
    p.fenetre(1100,690);p.poseQA(900.,100,0,45.);
    p.sectionCoqueQA(s);
    p.approcheRaquetteQA({.8,.7},pad,profondeur,1120.f);
    return p;
}
static unsigned prises(const Partie&p){
    unsigned n=0;for(auto e:p.evenements())n+=e.Type==E::PowerUp;return n;
}
int main(){
    using namespace lootvol;
    constexpr double eps=1.e-6;
    assert(std::abs(contactRaquette({-300,0,0},{300,0,0},{0,0,0},{105,105,.3})-179./600.)<eps);
    assert(std::isfinite(contactRaquette({0,0,0},{0,0,0},{120.99,0,0},{105,105,.3})));
    assert(!std::isfinite(contactRaquette({0,0,0},{0,0,0},{121.01,0,0},{105,105,.3})));
    assert(!std::isfinite(contactRaquette({0,0,0},{0,0,0},{117,117,0},{105,105,.3})));
    FRicocheyStageData s;s.Span=6000.f;
    const auto couper=[](double x){
        FRicocheyInputFrame in{};in.bPaddleAbsolute=true;in.PaddleX=x;return in;
    };
    { auto q=s;q.PowerUps.Add(objet(120.9,0,900.6));q.PowerUps.Add(objet(121.1,0,900.6,"exterieur"));
      auto p=construire(q);p.pas({});assert(p.pris(0)&&!p.pris(1)&&prises(p)==1&&p.etat().Score==10);
      p.pas({});assert(!p.pris(1)&&prises(p)==0&&p.etat().Score==10); }
    { auto q=s;q.PowerUps.Add(objet(117,117,900.6));
      auto p=construire(q);p.pas({});assert(!p.pris(0)); }
    { auto q=s;q.PowerUps.Add(objet(0,0,901));
      auto p=construire(q,{-.95,0});p.pas(couper(.95));assert(p.pris(0)&&prises(p)==1);
      puts("Balayage rapide : deux extrémités hors portée, vrai contact au milieu."); }
    {
      auto q=s; q.PowerUps.Add(objet(250,0,905));
      FRicocheyGateData mur;mur.Id="double-sas";mur.Z=890.;mur.Thickness=110.;
      FRicocheyHoleData h;h.Shape="rect";h.Width=280.;h.Height=480.;h.X=-260.;mur.Holes.Add(h);
      h.X=260.;mur.Holes.Add(h);q.Gates.Add(mur);
      auto p=construire(q,{-.85,0}),temoin=construire(q,{.85,0});
      p.pas(couper(.85));temoin.pas(couper(.85));
      assert(!p.pris(0)&&prises(p)==0&&temoin.pris(0)&&prises(temoin)==1);
      puts("Deux ouvertures : le vrai trajet dans le trou ramasse, le saut latéral à travers le montant non.");
    }
    {
      auto q=s;q.PowerUps.Add(objet(265,0,900.6));
      FRicocheyObstacleData b;b.Id="bloc-roulette";b.Z=870.;b.Depth=80.;b.Width=80.;b.Height=230.;
      b.Shape="box";b.Mode="move_y";b.Kind="block";b.Amplitude=23.;b.Phase=.3f;b.Speed=1.6f;
      q.Obstacles.Add(b);
      auto p=construire(q,{-.90,0});p.pas(couper(.9));assert(!p.pris(0));
      q.Obstacles.Reset();
      auto libre=construire(q,{-.90,0});libre.pas(couper(.9));assert(libre.pris(0));
      puts("Le trajet de contact derrière la caisse mobile ne donne aucune prise.");
    }
    {
      auto q=s;q.PowerUps.Add(objet(0,0,905));
      auto p=construire(q);
      p.approcheRaquetteQA({},{},35.f,1120.f);
      auto v=p.etat();p.pas({});assert(p.pris(0)&&prises(p)==1&&p.etat().Score-v.Score==10);
      p.pas({});assert(prises(p)==0);
      puts("Bille et raquette au même pas : une seule récompense.");
    }
    {
      auto q=s;q.PowerUps.Add(objet(0,0,1040));
      auto p=construire(q);
      p.approcheRaquetteQA({},{},70.f,2950.f);
      p.pas({});assert(p.pris(0)&&prises(p)==1);
    }
    {
      auto q=s;q.PowerUps.Add(objet(0,0,945));
      FRicocheyGateData mur;mur.Id="arret-longitudinal";mur.Z=930.;mur.Thickness=180.;
      q.Gates.Add(mur);
      auto ferme=construire(q);
      FRicocheyHoleData ouverture;ouverture.Shape="rect";ouverture.Width=700;ouverture.Height=480;
      q.Gates[0].Holes.Add(ouverture);
      auto ouvert=construire(q);
      auto boost=couper(0);boost.bAdvance=boost.bBoost=true;
      for(int i=0;i<50&&!ouvert.pris(0);++i){ferme.pas(boost);ouvert.pas(boost);}
      assert(!ferme.pris(0)&&ferme.etat().Travel<930.&&ouvert.pris(0));
      puts("Boost : la profondeur réellement écourtée empêche la prise derrière le mur.");
    }
    {
      auto q=s;q.Span=901.;
      auto p=construire(q);
      auto suiv=s;suiv.PowerUps.Add(objet(0,0,2,"apercu-seam"));
      assert(p.sectionSuivanteCoqueQA(suiv));
      auto avance=couper(0);avance.bAdvance=true;
      for(int i=0;i<120&&p.etat().Stage==0;++i)p.pas(avance);
      assert(p.etat().Stage==1&&!p.pris(0)&&prises(p)==0);
      p.pas(avance);assert(p.pris(0)&&prises(p)==1);
      puts("Raccord : aucune corde téléportée ; le vrai pas suivant prend l’objet du nouveau secteur.");
    }
    // Même partie, même graine et même capsule, seule la règle de reprise change.
    for(const auto plan:{voyage::loot::planBille,voyage::loot::planBilleEtRaquette}){
        Partie p{ERicocheyBareme::Ferro};
        const voyage::loot::Point point{{.section=5,.bareme=2},314,plan};
        assert(p.reprendreVoyageLoot(point)&&p.lootEnVol());
        const bool nouveau=plan==voyage::loot::planBilleEtRaquette;
        assert(p.collecteRaquette()==nouveau);
        p.fenetre(1100,690);p.poseQA(900.,100,0,45.);
        auto q=s;q.PowerUps.Add(objet(60,0,901));
        p.sectionCoqueQA(q);
        p.approcheRaquetteQA({.8,.7},{},200.,1120.f);
        p.pas({});
        assert(p.pris(0)==nouveau && prises(p)==unsigned(nouveau));
        assert(p.pointVoyageLoot()&&p.pointVoyageLoot()->plan==plan);
    }
    puts("Voyage repris : même capsule, plan 1 bille seule ; plan 2 prise par raquette.");
    {
      // Même pas, objets différents : l'ordre du conteneur ne décide pas.
      auto q=s;q.PowerUps.Add(objet(0,0,1040,"bille-plus-tard"));
      q.PowerUps.Add(objet(0,0,901,"raquette-deja-au-contact"));
      auto p=construire(q);
      p.approcheRaquetteQA({},{},70.f,2950.f);
      p.pas({});assert(!p.pris(0)&&p.pris(1)&&prises(p)==1);
      q=s;q.PowerUps.Add(objet(0,0,901,"raquette-plus-tard"));
      q.PowerUps.Add(objet(0,0,970,"bille-deja-au-contact"));
      p=construire(q,{-.95,0});
      p.approcheRaquetteQA({},{-.95,0},70.f,1120.f);
      p.pas(couper(.95));assert(!p.pris(0)&&p.pris(1)&&prises(p)==1);
      puts("Priorité au premier instant, balle ou raquette, indépendamment de l’ordre des capsules.");
    }
    Partie voyage;assert(voyage.demarrerVoyage()&&!voyage.collecteRaquette());
    Partie demo;assert(demo.demarrerPresentation()&&demo.collecteRaquette());
}
