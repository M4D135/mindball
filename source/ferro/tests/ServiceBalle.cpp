#include "Scene.hpp"
#include "ChampRaquetteAudit.hpp"
#include <cassert>
#include <cstdio>

using E=ERicocheySimEvent;

static bool event(const Partie& p,E type){
    for(const auto& e:p.evenements())if(e.Type==type)return true;
    return false;
}
static void vraieDalle(){
    Partie p;
    p.fenetre(1100,690);assert(p.demarrer(ERicocheyRunMode::Episode1,0,1));
    FRicocheyStageData s;s.Span=8000;
    FRicocheyGateData g;g.Id="sas-excentre";g.Z=650;g.Thickness=700;
    FRicocheyHoleData h;h.X=170;h.Width=110;h.Height=150;g.Holes.Add(h);
    s.Gates.Add(g);p.sectionCoqueQA(s);
    bool refus=false;
    FRicocheySimulationState premier;
    for(int k=0;k<131;++k){
        auto in=p.pilote();in.bAdvance=in.bBoost=true;if(p.etat().bBallStuck)in.bLaunch=true;
        const double z=p.etat().Travel;
        if(z>=g.Z-350&&z<g.Z+730){in.PaddleX=-1.f;in.PaddleY=-.65f;}
        assert(!in.bGodMode);
        p.pas(in);
        const auto& e=p.etat();
        if(e.bServiceDiffere&&!refus){
            refus=true;premier=e;
            assert(e.Tick==102&&event(p,E::PaddleMiss)&&!event(p,E::PaddleCatch)&&!event(p,E::GateHit));
            const double centre=e.Travel+e.BallDepth;
            assert(centre<g.Z&&centre+FRicocheyOriginalArtSpec::BallGameplayRadius>g.Z);
        }else if(refus){
            assert(e.bServiceDiffere&&e.BallDepthVelocity==0.&&e.Lives==premier.Lives&&e.Volleys==premier.Volleys);
            for(auto kind:{E::PaddleMiss,E::PaddleCatch,E::GateHit,E::GatePass})assert(!event(p,kind));
        }
    }
    const auto debut=p.etat();
    assert(refus&&debut.bServiceDiffere&&!debut.bBallStuck&&debut.BallDepthVelocity==0);
    FRicocheyInputFrame in{};in.bPaddleAbsolute=true;in.PaddleX=-1.f;in.PaddleY=-.65f;
    for(int k=0;k<8;++k){
        p.pas(in);const auto e=p.etat();
        assert(e.bServiceDiffere&&e.BallDepthVelocity==0&&e.BallDepth==1.0f);
        assert(debut.Lives==e.Lives&&debut.Volleys==e.Volleys);
        for(auto kind:{E::PaddleMiss,E::PaddleCatch,E::GateHit,E::GatePass})assert(!event(p,kind));
    }
    const auto o=FRicocheyLevelPack::EffectiveOpening(g.Holes[0],p.temps(),p.monde());
    in.PaddleX=float(o.X/(p.monde().X-p.demiRaquette()));in.PaddleY=float(-o.Y/(p.monde().Y-p.demiRaquette()));
    p.pas(in);
    const auto repris=p.etat();
    assert(!repris.bServiceDiffere&&repris.Lives==debut.Lives&&repris.BallDepthVelocity==1120.);
    assert(repris.BallDepth==1.f);
    assert(!event(p,E::PaddleMiss)&&!event(p,E::PaddleCatch)&&!event(p,E::GateHit)&&!event(p,E::GatePass));
    assert(champraquette::admet(g,champraquette::point(repris.Ball,p.monde()),p.monde(),p.temps(),0.));
    p.pas(in);
    const auto deuxieme=p.etat();
    assert(!deuxieme.bServiceDiffere&&deuxieme.BallDepth>repris.BallDepth&&deuxieme.BallDepthVelocity==1120.);
    assert(champraquette::admet(g,champraquette::point(deuxieme.Ball,p.monde()),p.monde(),p.temps(),0.));
    assert(deuxieme.Lives==debut.Lives&&deuxieme.Volleys==debut.Volleys);
}

struct Zone {bool libre=true;mutable int demandes=0;};
static bool sonde(const void* contexte,FVector2D a,double z0,FVector2D b,double z1){
    // Contrôle moteur pur : seuls les centres d'un service sont arrêtés.
    const auto& zone=*static_cast<const Zone*>(contexte);
    if(a!=b||z0!=z1)return true;
    ++zone.demandes;
    return zone.libre;
}

static void raccordEtExtras(){
    FRicocheySimulation s;
    s.Reset("servir-fixture",ERicocheyRunMode::Episode1);
    s.ResetStage(2,false);
    s.SetWorldHalfExtents({400,300});
    FRicocheySimPowerUp multi;
    multi.Kind=ERicocheyPowerUpKind::Multi;
    multi.Z=0.f;
    TArray<FRicocheySimPowerUp> objets;
    objets.Add(multi);
    s.SetStagePayload(objets,{});
    FRicocheyInputFrame in{};in.bPaddleAbsolute=true;
    Zone zone;
    in.ContactRaquette=sonde;in.ContexteRaquette=&zone;
    s.StepFixed(in);
    assert(s.IsPowerUpTaken(0));
    const auto extras=s.GetState().ExtraBalls;
    assert(extras.Num()==2);

    zone.libre=false;
    s.SetQaState(0,200,0,0); // timer à échéance, deux extras déjà légitimes
    s.ClearEvents();
    s.StepFixed(in);
    const auto bloque=s.GetState();
    assert(bloque.bServiceDiffere&&bloque.ExtraBalls.Num()==2);
    assert(bloque.Lives==4&&bloque.BallDepthVelocity==0.);
    assert(bloque.ExtraBalls[0].BallDepth>extras[0].BallDepth);
    for(const auto& e:s.PendingEvents())assert(e.Type!=E::PaddleCatch);
    s.StepFixed(in);
    assert(s.GetState().ExtraBalls[0].BallDepth>bloque.ExtraBalls[0].BallDepth);
    assert(s.GetState().Lives==bloque.Lives&&s.GetState().bServiceDiffere);

    const auto avant=s.GetState();
    s.AdvanceToStage(3);
    s.SetStagePayload(objets,{}); // nouveau Multi dans la section suivante
    const auto joint=s.GetState();
    assert(joint.Stage==3&&joint.Travel==0&&joint.Tick==avant.Tick);
    assert(joint.Lives==avant.Lives&&joint.ExtraBalls.Num()==avant.ExtraBalls.Num());
    assert(joint.bServiceDiffere&&joint.BallDepthVelocity==0.);
    assert(joint.ExtraBalls[0].BallDepth==avant.ExtraBalls[0].BallDepth);
    s.ClearEvents();
    s.StepFixed(in);
    assert(s.GetState().bServiceDiffere&&s.GetState().BallDepthVelocity==0.);
    assert(s.GetState().ExtraBalls[0].BallDepth>avant.ExtraBalls[0].BallDepth);
    assert(s.GetState().ExtraBalls.Num()==2&&!s.IsPowerUpTaken(0));
    const auto extraAvantReprise=s.GetState().ExtraBalls[0];
    for(const auto& e:s.PendingEvents())assert(e.Type!=E::PaddleCatch&&e.Type!=E::PaddleMiss);
    zone.libre=true;
    s.StepFixed(in);
    const auto repart=s.GetState();
    assert(!repart.bServiceDiffere&&repart.BallDepth==1.f&&repart.BallDepthVelocity==s.LaunchSpeed(3));
    assert(repart.ExtraBalls.Num()==4&&repart.Lives==avant.Lives&&s.IsPowerUpTaken(0));
    assert(repart.ExtraBalls[0].BallDepth>extraAvantReprise.BallDepth);
    assert(zone.demandes>=4);
    s.ResetStage(3,false);
    assert(!s.GetState().bServiceDiffere);
}

static void premiersEpisodes(){
    const int refus[]{46519,22632,36401};
    for(int k=0;k<3;++k){
        Partie p;p.fenetre(1280,720);
        assert(p.demarrer(ERicocheyRunMode(k)));
        auto fenetre=p;
        for(int i=1;i<refus[k];++i){
            if(i==46327&&k==0)fenetre=p; // Épisode 1 : déjà en vraie progression.
            const auto in=p.pilote();assert(!in.bGodMode);p.pas(in);
        }
        const auto avant=p.etat();
        p.pas(p.pilote());
        assert(!event(p,E::PaddleCatch)&&p.etat().Lives==avant.Lives);
        if(k==0){
            assert(event(p,E::PaddleMiss)&&event(p,E::ShieldSave));
            assert(!p.etat().bServiceDiffere&&p.etat().BallDepthVelocity==1616.f);
            // Démonstration QA uniquement : attendre 0,6 s sans avance
            // avant la caisse, puis conduire normalement, sans triche.
            const int vies=fenetre.etat().Lives;
            unsigned renvois=0;
            for(int t=0;t<719;++t){
                auto in=fenetre.pilote();assert(!in.bGodMode);
                if(t<72)in.bAdvance=in.bBoost=false;
                fenetre.pas(in);assert(fenetre.etat().Lives==vies&&!event(fenetre,E::PaddleMiss));
                renvois+=event(fenetre,E::PaddleCatch);
            }
            assert(renvois>0&&fenetre.etat().Travel>2900.);
        }else if(k==1){
            assert(event(p,E::PaddleMiss)&&event(p,E::ShieldSave));
            assert(p.etat().bServiceDiffere&&p.etat().BallDepthVelocity==0);
            unsigned attente=0;
            while(p.etat().bServiceDiffere&&attente<70u){
                p.pas(p.pilote());++attente;
                assert(p.etat().Lives==avant.Lives&&!event(p,E::PaddleMiss));
            }
            assert(attente>1&&attente<70u&&!p.etat().bServiceDiffere&&p.etat().BallDepthVelocity==1400.f);
            unsigned prolongation=0;
            while(p.etat().Travel<8216.05&&prolongation<150u){
                p.pas(p.pilote());++prolongation;
                assert(p.etat().Lives==avant.Lives&&!event(p,E::PaddleMiss));
            }
            assert(p.etat().Travel>=8216.05);
        }else{
            // L'extra en vol remplace naturellement la principale ;
            // le chemin de service ne doit jamais s'interposer.
            assert(avant.ExtraBalls.Num()==1&&p.etat().ExtraBalls.IsEmpty());
            assert(!p.etat().bServiceDiffere&&!event(p,E::PaddleMiss)&&event(p,E::GatePass));
            assert(p.etat().BallDepth>3200.f&&p.etat().BallDepthVelocity==1780.f);
        }
    }
}

static void secteursAdjoints(){
    // Dispositif contrôlé déclaré : le même bloc latéral se poursuit
    // de part et d'autre du raccord réel de Partie. Le passage axial
    // du vaisseau reste libre, à gauche le service reste dans la matière.
    Partie p;p.fenetre(1280,720);
    assert(p.demarrer(ERicocheyRunMode::Episode1,2,1));
    const auto compterBilles=[](const Partie& jeu){
        scene::Scene s;
        s.construire(jeu,1280.f,720.f,false,false);
        return std::count_if(s.objets.begin(),s.objets.end(),[](const auto& o){
            return o.forme==scene::Bille&&o.pose.centre.w==float(scene::Chrome);
        });
    };
    assert(compterBilles(p)==1);
    FRicocheyStageData ici,suivant;
    ici.Name="RACCORD QA - AMONT";ici.Span=3550.f;
    suivant.Name="RACCORD QA - AVAL";suivant.Span=3550.f;
    FRicocheyObstacleData obstacle;
    obstacle.Kind="block";obstacle.Shape="box";obstacle.Mode="fixed";
    obstacle.X=-220.f;obstacle.Width=170.f;obstacle.Height=200.f;
    obstacle.Id="raccord-qa-amont";obstacle.Z=3460.f;obstacle.Depth=160.f;
    ici.Obstacles.Add(obstacle);
    obstacle.Id="raccord-qa-aval";obstacle.Z=0.f;obstacle.Depth=70.f;
    suivant.Obstacles.Add(obstacle);
    FRicocheyPowerUpData multi;
    multi.Id="raccord-qa-multi";multi.Kind="multi";multi.Z=3500.f;
    ici.PowerUps.Add(multi);
    p.poseQA(3505.,42.f,1000,.06f);
    p.sectionCoqueQA(ici);assert(p.sectionSuivanteCoqueQA(suivant));
    FRicocheyInputFrame in{};in.bPaddleAbsolute=true;in.bAdvance=true;
    p.pas(in);
    assert(event(p,E::PowerUp)&&p.etat().ExtraBalls.Num()==2&&!p.etat().bServiceDiffere);
    assert(compterBilles(p)==3);
    in.PaddleX=-.78f;
    bool attente=false,raccord=false;
    for(int k=0;k<120&&!raccord;++k){
        const auto v=p.etat();p.pas(in);const auto a=p.etat();
        assert(!event(p,E::PaddleCatch)&&!event(p,E::PaddleMiss));
        assert(a.ExtraBalls.Num()==2);
        if(a.bServiceDiffere){assert(a.BallDepthVelocity==0);attente=true;}
        if(a.Stage!=v.Stage){
            assert(attente&&a.Stage==v.Stage+1&&a.Tick==v.Tick+1&&a.Lives==v.Lives);
            assert(v.bServiceDiffere&&a.bServiceDiffere&&p.stage().Name==suivant.Name);
            assert(compterBilles(p)==2);
            const double extraAvant=v.Travel+v.ExtraBalls[0].BallDepth;
            const double extraApres=ici.Span+a.Travel+a.ExtraBalls[0].BallDepth;
            // Une vraie intégration demeure, avec le reliquat de raccord
            // historique de Partie et sans reset de la balle supplémentaire.
            assert(extraApres>extraAvant&&extraApres-extraAvant<35.);
            raccord=true;
        }
    }
    assert(attente&&raccord);
    const auto joint=p.etat();
    in.bAdvance=false;
    p.pas(in);
    assert(p.etat().bServiceDiffere&&p.etat().BallDepthVelocity==0.);
    assert(p.etat().ExtraBalls[0].BallDepth>joint.ExtraBalls[0].BallDepth);
    in.PaddleX=0.;
    p.pas(in);
    assert(!p.etat().bServiceDiffere&&p.etat().BallDepthVelocity>0.);
    assert(p.etat().ExtraBalls.Num()==2&&p.etat().Lives==joint.Lives);
    assert(compterBilles(p)==3);
    assert(!event(p,E::PaddleCatch)&&!event(p,E::PaddleMiss));
    std::puts("Scène : 1 primaire seule → 3 avec Multi → 2 extras au service différé → 3 dès service libre.");
    std::puts("Partie : deux sections adjacentes, bloc latéral continu, extra en mouvement lors du véritable raccord et service libre à droite.");
}

static void extraOuMiss(){
    for(const bool extraVivante:{false,true}){
        FRicocheySimulation s; s.Reset("releve-extra",ERicocheyRunMode::Episode1);
        s.ResetStage(2,false);s.SetWorldHalfExtents({400,300});
        s.SetQaPaddleCollisionState({.82f,.42f},{-.82f,-.5f},.10f,-1120.f);
        FRicocheySimExtraBall extra;
        extra.Ball={.67f,.42f};extra.BallVelocity={.25f,.30f};
        extra.BallDepth=extraVivante?150.f:.10f;
        extra.BallDepthVelocity=extraVivante?1320.f:-1120.f;
        s.SetQaExtraBall(extra);
        auto reference=s;
        // Témoin passif : la primaire du témoin ne peut pas être manquée
        // au même tick ; son extra doit avancer, indépendamment du reste.
        reference.SetQaPaddleCollisionState({.82f,.42f},{-.82f,-.5f},150.f,1320.f);
        Zone mur{false};FRicocheyInputFrame in{};
        in.bPaddleAbsolute=true;in.PaddleX=-.82f;in.PaddleY=-.5f;
        in.ContactRaquette=sonde;in.ContexteRaquette=&mur;
        s.StepFixed(in);
        const auto a=s.GetState();
        assert(a.ExtraBalls.IsEmpty());
        unsigned miss=0,catchs=0;
        for(const auto& evt:s.PendingEvents()){miss+=evt.Type==E::PaddleMiss;catchs+=evt.Type==E::PaddleCatch;}
        assert(!catchs);
        if(extraVivante){
            assert(!miss&&!a.bServiceDiffere&&a.Lives==5&&mur.demandes==0);
            reference.StepFixed(in);
            const auto v=reference.GetState();
            assert(v.ExtraBalls.Num()==1);
            const auto b=v.ExtraBalls[0];
            assert(a.Ball==b.Ball&&a.BallVelocity==b.BallVelocity&&a.BallSpin==b.BallSpin);
            assert(a.BallDepth==b.BallDepth&&a.BallDepthVelocity==b.BallDepthVelocity);
        }else{
            assert(miss==1&&a.bServiceDiffere&&a.Lives==4&&a.BallDepthVelocity==0&&mur.demandes==1);
        }
    }
    std::puts("Même tick : extra survivante promue bit à bit sans service ; extra perdue, unique vrai manque et service suspendu.");
}

static void volumesIntegres(){
    for(const auto* forme:{"sphere","box"}){
        Partie p;p.fenetre(1100,690);
        assert(p.demarrer(ERicocheyRunMode::Episode1,0,1));
        FRicocheyStageData s;s.Span=8000.f;
        FRicocheyObstacleData obstacle;
        obstacle.Id="service-occlusion-qa";obstacle.Kind="block";obstacle.Shape=forme;obstacle.Mode="fixed";
        obstacle.Z=730.;obstacle.Width=obstacle.Height=obstacle.Depth=160.;
        obstacle.RotationX=19.;obstacle.RotationY=-8.;obstacle.Angle=13.;
        s.Obstacles.Add(obstacle);
        p.poseQA(800.,4.,1000,30);
        p.sectionCoqueQA(s);
        p.approcheRaquetteQA({},{},4.,-1120.);
        FRicocheyInputFrame in{};in.bPaddleAbsolute=true;
        const auto initial=p.etat();
        p.pas(in);
        const auto attente=p.etat();
        // La nouvelle occlusion refuse le faux renvoi et, avec la
        // politique de service, interdit le respawn dans le même volume.
        assert(attente.bServiceDiffere&&attente.BallDepthVelocity==0);
        assert(event(p,E::PaddleMiss)&&!event(p,E::PaddleCatch)&&!event(p,E::ObstacleHit));
        assert(attente.Lives==initial.Lives-1);
        p.pas(in);
        assert(p.etat().bServiceDiffere&&p.etat().Lives==attente.Lives);
        assert(!event(p,E::PaddleMiss)&&!event(p,E::PaddleCatch));
        in.PaddleX=.77f;
        p.pas(in);
        assert(!p.etat().bServiceDiffere&&p.etat().BallDepthVelocity==1120.);
        assert(!event(p,E::PaddleMiss)&&!event(p,E::PaddleCatch)&&p.etat().Lives==attente.Lives);

        // Le même obstacle, proche mais hors du trajet du renvoi, ne
        // doit rien changer au retour légal par rapport à une salle vide.
        auto retour=[&](FRicocheyStageData section){
            Partie q;q.fenetre(1100,690);assert(q.demarrer(ERicocheyRunMode::Episode1,0,1));
            q.poseQA(800.,4.,1000,30);
            q.sectionCoqueQA(section);
            q.approcheRaquetteQA({.67f,0.},{.77f,0.},4.,-1120.);
            q.pas(in);
            assert(event(q,E::PaddleCatch)&&!event(q,E::PaddleMiss)&&!q.etat().bServiceDiffere);
            return q.trajectoireQA();
        };
        const auto valide=retour(s);s.Obstacles.Reset();assert(valide==retour(s));
        printf("Volume combiné %s : vrai manque unique, service retardé puis libre, renvoi légitime identique.\n",forme);
    }
}

static void bouclierEtService(bool opaque){
    Partie p;
    p.fenetre(1100,690);assert(p.demarrer(ERicocheyRunMode::Episode1,0,1));
    FRicocheyStageData s;s.Span=8000.f;
    FRicocheyPowerUpData shield;shield.Id="service-bouclier";shield.Kind="shield";shield.Z=800.f;
    s.PowerUps.Add(shield);
    if(opaque){
        FRicocheyGateData g;g.Id="service-sas";g.Z=810.f;g.Thickness=90.f;
        FRicocheyHoleData h;h.X=175.f;h.Width=160.f;h.Height=240.f;g.Holes.Add(h);
        s.Gates.Add(g);
    }
    p.poseQA(800.,500.,0,60.f);p.sectionCoqueQA(s);
    FRicocheyInputFrame in{};in.bPaddleAbsolute=true;
    p.pas(in);
    assert(event(p,E::PowerUp)&&p.etat().bShield);
    const int vies=p.etat().Lives;
    // Une vraie balle entrante, mais derrière la raquette excentrée :
    // on manque le renvoi, sans forcer une perte ni simuler l'événement.
    p.approcheRaquetteQA({.78,.5},{},4.f,-1120.f);
    p.pas(in);
    assert(event(p,E::PaddleMiss)&&event(p,E::ShieldSave)&&!event(p,E::PaddleCatch));
    assert(!p.etat().bShield&&p.etat().Lives==vies);
    assert(p.etat().bServiceDiffere==opaque&&p.etat().BallDepthVelocity==(opaque?0.f:1120.f));
    if(opaque){
        for(int k=0;k<8;++k){
            p.pas(in);
            assert(p.etat().bServiceDiffere&&p.etat().Lives==vies);
            assert(!event(p,E::PaddleMiss)&&!event(p,E::ShieldSave)&&!event(p,E::PaddleCatch));
        }
        in.PaddleX=float(175./(p.monde().X-p.demiRaquette()));
        p.pas(in);
        assert(!p.etat().bServiceDiffere&&p.etat().Lives==vies&&p.etat().BallDepthVelocity==1120.f);
        assert(!event(p,E::PaddleMiss)&&!event(p,E::ShieldSave)&&!event(p,E::PaddleCatch));
    }
    printf("Vraie prise de bouclier : Miss + ShieldSave uniques, service %s, mêmes vies.\n",opaque?"différé puis libre":"libre");
}

int main(int argc,char** argv){
    vraieDalle();
    bouclierEtService(false);bouclierEtService(true);
    raccordEtExtras();
    secteursAdjoints();
    extraOuMiss();
    volumesIntegres();
    if(argc==2&&std::string(argv[1])=="--controle-dalle"){
        std::puts("Service contrôlé: refus t102, aucun événement répété, vrai service rétabli, extras et raccord préservés.");
        return 0;
    }
    if(argc==2&&std::string(argv[1])=="--diagnostic-episodes-historiques"){
        std::puts("Diagnostic volontaire : l'ancien tick ShieldSave se vérifie séparément.");
        premiersEpisodes();
    }
    std::puts("Service : vraie attente, reprise dans ouverture sur deux pas, extras préservés, raccord moteur sans relance ni perte fictive.");
}
