#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#undef TEXT
#undef interface
#include "Manette.hpp"
#endif
// Exerce les commandes et les poses de l'hôte sans fenêtre, pilote audio ni carte graphique.
#include "Poses.hpp"
#include "../VerreUI.hpp"
#include "../Traversees.hpp"
#include "../OptiqueEcran.hpp"
#include "../OptiqueVirage.hpp"
#include "../essai/trip/DessinRencontre.hpp"
#include <cassert>
#include <bitset>
#include <cstring>
#include <iostream>

// Halo HDR à 320 × 180 pour une scène 720p. Couvrir les tailles impaires
// et les très petites fenêtres sans réserver de surface vide.
static_assert(imagetrip::coteHalo(1280)==320 && imagetrip::coteHalo(720)==180);
static_assert(imagetrip::coteHalo(1501)==375 && imagetrip::coteHalo(733)==183);
static_assert(imagetrip::coteHalo(3)==1 && imagetrip::coteHalo(1)==1);

// Boule supplémentaire dirigée vers chaque jumelle de Prisme. Une cloison
// entre le joueur et la boule doit toujours bloquer le renvoi.
static void verifierVitresTrip(){
    for(int n : {1,2,4})for(int i=1;i<4;++i)for(bool libre : {false,true}){
        FRicocheySimulation sim;
        sim.Reset("prisme",ERicocheyRunMode::Episode1,ERicocheyBareme::Ferro);
        sim.SetWorldHalfExtents({462.,260.});
        auto& lois=sim.loisTrip();
        lois.actif=true;lois.vitres=n;lois.vitre=250.f;lois.vitesse=1150.f;lois.angle=.7f;lois.croisiere=0.f;
        auto& s=sim.etatEssai();
        s.Paddle={.875,.875};s.Speed=0;s.bBallStuck=false;s.bServiceDiffere=false;
        s.Ball={0,0};s.BallVelocity={0,0};s.BallSpin={0,0};s.BallDepth=780;s.BallDepthVelocity=150;
        FRicocheySimExtraBall q{};
        q.Ball=sim.vitreJumelleTrip(i)*.7; // Le centre de la boule doit rester à distance des parois.
        q.BallDepth=2.f;q.BallDepthVelocity=-1150.f;
        s.ExtraBalls.Add(q);
        FRicocheyInputFrame in{};
        in.bPaddleAbsolute=true;in.PaddleX=in.PaddleY=.875f;
        if(!libre)in.ContactRaquette=[](const void*,FVector2D,double,FVector2D,double){return false;};
        sim.ClearEvents();sim.StepFixed(in);
        const bool renvoi=libre&&i<n;
        int prises=0;
        for(const auto& ev:sim.PendingEvents())if(ev.Type==ERicocheySimEvent::PaddleCatch&&ev.bVraiRenvoi)++prises;
        assert(prises==int(renvoi)&&s.ExtraBalls.Num()==int(renvoi));
        if(renvoi)assert(s.ExtraBalls[0].BallDepthVelocity>0);
        assert(s.Volleys==0&&s.Bounces==0);
    }
}

// Même géométrie à la lecture des packs et au contact. Vérifie aussi les
// alias et la casse des anciens noms dans le passage du C++ à Rust.
// Les mêmes découpes sont lues dès l'entrée, puis lors du rebond latéral.
static void verifierTraverseesTrip(){
    using namespace traversee;
    assert(trip_origine(41.,40.,200.,false,128,false)==131);
    assert(trip_origine(201.,40.,200.,true,0,true)==130);
    assert(trip_origine(200.,40.,200.,true,0,true)==1);
    Impact choc{292.,1250.f,2,true,false,false,true,false,false,false,true};
    auto d=trip_impact_obstacle(choc);
    assert(d.touche&&!d.perce&&!d.brise&&d.vies==1&&d.etat==255);
    choc.revient=true;
    d=trip_impact_obstacle(choc);
    assert(d.perce&&d.brise&&d.vies==0&&d.etat==2);
    choc.extra=true;
    assert(trip_impact_obstacle(choc).etat==255);
    choc.boss=true;
    assert(!trip_impact_obstacle(choc).perce);

    const Trajet trajet{{0.,0.},{0.,0.},510.,590.,{320.,440.},0,1,true,false};
    Cible cible{600.,800.,{360.f,480.f},false,0,false};
    assert(trip_porte(trajet,cible,nullptr,0).touche);
    cible.cassable=true;
    assert(!trip_porte(trajet,cible,nullptr,0).touche);
    FRicocheyObstacleData bloc;
    assert(trip_bloc(trajet,cible,obstacle_trip::donnees(bloc,0),0.f,false).touche);

    TArray<FRicocheyHoleData> trous;
    FRicocheyHoleData h;
    h.Width=h.Height=200;h.Mode="slider";h.Axis="x";h.Amplitude=48;h.Period=4;
    trous.Add(h);
    const cordes::Decoupes un(trous);
    assert(!trip_porte(trajet,cible,un.data(),un.n).touche);
    Bord b{{0.,0.},{.75,.5},{.6,.4},{.1,.2},{320.,440.},{360.f,480.f},{0.f,1.f}};
    assert(trip_bord(b,un.data(),un.n));
    assert(b.arrivee.X==48./320. && b.arrivee.Y==0. && b.vitesse.X==-.6 && b.vitesse.Y==-.4);
    assert(b.effet.X==0. && b.effet.Y==0.);
    // La cinquième découpe (hors des quatre emplacements locaux) ouvre le chemin.
    for(int i=1;i<4;++i)trous.Add(h);
    h.Mode="fixed";h.X=240;h.Y=-220;
    trous.Add(h);
    const cordes::Decoupes cinq(trous);
    b.arrivee={.75,.5};
    assert(trip_libre({240.,-220.},b.monde,1.f,cinq.data(),cinq.n));
    assert(!trip_bord(b,cinq.data(),cinq.n) && b.arrivee.X==.75 && b.arrivee.Y==.5);
}

static void verifierPassagesTrip(){
    using Pack=FRicocheyLevelPack;
    const FVector2D monde{360.,480.};
    FRicocheyHoleData h;
    h.Width=400;h.Height=200;h.Period=4;h.Axis="Y";
    for(auto nom:{"elevator","IRIS"}){
        h.Mode=nom;
        auto q=Pack::EffectiveOpening(h,3,monde);
        assert(q.Width==400&&q.Height==16);
        assert(!Pack::OpeningAdmits(q,{0.,0.},40));
    }
    h.Amplitude=50;
    for(auto nom:{"Slide","slider"}){
        h.Mode=nom;
        assert(Pack::EffectiveOpening(h,1,monde).Y==50);
        assert(Pack::AdaptOpeningToWorld(h,monde).Y==0);
    }
    for(auto nom:{"porte","Door"}){
        h.Mode=nom;h.OpenTime=1;h.CloseTime=2;h.TransitionTime=.5f;
        assert(Pack::EffectiveOpening(h,-2,monde).Height==0);
        assert(Pack::EffectiveOpening(h,0,monde).Height==200);
    }
    for(auto nom:{"round","Losange","DIAMOND","triangle"}){
        h.Shape=nom;
        assert(Pack::OpeningAdmits(h,{0.,0.},40));
        assert(!Pack::OpeningAdmits(h,{159.,59.},40));
    }
    h.Shape="rectangle";
    assert(Pack::OpeningAdmits(h,{150.,50.},40));
    assert(!Pack::OpeningAdmits(h,{200.,100.},0));
    FRicocheyObstacleData b;
    b.Mode="Move_AB";b.X2=100;b.TravelTime=1;b.PauseTime=1;
    b.Width=200;b.Height=100;
    const auto centre=Pack::EffectiveObstacleCenter(b,.5f,monde);
    assert(centre.X==50&&centre.Y==0);
    for(auto nom:{"Sphere","cylinder","CONE","box"}){
        b.Shape=nom;
        assert(Pack::ObstacleContainsBall(b,{190.,0.},.5f,monde,40));
        assert(Pack::ObstacleContainsBall(b,{180.,80.},.5f,monde,40)==(b.Shape=="box"));
    }
}

// Le son d'un rebond latéral est placé avant l'avance en profondeur.
// Un coin compte pour un seul rebond, même quand les deux axes changent.
static void verifierRebondsTrip(){
    FRicocheySimulation sim;
    sim.Reset("parois",ERicocheyRunMode::Episode1,ERicocheyBareme::Ferro);
    sim.SetWorldHalfExtents({440.,360.});
    auto& lois=sim.loisTrip();
    lois.actif=true;lois.croisiere=0.f;lois.vitesse=800.f;
    auto& s=sim.etatEssai();
    s.Speed=0;s.bBallStuck=s.bServiceDiffere=false;
    s.Ball={.92f,.78f};s.BallVelocity={1.,1.};s.BallSpin={};
    s.BallDepth=3450.f;s.BallDepthVelocity=800.f;s.Bounces=0;
    sim.ClearEvents();
    sim.StepFixed({});
    assert(s.Bounces==1&&s.BallVelocity.X<0&&s.BallVelocity.Y<0);
    assert(s.BallDepth>3450.f&&s.BallDepthVelocity>0);
    int murs=0;
    for(const auto& e:sim.PendingEvents()){
        if(e.Type!=ERicocheySimEvent::WallBounce)continue;
        assert(e.Depth==3450.f&&e.Aux==3);++murs;
    }
    assert(murs==1);
    // À 60 cm la vitesse de côté reste intacte. En deçà, le
    // déblocage s'appuie sur les parités des deux compteurs.
    s.Travel=1210.;s.Bounces=4;s.Volleys=5;s.BallVelocity={};
    sim.ResolveGateLongitudinalHit(1270.,false);
    assert(s.BallDepth==60.f&&s.BallDepthVelocity==-800.f);
    assert(s.BallVelocity==FVector2D::ZeroVector);
    sim.ResolveGateLongitudinalHit(1269.,false);
    assert(s.BallDepth==59.f&&s.BallVelocity.X>0.&&s.BallVelocity.Y<0.);
    s.BallDepthVelocity=350.f;
    sim.ResolveObstacleLongitudinalHit(1269.,false,false);
    assert(s.BallDepthVelocity < -350.f&&s.BallDepthVelocity >= -800.f);
    const int score=s.Score,rebonds=s.Bounces;
    FRicocheySimExtraBall extra;
    extra.BallDepthVelocity=490.f;
    s.ExtraBalls.Add(extra);
    sim.ResolveExtraBallLongitudinalHit(1,1400.,true,true);
    assert(s.Score==score&&s.ExtraBalls[0].BallDepthVelocity==490.f);
    sim.ResolveExtraBallLongitudinalHit(0,1400.,true,true);
    assert(s.Score==score+3&&s.Bounces==rebonds);
    assert(s.ExtraBalls[0].BallDepth==190.f&&s.ExtraBalls[0].BallDepthVelocity==800.f);
    assert(s.BallDepth==59.f);
}

// Cas de bout en bout communs aux deux hôtes. Le centre rapide alterne,
// le bord ajoute des points et la Colle intercepte avant la frappe.
static void verifierFrappesTrip(){
    FRicocheySimulation sim;
    sim.Reset("frappe",ERicocheyRunMode::Episode1,ERicocheyBareme::Ferro);
    sim.SetWorldHalfExtents({440.,360.});
    auto& lois=sim.loisTrip();
    lois.actif=true;lois.croisiere=0.f;lois.vitesse=800.f;lois.vitre=200.f;lois.angle=.5f;
    auto& s=sim.etatEssai();
    FRicocheyInputFrame in{};
    in.bPaddleAbsolute=true;
    const auto retour=[&](double ecart,bool colle){
        sim.ClearEvents();
        s.Speed=0;s.Paddle={};s.SmoothedPaddleDelta={};
        // Deux échanges distincts, après la protection contre un retour immédiat.
        s.Tick+=60;
        s.Ball={ecart/400.,0.};s.BallVelocity={};s.BallSpin={};
        s.BallDepth=1.f;s.BallDepthVelocity=-800.f;
        s.bBallStuck=s.bServiceDiffere=false;s.GlueArmTime=colle?1.f:0.f;
        sim.StepFixed(in);
        assert(sim.PendingEvents().Num()==1);
        assert(sim.PendingEvents()[0].Type==ERicocheySimEvent::PaddleCatch);
    };
    s.Volleys=s.Score=s.Combo=0;
    for(int i=0;i<2;++i){
        retour(0.,false);
        assert(s.BallVelocity.X==double(i==0?.8f:-.8f)*.5);
        assert(s.BallDepthVelocity==800.f&&s.Volleys==i+1);
        const auto& e=sim.PendingEvents()[0];
        assert(e.bVraiRenvoi&&!e.bClutch&&e.Aux==int32(ERicocheyPaddleCatchQuality::CleanCenter));
    }
    const int score=s.Score;
    retour(120.,false);
    assert(s.Score==score+12&&s.BallVelocity.X>1.5);
    assert(sim.PendingEvents()[0].bClutch);
    assert(sim.PendingEvents()[0].Aux==int32(ERicocheyPaddleCatchQuality::ClutchEdge));
    // Après la Colle, isoler la position du service et le mouvement.
    // Les deux gestes finissent sur le même point, près du côté droit.
    for(const bool brosse:{false,true}){
        in={};in.bPaddleAbsolute=true;
        lois.services=0;
        retour(0.,true);
        assert(s.bBallStuck&&s.GlueArmTime==0&&s.Volleys==3&&s.Score==score+12);
        assert(!sim.PendingEvents()[0].bVraiRenvoi);
        in.PaddleX=.875f;in.bLaunch=true;
        if(!brosse)s.Paddle.X=in.PaddleX;
        sim.StepFixed(in);
        assert(!s.bBallStuck&&s.BallDepthVelocity==800.f);
        assert(lois.services==1&&s.Ball.X==(.875*340.)/400.);
        assert(s.BallVelocity.Y>0&&s.BallSpin.Y==0);
        if(brosse){
            assert(s.BallVelocity.X>0&&s.BallSpin.X<0);
            in.bLaunch=false;
            for(int i=0;i<60;++i)sim.StepFixed(in);
            assert(s.BallVelocity.X<0&&s.BallSpin.X<0&&s.BallDepthVelocity==800.f);
        }else{
            assert(s.BallVelocity.X<0&&s.BallSpin==FVector2D::ZeroVector);
        }
    }
    assert(sim.BallSpeedCap(17)==800.f&&sim.LaunchSpeed(27)==800.f);
    lois.actif=false;sim.SetDifficulty(1);
    assert(sim.BallSpeedCap(19)==2180.f&&sim.LaunchSpeed(29)==1900.f*1.03f);
}

// Le retour après un raté attend une ouverture. Garder la commande enfoncée
// pendant cette attente ne doit ni lancer la boule ni consommer de service.
static void verifierServiceTrip(){
    FRicocheySimulation sim;
    sim.Reset("service",ERicocheyRunMode::Episode1,ERicocheyBareme::Ferro);
    sim.SetWorldHalfExtents({440.,360.});
    constexpr float pas=float(FRicocheySimulation::FixedDeltaSeconds);
    auto& lois=sim.loisTrip();
    lois.actif=true;lois.croisiere=0.f;lois.vitesse=800.f;lois.vitre=140.f;
    lois.pause=pas;lois.tenue=2.f;
    auto& s=sim.etatEssai();
    s.Paddle={};s.Speed=0;s.bBallStuck=s.bServiceDiffere=false;
    s.Ball={.75,0.};s.BallVelocity={};s.BallSpin={};
    s.BallDepth=2.f;s.BallDepthVelocity=-800.f;
    const auto vies=s.Lives;
    FRicocheyInputFrame in{};
    in.bPaddleAbsolute=true;
    sim.ClearEvents();sim.StepFixed(in);
    assert(s.bServiceDiffere&&!s.bBallStuck&&lois.attente==pas&&s.Lives==vies);
    assert(sim.PendingEvents().Num()==1);
    const auto& manque=sim.PendingEvents()[0];
    assert(manque.Type==ERicocheySimEvent::PaddleMiss&&manque.Depth==0);
    assert(manque.Ball==FVector2D(.75,0.));
    sim.ClearEvents();
    in.bAdvance=true;
    in.SortieSphereLibre=[](const void*,FVector2D,double){return false;};
    sim.StepFixed(in);
    assert(s.bServiceDiffere&&!s.bBallStuck&&lois.attente==pas*.5f&&s.bAdvanceWasHeld);
    in.SortieSphereLibre=nullptr;
    sim.StepFixed(in);
    assert(!s.bServiceDiffere&&s.bBallStuck&&lois.attente==0);
    sim.StepFixed(in);
    assert(s.bBallStuck&&s.StuckHoldTime==pas&&lois.services==0&&sim.PendingEvents().IsEmpty());
    in.bAdvance=false;sim.StepFixed(in);
    in.bAdvance=true;sim.StepFixed(in);
    assert(!s.bBallStuck&&s.BallDepthVelocity==800.f&&lois.services==1);
    assert(sim.PendingEvents().Num()==1&&!sim.PendingEvents()[0].bVraiRenvoi);
}

// La première boule encore en jeu prend le relais de la principale.
// Son indice d’origine permet aux rencontres de suivre le même projectile.
static void verifierReleveTrip(){
    FRicocheySimulation sim;
    sim.Reset("releve",ERicocheyRunMode::Episode1,ERicocheyBareme::Ferro);
    sim.SetWorldHalfExtents({440.,360.});
    auto& lois=sim.loisTrip();
    lois.actif=true;lois.croisiere=0.f;lois.vitesse=800.f;lois.vitre=140.f;
    auto& s=sim.etatEssai();
    s.Paddle={};s.Speed=0;s.bBallStuck=s.bServiceDiffere=false;
    s.Ball={.75,0.};s.BallVelocity={};s.BallSpin={};
    s.BallDepth=2.f;s.BallDepthVelocity=-800.f;
    s.Combo=3;s.ComboTimer=1.f;
    FRicocheySimExtraBall q;
    q.Ball={-.75,0.};q.BallDepth=1.f;q.BallDepthVelocity=-800.f;
    s.ExtraBalls.Add(q);
    q.Ball={-.25,.25};q.BallDepth=300.f;q.BallDepthVelocity=800.f;
    s.ExtraBalls.Add(q);
    const auto vies=s.Lives;
    sim.ClearEvents();sim.StepFixed({});
    assert(s.ExtraBalls.IsEmpty()&&lois.releve==1&&s.Ball==q.Ball);
    assert(s.BallDepth>306.f&&s.BallDepth<307.f&&s.BallDepthVelocity==800.f);
    assert(s.Lives==vies&&s.Combo==3&&!s.bServiceDiffere&&sim.PendingEvents().IsEmpty());
}

// Le moteur Direct3D se cale sur le temps du jeu. Pendant la pause
// ou entre deux pas de simulation, il peut afficher le même instant.
static void verifierPauseVisuelle(){
    const auto origine=imagetrip::trouvailles();
    for(bool confort:{false,true}){
        imagetrip::trouvailles()={};
        imagetrip::PerceptionCommune rendu;
        scene::Camera cam{};
        imagetrip::Tampon t{};
        trip::Etat e{};
        e.phase=trip::Phase::Envol;e.genre=trip::Genre::Prisme;e.niveau=4.5f;
        e.temps=7.f;e.horloge=31.f;
        unsigned image=0;
        auto tracer=[&](float dt,bool taille=false){
            auto u=rendu.calculer(cam,t,e,confort,dt,++image,taille);
            assert(u);
            return *u;
        };
        constexpr float pas=1.f/60.f;
        imagetrip::HistoriquePerception historique;
        const auto debut=tracer(pas,true);
        const auto premier=historique.destination(debut,true);
        assert(debut.neuf==1.f&&premier==1);
        e.temps+=pas;e.horloge+=pas;e.niveau=5.f;
        imagetrip::trouvailles()={.25f,.5f,1.f};
        const auto avant=tracer(pas);
        assert(avant.neuf==0.f&&avant.poids1[2]<e.niveau);
        assert(avant.extra[1]>0.f&&avant.extra[2]>avant.extra[1]&&avant.extra[3]>avant.extra[2]&&avant.extra[3]<1.f);
        const unsigned actif=historique.destination(avant,false);
        assert(actif==0&&historique.courant==unsigned(confort));
        const auto temoin=rendu;
        for(int i=0;i<181;++i){
            const auto pause=tracer(i%2?pas:0.f);
            assert(rendu.trouve==temoin.trouve);
            assert(pause.neuf==0.f&&pause.poids1[3]==0.f);
            const unsigned precedente=historique.courant;
            const unsigned cible=historique.destination(pause,true);
            assert(historique.courant==precedente&&(cible==precedente)==!confort);
            assert(pause.poids1[2]==avant.poids1[2]&&pause.echoAge[3]==avant.echoAge[3]);
            assert(rendu.pisteTete==temoin.pisteTete);
        }
        e.temps+=pas;e.horloge+=pas;
        const auto apres=tracer(pas);
        assert(apres.extra[3]>avant.extra[3]);
        const unsigned ancienne=historique.courant;
        const unsigned nouvelle=historique.destination(apres,false);
        assert(nouvelle!=ancienne&&historique.courant==(confort?ancienne:nouvelle));
        auto direct=temoin;
        const auto attendu=direct.calculer(cam,t,e,confort,pas,temoin.derniere+1,false);
        assert(attendu&&std::memcmp(&apres,&*attendu,sizeof apres)==0);
        // Une nouvelle texture ou une coupure exige toujours une première image.
        const auto avantTaille=historique.courant;
        const auto taille=tracer(0.f,true);
        const auto redimensionne=historique.destination(taille,true);
        assert(taille.neuf==1.f&&redimensionne!=avantTaille);
        // Activer puis enlever Confort pendant la pause ne doit pas faire
        // réapparaître un écho de la scène précédente.
        auto fixe=taille;
        fixe.neuf=0.f;fixe.poids1[3]=0.f;fixe.confort=1.f;
        const auto flou=historique.destination(fixe,true);
        fixe.confort=0.f;
        const auto retour=historique.destination(fixe,true);
        assert(flou!=redimensionne&&retour==flou&&historique.courant==redimensionne);
        assert(tracer(0.f).neuf==0.f);
        ++image;
        assert(tracer(0.f).neuf==1.f);
        e.horloge-=1.f;
        assert(tracer(0.f).neuf==1.f);
    }
    imagetrip::trouvailles()=origine;
}

// Une seconde de mouvement suffit à faire le tour des 48 places.
// La projection choisie fait avancer la boule de 1/200 d'écran par image.
static void verifierTrainee(){
    imagetrip::PerceptionCommune rendu;
    scene::Camera cam{};
    cam.projection.x=cam.projection.y=cam.projection.z=cam.monde.y=100.f;
    imagetrip::Tampon t{};
    trip::Etat e{};
    e.phase=trip::Phase::Envol;e.genre=trip::Genre::Prisme;e.niveau=4.5f;
    unsigned image=0;
    auto tracer=[&](float dt,bool taille=false){
        e.temps+=dt;e.horloge+=dt;
        const auto u=rendu.calculer(cam,t,e,false,dt,++image,taille);
        assert(u);
        return *u;
    };
    t.boule[2]=100.f;t.boule[3]=4.f;
    for(int i=0;i<60;++i){
        t.boule[0]=float(i);
        tracer(.02f);
    }
    const auto pause=tracer(0.f);
    constexpr float ages[]={.06f,.13f,.20f,.28f,.36f,.44f,.52f,.62f};
    for(int k=0;k<8;++k){
        const auto& p=pause.trailUV[k];
        const float x=59.f-ages[k]/.02f;
        assert(std::abs(p[0]-(.5f+x/200.f))<1e-6f);
        assert(p[1]==.5f&&p[2]==.02f&&std::abs(p[3]-ages[k])<1e-6f);
    }

    // À âge égal, le premier emplacement physique prime, même à la jonction.
    rendu.piste={};rendu.pisteTete=1;
    rendu.piste[1]={30.f,0.f,100.f,4.f,.06f,true};
    rendu.piste[0]={10.f,0.f,100.f,4.f,.06f,true};
    rendu.piste.back()={20.f,0.f,100.f,4.f,.06f,true};
    const auto doublet=tracer(0.f);
    assert(doublet.trailUV[0][0]==.55f&&doublet.trailUV[1][0]==.55f);
    assert(doublet.trailUV[2][2]==0.f);

    t.boule[3]=0.f;
    for(int i=0;i<9;++i)tracer(.1f);
    for(const auto& p:rendu.piste)assert(!p.valide);
    t.boule[3]=4.f;
    const auto retour=tracer(.02f);
    assert(retour.trailUV[0][2]>0.f);
    t.boule[3]=0.f;
    const auto neuf=tracer(0.f,true);
    for(const auto& p:neuf.trailUV)assert(p[2]==0.f);
}


// Garder l'onde et la traînée dans la même caméra que les protections
// de la bille. L'optique du couloir sert de référence indépendante.
static void verifierProjection(){
    const float libre=-1.f;
    unsigned comptes=0;
    for(int sens=0;sens<=4;++sens)for(float gain:{.25f,1.f})
    for(float oeil:{-120.f,0.f,270.f,800.f,1030.f,1599.f,1600.f,
                    1599.f,1600.f,1601.f,2400.f,3199.f,3200.f,3201.f})
    for(float distance:{1.f,2.f,8.f,180.f,800.f,1550.f,2400.f}){
        scene::Camera cam{};
        cam.projection={1440.f,900.f,520.f,0.f};
        cam.monde={462.f,260.f,0.f,sens*10.f+gain};
        cam.oeil={7.f,-13.f,oeil+240.f,240.f};
        imagetrip::PerceptionCommune rendu;
        trip::Etat e{};
        e.phase=trip::Phase::Montee;e.genre=trip::Genre::Prisme;e.niveau=3.f;
        e.temps=12.f;e.horloge=31.f;
        imagetrip::Tampon t{};
        for(auto& f:t.u.fronts)f[3]=libre;
        const float x=-80.f,y=62.f,z=cam.oeil.z+distance;
        t.tour[0]=x;t.tour[1]=y;t.tour[2]=z;t.tour[3]=1.6f;
        t.u.fronts[0][3]=trip::kVitesseOnde*1.7f;
        t.u.fronts[1][0]=x;t.u.fronts[1][1]=y;t.u.fronts[1][2]=z;
        t.u.fronts[1][3]=trip::kVitesseOnde*.5f;
        auto debut=rendu.calculer(cam,t,e,false,1.f/60.f,1,true);
        assert(debut);
        rendu.piste[0]={x,y,z,40.f,.06f,true};rendu.pisteTete=0;
        auto bloc=rendu.calculer(cam,t,e,false,0.f,2,false);
        assert(bloc);
        float px=x,py=y,pz=z-cam.oeil.z;
        if(optiquevirage::actif(cam,z)){
            auto relatif=optiquevirage::relatif(cam,x,y,z);
            px=cam.oeil.x+relatif.x;py=cam.oeil.y+relatif.y;pz=relatif.z;
        }
        float u=.5f,v=.5f;
        const auto& trace=bloc->trailUV[0];
        if(pz>2.f){
            u+=(px-cam.oeil.x)*.625f/pz;
            v+=(py-cam.oeil.y)/pz;
            assert(std::abs(trace[0]-u)<.00001f && std::abs(trace[1]-v)<.00001f);
            assert(std::abs(trace[2]-40.f/pz)<.00001f && trace[3]==.06f);
        }else assert(trace[2]==0.f);
        for(int k=0;k<2;k++){
            const auto& choc=bloc->chocUV[k];
            assert(std::abs(choc[0]-std::clamp(u,-.5f,1.5f))<.00001f);
            assert(std::abs(choc[1]-std::clamp(v,-.5f,1.5f))<.00001f);
            assert(choc[2]==(k?.5f:1.6f)&&choc[3]==(k?3.f:1.f));
        }
        assert(bloc->chocUV[2][2]==libre && bloc->chocUV[3][2]==libre);
        ++comptes;
    }
    assert(comptes==980);
}

int main(int argc,char** argv){
    verifierProjection();
    verifierTrainee();
    verifierPauseVisuelle();
    verifierServiceTrip();
    verifierReleveTrip();
    verifierFrappesTrip();
    verifierRebondsTrip();
    verifierVitresTrip();
    verifierPassagesTrip();
    verifierTraverseesTrip();
    using namespace tripwin;
    namespace av=avertissement;
    if(argc!=2&&argc!=3)return 2;
    const auto dossier=std::filesystem::path(argv[1]);
    if(std::filesystem::exists(dossier))return 3;
    // Vérifier le profil vierge puis sa relecture sans modifier le dossier personnel.
    const auto profil=dossier/"Mindball";
    assert(profil.filename()==TRIP_NOM);
    assert(nuit::lire(profil/"nuits.txt").nuits==0);
    auto b=std::make_unique<Boucle>();
    b->fichier=profil/"options.txt";b->taille(1280,720);b->ouvrir(true,"es",true);
    assert(b->vue.avertissement==av::AvantDeJouer && b->vue.confort);
    assert(b->vue.langue==2&&b->vue.langueAvertissement==2);
    b->agir({ui::Action::Reprendre});b->avancer(1./60.);
    assert(b->jeu.etat().Tick==0&&b->vue.avertissement==av::AvantDeJouer);
    // L'essai garde la graine fixe et ne touche jamais au vrai carnet.
    b->joueur=false;
    b->agir({ui::Action::Avertissement,av::JouerConfort});
    Options options;options.lire(b->fichier);assert(options.confort&&options.version==av::kVersion);
    assert(b->vue.ecran==ui::Ecran::Titre);
    b->agir({ui::Action::Options});b->agir({ui::Action::Sensibilite,130});
    b->agir({ui::Action::AutoDemo,0});b->agir({ui::Action::Langue,2});
    options.lire(b->fichier);
    assert(options.complet&&options.profil.sensibilite==130&&!options.profil.autoDemo&&options.profil.langue==2);
    b->agir({ui::Action::Sensibilite,100});b->agir({ui::Action::Retour});
    for(int i=0;i<60;++i)b->avancer(.1);
    assert(b->vue.ecran==ui::Ecran::Titre&&!b->vue.demoTrip);
    b->agir({ui::Action::Options});b->agir({ui::Action::AutoDemo,1});
    for(int i=0;i<60;++i)b->avancer(.1);
    assert(b->vue.ecran==ui::Ecran::Options&&!b->vue.demoTrip);
    b->agir({ui::Action::Retour});
    for(int i=0;i<49;++i)b->avancer(.1);
    assert(b->vue.ecran==ui::Ecran::Titre&&!b->vue.demoTrip);
    b->avancer(.1);
    assert(b->vue.demoTrip&&jeutrip::demonstration);
    b->avancer(.1);assert(b->jeu.etat().Tick>=11);
    for(int i=0;i<4;i++)b->avancer(.1);
    assert(b->jeu.etat().Tick>=58&&trip::courant().sortie>0.f&&trip::courant().sortie<.1f);
    b->agir({ui::Action::Menu});assert(!jeutrip::demonstration&&b->vue.ecran==ui::Ecran::Titre);
    b->agir({ui::Action::Jouer});
    assert(b->passerOuverture());
    b->avancer(1./60.);assert(b->jeu.etat().Tick==2);
    b->main.position(.75,.25);b->main.lance=true;
    const auto in=b->main.entree();assert(in.PaddleX==.5&&in.PaddleY==.5&&in.bLaunch&&!b->main.entree().bLaunch);
#ifdef _WIN32
    {
        win::EvenementsPad gestes;
        XINPUT_GAMEPAD pad{};
        pad.bRightTrigger=200;
        assert(!gestes.actualiser(pad,0,true).disponible);
        const auto deja=gestes.actualiser(pad,0,true);
        assert(deja.disponible&&!deja.service&&!deja.avance);
        pad.bRightTrigger=0;
        gestes.actualiser(pad,0,true);
        pad.bRightTrigger=200;
        const auto pression=gestes.actualiser(pad,0,true);
        assert(pression.service&&pression.avance);
        assert(!gestes.actualiser(pad,0,true).service);
        pad.wButtons=XINPUT_GAMEPAD_A;
        const auto seconde=gestes.actualiser(pad,0,true);
        assert(seconde.service&&seconde.nouveauA&&seconde.avance);
        gestes.proteger();
        const auto retour=gestes.actualiser(pad,0,true);
        assert(!retour.avance&&!retour.service);
        pad={};gestes.actualiser(pad,0,true);
        pad.wButtons=XINPUT_GAMEPAD_A;
        const auto appui=gestes.actualiser(pad,0,true);
        b->main.boutonsPad(appui.avance,appui.turbo,appui.service);
        pad={};
        const auto fin=gestes.actualiser(pad,0,true);
        b->main.boutonsPad(fin.avance,fin.turbo,fin.service);
        const auto tir=b->main.entree();
        assert(tir.bLaunch&&!tir.bAdvance&&!b->main.entree().bLaunch);
    }
#endif
    b->main.boutonsPad(true,false,true);
    b->main.boutonsPad(false,false,false);
    const auto bref=b->main.entree();
    assert(bref.bLaunch&&!bref.bAdvance&&!b->main.entree().bLaunch);
    b->main.boutonsPad(true,false,true);
    assert(b->main.entree().bLaunch);
    b->main.boutonsPad(true,false,false);
    const auto maintenu=b->main.entree();
    assert(maintenu.bAdvance&&!maintenu.bLaunch);
    b->main.boutonsPad(false,false,false);
    // Stick à droite, flèche gauche, puis retour au stick à gauche.
    // Le lissage de la première direction ne doit pas survivre au clavier.
    {
        Main commandes;
        commandes.pad=true;
        commandes.axe={1.,0.};
        for(int i=0;i<24;++i)assert(commandes.entree().PaddleX>0);
        commandes.boutonsPad(true,true,true);
        commandes.fleche(jeutrip::Fleches::Gauche);commandes.gauche=true;
        const auto gauche=commandes.entree();
        assert(gauche.PaddleX<0&&gauche.bLaunch&&gauche.bBoost&&gauche.bAdvance);
        commandes.gauche=false;
        const auto repos=commandes.entree();
        assert(!repos.bPaddleAbsolute&&repos.PaddleX==0&&!repos.bLaunch);
        commandes.axe={-.45,0.};commandes.pad=true;
        assert(commandes.entree().PaddleX<0);
    }
    // La fenêtre peut livrer les deux événements avant le prochain pas.
    {
        using F=jeutrip::Fleches;
        Main m;
        m.position(.25,.5);
        m.fleche(F::Droite);
        m.fleche(F::Haut);
        m.boutonsPad(true,false,true);
        const auto bref=m.entree();
        assert(bref.PaddleX>0&&bref.PaddleY>0&&bref.bLaunch&&bref.bAdvance);
        const auto repos=m.entree();
        assert(!repos.bPaddleAbsolute&&repos.PaddleX==0&&repos.PaddleY==0&&!repos.bLaunch);
        m.fleche(F::Gauche);m.droite=true;
        assert(m.entree().PaddleX>0&&m.entree().PaddleX>0);
        m.droite=false;
        assert(m.entree().PaddleX==0);
        m.fleche(F::Bas);m.position(.75,.5);
        assert(m.entree().bPaddleAbsolute);
        m.fleche(F::Gauche);m.fleche(F::Droite);
        const auto annule=m.entree();
        assert(!annule.bPaddleAbsolute&&annule.PaddleX==0);
        m.fleche(F::Haut);m.relacher();
        assert(m.entree().PaddleY==0);
        m.fleche(F::Droite);m.stick();m.pad=false;
        assert(m.entree().PaddleX==0);
    }
    // Souris à deux boutons, relâchements dans les deux ordres, perte de capture.
    for(bool principal:{false,true}) {
        b->main.clic=b->main.clicDroit=true;
        b->main.boutonsRestants(principal,!principal);
        const auto tenu=b->main.entree();
        assert(tenu.bAdvance==principal&&tenu.bBoost!=principal);
        b->main.boutonsRestants(false,false);
        b->main.boutonsRestants(true,true);
        const auto libre=b->main.entree();
        assert(!libre.bAdvance&&!libre.bBoost&&!libre.bLaunch);
    }
    b->main.clic=b->main.clicDroit=b->main.s=true;
    b->main.boutonsRestants(false,false);
    assert(!b->main.entree().bAdvance&&b->main.entree().bBoost);
    b->main.s=false;assert(!b->main.entree().bBoost);
    b->main.gauche=true;assert(b->main.entree().PaddleX<0);
    b->main.gauche=false;
    const auto fixe=b->main.entree();
    assert(!fixe.bPaddleAbsolute&&fixe.PaddleX==0&&fixe.PaddleY==0);
    b->main.position(.25,.5);assert(b->main.entree().PaddleX==-.5);
    b->main.pad=true;b->main.axe={1,0};assert(b->main.entree().PaddleX>0);
    b->main.pad=false;assert(!b->main.entree().bPaddleAbsolute);
    b->main.q=true;b->pauser();b->avancer(.1);assert(!b->main.q&&b->jeu.etat().Tick==2);
    b->agir({ui::Action::Avertissement,av::OuvrirCarnet});b->reprendre();assert(b->vue.ecran==ui::Ecran::Pause);
    b->main.position(.97,.03); // le pointeur a servi à parcourir le carnet
    b->agir({ui::Action::Avertissement,av::Fermer});b->agir({ui::Action::Confort});b->reprendre();
    assert(!b->main.entree().bPaddleAbsolute);
    b->main.position(.6,.4);assert(b->main.entree().bPaddleAbsolute);
    options.lire(b->fichier);assert(!options.confort);
    for(int i=0;i<600;++i)b->avancer(1./60.,jeutrip::RobotPrisme);
    assert(b->jeu.etat().Tick==1202);
    auto& etat=b->jeu.etat();
    assert(!b->jeu.essai()&&b->jeu.enTrip());
    const auto avant=b->jeu.monde();
    b->taille(720,1280);
    assert(b->jeu.monde().X==avant.X&&b->jeu.monde().Y==avant.Y);
    b->taille(1280,720);
    std::cout<<"1202 pas, trajet "<<etat.Travel<<", profondeur "<<etat.BallDepth<<"\n";
    // Même en vol, 2 propose le Dub. Il faut prendre le produit pour se poser.
    b->nouvelle(false);
    assert(b->passerOuverture());
    auto& e=trip::courant();
    b->appeler(1);
    // Le trajet dépend des tirs qui traversent vraiment les cloisons.
    for(int i=0;i<60*600&&e.phase!=trip::Phase::Envol;++i){
        if(e.phase==trip::Phase::Montee&&e.genre!=trip::Genre::Prisme&&
           b->jeu.jeuTrip().aucunObjet()&&!b->jeu.jeuTrip().aventure.occupe())b->appeler(1);
        b->avancer(1./60.,jeutrip::RobotPrisme);
    }
    assert(e.phase==trip::Phase::Envol&&e.genre==trip::Genre::Prisme);
    const int prises=b->jeu.jeuTrip().bilan.objets;
    b->appeler(2);
    assert(b->jeu.jeuTrip().objets[0].genre==trip::Genre::Dub&&e.genre==trip::Genre::Prisme);
    for(int i=0;i<60*8&&e.phase==trip::Phase::Envol;++i)b->avancer(1./60.,jeutrip::RobotDub);
    assert(e.phase==trip::Phase::Montee&&e.genre==trip::Genre::Dub&&e.avant==trip::Genre::Prisme);
    assert(e.niveau==trip::kNiveauPose&&b->jeu.jeuTrip().bilan.objets==prises+1);
    b->nouvelle(false);
    int n=0;
    poses(*b,"sobre,prisme:3,dub:2,enfer:3,prisme:3+g1,dub:3+b,enfer:2+n3_2",[&](auto nom,auto){
        std::cout<<nom<<"\n";++n;
    });
    assert(n==7&&!imagetrip::vuePose()&&!imagetrip::battementImpose());
    // Échec d'écriture au milieu d'une série : le temps, le rendu et les
    // réglages de l'utilisateur doivent rester ceux de la partie.
    b->nouvelle(false);
    b->vue.confort=jeutrip::enConfort()=false;
    e.phase=trip::Phase::Fin;e.matin=true;e.fin=.4f;e.horloge=9.f;
    bool interrompu=false;
    try{
        poses(*b,"matin:0.85+s2+b0.4+confort,astral",[&](const std::string&,auto){
            assert(imagetrip::vuePose()&&imagetrip::battementImpose()&&jeutrip::enConfort());
            assert(e.matin&&e.fin==.85f&&e.scene==2);
            const float horloge=e.horloge;
            imagetrip::avancerMatin(.5f);
            assert(e.horloge==horloge&&e.fin==.85f);
            throw std::runtime_error("Capture interrompue");
        });
    }catch(const std::runtime_error& erreur){interrompu=std::string(erreur.what())=="Capture interrompue";}
    assert(interrompu&&!imagetrip::vuePose()&&!imagetrip::battementImpose());
    assert(!jeutrip::enConfort()&&!b->vue.confort&&imagetrip::astral(true)&&!imagetrip::cockpit(true));
    assert(e.matin&&e.fin==.4f&&e.horloge==9.f);
    imagetrip::avancerMatin(.5f);
    assert(e.horloge==9.5f&&e.fin>.4f);
    b->nouvelle(false);
    for(const char* choix:{"+l16","+l-1","+l1x","+l429496729600","+l","+g19","+x6","+n8.9",
                           "+n2_7","+g1@4@0","+s5","+v4","+charmes0.12","+chose1.2","+nu+nul"}){
        bool refuse=false;
        const auto texte=std::string("prisme:3")+choix;
        try{placer(*b,texte,0);}
        catch(const std::runtime_error& erreur){refuse=std::string(erreur.what())=="Pose inconnue : "+texte;}
        assert(refuse);
    }
    b->nouvelle(false);
    placer(*b,"sobre",0);
    assert(imagetrip::cockpit(true)&&!imagetrip::astral(true));
    placer(*b,"enfer:4+nu+c0.5+confort",0);
    assert(e.presence==.5f&&b->vue.confort&&!imagetrip::astral(true));
    assert(imagetrip::vuePose()&&!imagetrip::cockpit(true));
    assert(b->jeu.jeuTrip().aventure.choix<=0);
    placer(*b,"enfer:4+charmes0.5+chose.75",0);
    const auto& a=b->jeu.jeuTrip().aventure;
    assert(e.presence==.75f&&a.choix>0&&a.offre[0]==0&&a.offre[1]==5);
    b->nouvelle(false);
    placer(*b,"prisme:4+g11@2.8@2",0);
    assert(a.boss.quoi==11&&a.boss.duel&&a.boss.temps>=2.8f&&a.boss.temps<2.81f);
    assert(!b->jeu.etat().bBallStuck&&b->jeu.etat().BallDepth>0.f&&b->jeu.etat().BallDepth<950.f);
    b->nouvelle(false);
    placer(*b,"prisme:2.4+v1+h38+opaque+l13",0);
    assert(b->jeu.jeuTrip().aventure.bonus.actif(bonus::Disco)&&b->vue.reduireTransparence);
    assert(std::none_of(a.butin.cibles.begin(),a.butin.cibles.end(),[](const auto& c){return c.genre;}));
    const float verre=b->jeu.demiRaquette();
    placer(*b,"prisme:2.4+l0",1);
    assert(b->jeu.demiRaquette()>verre&&!a.bonus.actif(bonus::Disco));
    placer(*b,"prisme:2.4+l1",2);
    assert(b->jeu.demiRaquette()<verre&&!a.bonus.actif(bonus::Geante));

    b->nouvelle(false);
    int panneau=0;
    poses(*b,"astral+plat,astral+pause,astral+opaque,astral+pause+confort,astral",
          [&](const std::string&,imagetrip::Panneau mode){
        using P=imagetrip::Panneau;
        constexpr P attendus[]={P::Plat,P::Verre,P::Opaque,P::Verre,P::Aucun};
        assert(panneau<5&&mode==attendus[panneau]);
        const auto& v=b->vue;
        assert((v.ecran==ui::Ecran::Pause)==(panneau<4));
        assert(v.reduireTransparence==(panneau==2)&&v.confort==(panneau==3));
        const bool actif=mode!=P::Plat&&verreui::diffusion(v.ecran==ui::Ecran::Pause,v.confort,v.reduireTransparence);
        assert(actif==(panneau==1));
        ++panneau;
    });
    assert(panneau==5);
    for(bool portrait:{false,true})for(bool pause:{false,true})for(bool matin:{false,true}){
        const auto cadre=verreui::dialogue(portrait,pause,!pause,matin);
        const float w=portrait?440:956,h=portrait?956:440;
        const auto u=verreui::uniformes(cadre,portrait,2*w,3*h,b->jeu);
        assert(u.cadre[0]==cadre.x/w&&u.cadre[1]==cadre.y/h);
        assert(u.cadre[2]==cadre.w/w&&u.cadre[3]==cadre.h/h);
        assert(u.mesure[0]==2*cadre.w&&u.mesure[1]==3*cadre.h&&u.mesure[2]==2*cadre.rayon);
    }
    if(argc==3){
        b->nouvelle(false);
        std::bitset<rencontre::kNombre> programmes;
        int salles=0,duels=0,images=0;
        scene::Scene sc;
        poses(*b,argv[2],[&](const std::string& nom,auto){
            std::cout<<nom<<"\n";++images;
            sc.construire(b->jeu,1280,720,false,b->vue.confort,&b->effets,true,true,true,true,true,b->jeu.essai()!=nullptr);
            // Une onde de test doit disparaître dans les décors transformés,
            // rester au repos sans impulsion et suivre une vraie poussée ailleurs.
            const auto optique=[&](scene::V onde){
                return optiqueecran::construire(sc,b->jeu,fx::Effets{},false,0,0,onde,{});
            };
            const auto repos=optique({});
            assert(!repos.onde.x&&!repos.onde.y&&!repos.base.w);
            const auto tir=optique({.25f,.75f,0,0});
            if(imagetrip::enTrip(trip::courant()))assert(!tir.onde.x&&!tir.onde.y);
            else assert(tir.onde.x==.25f&&tir.onde.y==.75f);
            imagetrip::Tampon tampon{};
            jeutrip::signaler(tampon,b->jeu);
            assert(tampon.rencontre[0]>=0&&tampon.rencontre[0]<=16);
            const auto objets=sc.objets.size();
            jeutrip::viderCouloir(sc,b->jeu);
            if(jeutrip::dansSalle(b->jeu)){
                assert(sc.objets.size()<objets);
                assert(!b->jeu.jeuTrip().aventure.boss.duel);
                ++salles;assert(tampon.rencontre[1]==2);
            }else{
                assert(sc.objets.size()==objets);
                if(b->jeu.enTrip()&&b->jeu.jeuTrip().aventure.boss.duel){
                    ++duels;assert(tampon.rencontre[1]==1);
                }
            }
            // Fenêtre logique de 1280 × 720, cible de 2560 × 1440.
            jeutrip::projeterRencontres(b->jeu,sc,b->vue.confort,1440.f,
                [&](const rencontre::Rencontre&,rencontre::SceneVue s,float){
                    assert(std::abs(s.projection[2]*s.projection[1]*1440.f-2.f)<1e-5f);
                });
            jeutrip::projeterRencontres(b->jeu,sc,b->vue.confort,720.f,
                [&](const rencontre::Rencontre& r,rencontre::SceneVue s,float plan){
                    assert(std::abs(s.projection[2]*s.projection[1]*720.f-2.f)<1e-5f);
                    rencontre::CiblesVue t{};
                    const int nombre=rencontre::preparerCibles(r,s,0,0,plan,t);
                    if(!nombre)return;
                    programmes.set(r.quoi);
                    assert(nombre>0&&nombre<=int(t.size())&&std::isfinite(s.projection[0]));
                    if(r.duel){for(int i=0;i<nombre;++i)assert(t[i].centre[3]<98);}
                    else if(r.fiche->salle&&r.quoi!=rencontre::kButin)assert(t[0].centre[3]==98);
                    for(int i=0;i<nombre;++i)
                        for(auto coordonnee:t[i].centre)assert(std::isfinite(coordonnee));
            });
        });
        std::cout<<images<<" images, "<<programmes.count()<<" programmes, "<<salles<<" salles, "<<duels<<" duels\n";
        assert(programmes.all()&&salles==rencontre::kSalles-1&&duels==12);
    }
    nuit::Livre livre;livre.nuits=4;
    assert(nuit::ecrire(profil/"nuits.txt",livre));
    assert(nuit::lire(profil/"nuits.txt").nuits==4);
    const auto carnet=dossier/u8"étape"/u8"nuits d'été.txt";
    assert(nuit::ecrire(carnet,livre)&&nuit::lire(carnet).nuits==4);
    livre.nuits=5;livre.salles=255;
    assert(nuit::ecrire(carnet,livre)&&nuit::lire(carnet).nuits==5&&nuit::nombreCarnet(nuit::lire(carnet))==8);
    return 0;
}
