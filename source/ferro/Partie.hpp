#pragma once

#include "RepriseLootVol.hpp"
#include "RicocheyLevelData.h"
#include "RicocheySimulation.h"
#include "RepriseVoyage.hpp"
#include <array>
#ifdef RICOCHEY_ESSAI
#include <memory>
namespace essai { class Moteur; }
#endif
#ifdef RICOCHEY_TRIP
#include "essai/trip/JeuTrip.hpp"
#include <vector>
#endif

// Le pas fixe et le rendu lisent les mêmes sections et le même repère.
// Les coordonnées normalisées de la simulation ont Y vers le haut. Les
// coordonnées d'auteur des trous et des obstacles ont Y vers le bas.
struct ContactVisuel {
    enum Genre {Porte,Obstacle,Casse};
    Genre genre;
    FVector2D bille; // Coordonnées normalisées x droite, y haut.
    double profondeur; // Centre de la bille au contact résolu.
    double surface=profondeur; // Point de contact sur la matière, pas le centre.
    // Instantané géométrique de la source : l'ancien volume peut être
    // recyclé le même pas (Infini), donc ne pas y conserver un pointeur.
    struct Origine {
        FString matiere;
        int secteur=-1;
        float longueur=3400.f,ouverture=.18f;
        bool electrique=false;
        int indice=-1; // Dans le secteur du choc, jamais un pointeur.
    } origine{};
};

class Partie
{
public:
    Partie()=default;
    explicit Partie(ERicocheyBareme bareme) : Bareme(bareme) {}
    ERicocheyBareme bareme() const { return Bareme; }
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    uint64 trajectoireQA() const { return Simulation.TrajectoryFingerprint(); }
#endif
    // Le menu décide des déverrouillages. Un pack absent ne doit jamais
    // démarrer une autre campagne à l'insu du joueur.
    bool demarrer(ERicocheyRunMode mode, int premierStage = 0, int difficulte = 1);
    void rejouer();
    // Démo publique : entrée séparée, même moteur, route qualifiée et sans profil.
    static constexpr unsigned secondesPresentation=180;
    static constexpr unsigned secondesPresentation90=90;
    static constexpr uint64 grainePresentation=0x47731ULL;
    bool demarrerPresentation(int difficulte=1,bool rapide=false);
    bool demarrerPresentation90(int difficulte=1,bool rapide=false);
    void croisiereRapide(bool active){Simulation.SetCroisiereRapide(active);}
    FRicocheyInputFrame pilotePresentation() const;
    FRicocheyInputFrame pilotePresentation90() const;
    bool presentation90() const {return Presentation90;}
    void prendreEnMainPresentation(){Presentation90=false;}
    static std::pair<double,double> curseurDepuisRaquette(FVector2D paddle,double largeur,double hauteur);

    bool demarrerArcade();
    bool demarrerVoyage(int debutChapitre=0,int polarite=0);
    bool reprendreVoyage(const voyage::Reprise& reprise);
    bool voyageLong() const {return SalleArcade&&VoyageLong;}
    voyage::Reprise sauvegardeVoyage() const;

    int chapitreVoyage(int section) const;
    bool ancreVoyage(int chapitre,int section) const {
        return SalleArcade&&chapitre>=0&&chapitre<7&&AncresVoyage[chapitre]==section;
    }
    bool ancreVoyage(int chapitre) const {return ancreVoyage(chapitre,CurrentStageIndex);}
#ifdef RICOCHEY_VOYAGE_VIRAGE
    double debutVirageVoyage() const;
#endif
    double longueurVoyage() const {return SalleArcade?LevelPack.TotalSpan():0.0;}
    bool arcade() const { return SalleArcade; }
    bool avanceSuspendue() const {return SalleArcade&&!SortieArcade&&etat().Travel>=1570.0;}
    int ciblesArcade() const;
    int polariteVoyage() const { return PolariteVoyage; }
    int noyauxDetruits() const;
    bool demarrerVoyageLoot(bool choisie,bool slotOccupe,uint64 graine);
    bool reprendreVoyageLoot(const voyage::loot::Point&);
    const std::optional<voyage::loot::Point>& pointVoyageLoot() const{return PointVoyageLoot;}
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    bool demarrerVoyageLootQA(bool choisie,bool slotOccupe,uint64 graine){return demarrerVoyageLoot(choisie,slotOccupe,graine);}
    bool reprendreVoyageLootQA(const voyage::loot::Point& p){return reprendreVoyageLoot(p);}
    const std::optional<voyage::loot::Point>& pointVoyageLootQA() const{return pointVoyageLoot();}
    const FRicocheyStageData& sectionVoyageQA(int i) const {return LevelPack.Stage(i);}
#endif
    bool sortieArcade() const { return SalleArcade&&SortieArcade; }
    bool chargeExpiree() const { return SalleArcade&&CurrentStageIndex>=AncresVoyage[2]&&ChargeExpiree; }
    bool chargePrise() const { return SalleArcade&&(ancreVoyage(2)?Simulation.IsPowerUpTaken(0):CurrentStageIndex>AncresVoyage[2]&&ChargePriseArchive); }

#if defined(RICOCHEY_QA) && RICOCHEY_QA
    bool demarrerPresentationTemoinQA(){return demarrerPresentationInterne(false);}
    bool demarrerPresentationMiseEnSceneQA(){return demarrerPresentationInterne(true);}
    bool demarrerInfiniQA(uint64 graine,int premiere=0,int difficulte=1){
        return demarrerInfini(graine,premiere,difficulte);
    }
    void collerBilleQA(){Simulation.SetQaGlue();}
    bool validationSasQA(int i,bool apercu=false) const;
    void boostVisuelQA(float gain){Boost=std::clamp(gain,0.f,1.f);}
    void sectionCoqueQA(const FRicocheyStageData& section){
        LevelPack.Stage(CurrentStageIndex)=section;
        ResetGateTraversalState();
        PoseForcee=false;
    }
    bool sectionSuivanteCoqueQA(const FRicocheyStageData& section){
        const int i=prochaineSection();
        if(i<0||!LevelPack.IsValidIndex(i))return false;
        LevelPack.Stage(i)=section;
        preparerApercu(false);
        return true;
    }
    void approcheRaquetteQA(FVector2D bille,FVector2D raquette,float profondeur,float vitesse){
        Simulation.SetQaPaddleCollisionState(bille,raquette,profondeur,vitesse);
        PoseForcee=false;
        ResetGateTraversalState();
    }
    // Les mêmes paramètres que les captures de développement Unreal.
    void poseQA(double distance,float bille,int score,float temps,bool garderLaCasse=false){
        Simulation.SetQaState(distance,bille,score,temps);
        PoseForcee=true;
        if(!garderLaCasse)ResetGateTraversalState();
    }
#endif
    // Vise et avance comme le pilote de démonstration du jeu.
    FRicocheyInputFrame pilote() const;
    // Protection de la mise en scène de la démo, sans modifier le jeu manuel.
    struct PointVue {double x=0,y=0,z=0;};
    PointVue vueSecurisee(bool confort=false) const;
    struct VueSasMobile {
        PointVue pose;
        int64 tick=-1;
        int section=-1;
        double face=-1.;
        bool confort=false;
    };
    PointVue vueJeuSecurisee(VueSasMobile& suivi,bool confort=false) const;
    int obstructionDemo() const; // 0 = libre, 1 = porte, 2 = obstacle

#ifdef RICOCHEY_ESSAI
    // Essai « les rebonds qui construisent », à part des modes du jeu.
    bool demarrerEssai(uint64 graine,unsigned salle);
    essai::Moteur* essai() const {return Essai.get();}
#ifdef RICOCHEY_TRIP
    // Essai « Trip » : la vraie simulation du jeu, la règle de trip::courant().
    bool demarrerTrip(bool encore=false); // encore : on recommence, l'ouverture est plus courte
    bool demarrerTripParcoursDemo();
    bool enTrip() const {return Trip.actif;}
    const jeutrip::Etat& jeuTrip() const {return Trip;}
    uint64 sectionTripAtteinte() const {return PositionInfini;} // la section où il est, pour le journal de séance
    void appelerObjetTrip(trip::Genre genre); // touches 1, 2 et 3
    bool passerSortieTrip(){return Trip.actif&&trip::passer(trip::courant());} // un clic passe l'ouverture
    void preparerFinTrip(); // du couloir vide derrière le joueur, pour que la caméra puisse reculer
    float reculTrip(bool confort) const; // cm dont la caméra a reculé pendant la fin
    FRicocheyInputFrame piloteTrip(int scenario); // robot des essais hors écran
    void absenterTrip(bool absent){Trip.absent=absent;}
    void viderObjetsTrip(){Trip.objets={};} // photos : le couloir seul
    void viderCouloirTrip(){for(auto& s:LevelPack.Stages){s.Gates.Reset();s.Obstacles.Reset();}Trip.murs.clear();ResetGateTraversalState();} // photos : devant un gardien
    jeutrip::Aventure& aventureEssai(){return Trip.aventure;}
    // --poses : figer la vitre une fois sa transition de taille achevée.
    void poserReglages(){
        auto& a=Trip.aventure;
        a.reglages=bonus::reglages(a.bonus);
        bonus::Commandes c{};
        a.alliage.appliquer(a.bonus,a.reglages,c);
        a.vitre=a.reglages.vitre;
        a.envers=a.reglages.envers?1.f:0.f;
        Simulation.loisTrip().vitre=jeutrip::kDepart.vitre*a.vitre;
        Simulation.loisTrip().filet=a.bonus.actif(bonus::Filet);
    }
    // --poses : la vitre et la bille doivent être celles du même échange
    // que l'adversaire, même si le robot de préchauffage vient de servir.
    void poserEchange(const rencontre::Boule& balle,const rencontre::Vitre& vitre){
        auto& s=Simulation.etatEssai();
        const auto m=monde();
        const auto rayon=rencontre::Monde{}.rayon;
        const auto demi=demiRaquette();
        s.Paddle={vitre.x/std::max(40.,m.X-demi),-vitre.y/std::max(40.,m.Y-demi)};
        std::array<rencontre::Boule,rencontre::kBoules> q{balle};
        jeutrip::ProjectionArene projection{
            float(std::max(40.,m.X-rayon)),float(std::max(40.,m.Y-rayon)),1.f,0.f,1};
        projection.avance[0]=balle.vz;
        projection.versVitre=balle.vz<0.f;
        jeutrip::trip_arene_revenir(&projection,q.data());
        s.bBallStuck=false;s.bServiceDiffere=!balle.la;
        s.ExtraBalls.Reset();
        s.Ball=balle.la?FVector2D{q[0].x,q[0].y}:FVector2D::ZeroVector;
        s.BallDepth=balle.la?q[0].z:rayon;
        s.BallVelocity={q[0].vx,q[0].vy};s.BallDepthVelocity=q[0].vz;
        Trip.traces[0].vol=Trip.traces[1].vol=false;
    }
    bool rateTrip(int scenario) const;
    void fuirTrip(bool fuit){Trip.fuit=fuit;}
    int vitresTrip() const {return Simulation.loisTrip().vitres;}
    FVector2D vitreJumelleTrip(int i) const {return Simulation.vitreJumelleTrip(i);}
    bool departClair() const {return !Essai&&!Trip.actif&&etat().Stage==0;}
#else
    // La première salle du jeu est très claire ; le verre de l'essai demande l'ombre.
    bool departClair() const {return !Essai&&etat().Stage==0;}
#endif
#else
    bool departClair() const {return etat().Stage==0;}
#endif

    // Un seul pas de 1/120 s. Ne pas appeler pendant la pause.
    void pas(const FRicocheyInputFrame& entree);
    void dimensions(FVector2D demiMonde);
    void fenetre(double largeur, double hauteur);
    // Coordonnées de la souris depuis le coin supérieur gauche de la vue.
    static void souris(FRicocheyInputFrame& entree, double x, double y, double largeur, double hauteur);

    const FRicocheySimulationState& etat() const { return Simulation.GetState(); }
    const FRicocheyStageData& stage() const;
    const FRicocheyStageData* suivant() const;
    int indiceSuivant() const; // le rendu et la section suivante partagent ce numéro
    int nbStages() const { return LevelPack.Num(); }
    FVector2D monde() const { return DemiMonde; }
    bool lootEnVol() const;
    bool collecteRaquette() const;
    float demiRaquette() const { return Simulation.GetEffectivePaddleHalf(DemiMonde); }
    float temps() const { return static_cast<float>(etat().Tick * FRicocheySimulation::FixedDeltaSeconds); }
    float focale(bool confort=false) const;
    float boost() const { return Boost; }
    float chocCoque() const {
        return ChocCoqueTick>0?std::clamp(1.f-float(etat().Tick-ChocCoqueTick)/96.f,0.f,1.f):0.f;
    }

    bool casse(int i,bool apercu=false) const {
        const auto& obstacles=apercu?Apercu.Casses:ObstacleBrokenStates;
        return obstacles.IsValidIndex(i)&&obstacles[i];
    }
    bool pris(int i) const { return (i==0&&ancreVoyage(2)&&chargeExpiree())||
        (ancreVoyage(3)&&BalisesRangees)||Simulation.IsPowerUpTaken(i); }
    bool victoire() const { return Victoire; }
    bool perdu() const {
#ifdef RICOCHEY_TRIP
        // Sans vies : la partie finit au second raté dans la pénombre.
        if(Trip.actif)return trip::finie(trip::courant());
#endif
        return etat().Lives <= 0;
    }

    // Les impacts localisés incluent les destructions par perce et les balles
    // secondaires, qui ne produisent pas toutes un événement de simulation.
    int impactPorte() const { return PorteTouchee; }
    int impactObstacle() const { return ObstacleTouche; }
    const TArray<ContactVisuel>& contactsVisuels() const {return ContactsVisuels;}
    const TArray<FRicocheySimEventRecord>& evenements() const { return Simulation.PendingEvents(); }

private:
#ifdef RICOCHEY_ESSAI
    std::shared_ptr<essai::Moteur> Essai;
    void pasEssai(const FRicocheyInputFrame& entree);
    void copierEssai();
#endif
#ifdef RICOCHEY_TRIP
    jeutrip::Etat Trip;
    // Profondeurs absolues de la section courante et de son aperçu.
    struct BornesTrip {
        std::vector<std::array<double,2>> portes,obstacles;
        void vider(){portes.clear();obstacles.clear();}
    } iciTrip,suiteTrip;
    void bordsOuvertureTrip(const FRicocheySimulationState& avant); // la boule rebondit sur les bords d'une ouverture
    void filtrerObjetsDemoTrip();
    void avantPasTrip(FRicocheyInputFrame& commandes);
    void apresPasTrip();
    void decalerTrip(float span);

    void recalerTraverseesTrip(const FRicocheySimulationState& s,bool releve=false); // de quel côté de chaque mur et de chaque obstacle est la boule
    void avantRencontreTrip(FRicocheyInputFrame& commandes); // gardiens, trouvailles, charmes (PartieRencontre.inl)
    void apresRencontreTrip();
    bool rateRencontreTrip();
    void trouvailleTrip(float x,float y,float z,bool sure=false);
    void bouleEnPlusTrip(int combien);
    bool piloteRencontreTrip(float& x,float& y,float tBoule);
    void remurerTrip();          // à l'atterrissage : les murs et les obstacles reviennent devant lui
    void detourTrip(jeutrip::Objet& o) const; // un objet passe par les ouvertures, jamais au travers d'un mur
    void eclaterTrip(float x,float y,float z,float large,float haut,float profond); // les morceaux d'un obstacle
    FRicocheyInputFrame piloteHumainTrip(int scenario); // main humaine simulée (--pilote)
#endif
    struct Route {double libre;FVector2D axe;int solide;};
    Route navigation(double de,double a,float marge,FVector2D axe,float t,bool chercherDetour=true) const;
    bool PoseForcee=false;
    bool champLibre(FVector2D a,double z0,FVector2D b,double z1,bool collee=false,
                    double debut=0.,double fin=1.,bool stricte=false,
                    FVector2D* poussee=nullptr) const;
    void ResetGateTraversalState();
    bool LootEnVol=false;
    int LargeurVitrine=0;
    bool VitrineDemoLoot=false;
    bool Presentation90=false;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    bool demarrerPresentationInterne(bool capsules);
    bool JournalPresentationQA=false;
#endif
    std::optional<voyage::loot::Point> PointVoyageLoot;
    void preparerVoyageLoot(const voyage::loot::Point&);
    bool sectionVoyageLoot(int) const;
    void collecterEnVol(const FRicocheySimulationState& avant,const FRicocheySimulationState& preCollision,bool autoriseRaquette);
    void preparerApercu(bool conserver);
    void ProcessStageProgress(const FRicocheySimulationState& Previous, const FRicocheySimulationState& Current);
    bool BallFitsOpening(const FRicocheyGateData&, const FVector2D&, float, const FVector2D&) const;
    bool BallHitsObstacle(const FRicocheyObstacleData&, const FVector2D&, float, const FVector2D&) const;
    int prochaineSection() const;
    bool demarrerInfini(uint64 graine,int premiere,int difficulte,bool presentation=false);
    uint64 GraineInfini=0, PositionInfini=0;
    int DifficulteInfini=1;
    void AdvanceStage();

    FRicocheyLevelPack LevelPack;
    FRicocheySimulation Simulation;
    ERicocheyBareme Bareme=ERicocheyBareme::Oracle;
    FVector2D DemiMonde{462.0, 260.0};
    int CurrentStageIndex = 0;
    bool Victoire = false;
    bool SalleArcade=false,SortieArcade=false,ChargeExpiree=false;
    uint64 OuvertureArcade=0;
    int64 ChocCoqueTick=0, OuvertureBossTick=0;
    int PolariteVoyage=0;
    std::array<int,7> AncresVoyage{0,1,2,3,4,5,6};
    bool VoyageLong=false;
    bool ChargePriseArchive=false, BalisesRangees=false;
    float Boost = 0;
    int PorteTouchee = -1;
    int RetoursBloques = 0; // Pilote uniquement, hors sauvegarde.
    double PlanRetour = 0.;
    int ObstacleTouche = -1;
    TArray<ContactVisuel> ContactsVisuels;
    struct EtatApercu {
        int indice=-1;
        TArray<uint8> Portes,Obstacles;
        TArray<int32> Vies;
        TArray<bool> Casses;
    } Apercu;
    TArray<uint8> GateTraversalStates;
    TArray<uint8> ObstacleTraversalStates;
    TArray<int32> ObstacleHitPoints;
    TArray<bool> ObstacleBrokenStates;
};
