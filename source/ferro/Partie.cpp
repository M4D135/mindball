// Ricochey. Portage de RicocheyTunnelPawn.cpp (SetRunActive, Tick, ApplyVisualState,
// ResetGateTraversalState, ProcessStageProgress et AdvanceStage). Aucun appel de
// rendu ou d'audio dans cette unité. Les contacts sont lus après chaque pas.
#include "Partie.hpp"
#include "FormatFenetre.hpp"
#include "Traversees.hpp"
#ifdef RICOCHEY_ESSAI
#include "essai/Semis.hpp"
#endif
#include "ChampLibre.hpp"
#include "Infini.hpp"
#include "LootEnVol.hpp"
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#include <cstdio>
#endif
#include "BossVoyage.hpp"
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
// Le couloir de l'essai « Trip » : les secteurs du jeu, leurs vraies cloisons, leurs ouvertures et
// leurs obstacles, sans bonus (essai/trip/MursTrip.hpp). « libre » : rien (l'envol, la fin).
FRicocheyStageData sectionTrip(uint64 index,bool libre,uint64 graine){
    auto s=infini::secteur(index,graine,false);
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
    Simulation.ResetFromSeed(mode == Mode::Daily ? 0xf043429fu : 0xf11bb97bu, mode, Bareme);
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
    if(LootEnVol)for(int i=0;i<2;++i)lootvol::placer(LevelPack.Stages[i],GraineInfini,PositionInfini+i,lootvol::Mode::Infini);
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
    if(!LevelPack.chargerArcade())return false;
    CurrentStageIndex=0;SalleArcade=true;SortieArcade=ChargeExpiree=false;OuvertureArcade=0;Victoire=false;Boost=0;
    PolariteVoyage=0;ChargePriseArchive=BalisesRangees=false;ChocCoqueTick=OuvertureBossTick=0;
    AncresVoyage={0,1,2,3,4,5,6};VoyageLong=false;
    PorteTouchee=ObstacleTouche=-1;ContactsVisuels.Reset();
    PoseForcee=false;
    Simulation.SetDifficulty(1);
    Simulation.ResetFromSeed(0x53da21d0u,ERicocheyRunMode::Episode1,Bareme);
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
    if(!LevelPack.chargerArcade(&AncresVoyage))return false;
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
    FVector2D point;
    democronus::ferro_curseur(paddle,largeur,hauteur,point);
    return {point.X,point.Y};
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
            lootvol::placer(LevelPack.Stages[i],GraineInfini,PositionInfini+i,lootvol::Mode::Vitrine,LargeurVitrine);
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

namespace nav {
using Stage=FRicocheyStageData;
struct Porte {float z,epaisseur;size_t trous;bool cassable;};
struct Decoupe {cordes::Trou trou;bool triangle,ascenseur;};
struct Mobile {obstacle_trip::Obstacle corps;int forme,mode;bool arrondi,casse,apercu;};
struct Bloc {Mobile mobile;float z,largeur,hauteur,profondeur,rx,ry,angle;};
struct Niveau {const Stage* ptr;double origine;size_t portes,obstacles;};
struct Lecture {
    const Partie* partie;
    FVector2D demi;
    Niveau niveaux[2];
    Porte (*porte)(const Stage*,size_t);
    Decoupe (*decoupe)(const Stage*,size_t,size_t);
    Bloc (*bloc)(const Partie*,const Stage*,size_t);
};
struct Voie {double libre,x,y;int solide;};
struct Cible {
    FVector2D a;double z0;FVector2D b;double z1;
    int64 tick;double debut,fin;bool collee,stricte;
};
struct Verdict {double x,y; bool bloque,pousse;};
static_assert(sizeof(Porte)==24 && offsetof(Porte,cassable)==16);
static_assert(sizeof(Decoupe)==68 && offsetof(Decoupe,triangle)==64);
static_assert(sizeof(Mobile)==64 && offsetof(Mobile,arrondi)==60);
static_assert(sizeof(Bloc)==92 && offsetof(Bloc,angle)==88);
static_assert(sizeof(Lecture)==112 && offsetof(Lecture,porte)==88);
static_assert(sizeof(Voie)==32 && offsetof(Voie,solide)==24);
static_assert(sizeof(Cible)==80 && offsetof(Cible,collee)==72);
static_assert(sizeof(Verdict)==24 && offsetof(Verdict,pousse)==17);
static_assert(FRicocheySimulation::FixedDeltaSeconds==1./120. && BallRadius==40.f);
extern "C" Voie ferro_navigation(const Lecture&,double,double,float,FVector2D,float,bool);
extern "C" bool ferro_service(const Lecture&,FVector2D,double,float,bool);
extern "C" bool ferro_collee(const Lecture&,FVector2D,double,FVector2D&,double,int64,const balayage::Tables&);
extern "C" int ferro_obstruction(const Lecture&,double,float,float);
extern "C" Verdict ferro_champ_libre(const Lecture&,const Cible&,const balayage::Tables&);

// Seules les données des deux niveaux restent chez l'hôte.
Lecture lire(const Partie& p) {
    auto niveau=[](const Stage* s,double z)->Niveau{
        return s?Niveau{s,z,s->Gates.size(),s->Obstacles.size()}:Niveau{};
    };
    return {&p,p.monde(),{niveau(&p.stage(),0.),niveau(p.suivant(),p.stage().Span)},
        [](const Stage* s,size_t i)->Porte{
            const auto& g=s->Gates[i];
            return {g.Z,g.Thickness,g.Holes.size(),g.bBreakable};
        },
        [](const Stage* s,size_t i,size_t j)->Decoupe{
            const auto& h=s->Gates[i].Holes[j];
            return {cordes::lire(h),h.Shape=="triangle",h.Shape=="rect"&&h.Mode=="elevator"&&h.Rotation==0.f};
        },
        [](const Partie* p,const Stage* s,size_t i)->Bloc{
            const auto& o=s->Obstacles[i];
            return {{obstacle_trip::donnees(o,obstacle_trip::modeCentre(o)),balayage::forme3D(o),
                obstacle_trip::modeExact(o),obstacle_trip::arrondi(o),p->casse(int(i)),p->casse(int(i),true)},
                o.Z,o.Width,o.Height,o.Depth,o.RotationX,o.RotationY,o.Angle};
        }};
}
}

int Partie::obstructionDemo() const{
#ifdef RICOCHEY_VOYAGE_VIRAGE
    const auto distance=focale(etat().Mode==ERicocheyRunMode::Infinite);
#else
    const auto distance=focale();
#endif
    return nav::ferro_obstruction(nav::lire(*this),etat().Travel-distance,etat().Speed,temps());
}

Partie::Route Partie::navigation(double de,double a,float marge,FVector2D axe,float t,bool chercherDetour) const{
    const auto r=nav::ferro_navigation(nav::lire(*this),de,a,marge,axe,t,chercherDetour);
    return {r.libre,{r.x,r.y},r.solide};
}

namespace nav {
using Vue=Partie::PointVue;
using Suivi=Partie::VueSasMobile;
static_assert(sizeof(Vue)==24 && offsetof(Vue,z)==16);
static_assert(sizeof(Suivi)==56 && offsetof(Suivi,tick)==24 && offsetof(Suivi,section)==32 &&
              offsetof(Suivi,face)==40 && offsetof(Suivi,confort)==48);
extern "C" void ferro_vue(const Lecture&,double,float,int64,int,bool,bool,Suivi*,Vue&);
Vue vue(const Partie& p,bool forcee,bool confort,Suivi* suivi){
    Vue sortie;
    const auto& e=p.etat();
    ferro_vue(lire(p),e.Travel-p.focale(confort),p.temps(),e.Tick,e.Stage,forcee,confort,suivi,sortie);
    return sortie;
}
}
Partie::PointVue Partie::vueSecurisee(bool confort) const{
    return nav::vue(*this,PoseForcee,confort,nullptr);
}
Partie::PointVue Partie::vueJeuSecurisee(VueSasMobile& suivi,bool confort) const{
    return nav::vue(*this,PoseForcee,confort,&suivi);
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
    const auto m=ferro_demi_monde({largeur,hauteur});
    dimensions({m.largeur,m.hauteur});
}

void Partie::souris(FRicocheyInputFrame& entree, double x, double y, double largeur, double hauteur)
{
    if(ferro_viser({largeur,hauteur},{x,y},&entree.PaddleX,&entree.PaddleY))
        entree.bPaddleAbsolute=true;
}

float Partie::focale(bool confort) const
{
    return ferro_focale(float(DemiMonde.Y),etat().Speed,Boost,confort);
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
    const nav::Cible cible{a,z0,b,z1,etat().Tick,debut,fin,collee,stricte};
    const auto v=nav::ferro_champ_libre(nav::lire(*this),cible,balayage::tables());
    if(poussee&&v.pousse)*poussee={v.x,v.y};
    return !v.bloque;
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
    if(Trip.actif){avantPasTrip(commandes);avantRencontreTrip(commandes);}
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
    auto avant = etat();
    if(ancreVoyage(2)&&!ChargeExpiree&&!Simulation.IsPowerUpTaken(0)&&
       etat().Travel>stage().PowerUps[0].Z+200.f){
        // L'option reste à l'entrée du secteur : pas de collecte invisible
        // après l'avoir dépassée. L'essaim n'a pas d'autre bonus ni d'aimants.
        ChargeExpiree=true;
        Simulation.SetStagePayload({},{});
    }
#ifdef RICOCHEY_TRIP
    const bool arrets=!Trip.actif; // avantPasTrip a déjà borné la course au prochain mur
#else
    constexpr bool arrets=true;
#endif
    if(!PoseForcee&&arrets){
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
        if(bossvoyage::estBoss(stage()))
            commandes.TravelLimit=bossvoyage::ricochey_boss_vol(
                avant.Tick,OuvertureBossTick,avant.Travel,commandes.TravelLimit);
        if(avant.bBallStuck)commandes.TravelLimit=avant.Travel;
    }
    if(!PoseForcee){
        commandes.ContexteRaquette=this;
        commandes.ContactRaquette=[](const void* ctx,FVector2D a,double z0,FVector2D b,double z1){
            return static_cast<const Partie*>(ctx)->champLibre(a,z0,b,z1);
        };
    }
    if(!PoseForcee)commandes.SortieSphereLibre=[](const void* ctx,FVector2D q,double z){
        const auto& p=*static_cast<const Partie*>(ctx);
        return nav::ferro_service(nav::lire(p),q,z,p.temps(),false);
    };
#ifdef RICOCHEY_VOYAGE_VIRAGE
    if(!PoseForcee&&voyageLong())commandes.ServiceHorsObstacle=[](const void* ctx,FVector2D q,double z){
        const auto& p=*static_cast<const Partie*>(ctx);
        return nav::ferro_service(nav::lire(p),q,z,p.temps(),true);
    };
#endif
    if(!PoseForcee&&(avant.bBallStuck||avant.GlueArmTime>0.f)){
        commandes.ContactBilleCollee=[](const void* ctx,FVector2D a,double z0,FVector2D& b,double z1){
            const auto& p=*static_cast<const Partie*>(ctx);
            return nav::ferro_collee(nav::lire(p),a,z0,b,z1,p.etat().Tick,balayage::tables());
        };
    }
    // À bout portant, l'arrêt de la sphère peut précéder le débouché du
    // vaisseau ce pas-ci. Laisser sa place au renvoi avant de valider le pas ;
    // le contact et son événement sont toujours résolus par le parcours normal.
    if(!PoseForcee&&arrets&&!avant.bServiceDiffere&&!avant.bBallStuck&&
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
        Simulation.StepFixed(commandes);
        // Une balle manquée peut sortir de la liste à ce pas. Conserver
        // pour chaque survivante son propre point de départ. Le segment
        // reliant deux balles différentes n'est jamais un tir.
        auto& suivis=Trip.aventure.boss.avant;
        const int releve=Simulation.loisTrip().releve;
        if(avant.ExtraBalls.IsValidIndex(releve)){
            const auto& active=avant.ExtraBalls[releve];
            avant.Ball=active.Ball;avant.BallVelocity=active.BallVelocity;
            avant.BallDepth=active.BallDepth;avant.BallDepthVelocity=active.BallDepthVelocity;
            avant.BallSpin=active.BallSpin;
            Trip.traces[0].vol=Trip.traces[1].vol=false;
            suivis[0]=suivis.at(size_t(releve+1));
        }
        const auto& autres=etat().ExtraBalls;
        if(autres.Num()<avant.ExtraBalls.Num()){
            for(int i=0;i<autres.Num();++i){
                const int source=autres[i].origineTrip;
                if(source==i||!avant.ExtraBalls.IsValidIndex(source))continue;
                avant.ExtraBalls[i]=avant.ExtraBalls[source];
                suivis.at(size_t(i+1))=suivis.at(size_t(source+1));
            }
            avant.ExtraBalls.resize(size_t(autres.Num()));
        }
        recalerTraverseesTrip(avant,releve>=0);
        bordsOuvertureTrip(avant);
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
    if(bossvoyage::estBoss(stage())){
        const int n=noyauxDetruits();
        const auto h=bossvoyage::ricochey_boss_temps(etat().Tick,OuvertureBossTick,n,bossvoyage::requis(stage()));
        if(h.active){
            OuvertureBossTick=h.debut;
            bossvoyage::progression(LevelPack.Stage(CurrentStageIndex),n,h.fraction,monde());
        }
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
    if(Trip.actif){apresPasTrip();apresRencontreTrip();}
#endif
}

namespace lootvol {
struct P {double x,y,z;};
struct Segment {FVector2D a;double z0;FVector2D b;double z1;};
struct Prise {double contact=2.;int index=-1;bool raquette=false;};
struct Lecture {
    const Partie* contexte;
    size_t nombre;
    FVector2D monde;
    bool (*lire)(const Partie*,size_t,P&);
    bool (*libre)(const Partie*,const Segment&,double,double);
};
static_assert(sizeof(Lecture)==48 && offsetof(Lecture,lire)==32);
static_assert(sizeof(Prise)==16 && offsetof(Prise,raquette)==12);
static_assert(sizeof(Segment)==48 && offsetof(Segment,z1)==40);
static_assert(FRicocheyOriginalArtSpec::PaddleDepth==.6f);
extern "C" void ferro_collecte(Prise&,const Lecture&,Segment,double);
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
    const auto& objets=stage().PowerUps;
    if(objets.IsEmpty())return;
    lootvol::Prise prise;
    const lootvol::Lecture lecture{this,objets.size(),monde(),
        [](const Partie* p,size_t i,lootvol::P& cible){
            const auto& v=p->stage().PowerUps[i];
            if(p->pris(int(i))||((p->etat().bServiceDiffere||p->etat().bBallStuck)&&v.Kind=="multi"))return false;
            cible={v.X,v.Y,v.Z};
            return true;
        },
        [](const Partie* p,const lootvol::Segment& s,double debut,double fin){
            return p->champLibre(s.a,s.z0,s.b,s.z1,true,debut,fin,true);
        }};
    auto balayer=[&](FVector2D a,float za,FVector2D b,float zb){
        lootvol::ferro_collecte(prise,lecture,{a,avant.Travel+za,b,apres.Travel+zb},-1.);
    };
    if(balleContinue&&!avant.bBallStuck&&!preCollision.bBallStuck&&!avant.bServiceDiffere&&!preCollision.bServiceDiffere)
        balayer(avant.Ball,avant.BallDepth,apres.Ball,apres.BallDepth);
    if(balleContinue)for(int k=0;k<apres.ExtraBalls.Num();++k){
        const auto& a=avant.ExtraBalls[k]; const auto& b=apres.ExtraBalls[k];
        balayer(a.Ball,a.BallDepth,b.Ball,b.BallDepth);
    }
    // Un bloc réellement cassé durant ce pas ne donne pas une prise
    // rétroactive de l’autre côté. Un recul/cadrage dû à un impact ne
    // fournit pas non plus une corde de déplacement de raquette valide.
    bool casseCePas=false;
    for(const auto& hit:ContactsVisuels)casseCePas|=hit.genre==ContactVisuel::Casse;
    if(autoriseRaquette&&!casseCePas&&preCollision.Travel==apres.Travel&&
       avant.PaddleBonusScale==apres.PaddleBonusScale){
        lootvol::ferro_collecte(prise,lecture,{avant.Paddle,avant.Travel,apres.Paddle,apres.Travel},demiRaquette());
    }
    const int selection=prise.index;
    if(selection>=0){
        Simulation.RamasserBille(selection);
#if defined(RICOCHEY_QA) && RICOCHEY_QA
        // Le journal n'annonce rien avant la confirmation du moteur.
        if(JournalPresentationQA&&pris(selection)&&std::getenv("RICOCHEY_QA_JOURNAL_LOOT")){
            const auto& item=objets[selection];
            std::printf("DÉMO CAPSULE : t%lld, secteur %d, %s %s, XYZ %.3f %.3f %.3f, contact %.5f source=%s.\n",
                        static_cast<long long>(etat().Tick),etat().Stage+1,item.Id.c_str(),item.Kind.c_str(),
                        item.X,item.Y,item.Z,prise.contact,prise.raquette?"raquette":"bille");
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
            phase==trip::Phase::Envol||phase==trip::Phase::Fin||Trip.aventure.occupe(),GraineInfini);
        decalerTrip(spanQuitte);
    }else
#endif
    if(etat().Mode==ERicocheyRunMode::Infinite){
        ++PositionInfini;
        Simulation.AdvanceToStage(int(std::min<uint64>(PositionInfini,1000000000)));
        auto& futur=LevelPack.Stage(1-CurrentStageIndex);
        futur=infini::secteur(PositionInfini+1,GraineInfini);
        if(Presentation90&&((PositionInfini+1)%2u==0u))futur.Theme.BaieSpatiale=true;
        if(LootEnVol)lootvol::placer(futur,GraineInfini,PositionInfini+1,
            VitrineDemoLoot?lootvol::Mode::Vitrine:lootvol::Mode::Infini,LargeurVitrine);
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

#ifdef RICOCHEY_TRIP
static_assert(murstrip::kPercer==292.f && jeutrip::kFranchit==1250.f);
#endif
static_assert(GateBefore==0 && GateInsideForward==1 && GateAfter==2 && GateInsideReverse==3 && GateScoredMask==128);

void Partie::preparerApercu(bool conserver)
{
#ifdef RICOCHEY_TRIP
    if(!conserver)suiteTrip.vider();
#endif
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
    for(int i=0;i<prochain->Gates.Num();++i){
        const auto& g=prochain->Gates[i];
        const auto a=base+g.Z;
        Apercu.Portes[i]=traversee::trip_origine(z,a-BallRadius,
            a+std::clamp(g.Thickness,40.f,700.f)+BallRadius,forward,Apercu.Portes[i],false);
    }
    for(int i=0;i<prochain->Obstacles.Num();++i){
        const auto& o=prochain->Obstacles[i];
        const auto a=base+o.Z;
        Apercu.Obstacles[i]=traversee::trip_origine(z,a-BallRadius,
            a+std::clamp(o.Depth,10.f,700.f)+BallRadius,forward,0,false);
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
#ifdef RICOCHEY_TRIP
    iciTrip.vider();
#endif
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
        // Une porte derrière la boule au chargement ne rapporte rien rétroactivement.
        GateTraversalStates[GateIndex] = traversee::trip_origine(
            AbsoluteDepth, FrontContact, BackContact, bMovingForward, 0, true);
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
        ObstacleTraversalStates[ObstacleIndex] = traversee::trip_origine(
            AbsoluteDepth, FrontContact, BackContact, bMovingForward, 0, false);
        ObstacleHitPoints[ObstacleIndex] = Obstacle.bBreakable
            ? FMath::Max(1, Obstacle.HitPoints)
            : 0;
    }
    preparerApercu(false);
}

static_assert(FRicocheyOriginalArtSpec::BallGameplayRadius==40.f&&FRicocheySimulation::FixedDeltaSeconds==1./120.);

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
        const auto depuis=[&](double face,double fond,uint8 ancien){
            return traversee::trip_origine(z,face-BallRadius,fond+BallRadius,enAvant,ancien,false);
        };
        for(int i=0;i<Stage.Gates.Num();++i){
            const auto& g=Stage.Gates[i];
            GateTraversalStates[i]=depuis(g.Z,g.Z+std::clamp(g.Thickness,40.f,700.f),GateTraversalStates[i]);
        }
        for(int i=0;i<Stage.Obstacles.Num();++i){
            const auto& o=Stage.Obstacles[i];
            ObstacleTraversalStates[i]=depuis(o.Z,o.Z+std::clamp(o.Depth,10.f,700.f),0);
        }
    }
    // L'état de départ reste figé pendant les impacts de toutes les boules.
    const auto mondeJeu=monde();
    const FVector2D echelle{std::max(40.,mondeJeu.X-BallRadius),std::max(40.,mondeJeu.Y-BallRadius)};
    const auto simuler=[&](const auto& depart,const auto& arrivee,int indice){
        const bool extra=indice>=0;
        const double z0=Previous.Travel+depart.BallDepth,z1=Current.Travel+arrivee.BallDepth;
        if(std::abs(z1-z0)<=UE_DOUBLE_SMALL_NUMBER)return;
        const bool avance=z1>z0;
        const double pres=std::min(z0,z1)-BallRadius,loin=std::max(z0,z1)+BallRadius;
        const traversee::Trajet trajet{depart.Ball,arrivee.Ball,z0,z1,echelle,Previous.Tick,Current.Tick,
                                       arrivee.BallDepth>BallRadius,extra};
        const auto traiter=[&](const FRicocheyStageData& section,double base,
                               auto& portes,auto& obstacles,auto& vies,auto& casses) {
            const bool apercu=base!=0.;
            const int secteur=Current.Stage+apercu;
            for(int i=0;i<section.Gates.Num();++i){
                const auto& p=section.Gates[i];
                const double face=base+p.Z,dos=face+std::clamp(p.Thickness,40.f,700.f);
                if(face>loin||dos<pres)continue;
                const uint8 avant=extra?0:portes[i];
                const traversee::Cible cible{face,dos,{float(mondeJeu.X),float(mondeJeu.Y)},apercu,avant,p.bBreakable};
                auto sonde=trajet;
#ifdef RICOCHEY_TRIP
                // Une seconde bille peut devenir la principale au prochain
                // raté. Vérifier aussi l'intérieur et le dos du mur pour elle.
                if(enTrip()&&extra&&avance)sonde.extra=false;
#endif
                traversee::Contact c{};
                if((!sonde.extra&&sonde.libre)||!traversee::trip_sans_sonde(sonde,cible,true,c.etat)){
                    const cordes::Decoupes trous(p.Holes);
                    c=traversee::trip_porte(sonde,cible,trous.data(),trous.n);
                }
                if(!extra)portes[i]=c.etat;
                if(c.touche){
                    if(extra)Simulation.ResolveExtraBallLongitudinalHit(indice,c.centre,c.fond,false);
                    else{
                        Simulation.ResolveGateLongitudinalHit(c.centre,c.fond);
                        Simulation.RegisterGateHit(false);
                    }
                    if(!apercu&&(!extra||PorteTouchee<0))PorteTouchee=i;
                    ContactsVisuels.Add(ancrer({ContactVisuel::Porte,{c.x,c.y},c.profondeur,c.surface},
                        section,base,secteur,mondeJeu,&p,false,i));
                }
                if(!sonde.extra&&!c.touche&&!(avant&GateScoredMask)&&(c.etat&GateScoredMask)){
#ifdef RICOCHEY_TRIP
                    if(enTrip()){
                        const auto cle=(PositionInfini+std::uint64_t(apercu))*64ULL+std::uint64_t(i)+1ULL;
                        if(Trip.ouvrir||jeutrip::murOuvert(Trip,cle))continue;
                        // La géométrie change en fin de pas. Deux billes
                        // simultanées ne paient jamais deux fois le même mur.
                        auto& passages=Trip.traversees;
                        if(std::find(passages.begin(),passages.end(),cle)!=passages.end())continue;
                        if(avance&&!p.Holes.IsEmpty())passages.at(size_t(indice+1))=cle;
                    }
#endif
                    Simulation.RegisterGatePass();
                }
                if(c.touche)return true;
            }
            for(int i=0;i<section.Obstacles.Num();++i){
                const auto& o=section.Obstacles[i];
                const double face=base+o.Z,dos=face+std::clamp(o.Depth,10.f,700.f);
                if(face>loin||dos<pres||(casses.IsValidIndex(i)&&casses[i]))continue;
                const uint8 avant=extra?0:obstacles[i];
                const traversee::Cible cible{face,dos,{float(mondeJeu.X),float(mondeJeu.Y)},apercu,avant,o.bBreakable};
                traversee::Contact c{};
                if((!extra&&trajet.libre)||!traversee::trip_sans_sonde(trajet,cible,false,c.etat)){
                    const auto bloc=obstacle_trip::donnees(o,obstacle_trip::modeCentre(o));
                    c=traversee::trip_bloc(trajet,cible,bloc,o.Angle,obstacle_trip::arrondi(o));
                }
                if(!extra)obstacles[i]=c.etat;
                if(!c.touche)continue;
                if(!apercu&&(!extra||ObstacleTouche<0))ObstacleTouche=i;
                traversee::Impact choc{face-Current.Travel,Current.Speed,vies.IsValidIndex(i)?vies[i]:0,
                    false,Simulation.GetState().PierceTime>0.f,false,o.bBreakable,arrivee.BallDepthVelocity<0.f,
                    o.Kind.Equals(TEXT("boss"),ESearchCase::IgnoreCase),extra,avance};
#ifdef RICOCHEY_TRIP
                choc.trip=Trip.actif;
                choc.ruee=Trip.ruee>0.f;
#endif
                const auto degat=traversee::trip_impact_obstacle(choc);
                if(degat.touche){
                    vies[i]=degat.vies;
                    casses[i]=degat.brise;
                    if(degat.etat!=255)obstacles[i]=degat.etat;
                    Simulation.RegisterBrickDamage(degat.brise);
                }
                if(!degat.perce){
                    const bool bumper=o.Kind.Equals(TEXT("bumper"),ESearchCase::IgnoreCase);
                    if(extra)Simulation.ResolveExtraBallLongitudinalHit(indice,c.centre,c.fond,bumper);
                    else Simulation.ResolveObstacleLongitudinalHit(c.centre,c.fond,bumper);
                }
                const bool electrique=!degat.perce&&o.Kind.Equals(TEXT("electric"),ESearchCase::IgnoreCase);
                ContactsVisuels.Add(ancrer({degat.brise?ContactVisuel::Casse:ContactVisuel::Obstacle,
                    {c.x,c.y},c.profondeur,c.surface},section,base,secteur,mondeJeu,nullptr,electrique,i));
                return true;
            }
            return false;
        };
        // Examiner d'abord le secteur d'où arrive cette boule.
        const auto* suivantJeu=suivant();
        const auto apercu=[&]{
            return suivantJeu&&loin>=Stage.Span&&traiter(*suivantJeu,Stage.Span,
                Apercu.Portes,Apercu.Obstacles,Apercu.Vies,Apercu.Casses);
        };
        if(!avance&&apercu())return;
        if(traiter(Stage,0.,GateTraversalStates,ObstacleTraversalStates,ObstacleHitPoints,ObstacleBrokenStates))return;
        if(avance)apercu();
    };
    if(!Current.bBallStuck&&!Previous.bBallStuck&&!Current.bServiceDiffere&&!Previous.bServiceDiffere)
        simuler(Previous,Current,-1);
    if(Previous.ExtraBalls.Num()==Current.ExtraBalls.Num())
        for(int i=0;i<Current.ExtraBalls.Num();++i)simuler(Previous.ExtraBalls[i],Current.ExtraBalls[i],i);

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
    if (Gate.Holes.IsEmpty()) return Gate.bBreakable;
    const cordes::Decoupes trous(Gate.Holes);
    const float monde[]{float(WorldHalf.X),float(WorldHalf.Y)};
    return traversee::trip_libre(ImpactPoint,monde,TimeSeconds,trous.data(),trous.n);
}

#ifdef RICOCHEY_TRIP
#include "essai/trip/PartieTrip.inl"
#include "essai/trip/PartieRencontre.inl"
#endif
