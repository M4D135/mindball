// Ricochey. Portage de RicocheyTunnelPawn.cpp (SetRunActive, Tick, ApplyVisualState,
// ResetGateTraversalState, ProcessStageProgress et AdvanceStage). Aucun appel de
// rendu ou d'audio dans cette unité. Les contacts sont lus après chaque pas.
#include "Partie.hpp"
#include "RicocheyAutoPilotBrain.h"
#include "RicocheyOriginalArtSpec.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
constexpr float BallRadius = FRicocheyOriginalArtSpec::BallGameplayRadius;
constexpr uint8 GateLocationMask = 0x03;
constexpr uint8 GateScoredMask = 0x80;
constexpr uint8 GateBefore = 0;
constexpr uint8 GateInsideForward = 1;
constexpr uint8 GateAfter = 2;
constexpr uint8 GateInsideReverse = 3;
}

bool Partie::demarrer(ERicocheyRunMode mode, int premierStage, int difficulte)
{
    using Mode = ERicocheyRunMode;
    const int episode = mode == Mode::Episode3 ? 3 : mode == Mode::Episode2 ? 2 : 1;
    FRicocheyLevelPack pack;
    if (!pack.LoadBundledEpisode(episode) || pack.Num() == 0) return false;
    // Comme le pawn Unreal, Infini et Daily utilisent le pack de base.
    // Daily change la graine de départ et garde les 50 sections.
    LevelPack = std::move(pack);
    CurrentStageIndex = std::clamp(premierStage, 0, LevelPack.Num() - 1);
    Boost = 0;
    Victoire = false;
    PorteTouchee = ObstacleTouche = -1;
    Simulation.SetDifficulty(difficulte);
    Simulation.Reset(mode == Mode::Daily ? TEXT("RICOCHEY-DAILY") : TEXT("RICOCHEY-RUN"), mode);
    Simulation.SetWorldHalfExtents(DemiMonde);
    Simulation.ResetStage(CurrentStageIndex, false);
    ResetGateTraversalState();
    return true;
}

void Partie::rejouer()
{
    // RestartAfterGameOver conserve l'horloge, la difficulté et le générateur.
    if (Victoire || !LevelPack.IsValidIndex(CurrentStageIndex)) return;
    Simulation.ClearEvents();
    Simulation.ResetStage(CurrentStageIndex, false);
    PorteTouchee = ObstacleTouche = -1;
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
    return commande;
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

float Partie::focale() const
{
    constexpr float degre = 0.01745329252f;
    const float h = static_cast<float>(DemiMonde.Y);
    const float base = 2.0f * std::atan(h / 600.0f) * 1.15f / degre;
    const float vitesse = 4.0f * std::clamp(etat().Speed / 1400.0f, 0.0f, 1.0f) * (1 - Boost);
    const float angle = std::clamp(base + (93.0f - base) * Boost + vitesse, 30.0f, 132.0f);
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
    if (etat().Mode == ERicocheyRunMode::Infinite) return (CurrentStageIndex + 7) % LevelPack.Num();
    return CurrentStageIndex + 1 < LevelPack.Num() ? CurrentStageIndex + 1 : -1;
}

const FRicocheyStageData* Partie::suivant() const
{
    const int index = prochaineSection();
    return index < 0 ? nullptr : &LevelPack.Stage(index);
}

void Partie::pas(const FRicocheyInputFrame& entree)
{
    PorteTouchee = ObstacleTouche = -1;
    Simulation.ClearEvents();
    if (perdu() || Victoire || !LevelPack.IsValidIndex(CurrentStageIndex)) return;
    auto commandes = entree;
    commandes.bGodMode = false;
    commandes.bAdvance |= commandes.bBoost;

    // Le même niveau de zoom pour une même séquence, quelle que soit la
    // cadence de la vue. Le lissage du champ de vision reste purement visuel.
    const float cible = commandes.bBoost ? 1.0f : 0.0f;
    Boost += (cible - Boost) * (commandes.bBoost ? 6.0f : 3.2f) / 120.0f;
    const auto avant = etat();
    Simulation.StepFixed(commandes);
    // Instantané indispensable : résoudre un impact déplace la balle dans
    // la simulation alors que les autres contacts lisent encore la trajectoire.
    const auto apres = etat();
    ProcessStageProgress(avant, apres);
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
    CurrentStageIndex = prochain;
    Simulation.AdvanceToStage(CurrentStageIndex);
    // Les indices d'impact du pas précédent n'ont pas de sens dans la section suivante.
    PorteTouchee = ObstacleTouche = -1;
    ResetGateTraversalState();
}

void Partie::ResetGateTraversalState()
{
    if (!LevelPack.IsValidIndex(CurrentStageIndex))
    {
        GateTraversalStates.Reset();
        ObstacleTraversalStates.Reset();
        ObstacleHitPoints.Reset();
        ObstacleBrokenStates.Reset();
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
        PowerUp.Kind = Item.Kind.Equals(TEXT("life"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Life
            : Item.Kind.Equals(TEXT("bigger"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Bigger
            : Item.Kind.Equals(TEXT("smaller"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Smaller
            : Item.Kind.Equals(TEXT("x2"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::X2
            : Item.Kind.Equals(TEXT("shield"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Shield
            : Item.Kind.Equals(TEXT("fog"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Fog
            : Item.Kind.Equals(TEXT("glue"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Glue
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
    // La balle collée suit la raquette et traverse les murs sans collision.
    // Recaler les états de traversée à la capture et à la relance.
    if (Current.bBallStuck != Previous.bBallStuck)
    {
        ResetGateTraversalState();
    }
    const bool bBallCollisions = !Current.bBallStuck && !Previous.bBallStuck;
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
        for (int32 GateIndex = 0; GateIndex < Stage.Gates.Num() && !bResolvedHit; ++GateIndex)
        {
            uint8& Traversal = GateTraversalStates[GateIndex];
            const FRicocheyGateData& Gate = Stage.Gates[GateIndex];
            const double Front = Gate.Z;
            const double Back = Gate.Z + FMath::Clamp(Gate.Thickness, 40.0f, 700.0f);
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
                PorteTouchee = GateIndex;
                bResolvedHit = true;
            };

            if (bForward)
            {
                if (Location() == GateBefore && Crosses(Front - BallRadius))
                {
                    if (OpeningPassesAt(Front))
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
                    if (OpeningPassesAt(Back))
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
            ObstacleIndex < Stage.Obstacles.Num() && !bResolvedHit;
            ++ObstacleIndex)
        {
            if (ObstacleBrokenStates[ObstacleIndex])
            {
                continue;
            }
            uint8& Traversal = ObstacleTraversalStates[ObstacleIndex];
            const FRicocheyObstacleData& Obstacle = Stage.Obstacles[ObstacleIndex];
            const double Front = Obstacle.Z;
            const double Back = Obstacle.Z + FMath::Clamp(Obstacle.Depth, 10.0f, 700.0f);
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
                ObstacleTouche = ObstacleIndex;
                // Le bonus perce détruit les obstacles ordinaires sans rebond.
                if (Simulation.GetState().PierceTime > 0.0f
                    && !Obstacle.Kind.Equals(TEXT("boss"), ESearchCase::IgnoreCase))
                {
                    ObstacleHitPoints[ObstacleIndex] = 0;
                    ObstacleBrokenStates[ObstacleIndex] = true;
                    Simulation.RegisterBrickDamage(true);
                    SetLocation(bForward ? GateAfter : GateBefore);
                    bResolvedHit = true;
                    return;
                }
                bool bJustBroken = false;
                if (Obstacle.bBreakable && ObstacleHitPoints[ObstacleIndex] > 0)
                {
                    --ObstacleHitPoints[ObstacleIndex];
                    ObstacleBrokenStates[ObstacleIndex] = ObstacleHitPoints[ObstacleIndex] <= 0;
                    bJustBroken = ObstacleBrokenStates[ObstacleIndex];
                    // Bareme de l'oracle : 75 pts l'impact, 100 pts la casse.
                    Simulation.RegisterBrickDamage(bJustBroken);
                }
                Simulation.ResolveObstacleLongitudinalHit(
                    ContactDepth,
                    bReflectForward,
                    Obstacle.Kind.Equals(TEXT("bumper"), ESearchCase::IgnoreCase));
                SetLocation(bReflectForward ? GateAfter : GateBefore);
                bResolvedHit = true;
            };

            if (bForward)
            {
                if (Location() == GateBefore && Crosses(Front - BallRadius))
                {
                    if (ObstacleHitAt(Front))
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
                    if (ObstacleHitAt(Back))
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
            for (int32 GateIndex = 0; GateIndex < Stage.Gates.Num() && !bResolvedExtra; ++GateIndex)
            {
                const FRicocheyGateData& Gate = Stage.Gates[GateIndex];
                const double Front = Gate.Z;
                const double Back = Gate.Z + FMath::Clamp(Gate.Thickness, 40.0f, 700.0f);
                const double Plane = bFwd ? Front - BallRadius : Back + BallRadius;
                if (!ExtraCrosses(Plane))
                {
                    continue;
                }
                if (!BallFitsOpening(Gate, ExtraPointAt(Plane), NowSeconds, WorldHalf))
                {
                    Simulation.ResolveExtraBallLongitudinalHit(
                        ExtraIndex,
                        bFwd ? Front - BallRadius - 0.5 : Back + BallRadius + 0.5,
                        !bFwd,
                        false);
                    if (PorteTouchee < 0) PorteTouchee = GateIndex;
                    bResolvedExtra = true;
                }
            }
            for (int32 ObstacleIndex = 0;
                ObstacleIndex < Stage.Obstacles.Num() && !bResolvedExtra;
                ++ObstacleIndex)
            {
                if (ObstacleBrokenStates.IsValidIndex(ObstacleIndex)
                    && ObstacleBrokenStates[ObstacleIndex])
                {
                    continue;
                }
                const FRicocheyObstacleData& Obstacle = Stage.Obstacles[ObstacleIndex];
                const double Front = Obstacle.Z;
                const double Back = Obstacle.Z + FMath::Clamp(Obstacle.Depth, 10.0f, 700.0f);
                const double Plane = bFwd ? Front - BallRadius : Back + BallRadius;
                if (!ExtraCrosses(Plane))
                {
                    continue;
                }
                if (!BallHitsObstacle(Obstacle, ExtraPointAt(Plane), NowSeconds, WorldHalf))
                {
                    continue;
                }
                if (ObstacleTouche < 0) ObstacleTouche = ObstacleIndex;
                if (Simulation.GetState().PierceTime > 0.0f
                    && !Obstacle.Kind.Equals(TEXT("boss"), ESearchCase::IgnoreCase))
                {
                    ObstacleHitPoints[ObstacleIndex] = 0;
                    ObstacleBrokenStates[ObstacleIndex] = true;
                    Simulation.RegisterBrickDamage(true);
                    bResolvedExtra = true;
                    continue;
                }
                bool bJustBroken = false;
                if (Obstacle.bBreakable && ObstacleHitPoints.IsValidIndex(ObstacleIndex)
                    && ObstacleHitPoints[ObstacleIndex] > 0)
                {
                    --ObstacleHitPoints[ObstacleIndex];
                    ObstacleBrokenStates[ObstacleIndex] = ObstacleHitPoints[ObstacleIndex] <= 0;
                    bJustBroken = ObstacleBrokenStates[ObstacleIndex];
                    Simulation.RegisterBrickDamage(bJustBroken);
                }
                Simulation.ResolveExtraBallLongitudinalHit(
                    ExtraIndex,
                    bFwd ? Front - BallRadius - 0.5 : Back + BallRadius + 0.5,
                    !bFwd,
                    Obstacle.Kind.Equals(TEXT("bumper"), ESearchCase::IgnoreCase));
                bResolvedExtra = true;
            }
        }
    }

    // Figer la défaite à la dernière image du jeu. Un nouvel appel à pas()
    // vide les événements sans republier la mort ni avancer la simulation.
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
