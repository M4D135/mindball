// Ricochey. Portage de RicocheyTunnelPawn.cpp (SetRunActive, Tick, ApplyVisualState,
// ResetGateTraversalState, ProcessStageProgress et AdvanceStage). Aucun appel de
// rendu ou d'audio dans cette unité. Les contacts sont lus après chaque pas.
#include "Partie.hpp"
#ifdef RICOCHEY_ESSAI
#include "essai/Semis.hpp"
#endif
#include "VolumeObstacle.hpp"
#include "VolumeSphereMobile.hpp"
#include "VolumeBrique.hpp"
#include "BilleTenue.hpp"
#include "VolumeBriqueMobile.hpp"
#include "VolumeBumper.hpp"
#include "Infini.hpp"
#include "LootEnVol.hpp"
#include "LootRaquette.hpp"
#include "VitrineDemo.hpp"
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#include <cstdio>
#endif
#include "BossVoyage.hpp"
#include "TrameAmiga.hpp"
#include <cstdlib>
#include "CloisonBriques.hpp"
#include "DemoCronus.hpp"
#include "RicocheyAutoPilotBrain.h"
#include "RicocheyOriginalArtSpec.h"

#include <algorithm>
#include <cmath>
#include <atomic>
#include <chrono>
#include <random>
#include <utility>

namespace
{
constexpr float BallRadius = FRicocheyOriginalArtSpec::BallGameplayRadius;
constexpr uint8 GateLocationMask = 0x03;
constexpr uint8 GateScoredMask = 0x80;
constexpr uint8 GateBefore = 0;
constexpr uint8 GateInsideForward = 1;
constexpr uint8 GateAfter = 2;
ContactVisuel ancrer(ContactVisuel c,const FRicocheyStageData& section,
                     double decalage,int secteur,FVector2D monde,
                     const FRicocheyGateData* porte=nullptr,bool electrique=false,int indice=-1)
{
    const double z=c.profondeur-decalage;
    double avant=std::max(0.,section.Span-z),arriere=std::max(0.,z);
    for(const auto& g:section.Gates){
        if(g.Z<=z)arriere=std::min(arriere,z-g.Z);
        else avant=std::min(avant,g.Z-z);
    }
    c.origine={section.Theme.Wall,secteur,float(std::clamp(avant+arriere,600.,12000.)),.18f,electrique,indice};
    if(porte){
        float aire=0.f;
        for(const auto& h:porte->Holes){
            const auto forme=h.Shape.ToLower();
            const float facteur=(forme=="round"||forme=="circle"||forme=="ellipse")?PI/4:
                (forme=="triangle"||forme=="losange"||forme=="diamond")?.5f:1.f;
            aire+=facteur*std::max(0.f,h.Width*h.Height);
        }
        c.origine.ouverture=float(std::clamp(aire/std::max(1.,4*monde.X*monde.Y),0.,.92));
    }
    return c;
}
uint64 nouvelleGraine(){
    // Une source système au démarrage du processus puis une permutation
    // bijective du compteur : deux départs du même processus sont distincts.
    static const uint64 origine=[]{
        try{
            std::random_device r;
            return (uint64(r())<<32)^uint64(r());
        }catch(...){
            return uint64(std::chrono::steady_clock::now().time_since_epoch().count());
        }
    }();
    static std::atomic<uint64> numero{0};
    infini::Tirage melange{origine+numero.fetch_add(1,std::memory_order_relaxed)};
    return melange.lire();
}
constexpr uint8 GateInsideReverse = 3;
}

#ifdef RICOCHEY_TRIP
#include "essai/trip/MursTrip.hpp"
namespace {
// Le couloir de l'essai « Ricochey Trip » : les secteurs du jeu, leurs vraies cloisons, leurs ouvertures et
// leurs obstacles, sans bonus (essai/trip/MursTrip.hpp). « libre » : rien (l'envol, la fin).
FRicocheyStageData sectionTrip(uint64 index,bool libre){
    auto s=infini::secteur(index,jeutrip::kGraine,false);
    s.PowerUps.Reset();s.Magnets.Reset();
    s.Theme.GalerieAbyssale=s.Theme.AtelierMagnetique=s.Theme.ArcadeFantome=s.Theme.BaieSpatiale=false;
    s.Theme.AtelierMusical=0; // une seule musique de base : c'est le trip qui la change
    // Une seule lumière pour tout l'essai. Le jeu règle l'exposition sur ce thème, sans fondu :
    // passer d'une section « normal » à une section « dark » faisait sauter l'image de 10 %
    // en une image (contrôle, image 1670 du film ; 24 % en Enfer). Jamais blanc non plus.
    s.Theme.Light="normal";
    if(index<=uint64(jeutrip::kPremiere))murstrip::premiere(s);
    else murstrip::adoucir(s,int(std::min<uint64>(index-uint64(jeutrip::kPremiere),1000)));
    if(libre){s.Gates.Reset();s.Obstacles.Reset();}
    return s;
}
}
#endif

bool Partie::demarrer(ERicocheyRunMode mode, int premierStage, int difficulte)
{
    using Mode = ERicocheyRunMode;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    JournalPresentationQA=false;
#endif
    PointVoyageLoot.reset();
    LootEnVol=VitrineDemoLoot=false;
    if(mode==Mode::Infinite)return demarrerInfini(nouvelleGraine(),premierStage,difficulte);
    const int episode = mode == Mode::Episode3 ? 3 : mode == Mode::Episode2 ? 2 : 1;
    FRicocheyLevelPack pack;
    if (!pack.LoadBundledEpisode(episode) || pack.Num() == 0) return false;
    // Daily change la graine de départ et garde les 50 sections du pack de base.
    LevelPack = std::move(pack);
    SalleArcade=SortieArcade=ChargeExpiree=false;OuvertureArcade=0;
    CurrentStageIndex = std::clamp(premierStage, 0, LevelPack.Num() - 1);
    Boost = 0;
    ChocCoqueTick=OuvertureBossTick=0;
    Victoire = false;
    PorteTouchee = ObstacleTouche = -1;
    Simulation.SetDifficulty(difficulte);
    ContactsVisuels.Reset();
    Simulation.Reset(mode == Mode::Daily ? TEXT("RICOCHEY-DAILY") : TEXT("RICOCHEY-RUN"), mode, Bareme);
    Simulation.SetWorldHalfExtents(DemiMonde);
    Simulation.ResetStage(CurrentStageIndex, false);
    ResetGateTraversalState();
    return true;
}

bool Partie::demarrerInfini(uint64 graine,int premiere,int difficulte,bool presentation){
    GraineInfini=graine;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    JournalPresentationQA=false;
#endif
    PointVoyageLoot.reset();
    VitrineDemoLoot=false;
    Presentation90=false;
    LootEnVol=!presentation;
    PositionInfini=uint64(std::clamp(premiere,0,1000000000));
    DifficulteInfini=difficulte;
    LevelPack=FRicocheyLevelPack{};
    LevelPack.Title="Dérive";
    // Deux emplacements fixes : promouvoir l'aperçu sans le remplacer
    // ni le déplacer. Ensuite seulement préparer à nouveau l'autre slot.
    LevelPack.Stages.Add(infini::secteur(PositionInfini,GraineInfini));
    LevelPack.Stages.Add(infini::secteur(PositionInfini+1,GraineInfini));
    if(LootEnVol)for(int i=0;i<2;++i)lootvol::placerInfini(LevelPack.Stages[i],GraineInfini,PositionInfini+i);
    CurrentStageIndex=0;
    SalleArcade=SortieArcade=ChargeExpiree=false;OuvertureArcade=0;
    Boost=0;Victoire=false;PorteTouchee=ObstacleTouche=-1;
    ContactsVisuels.Reset();PoseForcee=false;
    Simulation.SetDifficulty(difficulte);
    Simulation.Reset(FString::Printf("DERIVE-%llu",static_cast<unsigned long long>(GraineInfini)),
                     ERicocheyRunMode::Infinite, Bareme);
    Simulation.SetWorldHalfExtents(DemiMonde);
    Simulation.ResetStage(int(PositionInfini),false);
    ResetGateTraversalState();
    return true;
}

bool Partie::demarrerArcade()
{
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    JournalPresentationQA=false;
#endif
    PointVoyageLoot.reset();
    LootEnVol=VitrineDemoLoot=false;
    // Pack neuf, uniquement en RAM : ne charge ni ne modifie la campagne.
    LevelPack=FRicocheyLevelPack{};
    LevelPack.Title="Effacement 6";
    FRicocheyStageData salle;
    salle.Name="SAS PRISME - EFFACEMENT 6";
    salle.Span=4180;
    salle.Theme.Hue=.57f;salle.Theme.Saturation=.60f;salle.Theme.Light="dark";
    salle.Theme.Wall="brushed_steel";salle.Theme.Floor="checker";
    constexpr const char* couleurs[]{"ff67ad","b98aff","68dfff","7fffc4","ffe66d","ffac60"};
    for(int i=0;i<6;++i){
        FRicocheyObstacleData cible;
        cible.Id=FString::Printf("effacement-%d",i+1);
        cible.Kind="block";cible.Shape="box";cible.Mode="fixed";
        cible.Color=couleurs[i];cible.Z=2350.f;
        cible.X=(i-2.5f)*112.f;cible.Y=0.f;
        cible.Width=106.f;cible.Height=337.f;cible.Depth=65.f;
        cible.bBreakable=true;cible.HitPoints=1;
        salle.Obstacles.Add(cible);
    }
    FRicocheyGateData sortie;
    sortie.Id="sortie-effacement";sortie.Z=3470.f;
    sortie.bBreakable=false;sortie.Thickness=150.f;
    salle.Gates.Add(sortie);
    LevelPack.Stages.Add(salle);
    // Chambre de résonance derrière la porte. Elle appartient au même
    // passage physique que le sas ; le pack court conserve la balle.
    FRicocheyStageData resonance;
    resonance.Name="CHAMBRE DE RESONANCE";
    resonance.Span=2980.f;
    resonance.Theme.Hue=.81f;resonance.Theme.Saturation=.71f;
    resonance.Theme.Light="dark";resonance.Theme.Wall="obsidian_mirror";resonance.Theme.Floor="checker_grid";
    FRicocheyGateData diaphragme;
    diaphragme.Id="diaphragme-resonance";diaphragme.Z=1790.f;diaphragme.Thickness=128.f;
    FRicocheyHoleData ouverture;
    ouverture.Shape="round";ouverture.Width=705.f;ouverture.Height=453.f;
    ouverture.Mode="slider";ouverture.Axis="x";ouverture.Amplitude=66;ouverture.Period=3.8f;
    diaphragme.Holes.Add(ouverture);
    resonance.Gates.Add(diaphragme);
    // Une seule rencontre : à droite après le diaphragme, hors axe de traversée.
    FRicocheyPowerUpData ganja;ganja.Id="capsule-ganja";ganja.Kind="ganja";
    ganja.X=176.f;ganja.Y=-48.f;ganja.Z=2400.f;
    resonance.PowerUps.Add(ganja);
    LevelPack.Stages.Add(resonance);
    // Pont de maintenance : la formation a deux lignes et laisse un
    // couloir central. La capsule est un choix, pas une clé obligatoire.
    FRicocheyStageData essaim;
    essaim.Name="PONT DE MAINTENANCE - ESSAIM";
    essaim.Span=4270.f;
    essaim.Theme.Hue=.32f;essaim.Theme.Saturation=.65f;
    essaim.Theme.Light="dark";essaim.Theme.Wall="riveted_steel";essaim.Theme.Floor="grid";
    FRicocheyPowerUpData inverseur;
    inverseur.Id="inverseur";inverseur.Kind="pierce";inverseur.Z=630.f;
    inverseur.X=0;inverseur.Y=0;
    essaim.PowerUps.Add(inverseur);
    for(int ligne=0;ligne<2;++ligne)for(int i=0;i<(ligne==0?6:4);++i){
        const int n=ligne==0?3:2;
        const float rang=i<n?float(i-n):float(i-n+1);
        FRicocheyObstacleData drone;
        drone.Id=FString::Printf("essaim-%d-%d",ligne,i);
        drone.Kind="drone";drone.Shape="box";drone.Mode="move_x";
        drone.X=(rang>0?1.f:-1.f)*(120.f+(std::abs(rang)-1.f)*79.f);
        drone.Y=ligne==0?-28.f:47.f;drone.Z=1630.f+825.f*ligne;
        drone.Width=72.f;drone.Height=106.f;drone.Depth=77.f;
        drone.Color=ligne==0?"ff9a4b":"ffcb68";
        drone.Amplitude=29.f;drone.Speed=1.62f;
        drone.Phase=ligne==0?0.f:PI; // une ligne se rétracte, l'autre arrive
        drone.bBreakable=true;drone.HitPoints=2;
        essaim.Obstacles.Add(drone);
    }
    FRicocheyGateData ecoutille;
    ecoutille.Id="ecoutille-essaim";ecoutille.Z=3540.f;ecoutille.Thickness=162.f;
    FRicocheyHoleData travers;
    travers.Shape="rect";travers.Width=580.f;travers.Height=478.f;
    travers.Mode="slider";travers.Axis="x";travers.Amplitude=69.f;travers.Period=3.30f;
    ecoutille.Holes.Add(travers);
    essaim.Gates.Add(ecoutille);
    LevelPack.Stages.Add(essaim);
    // Respiration après l'essaim : deux lectures du même hublot, jamais
    // deux téléporteurs. La balise choisie oriente le premier sas du secteur.
    auto secteur=[](const char* nom,float span,float teinte,const char* paroi,const char* sol){
        FRicocheyStageData a;a.Name=nom;a.Span=span;a.Theme.Hue=teinte;a.Theme.Saturation=.68f;
        a.Theme.Light="dark";a.Theme.Wall=paroi;a.Theme.Floor=sol;return a;
    };
    auto porte=[](const char* id,float z,float ep,const char* forme,float w,float h,float x=0.f){
        FRicocheyGateData g;g.Id=id;g.Z=z;g.Thickness=ep;
        FRicocheyHoleData trou;trou.Shape=forme;trou.Width=w;trou.Height=h;trou.X=x;
        g.Holes.Add(trou);return g;
    };
    auto observatoire=secteur("OBSERVATOIRE",3100.f,.54f,"obsidian_mirror","grid");
    observatoire.Status="serre-voyage";
    observatoire.Gates.Add(porte("polarites",2260.f,144.f,"rect",620,480));
    for(int signe:{-1,1}){
        FRicocheyPowerUpData balise;balise.Id=signe<0?"balise-azur":"balise-ambre";
        balise.Kind=signe<0?"shield":"x2";balise.X=235.f*signe;balise.Z=960.f;
        observatoire.PowerUps.Add(balise);
    }
    LevelPack.Stages.Add(observatoire);
    // Casse-briques et rangées descendantes évoqués par le relief du sas,
    // pas par des sprites : les lames laissent un vrai passage en vis-à-vis.
    auto dephaseur=secteur("DÉPHASEUR",3940.f,.79f,"riveted_steel","checker_grid");
    dephaseur.Gates.Add(porte("dephaseur-entree",930.f,122.f,"round",602,460));
    for(int i=0;i<4;++i){
        FRicocheyObstacleData barrette;barrette.Id=FString::Printf("dephaseur-%d",i);
        barrette.Kind="block";barrette.Mode="move_y";barrette.Shape="box";
        barrette.X=(i%2?-1.f:1.f)*288.f;barrette.Y=(i<2?-1.f:1.f)*127.f;
        barrette.Z=1470.f+365.f*i;barrette.Width=146;barrette.Height=73;barrette.Depth=130;
        barrette.Color=i%2?"56e5ff":"b486ff";barrette.Amplitude=48;
        barrette.Speed=1.6f;barrette.Phase=.5f*i;
        barrette.bBreakable=true;barrette.HitPoints=2;
        dephaseur.Obstacles.Add(barrette);
    }
    dephaseur.Gates.Add(porte("dephaseur-sortie",3100.f,125.f,"rect",622,476));
    cloisonbriques::ajouter(dephaseur);
    LevelPack.Stages.Add(dephaseur);
    // Le réacteur reprend le geste de la course arcade : viser, choisir
    // quand relancer l'accélération et garder le point central lisible.
    auto reacteur=secteur("VORTEX",4300.f,.10f,"brushed_steel","grid");
    // Ce ne sont pas des cadres ajoutés à l'écran : chaque anneau est
    // une ouverture traversable dans une vraie cloison circulaire/ovale.
    constexpr float largeur[]={520,596,670,545,658,576};
    constexpr float hauteur[]={510,510,425,512,439,512};
    for(int i=0;i<6;++i){
        const auto id=FString::Printf("vortex-%d",i+1);
        auto boucle=porte(id.c_str(),760.f+580.f*i,114.f+(i%3)*15.0f,
                         "round",largeur[i],hauteur[i]);
        auto& trou=boucle.Holes[0];trou.Mode="slider";trou.Axis="x";
        trou.Amplitude=28.f+5.f*i;trou.Period=3.1f+.29f*i;trou.Phase=.71f*i;
        // La rotation inclinée est ensuite utilisée par le même contour
        // aussi bien côté collisions que dans le maillage de la porte.
        trou.Rotation=i%2==0?11.f*i:-8.f*i;
        reacteur.Gates.Add(boucle);
    }
    LevelPack.Stages.Add(reacteur);
    auto sortieLumiere=secteur("HORIZON",2900.f,.14f,"brushed_steel","checker");
    sortieLumiere.Theme.Light="bright";
    sortieLumiere.Gates.Add(porte("horizon-hublot",1280.f,144.f,"round",746,510));
    LevelPack.Stages.Add(sortieLumiere);

    CurrentStageIndex=0;SalleArcade=true;SortieArcade=ChargeExpiree=false;OuvertureArcade=0;Victoire=false;Boost=0;
    PolariteVoyage=0;ChargePriseArchive=BalisesRangees=false;ChocCoqueTick=OuvertureBossTick=0;
    AncresVoyage={0,1,2,3,4,5,6};VoyageLong=false;
    PorteTouchee=ObstacleTouche=-1;ContactsVisuels.Reset();
    PoseForcee=false;
    Simulation.SetDifficulty(1);
    Simulation.Reset("RICOCHEY-ARCADE-EFFACEMENT-6",ERicocheyRunMode::Episode1,Bareme);
    Simulation.SetWorldHalfExtents(DemiMonde);
    Simulation.ResetStage(0,false);
    ResetGateTraversalState();
    return true;
}

int Partie::chapitreVoyage(int section) const{
    if(!SalleArcade)return -1;
    return std::clamp(int(std::upper_bound(AncresVoyage.begin(),AncresVoyage.end(),section)
                          -AncresVoyage.begin())-1,0,6);
}
bool Partie::demarrerVoyage(int debutChapitre,int polarite){
    if(!demarrerArcade())return false;
    auto chapitres=std::move(LevelPack.Stages);
    LevelPack.Stages.Reset();
    std::array<FRicocheyLevelPack,3> episodes;
    double brut=0;
    for(int e=0;e<3;++e){
        if(!episodes[e].LoadBundledEpisode(e+1)||episodes[e].Num()!=50)return false;
        brut+=episodes[e].TotalSpan();
    }
    std::array<FRicocheyStageData,3> chefs{
        bossvoyage::fabriquer(0),bossvoyage::fabriquer(1),bossvoyage::fabriquer(2)};
    double ancre=0;for(const auto& chapitre:chapitres)ancre+=chapitre.Span;
    for(const auto& chef:chefs)ancre+=chef.Span;
    constexpr double longueur=60.0*60.0*500.0; // vitesse normale, sans boost ni arrêt
    const float echelle=float((longueur-ancre)/brut);
    double total=0;
    for(int c=0;c<7;++c){
        AncresVoyage[c]=LevelPack.Num();
        total+=chapitres[c].Span;
        LevelPack.Stages.Add(std::move(chapitres[c]));
        if(c==6)break;
        auto& episode=episodes[c/2];
        for(int i=0;i<25;++i){
            auto& stage=episode.Stage((c%2)*25+i);
            // Contracter les espacements longitudinaux, jamais réduire ni
            // décaler latéralement la géométrie des ouvertures.
            stage.Span*=echelle;
            for(auto& g:stage.Gates){g.Z*=echelle;g.Thickness*=echelle;}
            for(auto& o:stage.Obstacles){o.Z*=echelle;o.Depth*=echelle;}
            for(auto& o:stage.PowerUps)o.Z*=echelle;
            for(auto& o:stage.Magnets){o.Z*=echelle;o.Reach*=echelle;}
            for(auto& o:stage.Finishes)o.Z*=echelle;
            // Une respiration après les premières salles, au-delà de
            // toutes les cargaisons mobiles et à distance du dernier sas.
            // La Chambre de résonance conserve son propre rendez-vous.
            if(c==0&&i==4){
                FRicocheyPowerUpData pause;
                pause.Id="capsule-ganja-respiration";pause.Kind="ganja";
                pause.X=112.f;pause.Y=-63.f;pause.Z=7020.f;
                stage.PowerUps.Add(pause);
            }
            // Une paire hors axe au début de la section 75, bien avant
            // le premier panneau et assez tôt pour vivre les 10 s de vision.
            if(c==2&&i==20)for(int signe:{-1,1}){
                FRicocheyPowerUpData choix;
                choix.Id=signe<0?"realite-rouge":"realite-bleue";
                choix.Kind=choix.Id;choix.X=208.f*signe;choix.Y=-34.f;choix.Z=960.f*echelle;
                stage.PowerUps.Add(choix);
            }
            if(LevelPack.Num()==cloisonbriques::sectionPrisme)
                cloisonbriques::ajouterPrisme(stage);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            if(!std::getenv("RICOCHEY_QA_TRAME_TEMOIN"))
#endif
                trameamiga::adapter(stage,LevelPack.Num());
            total+=stage.Span;
            LevelPack.Stages.Add(std::move(stage));
        }
        if(c==1||c==3||c==5){
            auto& chef=chefs[(c-1)/2];total+=chef.Span;LevelPack.Stages.Add(std::move(chef));
        }
    }
    LevelPack.Stages.Last().Span+=float(longueur-total);
    LevelPack.Title="Voyage Prisme";
    VoyageLong=true;
    debutChapitre=std::clamp(debutChapitre,0,6);
    if(debutChapitre>0){
        SortieArcade=true;
        CurrentStageIndex=AncresVoyage[debutChapitre];
        Simulation.ResetStage(CurrentStageIndex,false);
        if(debutChapitre>3&&polarite!=0){
            PolariteVoyage=polarite<0?-1:1;
            auto& secteur=LevelPack.Stage(AncresVoyage[4]);
            secteur.Theme.Hue=PolariteVoyage<0?.55f:.09f;
            secteur.Gates[0].Holes[0].X=125.f*PolariteVoyage;
        }
    }
    ResetGateTraversalState();
    return true;
}

bool Partie::reprendreVoyage(const voyage::Reprise& r){
    if(!r.valide()||r.terminee())return false;
    Bareme=r.bareme==2?ERicocheyBareme::Ferro:ERicocheyBareme::Oracle;
    if(!demarrerVoyage())return false;
    if(!LevelPack.IsValidIndex(r.section))return false;
    CurrentStageIndex=r.section;
    SortieArcade=r.section>0;
    // Le choix est durable seulement après la chambre des balises.
    if(r.section>AncresVoyage[3]&&r.polarite){
        PolariteVoyage=r.polarite;BalisesRangees=true;
        auto& suite=LevelPack.Stage(AncresVoyage[4]);
        suite.Gates[0].Holes[0].X=125.f*PolariteVoyage;
        suite.Theme.Hue=PolariteVoyage<0?.55f:.09f;
    }
    Simulation.ResetStage(CurrentStageIndex,false);
    Simulation.RestaurerDebutVoyage(r.score,r.vies,r.tick,r.bouclier);
    ResetGateTraversalState();
    return true;
}
voyage::Reprise Partie::sauvegardeVoyage() const{
    const auto& e=etat();
    return {victoire()?voyage::sections:CurrentStageIndex,PolariteVoyage,
            std::clamp(e.Score,0,100000000),std::clamp(e.Lives,1,9),
            std::clamp<int64>(e.Tick,0,1000000000),e.bShield,int(Bareme)};
}

bool Partie::collecteRaquette() const{
    if(PointVoyageLoot)
        return sectionVoyageLoot(CurrentStageIndex)&&voyage::loot::autoriseRaquette(*PointVoyageLoot);
    return LootEnVol&&etat().Mode==ERicocheyRunMode::Infinite;
}

bool Partie::lootEnVol() const{
    if(PointVoyageLoot&&sectionVoyageLoot(CurrentStageIndex))return true;
    return LootEnVol&&etat().Mode==ERicocheyRunMode::Infinite;
}

bool Partie::sectionVoyageLoot(int section) const{
    if(!voyageLong()||!LevelPack.IsValidIndex(section)||
       std::find(AncresVoyage.begin(),AncresVoyage.end(),section)!=AncresVoyage.end())return false;
    const auto& s=LevelPack.Stage(section);
    if(bossvoyage::estBoss(s)||cloisonbriques::presente(s))return false;
    for(const auto& item:s.PowerUps)if(item.Kind=="realite-rouge"||item.Kind=="realite-bleue")return false;
    return true;
}
void Partie::preparerVoyageLoot(const voyage::loot::Point& point){
    PointVoyageLoot=point;
    for(int i=0;i<LevelPack.Num();++i)
        if(sectionVoyageLoot(i))lootvol::placer(LevelPack.Stage(i),point.graine,uint64(i));
    ResetGateTraversalState();
}
bool Partie::demarrerVoyageLoot(bool choisie,bool slotOccupe,uint64 graine){
    const auto p=voyage::loot::nouvelle(choisie,slotOccupe,graine);
    if(!p)return false;
    Bareme=ERicocheyBareme::Ferro;
    // Un départ neuf ne rejoue pas le ResetStage d'une reprise :
    // il doit conserver la première bille de la campagne ordinaire.
    if(!demarrerVoyage())return false;
    preparerVoyageLoot(*p);
    return true;
}
bool Partie::reprendreVoyageLoot(const voyage::loot::Point& p){
    if(voyage::loot::encoder(p).empty())return false;
    if(p.reprise==voyage::Reprise{.bareme=2}){
        // Une ancienne V3 vierge conserve sa première bille et son plan.
        // Passer par le lanceur neuf substituerait la révision actuelle.
        Bareme=ERicocheyBareme::Ferro;
        if(!demarrerVoyage())return false;
    }else if(!reprendreVoyage(p.reprise))return false;
    preparerVoyageLoot(p);
    return true;
}

int Partie::noyauxDetruits() const{
    if(!bossvoyage::estBoss(stage()))return 0;
    int n=0;
    for(int i=0;i<stage().Obstacles.Num();++i)
        if(stage().Obstacles[i].bBreakable&&casse(i))++n;
    return n;
}
int Partie::ciblesArcade() const
{
    if(!SalleArcade)return 0;
    if(CurrentStageIndex>0)return 6;
    int n=0;
    for(int i=0;i<6;++i)n+=casse(i)?1:0;
    return n;
}

bool Partie::demarrerPresentation(int difficulte,bool rapide){
    Bareme=ERicocheyBareme::Ferro;
    if(!demarrerInfini(grainePresentation,0,difficulte))return false;
    croisiereRapide(rapide);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    JournalPresentationQA=true;
#endif
    return true;
}

bool Partie::demarrerPresentation90(int difficulte,bool rapide){
    // Réutilise Infini et CloisonBriques sans altérer ni Voyage ni Infini.
    Bareme=ERicocheyBareme::Ferro;
    if(!demarrerInfini(democronus::graine,0,difficulte))return false;
    Presentation90=true;
    // Secteur 0 : Infini d'ouverture habillé par la baie orbitale (visuel seul).
    LevelPack.Stage(0).Theme.BaieSpatiale=true;
    // Secteur 1 : vraie cloison destructible Alternateur (briques cassables + capsules).
    LevelPack.Stage(1)=democronus::secteurCloison();
    croisiereRapide(rapide);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    JournalPresentationQA=true;
#endif
    return true;
}

std::pair<double,double> Partie::curseurDepuisRaquette(FVector2D paddle,double largeur,double hauteur){
    return democronus::curseurDepuisRaquette(paddle,largeur,hauteur);
}

FRicocheyInputFrame Partie::pilotePresentation90() const{
    auto commande=pilotePresentation();
    const auto& e=etat();
    const auto& s=stage();
    if(cloisonbriques::presente(s)&&!cloisonbriques::prisme(s)){
        // Entrée strictement légale devant la cloison de 9 briques :
        // retient l'avance devant le mur tant que la cellule centrale (#4)
        // n'est pas brisée par la bille, puis franchit la brèche et collecte
        // la capsule bouclier réellement dévoilée derrière le mur.
        const int centreIdx=cloisonbriques::dependance(s,0);
        const bool centreLibre=centreIdx>=0&&casse(centreIdx);
        if(!centreLibre){
            if(e.Travel>2280.0)commande.bAdvance=false;
            commande.bBoost=false;
            // Centrer doucement la frappe vers la brique centrale (0,0) au renvoi.
            if(e.BallDepth<320.0&&e.BallDepthVelocity<0.0&&!e.bBallStuck){
                constexpr float dt=static_cast<float>(FRicocheySimulation::FixedDeltaSeconds);
                const auto m=monde();
                const double r=demiRaquette();
                const double rx=std::max(40.,m.X-r), ry=std::max(40.,m.Y-r);
                const auto axe=[&](double depart,float but,double demi){
                    const float pasMax=FRicocheyAutoPilotBrain::HumanPaddleSpeed*dt/static_cast<float>(std::max(40.,demi));
                    return static_cast<float>(std::clamp(depart+std::clamp(double(but)-depart,-double(pasMax),double(pasMax)),-1.0,1.0));
                };
                // Décaler la raquette sur le bord opposé à (0,0) pour renvoyer
                // la bille droit sur la brique centrale #4, strictement via commandes légales.
                const double bx=e.Ball.X, by=e.Ball.Y;
                const float cibleX=float(std::clamp(bx+(bx>0.03?0.26:bx<-0.03?-0.26:0.0),-0.95,0.95));
                const float cibleY=float(std::clamp(by+(by>0.03?0.26:by<-0.03?-0.26:0.0),-0.95,0.95));
                commande.PaddleX=axe(e.Paddle.X,cibleX,rx);
                commande.PaddleY=axe(e.Paddle.Y,cibleY,ry);
            }
        }else if(e.Travel>2850.0&&e.Travel<3520.0&&e.BallDepth>480.0&&!e.bBallStuck){
            // Aligner la raquette dans la brèche centrale pour ramasser la capsule dévoilée.
            constexpr float dt=static_cast<float>(FRicocheySimulation::FixedDeltaSeconds);
            const auto m=monde();
            const double r=demiRaquette();
            const double rx=std::max(40.,m.X-r), ry=std::max(40.,m.Y-r);
            const auto axe=[&](double depart,float but,double demi){
                const float pasMax=FRicocheyAutoPilotBrain::HumanPaddleSpeed*dt/static_cast<float>(std::max(40.,demi));
                return static_cast<float>(std::clamp(depart+std::clamp(double(but)-depart,-double(pasMax),double(pasMax)),-1.0,1.0));
            };
            commande.PaddleX=axe(e.Paddle.X,0.f,rx);
            commande.PaddleY=axe(e.Paddle.Y,0.f,ry);
            commande.bAdvance=true;
        }
    }
    return commande;
}

#if defined(RICOCHEY_QA) && RICOCHEY_QA
bool Partie::demarrerPresentationInterne(bool capsules){
    // Six ateliers par lot, couleurs et cargos du jeu. Graine éditoriale
    // stable, indépendante de la graine des vraies parties Infini.
    if(!demarrerInfini(0x90b8742cf3ae619dULL,0,1,true))return false;
    JournalPresentationQA=true;
    croisiereRapide(false); // Ancien témoin isolé, sans réglage de profil.
    // Ravitaillements de la mise en scène, que l'Infini ne reçoit pas.
    // Les capsules du parcours moderne ne se prennent que par la bille.
    auto& secteur=LevelPack.Stage(CurrentStageIndex);
    for(const auto& [nom,z]:std::array<std::pair<const char*,float>,3>{{
            {"shield",1220.f},{"realite-bleue",1870.f},{"x2",2650.f}}}){
        FRicocheyPowerUpData objet;
        objet.Id=FString::Printf("demo-ramassage-%s",nom);
        objet.Kind=nom;objet.Z=z;
        secteur.PowerUps.Add(objet);
    }
    if(capsules){
        LootEnVol=VitrineDemoLoot=true;
        LargeurVitrine=monde().Y==260.?int(monde().X):0;
        for(int i=0;i<LevelPack.Stages.Num();++i){
            lootvol::placer(LevelPack.Stages[i],GraineInfini,PositionInfini+i);
            vitrinedemo::ajouter(LevelPack.Stages[i],int(PositionInfini)+i,LargeurVitrine);
        }
    }
    ResetGateTraversalState();
    return true;
}

#endif

FRicocheyInputFrame Partie::pilotePresentation() const{
    auto commande=pilote();
    const auto& e=etat();
    commande.bBoost=false;
    if(e.bBallStuck){
        commande.bAdvance=false;
        commande.bLaunch=true;
        return commande;
    }
    if(e.bServiceDiffere){
        // Sans bille visible à suivre, viser une ouverture réelle plutôt
        // que poursuivre l'ancien point de renvoi pendant toute la démo.
        const auto m=monde();
        const double r=demiRaquette();
        const double rx=std::max(40.,m.X-r),ry=std::max(40.,m.Y-r);
        const FVector2D depart{e.Paddle.X*rx,-e.Paddle.Y*ry};
        const auto z=e.Travel+1.;
        const float t=temps()+1.f/120.f;
        double proche=1.e30;FVector2D cible=depart;
        auto sonder=[&](FVector2D q){
            const double bx=std::max(40.,m.X-BallRadius),by=std::max(40.,m.Y-BallRadius);
            if(std::abs(q.X)>std::min(rx,.92*bx)||std::abs(q.Y)>std::min(ry,.78*by))return;
            const double distance=std::hypot(q.X-depart.X,q.Y-depart.Y);
            if(distance>=proche||!champLibre({q.X/bx,-q.Y/by},z,{q.X/bx,-q.Y/by},z))return;
            for(const auto& [niveau,origine]:{std::pair{&stage(),0.},std::pair{suivant(),double(stage().Span)}}){
                if(!niveau)continue;
                for(const auto& g:niveau->Gates){
                    if(g.bBreakable&&g.Holes.IsEmpty())continue;
                    const double a=origine+g.Z,b=a+std::clamp(g.Thickness,40.f,700.f);
                    const double d=std::max({a-z,z-b,0.});
                    if(d>=BallRadius)continue;
                    bool libre=false;
                    const float disque=float(std::sqrt(BallRadius*BallRadius-d*d));
                    for(auto& h:g.Holes)
                        libre|=FRicocheyLevelPack::OpeningAdmits(
                            FRicocheyLevelPack::EffectiveOpening(h,t,m),q,disque);
                    if(!libre)return;
                }
            }
            proche=distance;cible=q;
        };
        for(const auto& g:stage().Gates){
            if(z<g.Z-BallRadius||z>g.Z+std::clamp(g.Thickness,40.f,700.f)+BallRadius)continue;
            for(const auto& h:g.Holes){
                const auto f=FRicocheyLevelPack::EffectiveOpening(h,t,m);
                sonder(FRicocheyLevelPack::OpeningPassCenter(f));
            }
        }
        // Une caisse latérale peut aussi barrer le service : un axe
        // alternatif reste une commande normale, jamais un déplacement forcé.
        for(double x:{-.7,-.35,0.,.35,.7})for(double y:{-.7,-.35,0.,.35,.7})sonder({x*rx,y*ry});
        if(proche<1.e29){
            const double pas=.60*FRicocheyAutoPilotBrain::HumanPaddleSpeed*FRicocheySimulation::FixedDeltaSeconds;
            commande.PaddleX=float((depart.X+std::clamp(cible.X-depart.X,-pas,pas))/rx);
            commande.PaddleY=float(-(depart.Y+std::clamp(cible.Y-depart.Y,-pas,pas))/ry);
        }
        return commande;
    }
    // Une poussée courte en début d'atelier, puis décélération normale.
    // L'espace complet est libre et pas seulement le centre d'un trou :
    // un cadrage qui s'élargit sous poussée ne découvre aucun volume caché.
    const double trajet=e.Travel;
    auto libre=[&](double z,double fin){return fin<trajet-640.||z>trajet+920.;};
    bool degage=trajet+920.<stage().Span;
    for(const auto& g:stage().Gates)degage&=libre(g.Z,g.Z+std::clamp(g.Thickness,40.f,700.f));
    for(const auto& o:stage().Obstacles){
        // Sphère conservative sur l'axe du tunnel (y compris les rotations).
        const double centre=o.Z+o.Depth*.5, rayon=.5*std::hypot(o.Width,o.Height,o.Depth);
        degage&=libre(centre-rayon,centre+rayon);
    }
    commande.bBoost=commande.bAdvance&&degage&&trajet>=72.&&trajet<=460.&&!obstructionDemo();
    return commande;
}

void Partie::rejouer()
{
#ifdef RICOCHEY_ESSAI
    if(Essai){demarrerEssai(Essai->graine(),Essai->etat().salle);return;}
#endif
#ifdef RICOCHEY_TRIP
    if(Trip.actif){const auto bilan=Trip.bilan;demarrerTrip(true);Trip.bilan=bilan;++Trip.bilan.parties;return;}
#endif
    if(SalleArcade){if(VoyageLong)demarrerVoyage(Victoire?0:chapitreVoyage(CurrentStageIndex),PolariteVoyage);else demarrerArcade();return;}
    if(etat().Mode==ERicocheyRunMode::Infinite){demarrerInfini(nouvelleGraine(),0,DifficulteInfini);return;}
    // RestartAfterGameOver conserve l'horloge, la difficulté et le générateur.
    if (Victoire || !LevelPack.IsValidIndex(CurrentStageIndex)) return;
    Simulation.ClearEvents();
    ContactsVisuels.Reset();
    Simulation.ResetStage(CurrentStageIndex, false);
    PorteTouchee = ObstacleTouche = -1;
    PoseForcee=false;
    ResetGateTraversalState();
}

FRicocheyInputFrame Partie::pilote() const
{
    const auto& e = etat();
    constexpr float dt = static_cast<float>(FRicocheySimulation::FixedDeltaSeconds);
    const auto cible = FRicocheyAutoPilotBrain::ComputeInput(e, stage(), DemiMonde, e.Paddle, dt);
    // Le cerveau donne une cible. Le pawn limite la course de la raquette
    // sur chaque axe, y compris avec les bonus de taille.
    const auto axe = [rayon = demiRaquette()](double depart, float but, double demiSection)
    {
        const float course = static_cast<float>(std::max(40.0, demiSection - rayon));
        const float pasMax = FRicocheyAutoPilotBrain::HumanPaddleSpeed * dt / course;
        const double approche = depart + FMath::Clamp(but - depart, -pasMax, pasMax);
        return static_cast<float>(std::clamp(approche, -1.0, 1.0));
    };
    FRicocheyInputFrame commande;
    commande.bPaddleAbsolute = true;
    commande.PaddleX = axe(e.Paddle.X, cible.PaddleX, DemiMonde.X);
    commande.PaddleY = axe(e.Paddle.Y, cible.PaddleY, DemiMonde.Y);
    commande.bAdvance = cible.bAdvance;
    commande.bBoost = cible.bBoost;
    // Quand la même face intercepte deux retours sans prise, avancer
    // juste assez pour replacer la raquette devant le point de contact.
    if(!SalleArcade && e.Mode==ERicocheyRunMode::Infinite && RetoursBloques>=2 && e.Travel<PlanRetour &&
       !e.bBallStuck && !e.bServiceDiffere)commande.bAdvance=true;
    return commande;
}

int Partie::obstructionDemo() const
{
    // L'œil avance au milieu du tunnel, en retrait de la raquette.
#ifdef RICOCHEY_VOYAGE_VIRAGE
    // Le contrôle de la présentation suit le recul réel du cockpit Infini.
    const double oeil=etat().Travel-focale(etat().Mode==ERicocheyRunMode::Infinite);
#else
    const double oeil=etat().Travel-focale();
#endif
    const double marge=std::clamp(40.0+etat().Speed*.11,40.0,220.0);
    const auto bloque=[&](const FRicocheyStageData& s,double origine,bool courant){
        for(const auto& g:s.Gates){
            const double z=origine+g.Z;
            if(z>oeil+marge||z+std::clamp(g.Thickness,40.f,700.f)<oeil-2.0)continue;
            bool ouvert=false;
            for(const auto& trou:g.Holes){
                const auto h=FRicocheyLevelPack::EffectiveOpening(trou,temps(),monde());
                if(FRicocheyLevelPack::OpeningAdmits(h,FVector2D::ZeroVector,21.f)){ouvert=true;break;}
            }
            if(!ouvert)return 1;
        }
        for(int i=0;i<s.Obstacles.Num();++i){
            if(casse(i,!courant))continue;
            const auto& b=s.Obstacles[i];
            const float a=b.RotationY*PI/180.f,h=b.RotationX*PI/180.f;
            const double rayon=.5*(b.Depth*std::abs(std::cos(a)*std::cos(h))+
                b.Width*std::abs(std::sin(a))+b.Height*std::abs(std::sin(h)*std::cos(a)));
            const double z=origine+b.Z+b.Depth*.5;
            if(z-rayon>oeil+marge||z+rayon<oeil-2.0)continue;
            if(FRicocheyLevelPack::ObstacleContainsBall(b,FVector2D::ZeroVector,temps(),monde(),21.f))return 2;
        }
        return 0;
    };
    if(const int resultat=bloque(stage(),0,true))return resultat;
    if(const auto* apres=suivant())return bloque(*apres,stage().Span,false);
    return 0;
}

// Vaisseau sur rails : une ouverture réelle ou une voie latérale peut
// guider le pilote. Sans voie libre, aucun franchissement en profondeur.
// La bille conserve ses propres contacts (rebond, dégâts et bonus).
Partie::Route Partie::navigation(double de,double a,float marge,FVector2D axe,float t,bool chercherDetour) const
{
    if(a<de)std::swap(a,de);
    Route route{a,axe,0};
    struct Tranche {const FRicocheyStageData* stage;double origine;};
    const Tranche tranches[]={{&stage(),0.},{suivant(),stage().Span}};
    const auto recoupe=[&](double z,double fin){return de<=fin+marge&&a>=z-marge;};
    // Rayon longitudinal orienté : projeter dans les trois axes locaux du
    // maillage. Une sphère enveloppante bloquerait des voies latérales réelles.
    const auto toucheIncline=[&](const FRicocheyObstacleData& b,double centre,FVector2D p){
        constexpr double rad=3.14159265358979323846/180.;
        const double ax=b.RotationX*rad,ay=b.RotationY*rad,az=b.Angle*rad;
        const double cx=std::cos(ax),sx=std::sin(ax),cy=std::cos(ay),sy=std::sin(ay),
            cz=std::cos(az),sz=std::sin(az);
        const auto c=FRicocheyLevelPack::EffectiveObstacleCenter(b,t,monde());
        const double x=p.X-c.X,y=p.Y-c.Y;
        const double u=cz*x+sz*y,v=-sz*x+cz*y;
        const double origine[]={cy*u,cx*v+sx*sy*u,-sx*v+cx*sy*u};
        const double pente[]={-sy,sx*cy,cx*cy};
        const double demi[]={b.Width*.5+marge,b.Height*.5+marge,b.Depth*.5+marge};
        double lo=de-centre,hi=a-centre;
        for(int i=0;i<3;++i){
            if(std::abs(pente[i])<1.e-7){
                if(std::abs(origine[i])>demi[i])return false;
                continue;
            }
            const auto v1=(-demi[i]-origine[i])/pente[i],v2=(demi[i]-origine[i])/pente[i];
            lo=std::max(lo,std::min(v1,v2));hi=std::min(hi,std::max(v1,v2));
            if(lo>hi)return false;
        }
        return true;
    };
    auto borne=[&](double z,int genre){
        const double lim=z-marge-2.;
        if(lim<=route.libre){route.libre=lim;route.solide=genre;}
    };
    // Évalue si un même axe est libre sur l'intervalle entier. En sortie d'une
    // cloison dynamique, le bord passé ne peut pas faire reculer la partie.
    const auto libre=[&](FVector2D p){
        if(std::abs(p.X)>monde().X-marge||std::abs(p.Y)>monde().Y-marge)return false;
        for(const auto& tranche:tranches)if(tranche.stage){
            for(const auto& g:tranche.stage->Gates){
                const double z=tranche.origine+g.Z;
                if(!recoupe(z,z+std::clamp(g.Thickness,40.f,700.f)))continue;
                bool ouverture=false;
                for(const auto& trou:g.Holes){
                    const auto h=FRicocheyLevelPack::EffectiveOpening(trou,t,monde());
                    if(FRicocheyLevelPack::OpeningAdmits(h,p,marge)){ouverture=true;break;}
                }
                if(!ouverture)return false;
            }
            for(int i=0;i<tranche.stage->Obstacles.Num();++i){
                if(casse(i,tranche.origine!=0.))continue;
                const auto& b=tranche.stage->Obstacles[i];
                const double z=tranche.origine+b.Z,centre=z+b.Depth*.5;
                const bool incline=std::abs(b.RotationX)>.01f||std::abs(b.RotationY)>.01f;
                const double rayon=.5*std::hypot(b.Width,b.Height,b.Depth);
                if(!recoupe(incline?centre-rayon:z,incline?centre+rayon:z+b.Depth))continue;
                if(incline){
                    if(toucheIncline(b,centre,p))return false;
                }else if(FRicocheyLevelPack::ObstacleContainsBall(b,p,t,monde(),marge))return false;
            }
        }
        return true;
    };
    if(libre(axe))return route;
    if(!chercherDetour)return {de,axe,2};
    double meilleur=1.e30;
    auto candidat=[&](FVector2D p){
        const auto d=p-axe;
        const double prix=d.X*d.X+d.Y*d.Y;
        if(prix>=meilleur||!libre(p))return;
        route.axe=p;meilleur=prix;
    };
    for(const auto& tranche:tranches)if(tranche.stage){
        for(const auto& g:tranche.stage->Gates){
            const double z=tranche.origine+g.Z;
            if(!recoupe(z,z+std::clamp(g.Thickness,40.f,700.f)))continue;
            for(const auto& trou:g.Holes){
                const auto h=FRicocheyLevelPack::EffectiveOpening(trou,t,monde());
                // Les triangles sont plus larges sous leur centre.
                candidat({h.X,h.Y});
                if(h.Shape=="triangle")candidat({h.X,h.Y+h.Height*.20});
                for(double x:{-.26,0.,.26})for(double y:{-.22,0.,.22})
                    candidat({h.X+x*h.Width,h.Y+y*h.Height});
            }
            bool dansTrou=false;
            for(const auto& trou:g.Holes)
                if(FRicocheyLevelPack::OpeningAdmits(FRicocheyLevelPack::EffectiveOpening(trou,t,monde()),axe,marge)){dansTrou=true;break;}
            if(!dansTrou)borne(z,1);
        }
        for(int i=0;i<tranche.stage->Obstacles.Num();++i){
            if(casse(i,tranche.origine!=0.))continue;
            const auto& b=tranche.stage->Obstacles[i];
            const double z=tranche.origine+b.Z,centre=z+b.Depth*.5,rayon=.5*std::hypot(b.Width,b.Height,b.Depth);
            const bool incline=std::abs(b.RotationX)>.01f||std::abs(b.RotationY)>.01f;
            const double entree=incline?centre-rayon:z;
            if(!recoupe(entree,incline?centre+rayon:z+b.Depth))continue;
            const auto c=FRicocheyLevelPack::EffectiveObstacleCenter(b,t,monde());
            const bool touche=incline?toucheIncline(b,centre,axe):
                FRicocheyLevelPack::ObstacleContainsBall(b,axe,t,monde(),marge);
            if(touche)borne(entree,2);
            const double dx=(incline?rayon:b.Width*.5)+marge+4,dy=(incline?rayon:b.Height*.5)+marge+4;
            candidat({c.X-dx,axe.Y});candidat({c.X+dx,axe.Y});
            candidat({axe.X,c.Y-dy});candidat({axe.X,c.Y+dy});
        }
    }
    candidat({0,0});
    for(double x:{-.92,-.62,-.31,0.,.31,.62,.92})for(double y:{-.92,-.62,-.31,0.,.31,.62,.92})candidat({x*monde().X,y*monde().Y});
    if(meilleur<1.e30)return {a,route.axe,0};
    if(route.solide==0)return {de,axe,2};
    return route;
}
Partie::PointVue Partie::vueSecurisee(bool confort) const{
    const double z=etat().Travel-focale(confort);
    if(PoseForcee)return {0,0,z};
    constexpr float marge=18;
    const auto proche=navigation(z-5,z+5,marge,{},temps());
    if(proche.solide)return {0,0,std::min(z,proche.libre)};
    if(proche.axe.X!=0||proche.axe.Y!=0)return {proche.axe.X,proche.axe.Y,z};
    // Décalage annoncé avant l'ouverture ; retour au centre derrière elle.
    // Les échantillons sont pris en espace monde, pas dans l'écran ou le fondu.
    constexpr double portee=160;
    // Un sas isolé possède deux bords réels et une seule voie latérale.
    // Ne pas faire dépendre la trajectoire de l'œil d'une marche de 32 cm
    // avant sa face. Une caisse ou plusieurs sas rapprochés gardent le
    // planificateur existant ; on ne déplace ni le Z ni la focale.
    const FRicocheyGateData* sas=nullptr;
    double bord=0.,debut=0.,fin=0.;
    const auto tranches={std::pair{&stage(),0.},std::pair{suivant(),double(stage().Span)}};
    for(const auto& [niveau,origine]:tranches){
        if(!niveau)continue;
        for(const auto& g:niveau->Gates){
            const auto avant=origine+g.Z, arriere=avant+std::clamp(g.Thickness,40.f,700.f);
            if(z+portee<avant-marge-5.||z-portee>arriere+marge+5.)continue;
            sas=&g;debut=avant;fin=arriere;
            bord=z<avant?avant-marge-5.:arriere+marge+5.;
        }
    }
    bool isole=sas&&sas->Holes.Num()==1;
    // Déterminer le voisinage par le sas, non par la position instantanée
    // de l'œil : l'entrée d'une caisse dans la fenêtre n'est pas un switch.
    const auto procheSas=[&](double a,double b){
        return a<=fin+2*(portee+marge+5.)&&b>=debut-2*(portee+marge+5.);
    };
    if(isole)for(const auto& [niveau,origine]:tranches){
        if(!niveau)continue;
        for(const auto& g:niveau->Gates)
            if(&g!=sas&&procheSas(origine+g.Z,origine+g.Z+std::clamp(g.Thickness,40.f,700.f)))isole=false;
        for(const auto& b:niveau->Obstacles){
            const bool incline=std::abs(b.RotationX)>.01f||std::abs(b.RotationY)>.01f;
            const auto c=origine+b.Z+b.Depth*.5;
            const auto r=incline?.5*std::hypot(b.Width,b.Height,b.Depth):b.Depth*.5;
            if(procheSas(c-r,c+r))isole=false;
        }
    }
    if(isole){
        const double signe=bord>z?1.:-1.;
        const auto autre=navigation(bord+signe*.1-5.,bord+signe*.1+5.,marge,{},temps());
        if(!autre.solide){
            const double u=std::clamp(1.-std::abs(bord-z)/portee,0.,1.);
            const auto cible=autre.axe*(u*u*(3.-2.*u));
            if(!navigation(z-5.,z+5.,marge,cible,temps(),false).solide)
                return {cible.X,cible.Y,z};
        }
    }
    for(const double d:{32.,64.,96.,128.,160.}){
        for(const double sens:{1.,-1.}){
            const double p=z+sens*d;
            const auto loin=navigation(p,p,marge,{},temps());
            if(!loin.solide&&(loin.axe.X!=0||loin.axe.Y!=0)){
                const double u=std::clamp(1.-(d-24.)/portee,0.,1.);const double poids=u*u*(3.-2.*u);
                // L'axe du sas anticipé est valide là-bas, pas forcément
                // ici. Interdire à l'œil de pénétrer une caisse voisine.
                const auto cible=loin.axe*poids;
                if(!navigation(z-5,z+5,marge,cible,temps(),false).solide)
                    return {cible.X,cible.Y,z};
                // L'axe neutre vient d’être validé à cette profondeur.
                // Aller jusqu’au bord libre, pas jusque dans le décor.
                double bon=0.,obstrue=1.;
                for(unsigned i=0;i<8;++i){
                    const double f=(bon+obstrue)*.5;
                    if(navigation(z-5,z+5,marge,cible*f,temps(),false).solide)obstrue=f;
                    else bon=f;
                }
                return {cible.X*bon,cible.Y*bon,z};
            }
        }
    }
    return {0,0,z};
}

Partie::PointVue Partie::vueJeuSecurisee(VueSasMobile& suivi,bool confort) const{
    const auto brute=vueSecurisee(confort);
    const auto tick=etat().Tick;
    const auto section=etat().Stage;
    const auto z=etat().Travel-focale(confort);
    // Garder les autres familles et les plans de présentation à
    // l'identique. La détente vérifiée ici ne concerne qu'un ascenseur
    // rectangulaire isolé de la scène effectivement parcourue.
    const FRicocheyGateData* porte=nullptr;
    double face=-1.,dos=-1.;
    if(!PoseForcee)for(const auto& g:stage().Gates){
        const auto fin=g.Z+std::clamp(g.Thickness,40.f,700.f);
        if(z<g.Z-265.||z>fin+265.||g.Holes.Num()!=1||g.Holes[0].Shape!="rect"||
            g.Holes[0].Mode!="elevator"||g.Holes[0].Rotation!=0.f)continue;
        if(porte){porte=nullptr;break;}
        porte=&g;face=g.Z;dos=fin;
    }
    if(porte)for(const auto& o:stage().Obstacles){
        // Ne pas substituer une seule fenêtre au planificateur si un
        // obstacle réel peut aussi affecter le segment.
        const auto c=o.Z+o.Depth*.5;
        const auto r=.5*std::hypot(o.Width,o.Height,o.Depth);
        if(c+r>face-265.&&c-r<dos+265.){porte=nullptr;break;}
    }
    if(porte)for(const auto& g:stage().Gates)if(&g!=porte&&
        g.Z+std::clamp(g.Thickness,40.f,700.f)>face-265.&&g.Z<dos+265.){porte=nullptr;break;}
    if(!porte){suivi={};return brute;}
    if(suivi.section!=section||suivi.face!=face||suivi.confort!=confort||tick<suivi.tick||tick-suivi.tick>24){
        suivi={brute,tick,section,face,confort};return brute;
    }
    if(tick==suivi.tick)return suivi.pose;
    const double pas=tick-suivi.tick;
    const auto avant=suivi.pose;
    const auto h=FRicocheyLevelPack::EffectiveOpening(porte->Holes[0],temps(),monde());
    constexpr double marge=18., tampon=marge+5.+1.e-3;
    const auto lisse=[](double u){u=std::clamp(u,0.,1.);return u*u*(3.-2.*u);};
    const double poids=avant.z<face?
        lisse((z-(face-240.))/(240.-tampon)):
        avant.z>dos?lisse((dos+240.-avant.z)/(240.-tampon)):1.;
    PointVue cible=brute;
    cible.x=h.X*poids;cible.y=h.Y*poids;
    // Rattraper le déplacement longitudinal réel sur plusieurs pas
    // au lieu de sauter directement au Travel après réouverture.
    cible.z=avant.z+std::clamp(cible.z-avant.z,-13.*pas,13.*pas);
    auto dx=cible.x-avant.x,dy=cible.y-avant.y;
    const auto fraction=std::min(1.,10.*pas/std::max(.0001,std::hypot(dx,dy)));
    cible.x=avant.x+dx*fraction;cible.y=avant.y+dy*fraction;
    auto libre=[&](PointVue o){
        return !navigation(o.z-5.,o.z+5.,marge,{o.x,o.y},temps(),false).solide;
    };
    // Orienter l'œil devant la dalle, puis reprendre la progression
    // seulement si l'enveloppe de l'œil rentre vraiment dans le trou.
    if(!libre(cible)&&avant.z<=face-tampon){
        cible.z=std::min(cible.z,face-tampon);
    }
    if(!libre(cible)){
        if(libre(avant))cible=avant;
        else cible=brute; // jamais de lissage en matière si le sas se referme
    }
    suivi={cible,tick,section,face,confort};
    return cible;
}

void Partie::dimensions(FVector2D demiMonde)
{
    if (!std::isfinite(demiMonde.X) || !std::isfinite(demiMonde.Y)
        || demiMonde.X <= BallRadius || demiMonde.Y <= BallRadius) return;
    DemiMonde = demiMonde;
    Simulation.SetWorldHalfExtents(DemiMonde);
}

void Partie::fenetre(double largeur, double hauteur)
{
    if (!(largeur > 0 && hauteur > 0)) return;
#ifdef RICOCHEY_ESSAI
    if (Essai) { dimensions({essai::demiLargeur, essai::demiHauteur}); return; }
#endif
    if (largeur < hauteur)
        dimensions({360, 480});
    else
        dimensions({std::round(260.0f * std::clamp(static_cast<float>(largeur / hauteur), 1.5f, 2.4f)), 260});
}

void Partie::souris(FRicocheyInputFrame& entree, double x, double y, double largeur, double hauteur)
{
    if (!(largeur > 0 && hauteur > 0) || !std::isfinite(x) || !std::isfinite(y)) return;
    entree.bPaddleAbsolute = true;
    entree.PaddleX = static_cast<float>(std::clamp(x / largeur * 2 - 1, -1.0, 1.0));
    entree.PaddleY = static_cast<float>(std::clamp(1 - y / hauteur * 2, -1.0, 1.0));
}

float Partie::focale(bool confort) const
{
    constexpr float degre = 0.01745329252f;
    const float h = static_cast<float>(DemiMonde.Y);
    const float base = 2.0f * std::atan(h / 600.0f) * 1.15f / degre;
    const float vitesse = 4.0f * std::clamp(etat().Speed / 1400.0f, 0.0f, 1.0f) * (1 - Boost);
    const float angle = std::clamp(confort?base:base + (93.0f - base) * Boost + vitesse, 30.0f, 132.0f);
    return h / std::tan(angle * degre * 0.5f);
}

const FRicocheyStageData& Partie::stage() const
{
    static const FRicocheyStageData vide;
    return LevelPack.IsValidIndex(CurrentStageIndex) ? LevelPack.Stage(CurrentStageIndex) : vide;
}

int Partie::prochaineSection() const
{
    if (LevelPack.Num() == 0) return -1;
    if (etat().Mode == ERicocheyRunMode::Infinite) return 1-CurrentStageIndex;
    return CurrentStageIndex + 1 < LevelPack.Num() ? CurrentStageIndex + 1 : -1;
}

int Partie::indiceSuivant() const{
    if(etat().Mode==ERicocheyRunMode::Infinite)
        return int(std::min<uint64>(PositionInfini+1,1000000000));
    return prochaineSection();
}

const FRicocheyStageData* Partie::suivant() const
{
    const int index = prochaineSection();
    return index < 0 ? nullptr : &LevelPack.Stage(index);
}

bool Partie::champLibre(FVector2D a,double z0,FVector2D b,double z1,bool collee,
                       double debut,double fin,bool stricte,FVector2D* poussee) const{
    // La collecte utilise aussi la corde stricte, sans bille à transporter.
    const bool tenue=collee&&!stricte;
    const auto m=monde();
    const auto mondeXY=[&](FVector2D p){
        return FVector2D(p.X*std::max(40.,m.X-BallRadius),-p.Y*std::max(40.,m.Y-BallRadius));
    };
    a=mondeXY(a);b=mondeXY(b);
    constexpr double eps=1e-8;
    const auto dt=FRicocheySimulation::FixedDeltaSeconds;
    auto coupe=[&](double front,double fond,double& lo,double& hi){
        if(std::abs(z1-z0)<eps)return z0>=front&&z0<=fond;
        lo=(front-z0)/(z1-z0);hi=(fond-z0)/(z1-z0);
        if(lo>hi)std::swap(lo,hi);
        lo=std::max(lo,0.);hi=std::min(hi,1.);
        return lo<=hi;
    };
    const double tick0=double(etat().Tick)-1.;
    const double temps0=(tick0+debut)*dt,temps1=(tick0+fin)*dt;
    const auto instant=[&](double f){return float((tick0+std::lerp(debut,fin,f))*dt);};
    for(const auto& [niveau,origine]:{std::pair{&stage(),0.},std::pair{suivant(),double(stage().Span)}}){
        if(!niveau)continue;
        for(const auto& g:niveau->Gates){
            if(!stricte&&g.bBreakable&&g.Holes.IsEmpty())continue; // Forme historique sans contrat de profondeur.
            const auto z=origine+g.Z;
            double lo=0.,hi=1.;
            const double fond=z+std::clamp(g.Thickness,40.f,700.f);
            if(!coupe(z,fond,lo,hi))continue;
            // Une frontière seule abandonnée ne constitue pas un trajet
            // à travers une épaisseur. Les points intérieurs, si.
            if(hi-lo<eps)continue;
            const auto ouverte=[&](const FRicocheyHoleData& h,double f){
                const auto p=a+(b-a)*f;
                return FRicocheyLevelPack::OpeningAdmits(
                    FRicocheyLevelPack::EffectiveOpening(h,instant(f),m),p,tenue?BallRadius:0.f);
            };
            if(collee){
                // Deux ouvertures disjointes ne permettent pas un saut
                // de souris à travers le montant qui les sépare. On peut
                // cependant passer d'un trou à l'autre là où ils se
                // chevauchent vraiment. Le mouvement de la porte lit
                // la même phase que le rendu au milieu de l'intervalle.
                const auto lie=[&](const auto& soi,double u,double v,unsigned niveau){
                    const double milieu=(u+v)*.5;
                    bool avant=false,pendant=false,apres=false;
                    for(const auto& h:g.Holes){
                        const bool aa=ouverte(h,u),bb=ouverte(h,milieu),cc=ouverte(h,v);
                        if(aa&&bb&&cc)return true;
                        avant|=aa;pendant|=bb;apres|=cc;
                    }
                    if(niveau==6||!avant||!pendant||!apres)return false;
                    return soi(soi,u,milieu,niveau+1)&&soi(soi,milieu,v,niveau+1);
                };
                if(!lie(lie,lo,hi,0))return false;
                continue;
            }
            for(double f:{lo,std::lerp(lo,hi,.25),(lo+hi)*.5,std::lerp(lo,hi,.75),hi}){
                bool libre=false;
                for(const auto& h:g.Holes)libre|=ouverte(h,f);
                if(!libre)return false;
            }
        }
        for(int k=0;k<niveau->Obstacles.Num();++k){
            const auto& o=niveau->Obstacles[k];
            if(casse(k,origine!=0.))continue;
            double lo=0.,hi=1.;const auto z=origine+o.Z;
            const bool incline=std::abs(o.RotationX)>.01||std::abs(o.RotationY)>.01;
            if(incline||collee){
                using namespace volume_obstacle;
                // La silhouette du bumper n'est jamais celle de son
                // champ Shape : Scene lui donne son propre maillage.
                if(o.Width<=0.||o.Height<=0.||o.Depth<=0.)continue;
                if(o.Kind.Equals("bumper",ESearchCase::IgnoreCase)){
                    const double centre=z+o.Depth*.5, rayon=.5*std::hypot(o.Width,o.Height,o.Depth);
                    if(!coupe(centre-rayon,centre+rayon,lo,hi)||hi-lo<eps)continue;
                    if(o.Mode!="fixed"&&o.Mode!="move_x"&&o.Mode!="move_y"){
                        if(stricte)return false;
                        continue;
                    }
                    volume_bumper::Compte compte;
                    const auto dedans=[&](P p){return volume_bumper::dedans(p,compte);};
                    const auto mobile=brique_mobile::rechercher(o,m,centre,{a.X,a.Y,z0},{b.X,b.Y,z1},
                        temps0,temps1,lo,hi,true,volume_bumper::peutContenir,dedans);
                    if(mobile.contact||(stricte&&mobile.bordIncertain))return false;
                    continue;
                }
                const auto forme=o.Shape=="pyramid"?std::optional{Forme::pyramide}:
                    o.Shape=="cone"?std::optional{Forme::cone}:
                    o.Shape=="cylinder"?std::optional{Forme::cylindre}:
                    o.Shape=="sphere"&&o.Mode=="fixed"?std::optional{Forme::sphere}:std::nullopt;
                const bool sphereMobile=o.Shape=="sphere"&&(o.Mode=="move_x"||o.Mode=="move_y"||o.Mode=="move_ab");
                // Les formes restantes rendues en Brick ne sont
                // traitées à pose fixe ou en mouvement ; jamais un bumper/sphère.
                const bool briqueFixe=!forme&&o.Shape!="sphere"&&o.Mode=="fixed";
                const bool briqueMobile=!forme&&o.Shape!="sphere"&&(o.Mode=="move_x"||o.Mode=="move_y"||o.Mode=="move_ab");
                const double centre=z+o.Depth*.5, rayon=.5*std::hypot(o.Width,o.Height,o.Depth);
                if(!coupe(centre-rayon,centre+rayon,lo,hi)||hi-lo<eps)continue;
                if(!forme&&!sphereMobile&&!briqueFixe&&!briqueMobile){
                    if(stricte)return false;
                    continue;
                }
                if(tenue&&(briqueFixe||briqueMobile)){
                    // Ne pas se contenter des extrémités, ni du centre.
                    // Subdiviser la trajectoire relative des caisses mobiles
                    // au même pas que les sondes temporelles ci-dessous.
                    const auto relatif=[&](double f){
                        const auto p=a+(b-a)*f;
                        return local(o,FRicocheyLevelPack::EffectiveObstacleCenter(o,instant(f),m),
                                     centre,{p.X,p.Y,std::lerp(z0,z1,f)});
                    };
                    const int n=briqueMobile?8:1;
                    auto u=relatif(lo);
                    for(int i=1;i<=n;++i){
                        const auto v=relatif(std::lerp(lo,hi,double(i)/n));
                        if(bille_tenue::longe(o,u,v,BallRadius)){
                            if(poussee&&briqueMobile)
                                *poussee=FRicocheyLevelPack::EffectiveObstacleCenter(o,instant(1.),m)-
                                         FRicocheyLevelPack::EffectiveObstacleCenter(o,instant(0.),m);
                            return false;
                        }
                        u=v;
                    }
                }
                if(collee&&o.Mode!="fixed"){
                    const auto dedans=[&](P p){
                        return forme?volume_obstacle::coupe(*forme,p,p):
                            o.Shape=="sphere"?volume_obstacle::coupe(Forme::sphere,p,p):volume_brique::dedans(p);
                    };
                    // Vérifier le terminus et divers points physiques
                    // avant de raffiner : un budget épuisé à l'entrée
                    // ne doit pas faire oublier ce terminus prouvé.
                    auto exact=[&](double f){
                        const auto p=a+(b-a)*f;
                        return dedans(local(o,FRicocheyLevelPack::EffectiveObstacleCenter(o,instant(f),m),
                                             centre,{p.X,p.Y,std::lerp(z0,z1,f)}));
                    };
                    if(exact(hi))return false;
                    for(double h:{.5,.25,.75,.125,.375,.625,.875})
                        if(exact(std::lerp(lo,hi,h)))return false;
                }
                if(sphereMobile){
                    const auto mobile=sphere_mobile::balayer(o,m,centre,{a.X,a.Y,z0},{b.X,b.Y,z1},
                        temps0,temps1,lo,hi);
                    if(mobile.contact||(stricte&&mobile.bordIncertain))return false;
                    continue;
                }
                if(briqueMobile){
                    const auto mobile=brique_mobile::balayer(o,m,centre,{a.X,a.Y,z0},{b.X,b.Y,z1},
                        temps0,temps1,lo,hi);
                    if(mobile.contact||(stricte&&mobile.bordIncertain))return false;
                    continue;
                }
                const auto versLocal=[&](double f){
                    const auto p=a+(b-a)*f;
                    return local(o,FRicocheyLevelPack::EffectiveObstacleCenter(o,instant(f),m),
                                 centre,{p.X,p.Y,std::lerp(z0,z1,f)});
                };
                if(o.Mode=="fixed"){
                    const auto a=versLocal(lo),b=versLocal(hi);
                    if(briqueFixe?volume_brique::coupe(a,b):volume_obstacle::coupe(*forme,a,b))return false;
                }else if(collee&&forme){
                    // Une cible absolue peut sauter d'un bord à l'autre
                    // en un seul pas. Pour les silhouettes mobiles
                    // convexes, chercher aussi dans les sous-intervalles
                    // de la vraie corde relative.
                    const auto enveloppe=[](P a,P b,double marge){
                        const double e=1./(1.+2.*(marge+4.e-6));
                        const auto dilater=[&](P p){return P{p.x*e,p.y*e,p.z*e};};
                        return volume_obstacle::coupe(Forme::boite,dilater(a),dilater(b));
                    };
                    const auto dedans=[&](P p){return volume_obstacle::coupe(*forme,p,p);};
                    const auto mobile=brique_mobile::rechercher(o,m,centre,{a.X,a.Y,z0},{b.X,b.Y,z1},
                        temps0,temps1,lo,hi,false,enveloppe,dedans);
                    if(mobile.contact||(stricte&&mobile.bordIncertain))return false;
                }else for(double f:{lo,std::lerp(lo,hi,.25),(lo+hi)*.5,std::lerp(lo,hi,.75),hi}){
                    const auto p=versLocal(f);
                    if(volume_obstacle::coupe(*forme,p,p))return false;
                }
                continue;
            }
            if(!coupe(z,z+o.Depth,lo,hi)||hi-lo<eps)continue;
            for(double f:{lo,std::lerp(lo,hi,.25),(lo+hi)*.5,std::lerp(lo,hi,.75),hi})
                if(FRicocheyLevelPack::ObstacleContainsBall(o,a+(b-a)*f,instant(f),m,0.f))return false;
        }
    }
    return true;
}

void Partie::pas(const FRicocheyInputFrame& entree)
{
    PorteTouchee = ObstacleTouche = -1;
    Simulation.ClearEvents();
    ContactsVisuels.Reset();
    if (perdu() || Victoire || !LevelPack.IsValidIndex(CurrentStageIndex)) return;
#ifdef RICOCHEY_ESSAI
    if (Essai) { pasEssai(entree); return; }
#endif
    auto commandes = entree;
    commandes.bGodMode = false;
#ifdef RICOCHEY_TRIP
    const bool abriAvant=Trip.actif&&Trip.abri;
    if(Trip.actif)avantPasTrip(commandes);
#endif
    if(chocCoque()>.08f)commandes.bBoost=false;
    if(avanceSuspendue()){
        // Plateau d'adresse : on continue de renvoyer la bille, mais la
        // raquette ne peut pas dépasser les cibles encore fermées.
        commandes.bBoost=commandes.bAdvance=false;
    }
    commandes.bAdvance |= commandes.bBoost;

    // Le même niveau de zoom pour une même séquence, quelle que soit la
    // cadence de la vue. Le lissage du champ de vision reste purement visuel.
    const float cible = commandes.bBoost ? 1.0f : 0.0f;
    Boost += (cible - Boost) * (commandes.bBoost ? 6.0f : 3.2f) / 120.0f;
    const auto avant = etat();
    if(ancreVoyage(2)&&!ChargeExpiree&&!Simulation.IsPowerUpTaken(0)&&
       etat().Travel>stage().PowerUps[0].Z+200.f){
        // L'option reste à l'entrée du secteur : pas de collecte invisible
        // après l'avoir dépassée. L'essaim n'a pas d'autre bonus ni d'aimants.
        ChargeExpiree=true;
        Simulation.SetStagePayload({},{});
    }
    if(!PoseForcee){
        const auto route=navigation(avant.Travel,avant.Travel+14.0,18.f,{},temps()+1.f/120.f);
        if(route.solide){
            commandes.TravelLimit=std::max(avant.Travel,route.libre);
            if(!avant.bBallStuck&&avant.Speed>=380.f&&commandes.TravelLimit-avant.Travel<avant.Speed/120.0&&chocCoque()<=.08f){
                ChocCoqueTick=avant.Tick+1;
                Boost=0;
            }
        }
        // Une bille collée ignore sa collision ordinaire : le vaisseau
        // reste donc immobile tout le pas, même en appuyant sur turbo.
        // On laisse l'impulsion de relance au moteur d'origine.
        if(bossvoyage::estBoss(stage())&&
           (OuvertureBossTick==0||avant.Tick-OuvertureBossTick<bossvoyage::dureeOuverture)){
            const double limite=std::max(avant.Travel,double(bossvoyage::butVol));
            if(commandes.TravelLimit<0||limite<commandes.TravelLimit)commandes.TravelLimit=limite;
        }
        if(avant.bBallStuck)commandes.TravelLimit=avant.Travel;
#ifdef RICOCHEY_TRIP
        bool retenu=false,vitreDevant=false; // arrêté devant une cloison ; sa vitre est devant l'ouverture
        double faceRetenue=0.;
        const bool reperes=Trip.actif&&!Trip.abri&&!trip::horsJeu(trip::courant());
        if(reperes){
            // Essai, deux règles aux cloisons (contrôle : rafales de renvois collé au mur, et
            // boule servie dans la matière qui n'en repartait plus) :
            // 1. tant que la boule est de son côté, on n'approche une cloison de plus près que
            //    kGardeCloison que si la vitre est devant l'ouverture ET si la boule est en train
            //    d'y passer elle aussi ; sinon il freine sans à-coup et s'arrête là. (La vitre
            //    seule ne suffisait pas : la boule tapait le mur juste à côté et revenait en
            //    rafale, et le trip montait sans vrai échange.)
            // 2. une ouverture se franchit d'un trait : tant que la vitre est dans l'épaisseur
            //    de la cloison, ou lancée dans les deux derniers mètres derrière la boule, il
            //    avance seul. Personne ne reste arrêté dans un mur, ni le nez dessus.
            const auto m=monde();
            const double demi=demiRaquette();
            // TRIP_GARDE=<cm> : essayer une autre distance sans recompiler.
            static const double garde=std::getenv("TRIP_GARDE")?std::atof(std::getenv("TRIP_GARDE")):double(jeutrip::kGardeCloison);
            const FVector2D xy{avant.Paddle.X*std::max(40.,m.X-demi),-avant.Paddle.Y*std::max(40.,m.Y-demi)};
            const double z=avant.Travel+1.;
            // Que devient l'échange s'il s'approche maintenant ? Les prochains pas de la boule, tels que
            // la simulation les fera (StepBallPhysics : dérive de côté, effet, rebonds aux parois, demi-tour
            // au fond), et les siens s'il avance. Vrai : la boule passe par l'ouverture, ou elle est déjà de
            // l'autre côté, et elle n'en revient pas avant qu'il ait traversé. Une boule qui le rattraperait à
            // un mètre du mur, ou dans l'ouverture, repartirait en rafale contre lui.
            const auto libre=[&](const FRicocheyGateData& g,double face,double dos){
                const auto& loi=Simulation.loisTrip();
                constexpr float dt=float(FRicocheySimulation::FixedDeltaSeconds);
                const float db=dt*loi.rythme;
                if(avant.bBallStuck||avant.bServiceDiffere||loi.rythme<=0.f)return false;
                const float amorti=std::pow(.965f,loi.rythme);
                FVector2D q=avant.Ball,v=avant.BallVelocity,effet=avant.BallSpin;
                double vue=avant.BallDepth,vz=avant.BallDepthVelocity,moi=avant.Travel,allure=avant.Speed;
                bool passee=avant.Travel+avant.BallDepth>face-BallRadius,rentre=false; // rentre : au retour, déjà dans l'ouverture
                for(int i=1;i<=420;++i){
                    allure=std::min(500.*loi.rythme,allure+1300.*dt);
                    v+=effet*db;effet*=amorti;
                    q+=v*float((.52+allure*.00022)*db);
                    if(std::abs(q.X)>.92f){q.X=FMath::Clamp(q.X,-.92f,.92f);v.X=-v.X;}
                    if(std::abs(q.Y)>.78f){q.Y=FMath::Clamp(q.Y,-.78f,.78f);v.Y=-v.Y;}
                    moi+=allure*dt;
                    if(moi>dos+BallRadius)return passee; // il a traversé
                    vue+=vz*db-allure*dt;
                    if(vue>=loi.fond){vue=loi.fond;vz=-std::abs(vz);}
                    const double z=moi+vue;
                    if(z>=face-BallRadius&&z<=dos+BallRadius){
                        const FVector2D b{q.X*std::max(40.,m.X-BallRadius),-q.Y*std::max(40.,m.Y-BallRadius)};
                        // Huit centimètres de prudence : elle doit passer franchement, pas en frôlant le bord.
                        const float quand=float((double(avant.Tick)+i)*FRicocheySimulation::FixedDeltaSeconds),large=BallRadius+(vz<0.?-8.f:8.f);
                        bool entre=false;
                        for(const auto& h:g.Holes)
                            entre|=FRicocheyLevelPack::OpeningAdmits(FRicocheyLevelPack::EffectiveOpening(h,quand,m),b,large);
                        if(!entre)
                            {if(!rentre)return passee;} // à l'aller, elle tape le mur ; au retour, elle reste derrière
                        else{passee=true;rentre=vz<0.;}
                        if(vz<0.&&vue<=0.)return false; // elle le rattrape dans l'ouverture : elle taperait ses bords
                    }else if(vz<0.&&z<face-BallRadius)return false; // elle revient de ce côté-ci avant qu'il soit passé
                }
                return passee;
            };
            double sortie=-1.,arret=-1.; // fin de l'épaisseur où il se trouve ; point d'arrêt le plus proche
            bool freiner=false;
            for(const auto& [niveau,origine]:{std::pair{&stage(),0.},std::pair{suivant(),double(stage().Span)}}){
                if(!niveau)continue;
                for(const auto& g:niveau->Gates){
                    if(g.bBreakable&&g.Holes.IsEmpty())continue;
                    const double face=origine+g.Z,dos=face+std::clamp(g.Thickness,40.f,700.f);
                    if(z>dos+BallRadius+2.||face-garde>avant.Travel+160.)continue;
                    if(z>face-BallRadius-2.){sortie=std::max(sortie,dos+BallRadius+4.);continue;}
                    // La boule est passée de l'autre côté : il peut la suivre, sinon elle
                    // rebondirait longtemps derrière la cloison sans revenir. Si elle revient déjà par
                    // l'ouverture, il l'attend, tant qu'il peut encore s'arrêter à deux mètres du mur.
                    const bool derriere=!avant.bBallStuck&&!avant.bServiceDiffere&&avant.Travel+avant.BallDepth>face-BallRadius;
                    const bool engage=derriere&&face-avant.Travel-double(avant.Speed)*avant.Speed/2600.<200.;
                    if(engage&&avant.Speed>5.f){sortie=std::max(sortie,dos+BallRadius+4.);continue;}
                    if(engage||(derriere&&libre(g,face,dos)))continue;
                    bool devant=false;
                    for(const auto& h:g.Holes)
                        devant|=FRicocheyLevelPack::OpeningAdmits(FRicocheyLevelPack::EffectiveOpening(h,temps(),m),xy,BallRadius);
                    if(devant&&libre(g,face,dos))continue;
                    const double ici=std::max(avant.Travel,face-garde);
                    if(arret<0||ici<arret){arret=ici;faceRetenue=face;vitreDevant=devant;}
                }
            }
            if(sortie>=0){
                // Dans l'épaisseur d'une cloison : il la traverse, quoi que demande la suivante
                // (deux cloisons proches l'arrêtaient dans la première, où aucune boule ne peut être servie).
                if(!avant.bBallStuck){
                    Simulation.loisTrip().croisiere=500.f*Simulation.loisTrip().rythme;
                    if(commandes.TravelLimit>=0)commandes.TravelLimit=std::max(commandes.TravelLimit,sortie);
                }
            }else if(arret>=0){
                // Arrêté là, il doit comprendre ce qu'il attend : le bord de l'ouverture le dit (jeutrip::reperer).
                retenu=arret-avant.Travel<40.;
                if(arret-avant.Travel<double(avant.Speed)*avant.Speed/2600.+double(avant.Speed)/60.+1.)freiner=true;
                if(commandes.TravelLimit<0||arret<commandes.TravelLimit)commandes.TravelLimit=arret;
            }
            if(freiner)commandes.bAdvance=false;
        }
        jeutrip::reperer(Trip,reperes,retenu,vitreDevant,float(faceRetenue),float(avant.Travel),float(FRicocheySimulation::FixedDeltaSeconds));
#endif
    }
    if(!PoseForcee){
        commandes.ContexteRaquette=this;
        commandes.ContactRaquette=[](const void* ctx,FVector2D a,double z0,FVector2D b,double z1){
            return static_cast<const Partie*>(ctx)->champLibre(a,z0,b,z1);
        };
    }
    if(!PoseForcee)commandes.SortieSphereLibre=[](const void* ctx,FVector2D q,double z){
        const auto& p=*static_cast<const Partie*>(ctx);
        const auto m=p.monde();
        const FVector2D xy{q.X*std::max(40.,m.X-BallRadius),-q.Y*std::max(40.,m.Y-BallRadius)};
        for(const auto& [niveau,origine]:{std::pair{&p.stage(),0.},std::pair{p.suivant(),double(p.stage().Span)}}){
            if(!niveau)continue;
            for(const auto& g:niveau->Gates){
                if(g.bBreakable&&g.Holes.IsEmpty())continue;
                const double devant=origine+g.Z,derriere=devant+std::clamp(g.Thickness,40.f,700.f);
                const double distance=std::max({devant-z,z-derriere,0.});
                if(distance>=BallRadius)continue;
                const float section=float(std::sqrt(BallRadius*BallRadius-distance*distance));
                bool libre=false;
                for(const auto& h:g.Holes)
                    libre|=FRicocheyLevelPack::OpeningAdmits(
                        FRicocheyLevelPack::EffectiveOpening(h,p.temps(),m),xy,section);
                if(!libre)return false;
            }
        }
        return true;
    };
#ifdef RICOCHEY_VOYAGE_VIRAGE
    if(!PoseForcee&&voyageLong())commandes.ServiceHorsObstacle=[](const void* ctx,FVector2D q,double z){
        // Le centre peut être à l'air libre alors que la bille touche
        // encore un obstacle mobile. Réutiliser la même enveloppe qu'en
        // vol au tick du service. Aucun changement des vrais renvois.
        const auto& p=*static_cast<const Partie*>(ctx);
        const auto m=p.monde();
        const FVector2D xy{q.X*std::max(40.,m.X-BallRadius),-q.Y*std::max(40.,m.Y-BallRadius)};
        for(const auto& [niveau,origine]:{std::pair{&p.stage(),0.},std::pair{p.suivant(),double(p.stage().Span)}}){
            if(!niveau)continue;
            for(int i=0;i<niveau->Obstacles.Num();++i){
                const auto& o=niveau->Obstacles[i];
                if(o.Mode!="move_ab"||p.casse(i,origine!=0.))continue;
                const double face=origine+o.Z,dos=face+std::clamp(o.Depth,10.f,700.f);
                if(z>face-BallRadius&&z<dos+BallRadius&&p.BallHitsObstacle(o,xy,p.temps(),m))return false;
            }
        }
        return true;
    };
#endif
    if(!PoseForcee&&(avant.bBallStuck||avant.GlueArmTime>0.f)){
        commandes.ContactBilleCollee=[](const void* ctx,FVector2D a,double z0,FVector2D& b,double z1){
            const auto& p=*static_cast<const Partie*>(ctx);
            if(p.champLibre(a,z0,b,z1,true))return true;
            b=a;
            // Une caisse peut avancer sur le point retenu. Accompagner son
            // déplacement seulement si la seconde corde est elle-même libre.
            // La raquette reste sous le contrôle du joueur et le tir attend.
            FVector2D delta{};
            if(!p.champLibre(a,z0,a,z1,true,0.,1.,false,&delta)&&delta.Size()>0.){
                const auto m=p.monde();
                const double x=std::max(40.,m.X-BallRadius),y=std::max(40.,m.Y-BallRadius);
                const auto repli=a+FVector2D(delta.X/x,-delta.Y/y);
                const FVector2D limite{std::clamp(repli.X,-.92,.92),std::clamp(repli.Y,-.78,.78)};
                const auto possible=[&](FVector2D q){
                    return std::abs(q.X)<=.92&&std::abs(q.Y)<=.78&&p.champLibre(a,z0,q,z1,true);
                };
                if(possible(limite))b=limite;
                else if(!(limite==repli)){
                    // La face oblique pousse contre la paroi. Chercher un
                    // glissement court le long de celle-ci, en vérifiant
                    // chaque trajet entier. Ne jamais téléporter au-delà.
                    const FVector2D tangent=limite.X!=repli.X?FVector2D(0.,1./y):FVector2D(1./x,0.);
                    const double maximum=std::min(BallRadius*.25,6.*delta.Size());
                    for(int i=1;i<=4;++i){
                        const auto d=tangent*(maximum*i/4.);
                        if(possible(limite+d)){b=limite+d;break;}
                        if(possible(limite-d)){b=limite-d;break;}
                    }
                }
            }
            return false;
        };
    }
    // À bout portant, l'arrêt de la sphère peut précéder le débouché du
    // vaisseau ce pas-ci. Laisser sa place au renvoi avant de valider le pas ;
    // le contact et son événement sont toujours résolus par le parcours normal.
    if(!PoseForcee&&!avant.bServiceDiffere&&!avant.bBallStuck&&
       avant.BallDepthVelocity>0.f && avant.BallDepth<14.f){
        const auto m=monde();
        const double debut=avant.Travel+avant.BallDepth;
        std::optional<FRicocheySimulationState> projet;
        for(const auto& [niveau,origine]:{std::pair{&stage(),0.},std::pair{suivant(),double(stage().Span)}}){
            if(!niveau)continue;
            const auto& masques=origine==0.?GateTraversalStates:Apercu.Portes;
            for(int j=0;j<niveau->Gates.Num();++j){
                const auto& g=niveau->Gates[j];
                if(!masques.IsValidIndex(j)||(masques[j]&GateLocationMask)!=GateBefore)continue;
                const double face=origine+g.Z, contact=face-BallRadius, arret=contact-.5;
                if(debut>=contact||arret<avant.Travel||arret>avant.Travel+14.)continue;
                if(!projet){
                    auto copie=Simulation;
                    copie.StepFixed(commandes);
                    projet=copie.GetState();
                }
                const auto& v=*projet;
                if(v.bBallStuck||v.bServiceDiffere||v.Travel<=arret||v.Travel+v.BallDepth<contact)continue;
                const auto alpha=std::clamp(((origine!=0.?contact:face)-debut)/(v.Travel+v.BallDepth-debut),0.,1.);
                const auto q=FMath::Lerp(avant.Ball,v.Ball,float(alpha));
                const FVector2D xy{q.X*std::max(40.,m.X-BallRadius),-q.Y*std::max(40.,m.Y-BallRadius)};
                const float t=float((double(avant.Tick)+alpha)*FRicocheySimulation::FixedDeltaSeconds);
                if(BallFitsOpening(g,xy,t,m))continue;
                const double limite=commandes.TravelLimit<0?arret:std::min(commandes.TravelLimit,arret);
                // Le pas raccourci doit encore atteindre la face et la vraie
                // ouverture doit rester opaque, sinon le frein serait fictif.
                auto copie=Simulation;
                auto test=commandes;test.TravelLimit=limite;
                copie.StepFixed(test);
                const auto& court=copie.GetState();
                const double zCourt=court.Travel+court.BallDepth;
                if(court.bServiceDiffere||court.bBallStuck||zCourt<contact)continue;
                const auto f=std::clamp(((origine!=0.?contact:face)-debut)/(zCourt-debut),0.,1.);
                const auto qc=FMath::Lerp(avant.Ball,court.Ball,float(f));
                const FVector2D xc{qc.X*std::max(40.,m.X-BallRadius),-qc.Y*std::max(40.,m.Y-BallRadius)};
                if(!BallFitsOpening(g,xc,float((double(avant.Tick)+f)*FRicocheySimulation::FixedDeltaSeconds),m))
                    commandes.TravelLimit=limite;
            }
        }
    }
#ifdef RICOCHEY_TRIP
    if(Trip.actif&&!Trip.abri&&!PoseForcee){
        const auto depart=etat();
        recalerTraverseesTrip();
        Simulation.StepFixed(commandes);
        bordsOuvertureTrip(depart);
    }else
#endif
    Simulation.StepFixed(commandes);
    // Instantané indispensable : résoudre un impact déplace la balle dans
    // la simulation alors que les autres contacts lisent encore la trajectoire.
    const auto apres = etat();
    if(ancreVoyage(3)&&!BalisesRangees){
        if(Simulation.IsPowerUpTaken(0)||Simulation.IsPowerUpTaken(1))
            PolariteVoyage=Simulation.IsPowerUpTaken(0)?-1:1;
        if(PolariteVoyage!=0||apres.Travel>1200.f){
            // Le défaut neutre reste accessible. Une seule balise par passage.
            BalisesRangees=true;
            Simulation.SetStagePayload({},{});
            if(PolariteVoyage){
                auto& observ=LevelPack.Stage(AncresVoyage[3]);
                observ.Gates[0].Holes[0].X=136.f*PolariteVoyage;
                // La voie se resserre après le choix mais garde la marge balle/coque.
                observ.Gates[0].Holes[0].Width=530.f;
                auto& suite=LevelPack.Stage(AncresVoyage[4]);
                suite.Gates[0].Holes[0].X=125.f*PolariteVoyage;
                suite.Theme.Hue=PolariteVoyage<0?.55f:.09f;
            }
        }
    }
    const int sectionAvant=CurrentStageIndex;
#ifdef RICOCHEY_TRIP
    if(abriAvant){
        // À l'abri, la boule n'est pas en vol : aucun rebond sur le décor.
        auto a=avant,b=apres;a.bServiceDiffere=b.bServiceDiffere=true;
        ProcessStageProgress(a,b);
    }else
#endif
    ProcessStageProgress(avant, apres);
    // Observer les vrais rebonds de la bille principale au dos d'un
    // sas validé, sans supposer que la porte de devant est ouverte.
    if(!SalleArcade && etat().Mode==ERicocheyRunMode::Infinite){
        const auto& e=etat();
        if(e.Travel>=PlanRetour || (e.Speed>0.f && RetoursBloques<2) ||
           e.bBallStuck || e.bServiceDiffere || e.Lives<avant.Lives || e.Volleys!=avant.Volleys)
            RetoursBloques=0;
        if(sectionAvant==CurrentStageIndex && e.Speed==0.f && GateTraversalStates.IsValidIndex(PorteTouchee) &&
           avant.BallDepthVelocity<0.f && e.BallDepthVelocity>0.f &&
           (GateTraversalStates[PorteTouchee]&(GateScoredMask|GateLocationMask))==(GateScoredMask|GateAfter)){
            const auto& g=stage().Gates[PorteTouchee];
            const double plan=double(g.Z)+std::clamp(g.Thickness,40.f,700.f)+BallRadius;
            // Réserver le geste aux retours presque axiaux. À l'échelle
            // de référence du pilote, la dérive en une seconde doit
            // rester sous le rayon. Un tir latéral peut se libérer seul.
            const double vx=e.BallVelocity.X*std::max(40.,DemiMonde.X-BallRadius);
            const double vy=e.BallVelocity.Y*std::max(40.,DemiMonde.Y-BallRadius);
            if(e.Travel>=plan-BallRadius && e.Travel<plan && vx*vx+vy*vy<BallRadius*BallRadius){
                RetoursBloques=(plan==PlanRetour)?std::min(RetoursBloques+1,2):1;
                PlanRetour=plan;
            }
        }
    }
    // Seulement au raccord : les prises après l'entrée ne peuvent pas à la
    // fois compter au score et réapparaître en rechargeant ce secteur.
    if(PointVoyageLoot&&(CurrentStageIndex!=sectionAvant||victoire())&&!perdu())
        PointVoyageLoot->reprise=sauvegardeVoyage();
    if(CurrentStageIndex==sectionAvant&&lootEnVol())collecterEnVol(avant,apres,collecteRaquette());
    if(cloisonbriques::presente(stage())){
        for(unsigned i=0;i<cloisonbriques::nbCapsules;++i)
            if(casse(cloisonbriques::dependance(stage(),int(i))))Simulation.DevoilerBonus(int(i));
    }
    if(bossvoyage::estBoss(stage())&&noyauxDetruits()>=bossvoyage::requis(stage())){
        if(!OuvertureBossTick)OuvertureBossTick=etat().Tick;
        bossvoyage::progression(LevelPack.Stage(CurrentStageIndex),noyauxDetruits(),
            float(etat().Tick-OuvertureBossTick)/bossvoyage::dureeOuverture,monde());
    }

    if(SalleArcade&&!SortieArcade&&ciblesArcade()==6){
        if(OuvertureArcade==0)OuvertureArcade=etat().Tick;
        // Le sas à deux vantaux s'écarte dans la vraie géométrie des portes.
        // La caméra reste en retrait jusqu'à la fin de son ouverture.
        const float t=std::clamp(float(etat().Tick-OuvertureArcade)/72.f,0.f,1.f);
        auto& portes=LevelPack.Stage(0).Gates[0].Holes;
        if(t>0.f){
            if(portes.IsEmpty()){FRicocheyHoleData passage;passage.Shape="rect";portes.Add(passage);}
            portes[0].Width=float(DemiMonde.X*2+4)*t*t*(3.f-2.f*t);
            portes[0].Height=2500.f;
        }
        SortieArcade=t>=1.f;
    }
#ifdef RICOCHEY_TRIP
    if(Trip.actif)apresPasTrip();
#endif
}

void Partie::collecterEnVol(const FRicocheySimulationState& avant,const FRicocheySimulationState& preCollision,bool autoriseRaquette){
    const auto& apres=etat();
    if(avant.Stage!=apres.Stage||
       avant.Lives!=apres.Lives)return;
    bool balleContinue=ContactsVisuels.IsEmpty()&&avant.ExtraBalls.Num()==apres.ExtraBalls.Num();
    // Aucun chord ne doit relier l'entrée et la sortie d'un rebond, ni
    // un service à la position précédente. L'essai omet ces pas ambigus.
    using E=ERicocheySimEvent;
    for(const auto& evt:evenements())switch(evt.Type){
        case E::PaddleCatch: case E::PaddleMiss: case E::WallBounce:
        case E::FarBounce: case E::Timeout: case E::GateHit:
        case E::ObstacleHit: case E::BumperHit: balleContinue=false;break;
        default: break;
    }
    const auto m=monde();
    auto xyz=[&](FVector2D q,double z){return lootvol::P{
        q.X*std::max(40.,m.X-BallRadius),-q.Y*std::max(40.,m.Y-BallRadius),z};};
    const auto& objets=stage().PowerUps;
    double contact=2.;int selection=-1;
    auto balayer=[&](FVector2D a,float za,FVector2D b,float zb){
        const auto debut=xyz(a,avant.Travel+za),fin=xyz(b,apres.Travel+zb);
        for(int i=0;i<objets.Num();++i){
            if(pris(i))continue;
            const auto& v=objets[i];
            if((apres.bServiceDiffere||apres.bBallStuck)&&v.Kind=="multi")continue;
            const double t=lootvol::premierContact(debut,fin,{v.X,v.Y,v.Z},BallRadius+lootvol::rayonObjet);
            if(t<contact){contact=t;selection=i;}
        }
    };
    if(balleContinue&&!avant.bBallStuck&&!preCollision.bBallStuck&&!avant.bServiceDiffere&&!preCollision.bServiceDiffere)
        balayer(avant.Ball,avant.BallDepth,apres.Ball,apres.BallDepth);
    if(balleContinue)for(int k=0;k<apres.ExtraBalls.Num();++k){
        const auto& a=avant.ExtraBalls[k]; const auto& b=apres.ExtraBalls[k];
        balayer(a.Ball,a.BallDepth,b.Ball,b.BallDepth);
    }
    [[maybe_unused]] bool parRaquette=false;
    // Un bloc réellement cassé durant ce pas ne donne pas une prise
    // rétroactive de l’autre côté. Un recul/cadrage dû à un impact ne
    // fournit pas non plus une corde de déplacement de raquette valide.
    bool casseCePas=false;
    for(const auto& hit:ContactsVisuels)casseCePas|=hit.genre==ContactVisuel::Casse;
    if(autoriseRaquette&&!casseCePas&&preCollision.Travel==apres.Travel&&
       avant.PaddleBonusScale==apres.PaddleBonusScale){
        using lootvol::P;
        const double demi=demiRaquette();
        const double epaisseur=FRicocheyOriginalArtSpec::PaddleDepth;
        const P cadre{demi,demi,epaisseur*.5};
        auto centre=[&](FVector2D pad,double z){
            return P{pad.X*std::max(40.,m.X-demi),-pad.Y*std::max(40.,m.Y-demi),z+epaisseur};
        };
        auto normaliser=[&](P p){
            return FVector2D{p.x/std::max(40.,m.X-BallRadius),-p.y/std::max(40.,m.Y-BallRadius)};
        };
        const auto depuis=centre(avant.Paddle,avant.Travel),vers=centre(apres.Paddle,apres.Travel);
        for(int i=0;i<objets.Num();++i){
            if(pris(i))continue;
            const auto& v=objets[i];
            if((apres.bServiceDiffere||apres.bBallStuck)&&v.Kind=="multi")continue;
            const P cible{v.X,v.Y,v.Z};
            const double t=lootvol::contactRaquette(depuis,vers,cible,cadre);
            // En cas d'égalité, garder l'ordre historique (bille, puis
            // suivant l'index). Une seule application des effets/points.
            if(!(t<contact))continue;
            const auto cc=lootvol::position(depuis,vers,t);
            const auto contactPad=lootvol::proche(cc,cible,cadre);
            const P departPad{depuis.x+contactPad.x-cc.x,depuis.y+contactPad.y-cc.y,depuis.z+contactPad.z-cc.z};
            if(!champLibre(normaliser(departPad),departPad.z,normaliser(contactPad),contactPad.z,true,0.,t,true)||
               !champLibre(normaliser(contactPad),contactPad.z,normaliser(cible),cible.z,true,t,t,true))continue;
            contact=t;selection=i;parRaquette=true;
        }
    }
    if(selection>=0){
        Simulation.RamasserBille(selection);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        // Le journal n'annonce rien avant la confirmation du moteur.
        if(JournalPresentationQA&&pris(selection)&&std::getenv("RICOCHEY_QA_JOURNAL_LOOT")){
            const auto& item=objets[selection];
            std::printf("DÉMO CAPSULE : t%lld, secteur %d, %s %s, XYZ %.3f %.3f %.3f, contact %.5f source=%s.\n",
                        static_cast<long long>(etat().Tick),etat().Stage+1,item.Id.c_str(),item.Kind.c_str(),
                        item.X,item.Y,item.Z,contact,parRaquette?"raquette":"bille");
        }
#endif
    }
}

void Partie::AdvanceStage()
{
    const int prochain = prochaineSection();
    if (prochain < 0)
    {
        Simulation.RegisterRunWin();
        Victoire = true;
        return;
    }
    if(ancreVoyage(2))ChargePriseArchive=Simulation.IsPowerUpTaken(0);
    // Chaque sas de boss démarre fermé et doit retenir le vaisseau
    // avant sa rangée de cibles. Le tick du boss précédent ne l'arme pas.
    OuvertureBossTick=0;
    // Les contacts déjà résolus dans le volume d’aperçu font partie
    // de la même section physique, même si les coordonnées basculent ici.
    auto passage=std::move(Apercu);
    const bool raccordVerifie=passage.indice==indiceSuivant();
    double avance=0.;
#ifdef RICOCHEY_VOYAGE_VIRAGE
    // Le pas a déjà déplacé le vaisseau et les billes au-delà du raccord.
    // Conserver cette fraction de pas dans le nouveau repère du Voyage.
    if(voyageLong()){
        avance=std::max(0.,etat().Travel-double(stage().Span));
        if(debutVirageVoyage()>0.)Simulation.raccorderVitesseVirage(CurrentStageIndex==0);
    }
#endif
#ifdef RICOCHEY_TRIP
    const float spanQuitte=stage().Span;
    if(Trip.actif)avance=std::max(0.,etat().Travel-double(spanQuitte));
#endif
    CurrentStageIndex = prochain;
#ifdef RICOCHEY_TRIP
    if(Trip.actif){
        // Même roulement à deux places que l'Infini. Le vol garde sa fraction de pas.
        ++PositionInfini;
        Simulation.AdvanceToStage(int(std::min<uint64>(PositionInfini,1000000000)),avance);
        const auto phase=trip::courant().phase;
        LevelPack.Stage(1-CurrentStageIndex)=sectionTrip(PositionInfini+1,
            phase==trip::Phase::Envol||phase==trip::Phase::Fin);
        decalerTrip(spanQuitte);
    }else
#endif
    if(etat().Mode==ERicocheyRunMode::Infinite){
        ++PositionInfini;
        Simulation.AdvanceToStage(int(std::min<uint64>(PositionInfini,1000000000)));
        auto& futur=LevelPack.Stage(1-CurrentStageIndex);
        futur=infini::secteur(PositionInfini+1,GraineInfini);
        if(Presentation90&&((PositionInfini+1)%2u==0u))futur.Theme.BaieSpatiale=true;
        if(LootEnVol){
            if(VitrineDemoLoot)lootvol::placer(futur,GraineInfini,PositionInfini+1);
            else lootvol::placerInfini(futur,GraineInfini,PositionInfini+1);
        }
        if(VitrineDemoLoot)vitrinedemo::ajouter(futur,int(PositionInfini+1),LargeurVitrine);
    }else Simulation.AdvanceToStage(CurrentStageIndex,avance);
    // Les indices d'impact du pas précédent n'ont pas de sens dans la section suivante.
    PorteTouchee = ObstacleTouche = -1;
    PoseForcee=false;
    ResetGateTraversalState();
    if(raccordVerifie&&passage.Portes.Num()==GateTraversalStates.Num()&&
       passage.Obstacles.Num()==ObstacleTraversalStates.Num()){
        GateTraversalStates=std::move(passage.Portes);
        ObstacleTraversalStates=std::move(passage.Obstacles);
        ObstacleHitPoints=std::move(passage.Vies);
        ObstacleBrokenStates=std::move(passage.Casses);
    }
}

#if defined(RICOCHEY_QA) && RICOCHEY_QA
bool Partie::validationSasQA(int i,bool apercu) const
{
    const auto& portes=apercu?Apercu.Portes:GateTraversalStates;
    return portes.IsValidIndex(i)&&(portes[i]&GateScoredMask);
}
#endif

void Partie::preparerApercu(bool conserver)
{
    const auto* prochain=suivant();
    if(!prochain){Apercu={};return;}
    conserver=conserver&&Apercu.indice==indiceSuivant()&&
        Apercu.Portes.Num()==prochain->Gates.Num()&&Apercu.Obstacles.Num()==prochain->Obstacles.Num();
    if(!conserver){
        Apercu={};
        Apercu.indice=indiceSuivant();
        Apercu.Portes.Init(0,prochain->Gates.Num());
        Apercu.Obstacles.Init(0,prochain->Obstacles.Num());
        Apercu.Casses.Init(false,prochain->Obstacles.Num());
        for(const auto& o:prochain->Obstacles)
            Apercu.Vies.Add(o.bBreakable?std::max(1,o.HitPoints):0);
    }
    const auto& e=etat();
    const double z=e.Travel+e.BallDepth;
    const bool forward=e.Speed+e.BallDepthVelocity>=0.;
    const double base=stage().Span;
    const auto suivantEtat=[&](double a,double b){
        return z<a-BallRadius?GateBefore:z>b+BallRadius?GateAfter:forward?GateInsideForward:GateInsideReverse;
    };
    for(int i=0;i<prochain->Gates.Num();++i){
        const auto& g=prochain->Gates[i];
        const auto a=base+g.Z;
        const auto ancien=Apercu.Portes[i]&GateScoredMask;
        Apercu.Portes[i]=ancien|suivantEtat(a,a+std::clamp(g.Thickness,40.f,700.f));
    }
    for(int i=0;i<prochain->Obstacles.Num();++i){
        const auto& o=prochain->Obstacles[i];
        const auto a=base+o.Z;
        Apercu.Obstacles[i]=suivantEtat(a,a+std::clamp(o.Depth,10.f,700.f));
    }
}

#ifdef RICOCHEY_VOYAGE_VIRAGE
#include "VirageVoyage.hpp"
double Partie::debutVirageVoyage() const{
    if(!voyageLong()||CurrentStageIndex>1||!LevelPack.IsValidIndex(1))return 0.;
    const auto& s=LevelPack.Stage(1);
    if(s.Gates.Num()!=4||s.Gates[1].Id!="l01_g01"||s.Gates[2].Id!="l01_g02"||
       s.Magnets.Num()!=0)return 0.;
    const double dos=s.Gates[1].Z+std::clamp(s.Gates[1].Thickness,40.f,700.f);
    const double face=s.Gates[2].Z;
    if(face-dos<viragevoyage::longueur+360.)return 0.;
    for(const auto& o:s.Obstacles)if(o.Z+o.Depth>dos&&o.Z<face)return 0.;
    // La section d'entrée affiche déjà le premier épisode dans son aperçu.
    return (CurrentStageIndex==0?double(stage().Span):0.)+(dos+face-viragevoyage::longueur)*.5;
}
#endif

void Partie::ResetGateTraversalState()
{
    RetoursBloques=0;
    PlanRetour=0.;
#ifdef RICOCHEY_VOYAGE_VIRAGE
    Simulation.virageVoyage(CurrentStageIndex==1?debutVirageVoyage():0.);
#endif
    if (!LevelPack.IsValidIndex(CurrentStageIndex))
    {
        GateTraversalStates.Reset();
        ObstacleTraversalStates.Reset();
        ObstacleHitPoints.Reset();
        ObstacleBrokenStates.Reset();
        Apercu={};
        return;
    }
    const FRicocheyStageData& Stage = LevelPack.Stage(CurrentStageIndex);
    const FRicocheySimulationState& State = Simulation.GetState();
    const double AbsoluteDepth = State.Travel + State.BallDepth;
    const bool bMovingForward = State.Speed + State.BallDepthVelocity >= 0.0f;

    // Injection du contenu actif du stage dans la simulation : bonus
    // ramassables et aimants qui dévient la balle.
    TArray<FRicocheySimPowerUp> SimPowerUps;
    SimPowerUps.Reserve(Stage.PowerUps.Num());
    for (const FRicocheyPowerUpData& Item : Stage.PowerUps)
    {
        FRicocheySimPowerUp PowerUp;
        PowerUp.X = Item.X;
        PowerUp.Y = Item.Y;
        PowerUp.Z = Item.Z;
        PowerUp.bMasque=cloisonbriques::dependance(Stage,SimPowerUps.Num())>=0;
        PowerUp.Kind = Item.Kind.Equals(TEXT("life"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Life
            : Item.Kind.Equals(TEXT("bigger"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Bigger
            : Item.Kind.Equals(TEXT("smaller"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Smaller
            : Item.Kind.Equals(TEXT("x2"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::X2
            : Item.Kind.Equals(TEXT("shield"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Shield
            : Item.Kind.Equals(TEXT("fog"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Fog
            : Item.Kind.Equals(TEXT("glue"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Glue
            : Item.Kind.Equals(TEXT("realite-rouge"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::RealiteRouge
            : Item.Kind.Equals(TEXT("realite-bleue"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::RealiteBleue
            : Item.Kind.Equals(TEXT("ganja"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Ganja
            : Item.Kind.Equals(TEXT("slow"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Slow
            : Item.Kind.Equals(TEXT("fast"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Fast
            : Item.Kind.Equals(TEXT("pierce"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Pierce
            : Item.Kind.Equals(TEXT("multi"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Multi
            : Item.Kind.Equals(TEXT("twin"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Twin
            : ERicocheyPowerUpKind::Other;
        SimPowerUps.Add(PowerUp);
    }
    TArray<FRicocheySimMagnet> SimMagnets;
    SimMagnets.Reserve(Stage.Magnets.Num());
    for (const FRicocheyMagnetData& Item : Stage.Magnets)
    {
        FRicocheySimMagnet Magnet;
        Magnet.X = Item.X;
        Magnet.Y = Item.Y;
        Magnet.Z = Item.Z;
        Magnet.Side = -1; // aimants d'atelier : attraction vers leur point
        Magnet.Reach = FMath::Max(40.0f, Item.Reach);
        Magnet.Strength = Item.Strength;
        SimMagnets.Add(Magnet);
    }
    Simulation.SetRamassageBille(lootEnVol());
    Simulation.SetStagePayload(SimPowerUps, SimMagnets);

    GateTraversalStates.SetNumUninitialized(Stage.Gates.Num());
    for (int32 GateIndex = 0; GateIndex < Stage.Gates.Num(); ++GateIndex)
    {
        const FRicocheyGateData& Gate = Stage.Gates[GateIndex];
        const double FrontContact = Gate.Z - BallRadius;
        const double BackContact = Gate.Z + FMath::Clamp(Gate.Thickness, 40.0f, 700.0f) + BallRadius;
        if (AbsoluteDepth < FrontContact)
        {
            GateTraversalStates[GateIndex] = GateBefore;
        }
        else if (AbsoluteDepth > BackContact)
        {
            // A runtime/QA reset beyond a gate must neither collide with it nor
            // award its score retroactively.
            GateTraversalStates[GateIndex] = GateAfter | GateScoredMask;
        }
        else
        {
            GateTraversalStates[GateIndex] = bMovingForward ? GateInsideForward : GateInsideReverse;
        }
    }

    ObstacleTraversalStates.SetNumUninitialized(Stage.Obstacles.Num());
    ObstacleHitPoints.SetNumUninitialized(Stage.Obstacles.Num());
    ObstacleBrokenStates.Init(false, Stage.Obstacles.Num());
    for (int32 ObstacleIndex = 0; ObstacleIndex < Stage.Obstacles.Num(); ++ObstacleIndex)
    {
        const FRicocheyObstacleData& Obstacle = Stage.Obstacles[ObstacleIndex];
        const double FrontContact = Obstacle.Z - BallRadius;
        const double BackContact = Obstacle.Z
            + FMath::Clamp(Obstacle.Depth, 10.0f, 700.0f)
            + BallRadius;
        if (AbsoluteDepth < FrontContact)
        {
            ObstacleTraversalStates[ObstacleIndex] = GateBefore;
        }
        else if (AbsoluteDepth > BackContact)
        {
            ObstacleTraversalStates[ObstacleIndex] = GateAfter;
        }
        else
        {
            ObstacleTraversalStates[ObstacleIndex] = bMovingForward ? GateInsideForward : GateInsideReverse;
        }
        ObstacleHitPoints[ObstacleIndex] = Obstacle.bBreakable
            ? FMath::Max(1, Obstacle.HitPoints)
            : 0;
    }
    preparerApercu(false);
}

void Partie::ProcessStageProgress(
    const FRicocheySimulationState& Previous,
    const FRicocheySimulationState& Current)
{
    if (!LevelPack.IsValidIndex(CurrentStageIndex))
    {
        return;
    }
    const FRicocheyStageData& Stage = LevelPack.Stage(CurrentStageIndex);
    if (GateTraversalStates.Num() != Stage.Gates.Num()
        || ObstacleTraversalStates.Num() != Stage.Obstacles.Num()
        || ObstacleHitPoints.Num() != Stage.Obstacles.Num()
        || ObstacleBrokenStates.Num() != Stage.Obstacles.Num())
    {
        ResetGateTraversalState();
    }
    if(Current.bBallStuck!=Previous.bBallStuck||
       (Previous.bServiceDiffere&&!Current.bServiceDiffere)){
        // La prise/relance et un service sûr déplacent l'origine de
        // traversée, pas le contenu du secteur (bonus, dégâts et score).
        preparerApercu(true);
        const double z=Current.Travel+Current.BallDepth;
        const bool enAvant=Current.Speed+Current.BallDepthVelocity>=0.;
        const auto depuis=[&](double face,double fond){
            if(z<face-BallRadius)return GateBefore;
            if(z>fond+BallRadius)return GateAfter;
            return enAvant?GateInsideForward:GateInsideReverse;
        };
        for(int i=0;i<Stage.Gates.Num();++i){
            const auto& g=Stage.Gates[i];
            GateTraversalStates[i]=(GateTraversalStates[i]&GateScoredMask)|
                depuis(g.Z,g.Z+std::clamp(g.Thickness,40.f,700.f));
        }
        for(int i=0;i<Stage.Obstacles.Num();++i){
            const auto& o=Stage.Obstacles[i];
            ObstacleTraversalStates[i]=depuis(o.Z,o.Z+std::clamp(o.Depth,10.f,700.f));
        }
    }
    const bool bBallCollisions = !Current.bBallStuck && !Previous.bBallStuck
        && !Current.bServiceDiffere && !Previous.bServiceDiffere;
    const double PreviousAbsoluteDepth = Previous.Travel + Previous.BallDepth;
    const double CurrentAbsoluteDepth = Current.Travel + Current.BallDepth;
    const double DepthDelta = CurrentAbsoluteDepth - PreviousAbsoluteDepth;
    const FVector2D WorldHalf = monde();
    bool bResolvedHit = false;
    if (bBallCollisions && FMath::Abs(DepthDelta) > UE_DOUBLE_SMALL_NUMBER)
    {
        const bool bForward = DepthDelta > 0.0;
        auto Crosses = [PreviousAbsoluteDepth, CurrentAbsoluteDepth, bForward](const double Plane)
        {
            return bForward
                ? PreviousAbsoluteDepth < Plane && CurrentAbsoluteDepth >= Plane
                : PreviousAbsoluteDepth > Plane && CurrentAbsoluteDepth <= Plane;
        };
        const auto traiter=[&](const FRicocheyStageData& Section,double Offset,auto& portes,auto& obstacles,
            auto& vies,auto& casses){
            for (int32 GateIndex = 0; GateIndex < Section.Gates.Num() && !bResolvedHit; ++GateIndex)
            {
                uint8& Traversal = portes[GateIndex];
                const FRicocheyGateData& Gate = Section.Gates[GateIndex];
                const double Front = Offset+Gate.Z;
                const double Back = Front + FMath::Clamp(Gate.Thickness, 40.0f, 700.0f);
                auto Location = [&Traversal]()
                {
                    return Traversal & GateLocationMask;
                };
                auto SetLocation = [&Traversal](const uint8 NewLocation)
                {
                    Traversal = (Traversal & GateScoredMask) | NewLocation;
                };
                auto RegisterPassOnce = [&Traversal, this]()
                {
                    if ((Traversal & GateScoredMask) == 0)
                    {
                        Simulation.RegisterGatePass();
                        Traversal |= GateScoredMask;
                    }
                };

                // Restaurer la traversée si la sphère démarre dans l'épaisseur du mur.
                // Une balle au plan de la raquette doit pouvoir repartir librement.
                const bool bBallClearOfPaddle = Current.BallDepth > BallRadius;
                if (Location() == GateBefore
                    && bBallClearOfPaddle
                    && PreviousAbsoluteDepth >= Front - BallRadius
                    && PreviousAbsoluteDepth <= Back + BallRadius)
                {
                    SetLocation(bForward ? GateInsideForward : GateInsideReverse);
                }
                if (Location() == GateAfter && bForward)
                {
                    continue;
                }
                if (Location() == GateBefore && !bForward)
                {
                    continue;
                }
                auto OpeningPassesAt = [&](const double Plane)
                {
                    const double RawAlpha = (Plane - PreviousAbsoluteDepth) / DepthDelta;
                    const double Alpha = FMath::Clamp(RawAlpha, 0.0, 1.0);
                    const FVector2D BallAtPlane = FMath::Lerp(Previous.Ball, Current.Ball, static_cast<float>(Alpha));
                    // Simulation Y is up, while authored level Y is down.
                    const FVector2D EvaluatedImpactPoint = FVector2D(
                        BallAtPlane.X * FMath::Max(40.0f, WorldHalf.X - BallRadius),
                        -BallAtPlane.Y * FMath::Max(40.0f, WorldHalf.Y - BallRadius));
                    const float ImpactTime = static_cast<float>(
                        (static_cast<double>(Previous.Tick) + Alpha) * FRicocheySimulation::FixedDeltaSeconds);
                    return BallFitsOpening(Gate, EvaluatedImpactPoint, ImpactTime, WorldHalf);
                };
                auto ResolveHit = [&](const double ContactDepth, const bool bReflectForward)
                {
                    Simulation.ResolveGateLongitudinalHit(ContactDepth, bReflectForward);
                    Simulation.RegisterGateHit(false);
                    if(Offset==0.)PorteTouchee = GateIndex;
                    const double alpha=FMath::Clamp((ContactDepth-PreviousAbsoluteDepth)/DepthDelta,0.0,1.0);
                    const double surface=std::clamp(ContactDepth+(bReflectForward?-BallRadius-.5:BallRadius+.5),Front,Back);
                    ContactsVisuels.Add(ancrer({ContactVisuel::Porte,
                        FMath::Lerp(Previous.Ball,Current.Ball,float(alpha)),ContactDepth,surface},
                        Section,Offset,Current.Stage+(Offset!=0.),WorldHalf,&Gate,false,GateIndex));
                    bResolvedHit = true;
                };

                if (bForward)
                {
                    if (Location() == GateBefore && Crosses(Front - BallRadius))
                    {
                        if (OpeningPassesAt(Offset!=0.?Front-BallRadius:Front))
                        {
                            SetLocation(GateInsideForward);
                        }
                        else
                        {
                            ResolveHit(Front - BallRadius - 0.5, false);
                            continue;
                        }
                    }
                    if ((Location() == GateInsideForward || Location() == GateInsideReverse)
                        && Crosses(Back - BallRadius))
                    {
                        if (!OpeningPassesAt(Back))
                        {
                            ResolveHit(Back - BallRadius - 0.5, false);
                        }
                    }
                    if ((Location() == GateInsideForward || Location() == GateInsideReverse)
                        && Crosses(Back + BallRadius))
                    {
                        RegisterPassOnce();
                        SetLocation(GateAfter);
                    }
                }
                else
                {
                    if (Location() == GateAfter && Crosses(Back + BallRadius))
                    {
                        if (OpeningPassesAt(Offset!=0.?Back+BallRadius:Back))
                        {
                            SetLocation(GateInsideReverse);
                        }
                        else
                        {
                            ResolveHit(Back + BallRadius + 0.5, true);
                            continue;
                        }
                    }
                    if ((Location() == GateInsideForward || Location() == GateInsideReverse)
                        && Crosses(Front + BallRadius))
                    {
                        if (!OpeningPassesAt(Front))
                        {
                            ResolveHit(Front + BallRadius + 0.5, true);
                        }
                    }
                    if ((Location() == GateInsideForward || Location() == GateInsideReverse)
                        && Crosses(Front - BallRadius))
                    {
                        SetLocation(GateBefore);
                    }
                }

                // Keep testing while the complete sphere is inside a thick slab.
                // Dynamic doors may close around it and shaped tunnels have real
                // lateral walls in the render geometry.
                if (!bResolvedHit
                    && bBallClearOfPaddle
                    && (Location() == GateInsideForward || Location() == GateInsideReverse)
                    && CurrentAbsoluteDepth > Front - BallRadius
                    && CurrentAbsoluteDepth < Back + BallRadius)
                {
                    const FVector2D CurrentPoint(
                        Current.Ball.X * FMath::Max(40.0f, WorldHalf.X - BallRadius),
                        -Current.Ball.Y * FMath::Max(40.0f, WorldHalf.Y - BallRadius));
                    const float CurrentTime = static_cast<float>(
                        Current.Tick * FRicocheySimulation::FixedDeltaSeconds);
                    if (!BallFitsOpening(Gate, CurrentPoint, CurrentTime, WorldHalf))
                    {
                        const bool bEnteredFromBack = Location() == GateInsideReverse;
                        ResolveHit(
                            bEnteredFromBack ? Back + BallRadius + 0.5 : Front - BallRadius - 0.5,
                            bEnteredFromBack);
                    }
                }
            }

            for (int32 ObstacleIndex = 0;
                ObstacleIndex < Section.Obstacles.Num() && !bResolvedHit;
                ++ObstacleIndex)
            {
                if (casses[ObstacleIndex])
                {
                    continue;
                }
                uint8& Traversal = obstacles[ObstacleIndex];
                const FRicocheyObstacleData& Obstacle = Section.Obstacles[ObstacleIndex];
                const double Front = Offset+Obstacle.Z;
                const double Back = Front + FMath::Clamp(Obstacle.Depth, 10.0f, 700.0f);
                auto Location = [&Traversal]()
                {
                    return Traversal & GateLocationMask;
                };
                auto SetLocation = [&Traversal](const uint8 NewLocation)
                {
                    Traversal = NewLocation;
                };
                // Même protection que pour les portes au contact de la raquette.
                const bool bBallClearOfPaddle = Current.BallDepth > BallRadius;
                if (Location() == GateBefore
                    && bBallClearOfPaddle
                    && PreviousAbsoluteDepth >= Front - BallRadius
                    && PreviousAbsoluteDepth <= Back + BallRadius)
                {
                    SetLocation(bForward ? GateInsideForward : GateInsideReverse);
                }
                if ((Location() == GateAfter && bForward) || (Location() == GateBefore && !bForward))
                {
                    continue;
                }

                auto ObstacleHitAt = [&](const double Plane)
                {
                    const double RawAlpha = (Plane - PreviousAbsoluteDepth) / DepthDelta;
                    const double Alpha = FMath::Clamp(RawAlpha, 0.0, 1.0);
                    const FVector2D BallAtPlane = FMath::Lerp(
                        Previous.Ball,
                        Current.Ball,
                        static_cast<float>(Alpha));
                    const FVector2D ImpactPoint(
                        BallAtPlane.X * FMath::Max(40.0f, WorldHalf.X - BallRadius),
                        -BallAtPlane.Y * FMath::Max(40.0f, WorldHalf.Y - BallRadius));
                    const float ImpactTime = static_cast<float>(
                        (static_cast<double>(Previous.Tick) + Alpha)
                        * FRicocheySimulation::FixedDeltaSeconds);
                    return BallHitsObstacle(Obstacle, ImpactPoint, ImpactTime, WorldHalf);
                };
                auto ResolveObstacleHit = [&](const double ContactDepth, const bool bReflectForward)
                {
                    if(Offset==0.)ObstacleTouche = ObstacleIndex;
                    const double surface=std::clamp(ContactDepth+(bReflectForward?-BallRadius-.5:BallRadius+.5),Front,Back);
                    const double alpha=FMath::Clamp((ContactDepth-PreviousAbsoluteDepth)/DepthDelta,0.0,1.0);
                    const ContactVisuel contact{ContactVisuel::Obstacle,
                        FMath::Lerp(Previous.Ball,Current.Ball,float(alpha)),ContactDepth,surface};
                    // Le bonus perce détruit les obstacles ordinaires sans rebond.
                    // Essai des trips : tout contre la vitre, l'obstacle éclate et la boule continue (murstrip::kPercer).
#ifdef RICOCHEY_TRIP
                    const bool bPres = Trip.actif && Front - Current.Travel < murstrip::kPercer;
#else
                    constexpr bool bPres = false;
#endif
                    if ((Simulation.GetState().PierceTime > 0.0f || bPres)
                        && !Obstacle.Kind.Equals(TEXT("boss"), ESearchCase::IgnoreCase))
                    {
                        vies[ObstacleIndex] = 0;
                        casses[ObstacleIndex] = true;
                        Simulation.RegisterBrickDamage(true);
                        ContactsVisuels.Add(ancrer({ContactVisuel::Casse,contact.bille,contact.profondeur,contact.surface},
                            Section,Offset,Current.Stage+(Offset!=0.),WorldHalf,nullptr,false,ObstacleIndex));
                        SetLocation(bForward ? GateAfter : GateBefore);
                        bResolvedHit = true;
                        return;
                    }
                    bool bJustBroken = false;
                    if (Obstacle.bBreakable && vies[ObstacleIndex] > 0)
                    {
                        --vies[ObstacleIndex];
                        casses[ObstacleIndex] = vies[ObstacleIndex] <= 0;
                        bJustBroken = casses[ObstacleIndex];
                        // Bareme de l'oracle : 75 pts l'impact, 100 pts la casse.
                        Simulation.RegisterBrickDamage(bJustBroken);
                    }
                    Simulation.ResolveObstacleLongitudinalHit(
                        ContactDepth,
                        bReflectForward,
                        Obstacle.Kind.Equals(TEXT("bumper"), ESearchCase::IgnoreCase));
                    SetLocation(bReflectForward ? GateAfter : GateBefore);
                    ContactsVisuels.Add(ancrer({bJustBroken?ContactVisuel::Casse:contact.genre,
                        contact.bille,contact.profondeur,contact.surface},Section,Offset,
                        Current.Stage+(Offset!=0.),WorldHalf,nullptr,
                        Obstacle.Kind.Equals(TEXT("electric"),ESearchCase::IgnoreCase),ObstacleIndex));
                    bResolvedHit = true;
                };

                if (bForward)
                {
                    if (Location() == GateBefore && Crosses(Front - BallRadius))
                    {
                        if (ObstacleHitAt(Offset!=0.?Front-BallRadius:Front))
                        {
                            ResolveObstacleHit(Front - BallRadius - 0.5, false);
                        }
                        else
                        {
                            SetLocation(GateInsideForward);
                        }
                    }
                    if ((Location() == GateInsideForward || Location() == GateInsideReverse)
                        && Crosses(Back + BallRadius))
                    {
                        SetLocation(GateAfter);
                    }
                }
                else
                {
                    if (Location() == GateAfter && Crosses(Back + BallRadius))
                    {
                        if (ObstacleHitAt(Offset!=0.?Back+BallRadius:Back))
                        {
                            ResolveObstacleHit(Back + BallRadius + 0.5, true);
                        }
                        else
                        {
                            SetLocation(GateInsideReverse);
                        }
                    }
                    if ((Location() == GateInsideForward || Location() == GateInsideReverse)
                        && Crosses(Front - BallRadius))
                    {
                        SetLocation(GateBefore);
                    }
                }

                // A moving obstacle can sweep laterally over the ball after the
                // front face was avoided. Resolve conservatively toward the side
                // from which the ball entered; this prevents tunnelling without
                // inventing an invisible transverse wall.
                if (!bResolvedHit
                    && bBallClearOfPaddle
                    && (Location() == GateInsideForward || Location() == GateInsideReverse)
                    && CurrentAbsoluteDepth > Front - BallRadius
                    && CurrentAbsoluteDepth < Back + BallRadius)
                {
                    const FVector2D CurrentPoint(
                        Current.Ball.X * FMath::Max(40.0f, WorldHalf.X - BallRadius),
                        -Current.Ball.Y * FMath::Max(40.0f, WorldHalf.Y - BallRadius));
                    const float CurrentTime = static_cast<float>(
                        Current.Tick * FRicocheySimulation::FixedDeltaSeconds);
                    if (BallHitsObstacle(Obstacle, CurrentPoint, CurrentTime, WorldHalf))
                    {
                        const bool bEnteredFromBack = Location() == GateInsideReverse;
                        ResolveObstacleHit(
                            bEnteredFromBack ? Back + BallRadius + 0.5 : Front - BallRadius - 0.5,
                            bEnteredFromBack);
                    }
                }
            }
        };
        const auto* apercu=suivant();
        const bool enApercu=apercu&&std::max(PreviousAbsoluteDepth,CurrentAbsoluteDepth)+BallRadius>=Stage.Span;
        const auto traiterApercu=[&]{
            if(enApercu&&!bResolvedHit)traiter(*apercu,Stage.Span,
                Apercu.Portes,Apercu.Obstacles,Apercu.Vies,Apercu.Casses);
        };
        if(!bForward)traiterApercu();
        if(!bResolvedHit)traiter(Stage,0.,GateTraversalStates,ObstacleTraversalStates,ObstacleHitPoints,ObstacleBrokenStates);
        if(bForward)traiterApercu();
    }
    // Vague 3 : collisions SIMPLIFIEES des balles extras (bonus Multi) —
    // crossing exact par plan, sans machine d'etats (elles sont ephemeres).
    // Elles rebondissent sur les portes fermees et les obstacles pleins,
    // cassent les briques au bareme oracle, profitent de la perce et des
    // bumpers ; JAMAIS de RegisterGateHit (pas de recul du joueur).
    if (!Current.ExtraBalls.IsEmpty()
        && Previous.ExtraBalls.Num() == Current.ExtraBalls.Num())
    {
        const float NowSeconds = static_cast<float>(
            Current.Tick * FRicocheySimulation::FixedDeltaSeconds);
        for (int32 ExtraIndex = 0; ExtraIndex < Current.ExtraBalls.Num(); ++ExtraIndex)
        {
            const FRicocheySimExtraBall& PrevExtra = Previous.ExtraBalls[ExtraIndex];
            const FRicocheySimExtraBall& CurExtra = Current.ExtraBalls[ExtraIndex];
            const double PrevAbs = Previous.Travel + PrevExtra.BallDepth;
            const double CurAbs = Current.Travel + CurExtra.BallDepth;
            const double Delta = CurAbs - PrevAbs;
            if (FMath::Abs(Delta) <= UE_DOUBLE_SMALL_NUMBER)
            {
                continue;
            }
            const bool bFwd = Delta > 0.0;
            auto ExtraCrosses = [&](const double Plane)
            {
                return bFwd
                    ? (PrevAbs < Plane && CurAbs >= Plane)
                    : (PrevAbs > Plane && CurAbs <= Plane);
            };
            auto ExtraPointAt = [&](const double Plane)
            {
                const double Alpha = FMath::Clamp((Plane - PrevAbs) / Delta, 0.0, 1.0);
                const FVector2D BallAt = FMath::Lerp(
                    PrevExtra.Ball, CurExtra.Ball, static_cast<float>(Alpha));
                return FVector2D(
                    BallAt.X * FMath::Max(40.0f, WorldHalf.X - BallRadius),
                    -BallAt.Y * FMath::Max(40.0f, WorldHalf.Y - BallRadius));
            };
            bool bResolvedExtra = false;
            const auto tempsImpact=[&](double plane){
                const double u=std::clamp((plane-PrevAbs)/Delta,0.,1.);
                return float((double(Previous.Tick)+u)*FRicocheySimulation::FixedDeltaSeconds);
            };
            const auto traiterExtra=[&](const FRicocheyStageData& Section,double Offset,auto& vies,auto& casses){
                for (int32 GateIndex = 0; GateIndex < Section.Gates.Num() && !bResolvedExtra; ++GateIndex)
                {
                    const FRicocheyGateData& Gate = Section.Gates[GateIndex];
                    const double Front = Offset+Gate.Z;
                    const double Back = Front + FMath::Clamp(Gate.Thickness, 40.0f, 700.0f);
                    const double Plane = bFwd ? Front - BallRadius : Back + BallRadius;
                    if (!ExtraCrosses(Plane))
                    {
                        continue;
                    }
                    if (!BallFitsOpening(Gate, ExtraPointAt(Plane), Offset==0.?NowSeconds:tempsImpact(Plane), WorldHalf))
                    {
                        Simulation.ResolveExtraBallLongitudinalHit(
                            ExtraIndex,
                            bFwd ? Front - BallRadius - 0.5 : Back + BallRadius + 0.5,
                            !bFwd,
                            false);
                        if (Offset==0.&&PorteTouchee < 0) PorteTouchee = GateIndex;
                        auto touche=ExtraPointAt(Plane);
                        ContactsVisuels.Add(ancrer({ContactVisuel::Porte,{touche.X/FMath::Max(40.,WorldHalf.X-BallRadius),
                            -touche.Y/FMath::Max(40.,WorldHalf.Y-BallRadius)},Plane,bFwd?Front:Back},
                            Section,Offset,Current.Stage+(Offset!=0.),WorldHalf,&Gate,false,GateIndex));
                        bResolvedExtra = true;
                    }
                }
                for (int32 ObstacleIndex = 0;
                    ObstacleIndex < Section.Obstacles.Num() && !bResolvedExtra;
                    ++ObstacleIndex)
                {
                    if (casses.IsValidIndex(ObstacleIndex)
                        && casses[ObstacleIndex])
                    {
                        continue;
                    }
                    const FRicocheyObstacleData& Obstacle = Section.Obstacles[ObstacleIndex];
                    const double Front = Offset+Obstacle.Z;
                    const double Back = Front + FMath::Clamp(Obstacle.Depth, 10.0f, 700.0f);
                    const double Plane = bFwd ? Front - BallRadius : Back + BallRadius;
                    if (!ExtraCrosses(Plane))
                    {
                        continue;
                    }
                    if (!BallHitsObstacle(Obstacle, ExtraPointAt(Plane), Offset==0.?NowSeconds:tempsImpact(Plane), WorldHalf))
                    {
                        continue;
                    }
                    if (Offset==0.&&ObstacleTouche < 0) ObstacleTouche = ObstacleIndex;
                    auto touche=ExtraPointAt(Plane);
                    auto bille=FVector2D(touche.X/FMath::Max(40.,WorldHalf.X-BallRadius),
                                        -touche.Y/FMath::Max(40.,WorldHalf.Y-BallRadius));
                    if (Simulation.GetState().PierceTime > 0.0f
                        && !Obstacle.Kind.Equals(TEXT("boss"), ESearchCase::IgnoreCase))
                    {
                        vies[ObstacleIndex] = 0;
                        casses[ObstacleIndex] = true;
                        Simulation.RegisterBrickDamage(true);
                        ContactsVisuels.Add(ancrer({ContactVisuel::Casse,bille,Plane,bFwd?Front:Back},
                            Section,Offset,Current.Stage+(Offset!=0.),WorldHalf,nullptr,false,ObstacleIndex));
                        bResolvedExtra = true;
                        continue;
                    }
                    bool bJustBroken = false;
                    if (Obstacle.bBreakable && vies.IsValidIndex(ObstacleIndex)
                        && vies[ObstacleIndex] > 0)
                    {
                        --vies[ObstacleIndex];
                        casses[ObstacleIndex] = vies[ObstacleIndex] <= 0;
                        bJustBroken = casses[ObstacleIndex];
                        Simulation.RegisterBrickDamage(bJustBroken);
                    }
                    ContactsVisuels.Add(ancrer({bJustBroken?ContactVisuel::Casse:ContactVisuel::Obstacle,bille,Plane,bFwd?Front:Back},
                        Section,Offset,Current.Stage+(Offset!=0.),WorldHalf,nullptr,
                        Obstacle.Kind.Equals(TEXT("electric"),ESearchCase::IgnoreCase),ObstacleIndex));
                    Simulation.ResolveExtraBallLongitudinalHit(
                        ExtraIndex,
                        bFwd ? Front - BallRadius - 0.5 : Back + BallRadius + 0.5,
                        !bFwd,
                        Obstacle.Kind.Equals(TEXT("bumper"), ESearchCase::IgnoreCase));
                    bResolvedExtra = true;
                }
            };
            const auto* apercu=suivant();
            const auto traiterExtraApercu=[&]{
                if(apercu&&!bResolvedExtra&&std::max(PrevAbs,CurAbs)+BallRadius>=Stage.Span)
                    traiterExtra(*apercu,Stage.Span,Apercu.Vies,Apercu.Casses);
            };
            if(!bFwd)traiterExtraApercu();
            if(!bResolvedExtra)traiterExtra(Stage,0.,ObstacleHitPoints,ObstacleBrokenStates);
            if(bFwd)traiterExtraApercu();
        }
    }

    // Figer la défaite à la dernière image du jeu. Un nouvel appel à pas()
    // vide les événements sans republier la mort ni avancer la simulation.
#ifdef RICOCHEY_TRIP
    // Pendant la fin, le couloir remis derrière le joueur ne compte pas comme une section franchie.
    if (Trip.actif && trip::courant().phase == trip::Phase::Fin) return;
#endif
    if (!perdu() && Current.Travel >= Stage.Span) AdvanceStage();
}

bool Partie::BallFitsOpening(
    const FRicocheyGateData& Gate,
    const FVector2D& ImpactPoint,
    const float TimeSeconds,
    const FVector2D& WorldHalf) const
{
    if (Gate.Holes.IsEmpty())
    {
        return Gate.bBreakable;
    }
    for (const FRicocheyHoleData& Hole : Gate.Holes)
    {
        const FRicocheyHoleData Effective = FRicocheyLevelPack::EffectiveOpening(Hole, TimeSeconds, WorldHalf);
        if (FRicocheyLevelPack::OpeningAdmits(Effective, ImpactPoint, BallRadius))
        {
            return true;
        }
    }
    return false;
}

bool Partie::BallHitsObstacle(
    const FRicocheyObstacleData& Obstacle,
    const FVector2D& ImpactPoint,
    const float TimeSeconds,
    const FVector2D& WorldHalf) const
{
    return FRicocheyLevelPack::ObstacleContainsBall(
        Obstacle,
        ImpactPoint,
        TimeSeconds,
        WorldHalf,
        BallRadius);
}

#ifdef RICOCHEY_TRIP
#include "essai/trip/PartieTrip.inl"
#endif
