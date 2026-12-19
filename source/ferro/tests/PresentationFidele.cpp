#include "ChampRaquetteAudit.hpp"
#include "FormatFenetre.hpp"
#include "Partie.hpp"
#include "Effets.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>

// Les champs sont comparés en clair, sans échantillonnage ni tolérance
// qui laisserait passer une différence mineure avant le cas suivant.
#define EQ(n) assert(a.n==b.n)
template<class T,class F> void liste(const T& a,const T& b,F f){
    assert(a.Num()==b.Num());for(int i=0;i<a.Num();++i)f(a[i],b[i]);
}
static void geometrie(const FRicocheyStageData& a,const FRicocheyStageData& b){
    EQ(Name);EQ(Status);EQ(OrientationPreference);EQ(OrientationHint);EQ(AuthorTime);EQ(Span);
    EQ(Theme.Hue);EQ(Theme.Saturation);EQ(Theme.ValueScale);EQ(Theme.bRainbow);EQ(Theme.Floor);EQ(Theme.Light);
    EQ(Theme.Wall);EQ(Theme.AtelierMusical);
    liste(a.Gates,b.Gates,[](const auto& a,const auto& b){
        EQ(Id);EQ(Cover);EQ(Color);EQ(Z);EQ(X);EQ(Y);EQ(Width);EQ(Height);EQ(Thickness);EQ(HitPoints);EQ(bOpaque);EQ(bBreakable);
        liste(a.Holes,b.Holes,[](const auto& a,const auto& b){
            EQ(Shape);EQ(Mode);EQ(Axis);EQ(Rotation);EQ(X);EQ(Y);EQ(Width);EQ(Height);EQ(Period);EQ(Amplitude);
            EQ(Phase);EQ(OpenTime);EQ(CloseTime);EQ(TransitionTime);EQ(bContourEntier);
        });
    });
    liste(a.Obstacles,b.Obstacles,[](const auto& a,const auto& b){
        EQ(Id);EQ(Kind);EQ(Mode);EQ(Shape);EQ(Drop);EQ(Color);EQ(Z);EQ(X);EQ(Y);EQ(X2);EQ(Y2);EQ(Width);EQ(Height);
        EQ(Depth);EQ(Amplitude);EQ(Speed);EQ(Phase);EQ(Angle);EQ(RotationX);EQ(RotationY);EQ(TravelTime);
        EQ(PauseTime);EQ(HitPoints);EQ(bCube);EQ(bLocked);EQ(bBreakable);
    });
    liste(a.PowerUps,b.PowerUps,[](const auto& a,const auto& b){EQ(Id);EQ(Kind);EQ(Z);EQ(X);EQ(Y);});
    liste(a.Magnets,b.Magnets,[](const auto& a,const auto& b){
        EQ(Id);EQ(Z);EQ(Side);EQ(X);EQ(Y);EQ(RotationX);EQ(RotationY);EQ(RotationZ);EQ(Size);
        EQ(Thickness);EQ(Reach);EQ(Strength);EQ(bLocked);
    });
    liste(a.Finishes,b.Finishes,[](const auto& a,const auto& b){EQ(Id);EQ(Z);EQ(bLocked);});
}
static void etat(const FRicocheySimulationState& a,const FRicocheySimulationState& b){
    EQ(Tick);EQ(Travel);EQ(Speed);EQ(StageTime);EQ(Paddle);EQ(Ball);EQ(BallVelocity);EQ(BallDepth);EQ(BallDepthVelocity);
    EQ(Score);EQ(Bounces);EQ(Stage);EQ(Lives);EQ(Combo);EQ(RandomState);EQ(Mode);EQ(TimeoutCount);EQ(ComboTimer);
    EQ(ScoreMultiplierTime);EQ(FogTime);EQ(GlueArmTime);EQ(PierceTime);EQ(FastTime);EQ(StuckHoldTime);EQ(bBallStuck);
    EQ(bServiceDiffere);EQ(bAdvanceWasHeld);EQ(PaddleBonusScale);EQ(DistanceScoreCarry);EQ(bShield);EQ(BallSpin);EQ(SmoothedPaddleDelta);
    EQ(Volleys);EQ(bTwinActive);EQ(TwinTime);EQ(TwinPaddle);
    liste(a.ExtraBalls,b.ExtraBalls,[](const auto& a,const auto& b){
        EQ(Ball);EQ(BallVelocity);EQ(BallDepth);EQ(BallDepthVelocity);EQ(BallSpin);
    });
}
static void comparer(const Partie& q,const Partie& v){
    assert(q.bareme()==v.bareme()&&q.trajectoireQA()==v.trajectoireQA()&&q.monde()==v.monde());
    assert(q.boost()==v.boost()&&q.chocCoque()==v.chocCoque()&&q.indiceSuivant()==v.indiceSuivant());
    assert(q.lootEnVol()==v.lootEnVol()&&q.collecteRaquette()==v.collecteRaquette());
    assert(q.victoire()==v.victoire()&&q.perdu()==v.perdu());
    etat(q.etat(),v.etat());
    geometrie(q.stage(),v.stage());assert(q.suivant()&&v.suivant());geometrie(*q.suivant(),*v.suivant());
    for(int i=0;i<q.stage().PowerUps.Num();++i)assert(q.pris(i)==v.pris(i));
    for(bool apercu:{false,true}){
        const auto& s=apercu?*q.suivant():q.stage();
        for(int i=0;i<s.Obstacles.Num();++i)assert(q.casse(i,apercu)==v.casse(i,apercu));
        for(int i=0;i<s.Gates.Num();++i)assert(q.validationSasQA(i,apercu)==v.validationSasQA(i,apercu));
    }
    liste(q.evenements(),v.evenements(),[](const auto& a,const auto& b){
        EQ(Type);EQ(Ball);EQ(Depth);EQ(Strength);EQ(Combo);EQ(Aux);EQ(bClutch);
    });
    liste(q.contactsVisuels(),v.contactsVisuels(),[](const auto& a,const auto& b){
        EQ(genre);EQ(bille);EQ(profondeur);EQ(surface);EQ(origine.matiere);EQ(origine.secteur);
        EQ(origine.longueur);EQ(origine.ouverture);EQ(origine.electrique);
    });
    for(bool confort:{false,true}){
        const auto a=q.vueSecurisee(confort),b=v.vueSecurisee(confort);
        EQ(x);EQ(y);EQ(z);
    }
}
#undef EQ
int main(){
    using E=ERicocheySimEvent;
    unsigned scenarios=0;
    for(int format=0;format<4;++format)
    for(int d=0;d<3;++d)for(bool rapide:{false,true}){
        const auto g=std::array{FVector2D{1100,690},FVector2D{440,680},FVector2D{1376,774},FVector2D{440,680}}[format];
        const bool redimensionne=format==3;
        if(redimensionne&&d!=1)continue;
        Partie demo, infini{ERicocheyBareme::Ferro};
        demo.fenetre(g.X,g.Y);infini.fenetre(g.X,g.Y);
        assert(demo.demarrerPresentation(d,rapide)&&infini.demarrerInfiniQA(Partie::grainePresentation,0,d));
        infini.croisiereRapide(rapide);
        std::ofstream trace;
        if(const auto* dossier=std::getenv("RICOCHEY_TEST_TRACE_DEMO"))
            if(!redimensionne&&((g.X==1100&&d==1&&!rapide)||(g.X==440&&d==0&&rapide))){
                trace.open(std::string(dossier)+"/"+std::to_string(int(g.X))+".trace");
                assert(trace);trace<<std::setprecision(9);
            }
        const auto gabarit=demo.monde();
        auto cadre=g;
        unsigned boosts=0, prises=0, impacts=0;
        uint64 empreinte=0x9e3779b97f4a7c15ULL;
        champraquette::Resultat audit;
        fx::Effets imagesDemo,imagesInfini;
        comparer(demo,infini);
        for(unsigned t=0;t<120*Partie::secondesPresentation;++t){
            if(redimensionne&&t==10800){
                // Simuler le même nouveau client qu'en Win32 sans en
                // déduire une nouvelle géométrie de collisions.
                cadre={1100,690};
                const auto f=demo.focale(false);
                assert(formatfenetre::focaleAffichee(f,cadre.X/cadre.Y,gabarit.X,gabarit.Y,0,0,500)==f);
            }
            assert(demo.monde()==gabarit&&infini.monde()==gabarit);
            assert(!demo.obstructionDemo());
            const auto v=demo.etat();
            auto s=demo.stage();
            const auto in=demo.pilotePresentation();
            assert(in.bPaddleAbsolute&&std::abs(in.PaddleX)<=1&&std::abs(in.PaddleY)<=1&&!in.bGodMode&&in.TravelLimit<0.);
            boosts+=in.bBoost;
            if(trace)trace<<in.PaddleX<<' '<<in.PaddleY<<' '<<in.bAdvance<<' '<<in.bLaunch<<' '<<in.bBoost<<'\n';
            demo.pas(in);infini.pas(in);
            comparer(demo,infini);
            imagesDemo.pas(demo,{.2f,.7f,1.f,1.f},false);
            imagesInfini.pas(infini,{.2f,.7f,1.f,1.f},false);
            assert(imagesDemo.generation==imagesInfini.generation&&imagesDemo.curseur==imagesInfini.curseur&&
                imagesDemo.prise==imagesInfini.prise&&imagesDemo.passage==imagesInfini.passage&&
                imagesDemo.capsuleSon==imagesInfini.capsuleSon&&imagesDemo.doseCapsule(false)==imagesInfini.doseCapsule(false)&&
                imagesDemo.deformationSon(false)==imagesInfini.deformationSon(false));
            champraquette::lire(audit,demo,v,s,"Démo Infini honnête");
            assert(!demo.perdu()&&!demo.victoire()&&demo.etat().Tick==t+1);
            for(const auto& evt:demo.evenements())prises+=evt.Type==E::PowerUp;
            impacts+=demo.contactsVisuels().Num();
            empreinte=(empreinte^demo.trajectoireQA())*0x100000001b3ULL;
        }
        assert(demo.etat().Stage>=6&&impacts&&boosts&&audit.opaque==0&&audit.ligneOpaque==0);
        printf("Démo=Infini %gx%g d%d rapide=%d : %lld pas, %d raccords, %d vies, %u prise(s), %u impacts, %u boost ; score %d, empreinte %016llx.\n",
               g.X,g.Y,d,rapide,(long long)demo.etat().Tick,demo.etat().Stage,demo.etat().Lives,prises,impacts,boosts,
               demo.etat().Score,(unsigned long long)empreinte);
        if(redimensionne)printf("   Portrait → paysage à 90 s, mêmes entrées et monde du départ inchangé.\n");
        ++scenarios;
    }
    assert(scenarios==20);
}
