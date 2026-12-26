#pragma once

#include "CoreMinimal.h"
#include "RicocheyModeCatalog.h"

struct RICOCHEY_API FRicocheyInputFrame
{
    float PaddleX = 0.0f;
    float PaddleY = 0.0f;
    bool bPaddleAbsolute = false;
    bool bAdvance = false;
    bool bBoost = false;
    // Impulsion distincte de l'avance : un tap court relance une balle collee
    // sans faire avancer le joueur pendant une image.
    bool bLaunch = false;
    bool bGodMode = false;
#if defined(RICOCHEY_FERRO_CORE)
    // Plafond physique facultatif du vaisseau, dans la section courante.
    // Les trajectoires, impulsions et scores de l'oracle gardent leur défaut.
    double TravelLimit = -1.0;
    // Sonde FERRO facultative, sans valeur sauvegardée. L'appelant détermine
    // l'occlusion avant son, volée, score ou modification d'une balle.
    bool (*ContactRaquette)(const void*,FVector2D,double,FVector2D,double)=nullptr;
    bool (*SortieSphereLibre)(const void*,FVector2D,double)=nullptr;
#ifdef RICOCHEY_VOYAGE_VIRAGE
    // Une remise en jeu ne peut pas naître en contact avec un obstacle mobile.
    bool (*ServiceHorsObstacle)(const void*,FVector2D,double)=nullptr;
#endif
    const void* ContexteRaquette=nullptr;
    // En sortie, position tenue autorisée. Un refus interdit toute relance.
    bool (*ContactBilleCollee)(const void*,FVector2D,double,FVector2D&,double)=nullptr;
#endif
};

// Evenements emis par la simulation pour la presentation (audio, FX, HUD,
// vibration). Draines chaque frame par le pawn ; jamais integres au
// Fingerprint, exactement comme le bus events de l'oracle Godot (game.gd).
enum class ERicocheySimEvent : uint8
{
    WallBounce,
    FarBounce,
    PaddleCatch,
    PaddleMiss,
    GateHit,
    GatePass,
    ObstacleHit,
    BumperHit,
    Timeout,
    PowerUp,
    ShieldSave,
    Win,
};

// Qualité de contact purement présentative, transportée dans SimEvent.Aux.
// Elle ne modifie ni trajectoire, ni score, ni fingerprint.
enum class ERicocheyPaddleCatchQuality : int32
{
    Standard = 0,
    CleanCenter = 1,
    ClutchEdge = 2,
};

// Types de bonus portes de l'oracle Godot (vague 3 : multi-balle et twin).
enum class ERicocheyPowerUpKind : uint8
{
    Life,
    Bigger,
    Smaller,
    X2,
    Shield,
    Fog,
    Glue,
    Slow,
    Fast,
    Pierce,
    Multi,
    Twin,
    Other,
    Ganja, // identité de collecte ; règle de simulation identique à Slow
    RealiteRouge, // effets seulement, même score de collecte
    RealiteBleue,
};

struct RICOCHEY_API FRicocheySimEventRecord
{
    ERicocheySimEvent Type = ERicocheySimEvent::WallBounce;
    FVector2D Ball = FVector2D::ZeroVector;
    float Depth = 0.0f;
    float Strength = 0.0f;
    int32 Combo = 0;
    int32 Aux = 0;
    bool bClutch = false;
#ifdef RICOCHEY_TRIP
    // La boule a vraiment rebondi sur une vitre : ni service, ni colle.
    bool bVraiRenvoi = false;
#endif
};

// Donnees de stage injectees dans la simulation (bonus et aimants actifs).
// Coordonnees monde authoring : X droite, Y VERS LE BAS, Z profondeur absolue.
struct RICOCHEY_API FRicocheySimPowerUp
{
    ERicocheyPowerUpKind Kind = ERicocheyPowerUpKind::Life;
    float X = 0.0f;
    float Y = 0.0f;
    float Z = 3000.0f;
    bool bMasque = false;
};

struct RICOCHEY_API FRicocheySimMagnet
{
    float X = 0.0f;
    float Y = 0.0f;
    float Z = 3000.0f;
    int32 Side = -1;      // -1 = aimant libre (attire vers son point X/Y)
    float Reach = 260.0f;  // portee longitudinale (zr Godot)
    float Strength = 720.0f;
};

// Balle supplementaire du bonus Multi (vague 3, phase A : sim seulement).
// Memes conventions que la balle primaire : position et vitesses laterales
// NORMALISEES par (WorldHalf - BallR), profondeur RELATIVE au joueur,
// vitesse de profondeur absolue. La primaire reste State.Ball* : des
// dizaines de lecteurs (pawn, brain, tests) dependent de ces champs.
struct RICOCHEY_API FRicocheySimExtraBall
{
    FVector2D Ball = FVector2D::ZeroVector;
    FVector2D BallVelocity = FVector2D::ZeroVector;
    float BallDepth = 0.0f;
    float BallDepthVelocity = 0.0f;
    FVector2D BallSpin = FVector2D::ZeroVector;
#ifdef RICOCHEY_TRIP
    int32 origineTrip = -1; // indice avant les retraits du pas courant
#endif
};

struct RICOCHEY_API FRicocheySimulationState
{
    int64 Tick = 0;
    double Travel = 0.0;
    float Speed = 0.0f;
    float StageTime = 140.0f;
    FVector2D Paddle = FVector2D::ZeroVector;
    FVector2D Ball = FVector2D(-0.28f, 0.18f);
    FVector2D BallVelocity = FVector2D(0.48f, 0.36f);
    float BallDepth = 0.0f;
    float BallDepthVelocity = 1120.0f;
    int32 Score = 0;
    int32 Bounces = 0;
    int32 Stage = 0;
    int32 Lives = 5;
    int32 Combo = 0;
    uint32 RandomState = 1u;
    ERicocheyRunMode Mode = ERicocheyRunMode::Episode1;
    // --- Bases portees de l'oracle Godot (vague 1) ---
    int32 TimeoutCount = 0;        // cumulatif par run : grace des stages 1-2
    float ComboTimer = 0.0f;       // combo perime apres 3 s sans prise
    float ScoreMultiplierTime = 0.0f; // bonus x2 (12 s)
    float FogTime = 0.0f;          // bonus fog (5 s, rendu seulement)
    // Phase 2 (oracle game.gd:1591-1639) : colle armee 5 s puis capture,
    // maintien 2 s avant relance auto ; perce 7 s ; fast = timer COSMETIQUE
    // (le x1.2 est instantane et definitif, game.gd:1631-1635).
    float GlueArmTime = 0.0f;
    float PierceTime = 0.0f;
    float FastTime = 0.0f;
    float StuckHoldTime = 0.0f;
    bool bBallStuck = false;
    bool bServiceDiffere = false; // Position d'attente, pas une bille en vol.
    bool bAdvanceWasHeld = false; // front montant d'AVANCE (relance collee)
    float PaddleBonusScale = 1.0f; // bigger/smaller (x1.3 / x0.75)
    float DistanceScoreCarry = 0.0f; // report fractionnaire du score distance
    bool bShield = false;          // absorbe la prochaine perte de vie
    // --- Feel de l'oracle (vague 2) ---
    FVector2D BallSpin = FVector2D::ZeroVector;          // effet persistant (PAD_SPIN 4.2, decay 0.965/tick)
    FVector2D SmoothedPaddleDelta = FVector2D::ZeroVector; // approx. delta raquette par frame de rendu
    int32 Volleys = 0;             // prises raquette (parite du coup anti-blocage)
    // --- Multi-balle + twin (vague 3, phase A : sim seulement) ---
    // Balles supplementaires du bonus Multi (game.gd:1641-1657). Vide par
    // defaut : les scenarios single-ball gardent leurs empreintes actuelles.
    // Le pawn ne rend encore QUE la primaire (rendu des extras = phase B).
    TArray<FRicocheySimExtraBall> ExtraBalls;
    // Raquette jumelle du bonus Twin (game.gd:1620-1624) : suit la balle la
    // plus proche du plan raquette (game.gd:920-932) et renvoie NU pendant
    // 14 s (TWIN_TIME oracle). TwinPaddle est normalisee comme Paddle.
    bool bTwinActive = false;
    float TwinTime = 0.0f;
    FVector2D TwinPaddle = FVector2D::ZeroVector;
};

enum class ERicocheyBareme : uint8 { Oracle=1, Ferro=2 };

class RICOCHEY_API FRicocheySimulation
{
public:
    static constexpr double FixedDeltaSeconds = 1.0 / 120.0;

    void Reset(const FString& Seed, ERicocheyRunMode Mode,
        ERicocheyBareme Bareme=ERicocheyBareme::Oracle);
    ERicocheyBareme GetBareme() const { return Bareme; }
#ifdef RICOCHEY_VOYAGE_VIRAGE
    void virageVoyage(double debut){DebutVirage=debut;}
    void raccorderVitesseVirage(bool entrer);
#endif
    void StepFixed(const FRicocheyInputFrame& Input);
    void ResetStage(int32 StageIndex, bool bKeepScore = true);
    // Passage de stage vivant (oracle Godot) : bonus de temps 100 pts/s,
    // report plafonne a 12 s, recharge de vies en fin de chapitre.
    void AdvanceToStage(int32 StageIndex,double avance=0.);
    // Franchissement du dernier stage d'un episode : bonus de temps + Win.
    void RegisterRunWin();
    // Degats de brique (75 pts) et casse (100 pts), scores via x2.
    void RegisterBrickDamage(bool bBroken);
    void SetRamassageBille(bool actif){ RamassageBille=actif; }
    void RamasserBille(int32 index){ CollectPowerUps(index); }
    void SetStagePayload(
        const TArray<FRicocheySimPowerUp>& InPowerUps,
        const TArray<FRicocheySimMagnet>& InMagnets);
    void DevoilerBonus(int32 Index)
    {
        if (PowerUps.IsValidIndex(Index)) PowerUps[Index].bMasque = false;
    }
    bool IsPowerUpTaken(int32 Index) const
    {
        return PowerUpTaken.IsValidIndex(Index) && PowerUpTaken[Index];
    }
    void RegisterGateHit(bool bGodMode);
    void RegisterGatePass();
    void ResolveGateLongitudinalHit(double AbsoluteCenterDepth, bool bReflectForward);
    // Vague 3 phase B : reflexion longitudinale d'une balle EXTRA sur un
    // plan (porte ou obstacle) — meme physique que la primaire, sans
    // RegisterGateHit (pas de Speed=0 : les extras sont du chaos bonus).
    void ResolveExtraBallLongitudinalHit(
        int32 ExtraIndex,
        double AbsoluteCenterDepth,
        bool bReflectForward,
        bool bBumper);
    void ResolveObstacleLongitudinalHit(
        double AbsoluteCenterDepth,
        bool bReflectForward,
        bool bBumper);
    void SetWorldHalfExtents(const FVector2D& InWorldHalfExtents);
    float GetEffectivePaddleHalf(const FVector2D& InWorldHalfExtents) const;
#if defined(RICOCHEY_FERRO_CORE)
    void SetCroisiereRapide(bool active) { CroisiereRapide=active; }
#endif
    void SetDifficulty(int32 InDifficulty) { Difficulty = FMath::Clamp(InDifficulty, 0, 2); }
    int32 GetDifficulty() const { return Difficulty; }
    // Rampes de vitesse par stage de l'oracle (_ball_speed_cap/_launch_speed).
    float BallSpeedCap(int32 StageIndex) const;
    // Retour de proximite de l'oracle (_prox_return, game.gd:320) : un rebond
    // sur un plan proche du joueur renvoie plus vite, borne par le plafond.
    float ProximityReturn(float Speed, double AbsolutePlaneDepth) const;
    float LaunchSpeed(int32 StageIndex) const;
#if !UE_BUILD_SHIPPING
    void SetQaState(double Travel, float BallDepth, int32 Score, float StageTime);
    // Combo force (tests) : verifie qu'un rebond d'obstacle ne le casse pas.
    void SetQaCombo(int32 Combo) { State.Combo = FMath::Max(0, Combo); }
    void SetQaGlue(){State.bBallStuck=true;State.bAdvanceWasHeld=true;State.StuckHoldTime=0;}
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    void SetQaExtraBall(const FRicocheySimExtraBall& Extra){
        State.ExtraBalls.Reset();
        State.ExtraBalls.Add(Extra);
    }
#endif
    void SetQaPaddleCollisionState(
        const FVector2D& Ball,
        const FVector2D& Paddle,
        float BallDepth,
        float BallDepthVelocity);
#endif
#if defined(RICOCHEY_FERRO_CORE)
    void RestaurerDebutVoyage(int32 Score,int32 Vies,int64 Tick,bool Bouclier){
        State.Score=Score;State.Lives=Vies;State.Tick=Tick;State.bShield=Bouclier;
    }
#endif
    const FRicocheySimulationState& GetState() const { return State; }
#ifdef RICOCHEY_TRIP
    // Essai « Trip ». La partie lit trip::courant() et pose ces lois ;
    // la simulation les applique. Tout est neutre tant que « actif » est faux.
    struct LoisTrip {
        bool actif = false;       // ni vies ni chronomètre ; un raté attend puis rend une boule
        float rythme = 1.0f;      // allure de la boule (trip::facteurBoule), tant que la loi dure
        int32 vitres = 1;         // 1, 2 (miroir gauche-droite) ou 4 (et haut-bas)
        int32 releve = -1;        // secondaire promue après un raté, indice au début du pas
        bool abri = false;        // envol : la boule n'est plus en jeu, la partie la tient
        double dernierRenvoi = -120.; // pas réel du contact avec la vitre
        float attente = 0.0f;     // s avant la nouvelle boule sur la vitre
        float tenue = 2.0f;       // s de boule tenue avant le départ seul
        // En tir libre, la vue accompagne la boule. Son avance dans le monde
        // continue, même après plusieurs ouvertures. Aucun plan de rebond.
        static constexpr float debutSuivi = 1100.f, porteeSuivi = 2060.f;
        static constexpr float avanceMinimale = 90.f; // cm/s avant suivi, même en cumulant les ralentis
        static float suivi(float profondeur) {
            return FMath::Clamp((profondeur-debutSuivi)/(porteeSuivi-debutSuivi),0.f,1.f);
        }
        static float pasLibre(float profondeur, float pas) {
            if (pas<=0.f) return pas;
            // Le suivi du joueur ne doit jamais immobiliser une balle
            // au centre de l'image. Le tir continue dans la section suivante.
            const float k=FMath::Max(0.f,(profondeur-debutSuivi)/(porteeSuivi-debutSuivi));
            return pas/(1.f+k*k);
        }
        float croisiere = -1.0f;  // cm/s : le vaisseau avance seul ; négatif : commandes du joueur
        float acceleration = 900.0f; // cm/s² : pour atteindre cette allure
        float pause = 0.55f;      // s de vitre vide après un raté
        // Ce que l'avance du joueur retranche à la vitesse de la boule. Elle est emportée avec lui : à pleine allure, une
        // boule qui n'aurait que sa propre vitesse ne partirait plus de la vitre.
        static float portage(float Avance) { return FMath::Min(0.35f * Avance, 330.0f); }
        int32 palier = 1;         // section de référence pour les vitesses et la taille de la vitre
        // Réglages de départ de l'atelier « main humaine » (essai/trip/humain/Reglages.hpp).
        float vitesse = 0.0f;     // cm/s : vitesse de la boule en profondeur, constante ; 0 : celle du palier
        float vitre = 0.0f;       // cm : côté de la vitre ; 0 : celle du palier
        float angle = 1.0f;       // part de la vitesse de côté d'origine que la vitre donne à chaque renvoi
        int32 contactsGenes = 0;  // essais : renvois faits alors qu'une cloison occupait le plan de la vitre
        float biais = 0.50f;      // vitesse de côté de la boule servie, à l'échelle du moteur : 0,50 la décale de 2,3 m
                                  // en un aller-retour (la vitre en couvre 1,65 de chaque côté ; avant : 0,30, soit 1,4 m)
        bool filet = false;       // une trouvaille : la boule manquée rebondit au plan de la vitre
        int32 services = 0;       // boules déjà servies : chacune part dans une autre direction
    };
    LoisTrip& loisTrip() { return Trip; }
    const LoisTrip& loisTrip() const { return Trip; }
    // Boule posée sur la vitre : part au clic, ou seule après « tenue ».
    void tenirBouleTrip();
    // Centre d'une vitre jumelle, normalisé comme Paddle. i : 1 à vitres-1.
    FVector2D vitreJumelleTrip(int32 i) const;
#endif
#ifdef RICOCHEY_ESSAI
    // L'essai joue dans son propre moteur et reflète ici son état.
    FRicocheySimulationState& etatEssai() { return State; }
    void emettreEssai(ERicocheySimEvent Type,const FVector2D& Ball,float Depth,float Strength,bool bClutch,int32 Aux){
        Emit(Type,Ball,Depth,Strength,bClutch,Aux);
    }
#endif
    uint64 Fingerprint() const;
    // Fingerprint restreint a la trajectoire pure : stable quand seuls le
    // barème de score, les vies ou les timers cosmetiques evoluent.
    uint64 TrajectoryFingerprint() const;

    // Le flux d'evenements est un canal de sortie pur : il n'entre pas dans
    // Fingerprint() et son drainage n'altere aucun etat simule.
    const TArray<FRicocheySimEventRecord>& PendingEvents() const { return Events; }
    void DrainEvents(TArray<FRicocheySimEventRecord>& OutEvents)
    {
        OutEvents.Append(Events);
        Events.Reset();
    }
    void ClearEvents() { Events.Reset(); }

private:
    ERicocheyBareme Bareme = ERicocheyBareme::Oracle;
    bool ScoreFerro() const { return Bareme == ERicocheyBareme::Ferro; }
    int32 BonusTemps() const;
    static float StageTimeBudget(int32 StageIndex);
    void Emit(ERicocheySimEvent Type, float Strength, bool bClutch = false, int32 Aux = 0);
    // Variante avec position explicite : les evenements des ExtraBalls ne
    // doivent pas pointer sur la position de la primaire.
    void Emit(
        ERicocheySimEvent Type,
        const FVector2D& Ball,
        float Depth,
        float Strength,
        bool bClutch = false,
        int32 Aux = 0);
    void LoseLifeGuarded();
    void ApplyMagnets(float Dt);
    void CollectPowerUps(int32 contact=-1);
    bool RamassageBille=false;
    int32 Gain(int32 Points) const { return State.ScoreMultiplierTime > 0.0f ? Points * 2 : Points; }
    uint32 NextRandom();
    float NextSignedUnit();
    // Physique commune primaire/extra (vague 3) : spin, derive laterale,
    // rebonds parois et intégration de la profondeur. Le plan du fond
    // ne concerne que les modes historiques, jamais Trip.
    float ProfondeurImpact(double centre) const;
    void StepBallPhysics(
        FVector2D& Ball,
        FVector2D& BallVelocity,
        float& BallDepth,
        float& BallDepthVelocity,
        FVector2D& BallSpin,
        float Dt);
    // Renvoi NU au plan raquette (branche isTwin de game.gd:1670-1701) :
    // biseau simple, pas de lift/spin/chanfrein/anti-pin/combo/volley.
    void PlainReturn(
        FVector2D& Ball,
        FVector2D& BallVelocity,
        float& BallDepth,
        float& BallDepthVelocity,
        FVector2D& BallSpin,
        const FVector2D& PaddleWorld);
    void StepExtraBalls(float Dt,const FRicocheyInputFrame& Input,double PreviousTravel);
    void SpawnMultiBalls();
    void UpdateTwin(float Dt);
    FVector2D BallWorldPosition() const;
    FVector2D BallWorldPositionOf(const FVector2D& NormalizedBall) const;
    FVector2D PaddleWorldPosition() const;
    FVector2D TwinWorldPosition() const;
    bool PaddleCoversBall() const;
    bool PaddleCoversPoint(const FVector2D& PaddleWorld, const FVector2D& BallWorld) const;
    FVector2D PositionServiceRaquette() const;
    void ServirEnZoneLibre(const FRicocheyInputFrame& Input);
    void ResetBallOnPaddle();

#ifdef RICOCHEY_VOYAGE_VIRAGE
    double DebutVirage=0.;
#endif
#ifdef RICOCHEY_TRIP
    LoisTrip Trip;
    bool RenvoiJumelleTrip(FRicocheySimExtraBall* Extra = nullptr);
    void MarquerRenvoiTrip();
#endif
    FRicocheySimulationState State;
    TArray<FRicocheySimEventRecord> Events;
    TArray<FRicocheySimPowerUp> PowerUps;
    TArray<bool> PowerUpTaken;
    TArray<FRicocheySimMagnet> Magnets;
    int32 Difficulty = 1;
#if defined(RICOCHEY_FERRO_CORE)
    bool CroisiereRapide=false;
#endif
    FVector2D WorldHalfExtents = FVector2D(564.0f, 260.0f);
};
