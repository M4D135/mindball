#include "RicocheyAutoPilotBrain.h"

#include "RicocheyOriginalArtSpec.h"

// Port du DemoBot Godot (demo_bot.gd). Le pawn applique lui-meme le cap de
// vitesse HumanPaddleSpeed vers la cible retournee : le cerveau reste une
// fonction pure de l'etat simule, sans allocation par tick.

namespace
{
constexpr float GameBallRadius = FRicocheyOriginalArtSpec::BallGameplayRadius;

// Bornes de rebond lateral de la balle normalisee (StepFixed).
constexpr float BallBoundX = 0.92f;
constexpr float BallBoundY = 0.78f;

// Filet de securite catch : fraction de la couverture utile de la raquette.
// L'ecart cible<->balle predite reste sous 0.62 x (demi-raquette - rayon),
// donc toujours sous la couverture (demi-raquette + rayon) : prise garantie.
constexpr float CatchNetRatio = 0.62f;

// Renvoi raquette (StepFixed) : vitesse imprimee = offset / couverture x 1.10,
// bornee a +-1.80. Le cerveau inverse cette formule pour orienter la balle.
constexpr float KickOffsetGain = 1.10f;
constexpr float MaxKickSideVelocity = 1.80f;

// Throttle prudent : mur non franchi a moins de 800 unites devant le joueur
// pendant que la balle revient (levier decisif du bot Godot).
constexpr float ThrottleWallDistance = 800.0f;

// Anti-blocage : balle laterale quasi immobile + joueur colle au mur (< 300).
constexpr float AntiPinWallDistance = 300.0f;
constexpr float AntiPinOffset = 0.2f;
constexpr float AntiPinLateralSpeed = 0.05f;

// Visee : distance de tir minimale et bornes de la vitesse longitudinale
// post-catch (memes clamps que StepFixed apres une prise).
constexpr float MinAimDistance = 150.0f;
constexpr float MinDepthVelocity = 1120.0f;
constexpr float MaxDepthVelocity = 2950.0f;

// ATTENTE VOLONTAIRE (stages 29+) : balayage temporel des ouvertures lentes
// (grow/slider) et cadence d'avance calee sur le premier creneau OUVERT —
// arriver au rendez-vous plutot que bonker en boucle jusqu'au timeout.
constexpr float SlotScanStep = 0.10f;    // resolution du balayage
constexpr float SlotScanHorizon = 8.0f;  // au-dela : fallback historique
constexpr float SlotSlack = 0.05f;       // hysteresis de la cadence d'avance

// Demi-raquette effective, miroir de GetEffectivePaddleHalf en difficulte
// NORMALE (la difficulte n'est pas exposee dans l'etat simule ; la QA tourne
// en difficulte par defaut). Sous-estimer resterait sans danger, surestimer
// relacherait le filet.
float EffectivePaddleHalf(const FRicocheySimulationState& State, const FVector2D& WorldHalf)
{
    const float StageScale = FMath::Max(
        0.45f,
        1.0f - 0.01f * FMath::FloorToFloat(static_cast<float>(State.Stage) / 2.0f));
    return FMath::Clamp(
        FRicocheyOriginalArtSpec::PaddleHalfExtent * StageScale * State.PaddleBonusScale,
        45.0f,
        FMath::Min(
            static_cast<float>(FMath::Max(45.0, WorldHalf.X)),
            static_cast<float>(FMath::Max(45.0, WorldHalf.Y))));
}

// Point de chute de la balle au plan raquette, avec la MEME physique que
// StepFixed : derive laterale, rebonds sur parois et deviation des aimants
// (le bot predit AVEC les aimants, sinon il rate systematiquement sur ces
// stages — regle _sim_landing du bot Godot). Vitesse du joueur tenue
// constante : approximation honnete, corrigee a chaque tick.
FVector2D PredictLanding(
    const FRicocheySimulationState& State,
    const FRicocheyStageData& Stage,
    const FVector2D& WorldHalf)
{
    if (State.BallDepthVelocity >= 0.0f)
    {
        return State.Ball; // balle qui s'eloigne : rien a rattraper pour l'instant
    }
    const float DepthRate = State.BallDepthVelocity - State.Speed;
    if (DepthRate >= 0.0f)
    {
        return State.Ball;
    }
    const float Dt = static_cast<float>(FRicocheySimulation::FixedDeltaSeconds);
    const float BallScale = 0.52f + State.Speed * 0.00022f;
    const float ScaleX = FMath::Max(40.0f, static_cast<float>(WorldHalf.X) - GameBallRadius);
    const float ScaleY = FMath::Max(40.0f, static_cast<float>(WorldHalf.Y) - GameBallRadius);
    float X = static_cast<float>(State.Ball.X);
    float Y = static_cast<float>(State.Ball.Y);
    float VelocityX = static_cast<float>(State.BallVelocity.X);
    float VelocityY = static_cast<float>(State.BallVelocity.Y);
    float Depth = State.BallDepth;
    double TravelSim = State.Travel;
    int32 Guard = 0;
    while (Depth > 0.0f && Guard < 6000)
    {
        ++Guard;
        if (!Stage.Magnets.IsEmpty())
        {
            // Meme formule que ApplyMagnets avec l'injection du pawn
            // (attraction ponctuelle, portee minimale 40, X nominal 360).
            const double BallZ = TravelSim + Depth;
            bool bTouched = false;
            for (const FRicocheyMagnetData& Magnet : Stage.Magnets)
            {
                const float Reach = FMath::Max(40.0f, Magnet.Reach);
                const float DepthDistance = FMath::Abs(static_cast<float>(BallZ - Magnet.Z));
                if (DepthDistance > Reach)
                {
                    continue;
                }
                bTouched = true;
                const float Pull = (1.0f - DepthDistance / Reach) * Magnet.Strength * Dt;
                const float BallWorldX = X * ScaleX;
                const float BallWorldY = -Y * ScaleY; // atelier : Y vers le bas
                const float MagnetWorldX = Magnet.X * (static_cast<float>(WorldHalf.X) / 360.0f);
                const float DeltaX = MagnetWorldX - BallWorldX;
                const float DeltaY = Magnet.Y - BallWorldY;
                const float Length = FMath::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY);
                if (Length > 1.0f)
                {
                    VelocityX += Pull * (DeltaX / Length) / ScaleX;
                    VelocityY += Pull * (-DeltaY / Length) / ScaleY;
                }
            }
            if (bTouched)
            {
                VelocityX = FMath::Clamp(VelocityX, -0.72f, 0.72f);
                VelocityY = FMath::Clamp(VelocityY, -0.62f, 0.62f);
            }
        }
        X += VelocityX * BallScale * Dt;
        Y += VelocityY * BallScale * Dt;
        if (X < -BallBoundX)
        {
            X = -BallBoundX;
            VelocityX = FMath::Abs(VelocityX);
        }
        else if (X > BallBoundX)
        {
            X = BallBoundX;
            VelocityX = -FMath::Abs(VelocityX);
        }
        if (Y < -BallBoundY)
        {
            Y = -BallBoundY;
            VelocityY = FMath::Abs(VelocityY);
        }
        else if (Y > BallBoundY)
        {
            Y = BallBoundY;
            VelocityY = -FMath::Abs(VelocityY);
        }
        Depth += DepthRate * Dt;
        TravelSim += static_cast<double>(State.Speed) * Dt;
    }
    return FVector2D(X, Y);
}

// Prochaine porte non franchie devant la balle (Gate.Z > Travel + BallDepth).
// Une porte que la balle n'a pas encore enfilee reste LA cible, meme si le
// joueur en est loin — regle _next_gate du bot Godot.
int32 SelectNextGate(const FRicocheyStageData& Stage, const double BallAbsoluteDepth)
{
    int32 BestIndex = INDEX_NONE;
    float BestZ = TNumericLimits<float>::Max();
    for (int32 Index = 0; Index < Stage.Gates.Num(); ++Index)
    {
        const float GateZ = Stage.Gates[Index].Z;
        if (GateZ > BallAbsoluteDepth && GateZ < BestZ)
        {
            BestZ = GateZ;
            BestIndex = Index;
        }
    }
    return BestIndex;
}

// Une ouverture au moins admet-elle la balle a l'instant absolu AbsTime ?
// (meme verite que la collision pawn : EffectiveOpening + OpeningAdmits).
// SUPPRIME le 17/07 : AnyHoleAdmitsAt() testait si une ouverture admet son
// PROPRE CENTRE (OpeningAdmits(E, OpeningPassCenter(E), r)) — une tautologie
// pour tout trou plus grand que ~84x84, alors que le plus petit du jeu fait
// 290x350. Utilisee comme garde-fou de recul sur la jambe aller, elle rendait
// ce garde-fou inoperant et laissait le bot se coller a 41 unites des portes.
// Ne pas la reintroduire : une fausse securite est pire que pas de securite.

// Centre (espace atelier, Y vers le bas) de la meilleure ouverture du mur a
// l'instant absolu AbsTime : admise d'abord (score Godot : grande ouverture,
// puis proximite de la balle), sinon centre de la plus grande ouverture
// (filet du filet historique). bAdmittedOut dit si une ouverture admettait.
FVector2D BestHoleCenterAt(
    const FRicocheyGateData& Gate,
    const float AbsTime,
    const FVector2D& WorldHalf,
    const FVector2D& BallAuthored,
    bool* bAdmittedOut = nullptr)
{
    FVector2D Fallback(Gate.X, Gate.Y);
    float FallbackMargin = -1.0f;
    bool bFound = false;
    float BestScore = -TNumericLimits<float>::Max();
    FVector2D Best = Fallback;
    for (const FRicocheyHoleData& Hole : Gate.Holes)
    {
        const FRicocheyHoleData Effective =
            FRicocheyLevelPack::EffectiveOpening(Hole, AbsTime, WorldHalf);
        const FVector2D Center = FRicocheyLevelPack::OpeningPassCenter(Effective);
        const float Margin = 0.5f * FMath::Min(Effective.Width, Effective.Height);
        if (Margin > FallbackMargin)
        {
            FallbackMargin = Margin;
            Fallback = Center;
        }
        if (!FRicocheyLevelPack::OpeningAdmits(Effective, Center, GameBallRadius + 2.0f))
        {
            continue;
        }
        const float Score = Margin * 0.01f
            - (FMath::Abs(static_cast<float>(Center.X - BallAuthored.X))
                + FMath::Abs(static_cast<float>(Center.Y - BallAuthored.Y))) * 0.002f;
        if (Score > BestScore)
        {
            BestScore = Score;
            Best = Center;
            bFound = true;
        }
    }
    if (bAdmittedOut != nullptr)
    {
        *bAdmittedOut = bFound;
    }
    return bFound ? Best : Fallback;
}

// Visee fold-aware (_aim_v du bot Godot) : vitesse laterale normalisee pour
// que la balle, repliee sur +-Limit par les parois, atterrisse sur Target.
// On essaie les pre-images du repli triangulaire (periode 4 x Limit) et on
// garde le PLUS PETIT offset admissible — le rattrapage le plus sur.
float AimVelocity(
    const float Landing,
    const float Target,
    const float LateralTime,
    const float Limit,
    bool* bFeasibleOut = nullptr)
{
    if (LateralTime <= KINDA_SMALL_NUMBER)
    {
        if (bFeasibleOut != nullptr)
        {
            *bFeasibleOut = false;
        }
        return 0.0f;
    }
    const float Period = 4.0f * Limit;
    bool bFound = false;
    float BestVelocity = 0.0f;
    float BestOffset = TNumericLimits<float>::Max();
    for (int32 Fold = -2; Fold <= 2; ++Fold)
    {
        const float Shift = Period * static_cast<float>(Fold);
        const float Candidates[2] = { Target + Shift, 2.0f * Limit - Target + Shift };
        for (const float Candidate : Candidates)
        {
            const float Need = (Candidate - Landing) / LateralTime;
            if (FMath::Abs(Need) <= MaxKickSideVelocity && FMath::Abs(Need) < BestOffset)
            {
                BestOffset = FMath::Abs(Need);
                BestVelocity = Need;
                bFound = true;
            }
        }
    }
    if (!bFound)
    {
        BestVelocity = FMath::Clamp(
            (Target - Landing) / LateralTime, -MaxKickSideVelocity, MaxKickSideVelocity);
    }
    if (bFeasibleOut != nullptr)
    {
        *bFeasibleOut = bFound;
    }
    return BestVelocity;
}
}

FRicocheyBrainInput FRicocheyAutoPilotBrain::ComputeInput(
    const FRicocheySimulationState& State,
    const FRicocheyStageData& Stage,
    const FVector2D& WorldHalfExtents,
    const FVector2D& CurrentPaddle,
    const float DeltaSeconds)
{
    // CurrentPaddle et DeltaSeconds appartiennent au cablage pawn : c'est lui
    // qui rapproche la raquette de la cible a HumanPaddleSpeed x DeltaSeconds.
    (void)CurrentPaddle;
    (void)DeltaSeconds;

    FRicocheyBrainInput Input;
    Input.bBoost = false; // QA honnete : jamais de boost.

    const float ScaleX = FMath::Max(40.0f, static_cast<float>(WorldHalfExtents.X) - GameBallRadius);
    const float ScaleY = FMath::Max(40.0f, static_cast<float>(WorldHalfExtents.Y) - GameBallRadius);
    const float PaddleHalf = EffectivePaddleHalf(State, WorldHalfExtents);
    const float PaddleLimX = FMath::Max(1.0f, static_cast<float>(WorldHalfExtents.X) - PaddleHalf);
    const float PaddleLimY = FMath::Max(1.0f, static_cast<float>(WorldHalfExtents.Y) - PaddleHalf);
    const float Coverage = PaddleHalf + GameBallRadius;
    const float CatchNet = FMath::Max(12.0f, CatchNetRatio * (PaddleHalf - GameBallRadius));

    // Ancre du filet : point de chute predit (balle qui revient) ou position
    // courante (balle qui s'eloigne — on se pre-place pour son retour).
    const FVector2D Landing = PredictLanding(State, Stage, WorldHalfExtents);
    const float LandingWorldX = static_cast<float>(Landing.X) * ScaleX;
    const float LandingWorldY = static_cast<float>(Landing.Y) * ScaleY;

    const double BallAbsoluteDepth = State.Travel + State.BallDepth;
    const int32 GateIndex = SelectNextGate(Stage, BallAbsoluteDepth);

    // TOUJOURS VISER LE TROU : la cible raquette = balle a l'impact DECALEE a
    // l'oppose de la vitesse voulue, pour que le renvoi parte vers l'ouverture.
    float PaddleTargetX = LandingWorldX;
    float PaddleTargetY = LandingWorldY;
    if (GateIndex != INDEX_NONE)
    {
        const FRicocheyGateData& Gate = Stage.Gates[GateIndex];
        const float TimeNow = static_cast<float>(
            static_cast<double>(State.Tick) * FRicocheySimulation::FixedDeltaSeconds);
        const float WallDistance = Gate.Z - static_cast<float>(State.Travel);
        const float DepthVelocityAfterCatch = FMath::Clamp(
            FMath::Abs(State.BallDepthVelocity), MinDepthVelocity, MaxDepthVelocity);
        const float BallScale = 0.52f + State.Speed * 0.00022f;
        const bool bIncoming = State.BallDepthVelocity < 0.0f;

        // Arrivee naturelle au mur : vol en cours depuis la balle (aller), ou
        // prochain renvoi depuis le plan joueur, delai de prise compris
        // (retour). C'est l'horaire que la cadence d'avance pilote ensuite.
        float CatchDelay = 0.0f;
        float NaturalArrival;
        if (bIncoming)
        {
            const float ClosingRate = FMath::Max(50.0f, State.Speed - State.BallDepthVelocity);
            CatchDelay = FMath::Max(0.0f, State.BallDepth) / ClosingRate;
            NaturalArrival = CatchDelay
                + FMath::Max(MinAimDistance, WallDistance) / DepthVelocityAfterCatch;
        }
        else
        {
            NaturalArrival = FMath::Max(
                MinAimDistance, Gate.Z - static_cast<float>(BallAbsoluteDepth))
                / FMath::Max(50.0f, State.BallDepthVelocity);
        }

        // Espace atelier : X identique, Y inverse par rapport a la simulation.
        const FVector2D BallAuthored(LandingWorldX, -LandingWorldY);
        FVector2D TargetAuthored(Gate.X, Gate.Y);
        float AimTime = TimeNow + NaturalArrival;
        float SlotTime = -1.0f;
        if (!Gate.Holes.IsEmpty())
        {
            // ATTENTE VOLONTAIRE : balayage des instants depuis l'arrivee
            // naturelle — premier creneau OUVERT et VISABLE (pre-images du
            // repli sous +-1.80), sinon premier creneau ouvert. Les trous
            // lents des stages 29+ deviennent des rendez-vous a honorer au
            // lieu de bonks repetes jusqu'au timeout.
            float FirstAdmitted = -1.0f;
            FVector2D FirstAdmittedCenter = TargetAuthored;
            // Index entier (revue Codex) : pas de derive additive du float
            // sur les 81 echantillons du balayage.
            constexpr int32 SlotScanCount = static_cast<int32>(SlotScanHorizon / SlotScanStep);
            for (int32 Sample = 0; Sample <= SlotScanCount; ++Sample)
            {
                const float T = TimeNow + NaturalArrival
                    + static_cast<float>(Sample) * SlotScanStep;
                bool bAdmitted = false;
                const FVector2D Center =
                    BestHoleCenterAt(Gate, T, WorldHalfExtents, BallAuthored, &bAdmitted);
                if (!bAdmitted)
                {
                    continue;
                }
                if (FirstAdmitted < 0.0f)
                {
                    FirstAdmitted = T;
                    FirstAdmittedCenter = Center;
                }
                const float CandidateNormX = FMath::Clamp(
                    static_cast<float>(Center.X) / ScaleX, -BallBoundX, BallBoundX);
                const float CandidateNormY = FMath::Clamp(
                    static_cast<float>(-Center.Y) / ScaleY, -BallBoundY, BallBoundY);
                const float CandidateLateralTime =
                    BallScale * FMath::Max(0.05f, T - TimeNow - CatchDelay);
                bool bFeasibleX = false;
                bool bFeasibleY = false;
                AimVelocity(static_cast<float>(Landing.X), CandidateNormX,
                    CandidateLateralTime, BallBoundX, &bFeasibleX);
                AimVelocity(static_cast<float>(Landing.Y), CandidateNormY,
                    CandidateLateralTime, BallBoundY, &bFeasibleY);
                if (bFeasibleX && bFeasibleY)
                {
                    SlotTime = T;
                    TargetAuthored = Center;
                    break;
                }
            }
            if (SlotTime < 0.0f && FirstAdmitted >= 0.0f)
            {
                SlotTime = FirstAdmitted;
                TargetAuthored = FirstAdmittedCenter;
            }
            if (SlotTime >= 0.0f)
            {
                AimTime = SlotTime;
            }
            else
            {
                // Tout reste ferme sur l'horizon : filet du filet historique,
                // centre de la plus grande ouverture a l'arrivee naturelle.
                TargetAuthored =
                    BestHoleCenterAt(Gate, AimTime, WorldHalfExtents, BallAuthored);
            }
        }

        // A la paroi, tir direct et miroir ont la meme longueur. Un dernier
        // bit de sinf sur le coulisseau peut inverser le choix d'AimVelocity.
        // Garder le creneau et la phase float d'EffectiveOpening, mais evaluer
        // le sinus en double pour la seule cible de visee sur cet axe.
        // En Infini, une fraction de pixel loin du bord peut aussi changer
        // un renvoi après de nombreux secteurs. Ne pas modifier la physique.
        if (Gate.Holes.Num() == 1 && Gate.Holes[0].Mode == TEXT("slider"))
        {
            const auto& Hole = Gate.Holes[0];
            const bool bVertical = Hole.Axis == TEXT("y");
            if (State.Mode == ERicocheyRunMode::Infinite ||
                (bVertical ? FMath::Abs(Landing.Y) == BallBoundY : FMath::Abs(Landing.X) == BallBoundX))
            {
                auto Opening = FRicocheyLevelPack::AdaptOpeningToWorld(Hole, WorldHalfExtents);
                const float Period = Hole.Period != 0.0f ? Hole.Period : 3.0f;
                const float Phase = 2.0f * PI / Period * AimTime + Hole.Phase;
                const float Wave = static_cast<float>(FMath::Sin(static_cast<double>(Phase)));
                (bVertical ? Opening.Y : Opening.X) += Opening.Amplitude * Wave;
                TargetAuthored = FRicocheyLevelPack::OpeningPassCenter(Opening);
            }
        }

        const float TargetNormX = FMath::Clamp(
            static_cast<float>(TargetAuthored.X) / ScaleX, -BallBoundX, BallBoundX);
        const float TargetNormY = FMath::Clamp(
            static_cast<float>(-TargetAuthored.Y) / ScaleY, -BallBoundY, BallBoundY);
        const float LateralTime =
            BallScale * FMath::Max(0.05f, AimTime - TimeNow - CatchDelay);
        const float WantVelocityX =
            AimVelocity(static_cast<float>(Landing.X), TargetNormX, LateralTime, BallBoundX);
        const float WantVelocityY =
            AimVelocity(static_cast<float>(Landing.Y), TargetNormY, LateralTime, BallBoundY);

        // StepFixed imprime v = (balle - raquette) / couverture x 1.10 :
        // la raquette se place donc a l'OPPOSE de la vitesse voulue.
        PaddleTargetX = LandingWorldX - WantVelocityX * Coverage / KickOffsetGain;
        PaddleTargetY = LandingWorldY - WantVelocityY * Coverage / KickOffsetGain;

        // CADENCE D'AVANCE : le throttle historique (mur non franchi < 800
        // pendant que la balle revient) reste le plancher de securite ; la
        // strategie d'attente s'exprime au-dela.
        // CRUNCH CHRONO : l'attente coute du temps de stage — s'il reste
        // juste assez pour traverser ce qui reste du span (mur du stage 46 :
        // span 16k, timer ~125 s), on cesse d'attendre et on pousse. Mieux
        // vaut bonker en avancant que mourir au chrono en roue libre.
        const float RemainingSpan =
            FMath::Max(0.0f, Stage.Span - static_cast<float>(State.Travel));
        const bool bTimeCrunch = State.StageTime < RemainingSpan / 420.0f + 6.0f;
        if (Gate.Holes.IsEmpty())
        {
            Input.bAdvance = !(bIncoming && WallDistance < ThrottleWallDistance);
        }
        else if (bIncoming)
        {
            // CORRECTIF 17/07 : le crunch chrono passe AVANT le throttle. Il
            // etait teste apres, donc inatteignable dans le seul cas ou il
            // sert : throttle -> Speed=0 -> Travel gele -> WallDistance gele
            // sous le seuil -> throttle a jamais. Le failsafe ne pouvait pas
            // s'armer. Mieux vaut bonker en avancant que mourir au chrono.
            if (bTimeCrunch)
            {
                Input.bAdvance = true;
            }
            else if (WallDistance < ThrottleWallDistance)
            {
                Input.bAdvance = false; // levier decisif du bot Godot, inchange
            }
            else if (SlotTime < 0.0f)
            {
                Input.bAdvance = true; // ferme sur l'horizon
            }
            else if (SlotTime <= TimeNow + NaturalArrival + SlotSlack)
            {
                Input.bAdvance = true; // ouvert a l'horaire courant : on fonce
            }
            else
            {
                // On arriverait AVANT l'ouverture. Roue libre si le retard de
                // la roue libre suffit a honorer le rendez-vous ; sinon marche
                // de phase deterministe (un renvoi sur trois raccourci) pour
                // faire glisser l'arrivee vers la fenetre au fil des volees.
                const float CoastArrival = TimeNow
                    + FMath::Max(0.0f, State.BallDepth)
                        / FMath::Max(50.0f, -State.BallDepthVelocity)
                    + FMath::Max(MinAimDistance, WallDistance) / DepthVelocityAfterCatch;
                Input.bAdvance = SlotTime <= CoastArrival + SlotSlack
                    ? false
                    : State.Volleys % 3 == 2;
            }
        }
        else
        {
            // Aller : suivre la balle, mais ne pas venir se coller a un mur
            // qui sera FERME a l'arrivee (le renvoi suivant a besoin de champ
            // pour rester visable) — sauf crunch chrono.
            //
            // CORRECTIF 17/07 : ce garde-fou etait ANNULE par un disjonctif
            // tautologique. AnyHoleAdmitsAt() demandait si une ouverture admet
            // son PROPRE CENTRE — toujours vrai au-dessus de 84x84, alors que
            // le plus petit trou du jeu fait 290x350. Resultat : aucun plancher
            // de recul sur l'aller, le bot approchait son nez a 41 unites de la
            // porte, ou la balle n'a plus que 0,02 s de vol lateral (~17 unites
            // d'autorite pour un trou a 250 unites). Puis la jambe retour
            // (WallDistance < Throttle -> bAdvance=false) figeait Speed a 0,
            // donc Travel, donc WallDistance : auto-verrou sans sortie, mort au
            // chrono. On garde exactement l'intention du commentaire ci-dessus.
            Input.bAdvance = bTimeCrunch || WallDistance >= ThrottleWallDistance;
        }
    }

    // FILET DE SECURITE catch : on garde la visee MAIS l'ecart avec la balle
    // predite reste borne par la couverture reelle -> la prise est garantie,
    // priorite absolue quand la balle revient ou est proche (elle est alors
    // l'ancre exacte du filet).
    PaddleTargetX = LandingWorldX
        + FMath::Clamp(PaddleTargetX - LandingWorldX, -CatchNet, CatchNet);
    PaddleTargetY = LandingWorldY
        + FMath::Clamp(PaddleTargetY - LandingWorldY, -CatchNet, CatchNet);

    Input.PaddleX = PaddleTargetX / PaddleLimX;
    Input.PaddleY = PaddleTargetY / PaddleLimY;

    // ANTI-BLOCAGE : balle laterale quasi immobile revenant contre un mur
    // proche OU en ping-pong a bout portant (obstacle au ras de la raquette,
    // vu au stage 46) -> cible legerement decentree, alternee par periodes
    // de 8 ticks (l'alternance par tick s'annulait : la raquette n'a pas le
    // temps de bouger a 2600 u/s — revue Codex), pour re-imprimer un angle.
    // L'offset reste sous la couverture raquette + balle : prise garantie.
    const bool bNearUnpassedWall = GateIndex != INDEX_NONE
        && Stage.Gates[GateIndex].Z - static_cast<float>(State.Travel) < AntiPinWallDistance;
    const bool bPointBlankPingPong =
        State.BallDepth < 60.0f && State.BallDepthVelocity < 0.0f;
    if ((bNearUnpassedWall || bPointBlankPingPong)
        && FMath::Abs(State.BallVelocity.X) < AntiPinLateralSpeed
        && FMath::Abs(State.BallVelocity.Y) < AntiPinLateralSpeed)
    {
        Input.PaddleX += (State.Tick / 8) % 2 == 0 ? AntiPinOffset : -AntiPinOffset;
    }

    // À l’arrêt devant une ouverture, une prise en butée peut
    // renvoyer la balle au même point. Chercher la bande du côté de
    // la butée en ramenant la raquette vers l’intérieur du tunnel.
    // Garder la cible à l’aller aussi pour préparer le retour. Il faut
    // au moins un diamètre entre la raquette et la porte pour ce geste.
    if (State.Mode == ERicocheyRunMode::Infinite && bNearUnpassedWall &&
        State.Speed == 0.0f && Stage.Gates[GateIndex].Z - State.Travel >= 2.f * GameBallRadius &&
        !Stage.Gates[GateIndex].Holes.IsEmpty())
    {
        const auto ViserParLaBande = [Coverage](float& Commande, float Point, float Limite)
        {
            if (FMath::Abs(Point) >= Limite && FMath::Abs(Commande) >= 1.0f && Commande * Point > 0.0f)
                Commande = (Point - FMath::Sign(Point) * (Coverage * CatchNetRatio)) / Limite;
        };
        ViserParLaBande(Input.PaddleX, LandingWorldX, PaddleLimX);
        ViserParLaBande(Input.PaddleY, LandingWorldY, PaddleLimY);
    }

    // Sortie TOUJOURS bornee.
    Input.PaddleX = FMath::Clamp(Input.PaddleX, -1.0f, 1.0f);
    Input.PaddleY = FMath::Clamp(Input.PaddleY, -1.0f, 1.0f);

    // La cadence d'avance est decidee dans le bloc porte (throttle historique
    // + attente volontaire) ; sans porte devant, on avance (defaut du struct).
    return Input;
}
