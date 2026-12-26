#include "RicocheySimulation.h"

#include "RicocheyOriginalArtSpec.h"

namespace
{
uint32 HashSeed(const FString& Seed)
{
    uint32 Hash = 2166136261u;
    const FTCHARToUTF8 Utf8(*Seed);
    for (int32 Index = 0; Index < Utf8.Length(); ++Index)
    {
        Hash ^= static_cast<uint8>(Utf8.Get()[Index]);
        Hash *= 16777619u;
    }
    return Hash == 0u ? 1u : Hash;
}

uint64 MixFingerprint(uint64 Hash, const uint64 Value)
{
    Hash ^= Value + 0x9e3779b97f4a7c15ULL + (Hash << 6u) + (Hash >> 2u);
    return Hash;
}
}

float FRicocheySimulation::BallSpeedCap(const int32 StageIndex) const
{
    // Rampe de plafond de l'oracle (_ball_speed_cap, game.gd:295-310) :
    // progression douce en debut de partie, quasi-plateau apres le stage 20.
#ifdef RICOCHEY_TRIP
    // Essai : une seule vitesse, réglée sur une main humaine. Ni rampe, ni
    // relance près d'une cloison ; seul trip::facteurBoule la change (temps de la boule).
    if (Trip.actif && Trip.vitesse > 0.0f) return Trip.vitesse;
    const int32 Stage = (Trip.actif ? Trip.palier : StageIndex) + 1;
#else
    const int32 Stage = StageIndex + 1;
#endif
    float Cap;
    if (Stage <= 3)
    {
        Cap = 1300.0f + (Stage - 1) * 50.0f;
    }
    else if (Stage <= 8)
    {
        Cap = 1400.0f + (Stage - 3) * 60.0f;
    }
    else if (Stage <= 20)
    {
        Cap = 1700.0f + (Stage - 8) * 40.0f;
    }
    else
    {
        Cap = 2180.0f + (Stage - 20) * 15.0f;
    }
    const float DifficultyScale = Difficulty == 0 ? 0.90f : Difficulty == 2 ? 1.08f : 1.0f;
    return FMath::Clamp(Cap * DifficultyScale, 1012.5f, 2950.0f);
}

float FRicocheySimulation::LaunchSpeed(const int32 StageIndex) const
{
    // Vitesse de relance par stage (_launch_speed, game.gd:551-562).
#ifdef RICOCHEY_TRIP
    if (Trip.actif && Trip.vitesse > 0.0f) return Trip.vitesse;
    const int32 Stage = (Trip.actif ? Trip.palier : StageIndex) + 1;
#else
    const int32 Stage = StageIndex + 1;
#endif
    float Launch;
    if (Stage <= 3)
    {
        Launch = 1120.0f + (Stage - 1) * 40.0f;
    }
    else if (Stage <= 8)
    {
        Launch = 1240.0f + (Stage - 3) * 40.0f;
    }
    else
    {
        Launch = FMath::Min(1900.0f, 1500.0f + (Stage - 8) * 20.0f);
    }
    const float DifficultyScale = Difficulty == 0 ? 0.8f : Difficulty == 2 ? 1.2f : 1.0f;
    // CORRECTIF DE PORTAGE 05/08 : l'oracle multiplie aussi par une escalade
    // « par decennie » (game.gd:562, `1.0 + 0.01 * floori(s / 10.0)`) que ce
    // portage avait perdue. Sans elle, la vitesse de lancement restait FIGEE du
    // stage 28 au stage 50 (mesure : zero mort du bot sur ces 22 stages).
    const float DecadeScale = 1.0f + 0.01f * FMath::FloorToInt(Stage / 10.0f);
    return FMath::Min(Launch * DifficultyScale * DecadeScale, BallSpeedCap(StageIndex));
}

float FRicocheySimulation::StageTimeBudget(const int32 StageIndex)
{
    const int32 Stage = StageIndex + 1;
    if (Stage <= 1)
    {
        return 140.0f;
    }
    if (Stage <= 3)
    {
        return 135.0f;
    }
    if (Stage <= 8)
    {
        return 130.0f;
    }
    return FMath::Max(120.0f, 135.0f - FMath::FloorToFloat(static_cast<float>(Stage - 8) / 4.0f));
}

void FRicocheySimulation::Reset(const FString& Seed, const ERicocheyRunMode Mode,
    const ERicocheyBareme NouveauBareme)
{
    Bareme = NouveauBareme;
    Events.Reset();
    State = FRicocheySimulationState{};
    State.Mode = Mode;
    State.RandomState = HashSeed(Seed);
    State.Ball = FVector2D(NextSignedUnit() * 0.35f, NextSignedUnit() * 0.28f);
    State.BallVelocity = FVector2D(0.44f + FMath::Abs(NextSignedUnit()) * 0.18f, 0.32f + FMath::Abs(NextSignedUnit()) * 0.16f);
    State.BallDepth = 0.0f;
    State.BallDepthVelocity = 1120.0f;
}

void FRicocheySimulation::Emit(const ERicocheySimEvent Type, const float Strength, const bool bClutch, const int32 Aux)
{
    Emit(Type, State.Ball, State.BallDepth, Strength, bClutch, Aux);
}

void FRicocheySimulation::Emit(
    const ERicocheySimEvent Type,
    const FVector2D& Ball,
    const float Depth,
    const float Strength,
    const bool bClutch,
    const int32 Aux)
{
    // Garde-fou : un rattrapage de frame apres un hitch ne doit pas faire
    // grossir le tampon sans limite si la presentation ne draine plus.
    if (Events.Num() >= 256)
    {
        return;
    }
    FRicocheySimEventRecord Record;
    Record.Type = Type;
    Record.Ball = Ball;
    Record.Depth = Depth;
    Record.Strength = Strength;
    Record.Combo = State.Combo;
    Record.Aux = Aux;
    Record.bClutch = bClutch;
    Events.Add(Record);
}

void FRicocheySimulation::LoseLifeGuarded()
{
    // Cascade de l'oracle : le bouclier absorbe AVANT la remise a zero du
    // combo — c'est ce qui preserve la serie du joueur protege.
    if (State.bShield)
    {
        State.bShield = false;
        Emit(ERicocheySimEvent::ShieldSave, 0.8f);
        return;
    }
    State.Combo = 0;
    State.ComboTimer = 0.0f;
    State.Lives = FMath::Max(0, State.Lives - 1);
}

void FRicocheySimulation::SetStagePayload(
    const TArray<FRicocheySimPowerUp>& InPowerUps,
    const TArray<FRicocheySimMagnet>& InMagnets)
{
    // Re-injection du MEME payload (recalage de traversee, resize, QA) : les
    // bonus deja ramasses le RESTENT — sinon une colle re-ramassee en boucle
    // collait la balle a l'infini (41k catches/2,1M pts au stage 3 en QA).
    const bool bSamePayload = PowerUps.Num() == InPowerUps.Num()
        && PowerUpTaken.Num() == InPowerUps.Num();
    PowerUps = InPowerUps;
    Magnets = InMagnets;
    if (!bSamePayload)
    {
        PowerUpTaken.Init(false, PowerUps.Num());
    }
}

void FRicocheySimulation::ApplyMagnets(const float Dt)
{
    if (Magnets.IsEmpty())
    {
        return;
    }
    // Portage de _apply_magnets (game.gd:1359) : force lineairement degressive
    // avec la distance longitudinale, en unites monde converties vers l'espace
    // normalise de la balle. Clamp final unique, comme l'oracle.
    const double BallAbsoluteZ = State.Travel + State.BallDepth;
    const float BallRadius = FRicocheyOriginalArtSpec::BallGameplayRadius;
    const float ScaleX = FMath::Max(40.0f, WorldHalfExtents.X - BallRadius);
    const float ScaleY = FMath::Max(40.0f, WorldHalfExtents.Y - BallRadius);
    bool bTouched = false;
    for (const FRicocheySimMagnet& Magnet : Magnets)
    {
        const float DepthDistance = FMath::Abs(static_cast<float>(BallAbsoluteZ - Magnet.Z));
        if (DepthDistance > Magnet.Reach || Magnet.Reach <= 1.0f)
        {
            continue;
        }
        bTouched = true;
        const float Pull = (1.0f - DepthDistance / Magnet.Reach) * Magnet.Strength * Dt;
        const float BallWorldX = State.Ball.X * ScaleX;
        const float BallWorldY = -State.Ball.Y * ScaleY; // authoring : Y vers le bas
        // Meme adaptation proportionnelle que le rendu des aimants : le X
        // d'atelier vit dans l'espace nominal 360 (systeme Godot build 91).
        const float MagnetWorldX = Magnet.X * (WorldHalfExtents.X / 360.0f);
        if (Magnet.Side < 0)
        {
            const float DeltaX = MagnetWorldX - BallWorldX;
            const float DeltaY = Magnet.Y - BallWorldY;
            const float Length = FMath::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY);
            if (Length > 1.0f)
            {
                State.BallVelocity.X += Pull * (DeltaX / Length) / ScaleX;
                State.BallVelocity.Y += Pull * (-DeltaY / Length) / ScaleY;
            }
        }
        else if (Magnet.Side == 0)
        {
            State.BallVelocity.X -= Pull / ScaleX;
        }
        else if (Magnet.Side == 1)
        {
            State.BallVelocity.X += Pull / ScaleX;
        }
        else if (Magnet.Side == 2)
        {
            State.BallVelocity.Y += Pull / ScaleY;
        }
        else
        {
            State.BallVelocity.Y -= Pull / ScaleY;
        }
    }
    if (bTouched)
    {
        // Enveloppe NATURELLE de la balle (memes bornes que la derive
        // periodique) : l'aimant devie mais ne rend jamais la balle plus
        // rapide que ce que la raquette sait suivre. Le clamp large de la
        // premiere version (±1,80) rendait les stages a aimant injouables
        // (game over « pour rien », retour de jeu du 16/07).
        State.BallVelocity.X = FMath::Clamp(State.BallVelocity.X, -0.72f, 0.72f);
        State.BallVelocity.Y = FMath::Clamp(State.BallVelocity.Y, -0.62f, 0.62f);
    }
}

void FRicocheySimulation::CollectPowerUps(int32 contact)
{
    if(RamassageBille!=(contact>=0))return;
    if (PowerUps.IsEmpty())
    {
        return;
    }
    // Portage de _collect_powerups (game.gd:1591) : c'est la RAQUETTE qui
    // ramasse, marge 30, quand le joueur a atteint la profondeur du bonus.
    const float PaddleHalf = GetEffectivePaddleHalf(WorldHalfExtents);
    const FVector2D PaddleWorld = PaddleWorldPosition();
    for (int32 Index = 0; Index < PowerUps.Num(); ++Index)
    {
        if ((contact>=0 && Index!=contact)||PowerUpTaken[Index])
        {
            continue;
        }
        const FRicocheySimPowerUp& Item = PowerUps[Index];
        // Un Multi a besoin d'une primaire réelle comme origine. Il
        // reste ramassable après le service, sans engendrer d'extra fictive
        // à l'emplacement en attente. Les bonus qui ne créent pas de
        // bille et les extras déjà en vol ne sont pas suspendus.
        if (Item.bMasque || (contact<0&&State.Travel<Item.Z) ||
            (State.bServiceDiffere && Item.Kind == ERicocheyPowerUpKind::Multi))
        {
            continue;
        }
        const float Coverage = PaddleHalf + 30.0f;
        if (contact<0&&(FMath::Abs(PaddleWorld.X - Item.X) > Coverage
            || FMath::Abs(PaddleWorld.Y - (-Item.Y)) > Coverage))
        {
            continue;
        }
        PowerUpTaken[Index] = true;
        // La paire authored est exclusive : ni création de chemin, ni
        // changement de déplacement, ni deuxième récompense.
        if (Item.Kind == ERicocheyPowerUpKind::RealiteRouge ||
            Item.Kind == ERicocheyPowerUpKind::RealiteBleue)
        {
            for (int32 J = 0; J < PowerUps.Num(); ++J)
                if (J != Index && PowerUps[J].Z == Item.Z &&
                    (PowerUps[J].Kind == ERicocheyPowerUpKind::RealiteRouge ||
                     PowerUps[J].Kind == ERicocheyPowerUpKind::RealiteBleue))
                    PowerUpTaken[J] = true;
        }
        State.Score += Gain(ScoreFerro() ? 10 : 150);
        switch (Item.Kind)
        {
        case ERicocheyPowerUpKind::Life:
            State.Lives = FMath::Min(9, State.Lives + 1);
            break;
        case ERicocheyPowerUpKind::Bigger:
            State.PaddleBonusScale = FMath::Min(2.4f, State.PaddleBonusScale * 1.3f);
            break;
        case ERicocheyPowerUpKind::Smaller:
            State.PaddleBonusScale = FMath::Max(0.42f, State.PaddleBonusScale * 0.75f);
            break;
        case ERicocheyPowerUpKind::X2:
            State.ScoreMultiplierTime = 12.0f;
            break;
        case ERicocheyPowerUpKind::Shield:
            State.bShield = true;
            break;
        case ERicocheyPowerUpKind::Fog:
            State.FogTime = 5.0f;
            break;
        case ERicocheyPowerUpKind::Glue:
            // Arme la capture : le prochain contact raquette COLLE la balle
            // (game.gd:1609-1611), fenetre de 5 s.
            State.GlueArmTime = 5.0f;
            break;
        case ERicocheyPowerUpKind::Ganja:
        case ERicocheyPowerUpKind::Slow:
            // Ponctuel et definitif : x0.6 sur les trois composantes
            // (game.gd:1612-1617) ; la vitesse remonte par les renvois.
            if (!State.bBallStuck)
            {
                State.BallVelocity *= 0.6f;
                State.BallDepthVelocity *= 0.6f;
            }
            break;
        case ERicocheyPowerUpKind::Fast:
            // Malus ponctuel x1.2 plafonne + timer purement cosmetique
            // (game.gd:1631-1635 : fastT n'a AUCUN effet gameplay).
            if (!State.bBallStuck)
            {
                const float Cap = BallSpeedCap(State.Stage);
                State.BallDepthVelocity = FMath::Sign(State.BallDepthVelocity)
                    * FMath::Min(Cap, FMath::Abs(State.BallDepthVelocity) * 1.2f);
            }
            State.FastTime = 4.0f;
            break;
        case ERicocheyPowerUpKind::Pierce:
            // 7 s : la balle DETRUIT les obstacles non-boss au lieu de
            // rebondir (game.gd:1508-1510) — resolution cote pawn.
            State.PierceTime = 7.0f;
            break;
        case ERicocheyPowerUpKind::Multi:
            // Multi-balle (game.gd:1618-1619) : jusqu'a 2 balles ajoutees,
            // plafond TOTAL 6 (MAX_BALLS oracle).
            SpawnMultiBalls();
            break;
        case ERicocheyPowerUpKind::Twin:
            // Raquette jumelle (game.gd:1620-1624) : armee 14 s (TWIN_TIME),
            // position initiale = raquette principale.
            State.bTwinActive = true;
            State.TwinTime = 14.0f;
            State.TwinPaddle = State.Paddle;
            break;
        default:
            break;
        }
        Emit(ERicocheySimEvent::PowerUp, 0.7f, false, static_cast<int32>(Item.Kind));
    }
}

void FRicocheySimulation::SpawnMultiBalls()
{
    // Portage de _spawn_multi (game.gd:1641-1657). Source = balle PRIMAIRE
    // non collee (l'oracle prend la premiere balle non collee ; en phase A
    // les extras ne collent jamais, donc primaire collee => no-op).
    if (State.bBallStuck)
    {
        return;
    }
    const int32 TotalBalls = 1 + State.ExtraBalls.Num();
    const int32 Add = FMath::Min(2, 6 - TotalBalls);
    if (Add <= 0)
    {
        return;
    }
    const float BallR = FRicocheyOriginalArtSpec::BallGameplayRadius;
    const float ScaleX = FMath::Max(40.0f, static_cast<float>(WorldHalfExtents.X) - BallR);
    const float ScaleY = FMath::Max(40.0f, static_cast<float>(WorldHalfExtents.Y) - BallR);
    // C.MAX_SIDE_V = 1300 unites monde, converti dans l'espace normalise.
    const float MaxSideX = 1300.0f / ScaleX;
    const float MaxSideY = 1300.0f / ScaleY;
    for (int32 K = 0; K < Add; ++K)
    {
        // Eventail de l'oracle : angle (k+1)*0.6 rad, 200 unites monde de
        // deviation laterale (cos alterne de signe par parite de k).
        const float Angle = static_cast<float>(K + 1) * 0.6f;
        const float SideSign = K % 2 == 0 ? 1.0f : -1.0f;
        FRicocheySimExtraBall Extra;
        Extra.Ball = State.Ball;
        Extra.BallVelocity.X = FMath::Clamp(
            static_cast<float>(State.BallVelocity.X)
                + FMath::Cos(Angle) * 200.0f * SideSign / ScaleX,
            -MaxSideX, MaxSideX);
        Extra.BallVelocity.Y = FMath::Clamp(
            static_cast<float>(State.BallVelocity.Y)
                + FMath::Sin(Angle) * 200.0f / ScaleY,
            -MaxSideY, MaxSideY);
        Extra.BallDepth = State.BallDepth;
        // Toujours SORTANTE (abs oracle), au moins 60 % de la relance du
        // stage, jamais au-dessus du plafond.
        Extra.BallDepthVelocity = FMath::Min(
            BallSpeedCap(State.Stage),
            FMath::Max(LaunchSpeed(State.Stage) * 0.6f, FMath::Abs(State.BallDepthVelocity)));
        Extra.BallSpin = FVector2D::ZeroVector;
        State.ExtraBalls.Add(Extra);
    }
}

void FRicocheySimulation::UpdateTwin(const float Dt)
{
    if (!State.bTwinActive)
    {
        return;
    }
    // TTL au pas fixe (game.gd:672-675).
    State.TwinTime -= Dt;
    if (State.TwinTime <= 0.0f)
    {
        State.bTwinActive = false;
        State.TwinTime = 0.0f;
        return;
    }
    // Portage de _update_twin (game.gd:920-932) : cible = balle NON collee la
    // plus proche du plan raquette (profondeur >= 0), lissage k = min(1, dt*5),
    // centre si aucune cible. L'oracle lisse en coordonnees monde ; on lisse
    // dans l'espace normalise raquette (transformation affine : equivalent).
    bool bHasTarget = false;
    FVector2D TargetBallNormalized = FVector2D::ZeroVector;
    float BestDepth = 0.0f;
    if (!State.bBallStuck && State.BallDepth >= 0.0f)
    {
        BestDepth = State.BallDepth;
        TargetBallNormalized = State.Ball;
        bHasTarget = true;
    }
    for (const FRicocheySimExtraBall& Extra : State.ExtraBalls)
    {
        if (Extra.BallDepth >= 0.0f && (!bHasTarget || Extra.BallDepth < BestDepth))
        {
            BestDepth = Extra.BallDepth;
            TargetBallNormalized = Extra.Ball;
            bHasTarget = true;
        }
    }
    FVector2D TargetPaddleNormalized = FVector2D::ZeroVector;
    if (bHasTarget)
    {
        const FVector2D TargetWorld = BallWorldPositionOf(TargetBallNormalized);
        const float PaddleHalf = GetEffectivePaddleHalf(WorldHalfExtents);
        TargetPaddleNormalized.X = FMath::Clamp(
            TargetWorld.X / FMath::Max(1.0f, static_cast<float>(WorldHalfExtents.X) - PaddleHalf),
            -1.0f, 1.0f);
        TargetPaddleNormalized.Y = FMath::Clamp(
            TargetWorld.Y / FMath::Max(1.0f, static_cast<float>(WorldHalfExtents.Y) - PaddleHalf),
            -1.0f, 1.0f);
    }
    const float K = FMath::Min(1.0f, Dt * 5.0f);
    State.TwinPaddle += (TargetPaddleNormalized - State.TwinPaddle) * K;
}

#ifdef RICOCHEY_VOYAGE_VIRAGE
#include "VirageVoyage.hpp"
void FRicocheySimulation::raccorderVitesseVirage(bool entrer)
{
    // Aux deux plans de jonction, les axes monde sont parallèles.
    // Les vitesses stockées sont normalisées différemment en vol droit
    // et dans la section courbe. Conserver les cm/s à la conversion.
    const double droit=0.52f+State.Speed*0.00022f;
    const double courbe=viragevoyage::lateral;
    const double facteur=entrer?droit/courbe:courbe/droit;
    State.BallVelocity=State.BallVelocity*facteur;
    for(auto& extra:State.ExtraBalls)extra.BallVelocity=extra.BallVelocity*facteur;
}
#endif
void FRicocheySimulation::StepBallPhysics(
    FVector2D& Ball,
    FVector2D& BallVelocity,
    float& BallDepth,
    float& BallDepthVelocity,
    FVector2D& BallSpin,
    const float Dt)
{
    // Physique commune primaire/extra (vague 3) : sequence STRICTEMENT
    // identique a l'ancien corps de StepFixed pour preserver les empreintes
    // single-ball. Spin persistant de l'oracle (ball.gd:49-53), derive
    // laterale, rebonds parois ±0.92/±0.78, integration profondeur relative
    // sans plan de fond pour Trip. MEME BallScale pour toutes les balles.
    int32 AxesMur = 0;
#ifdef RICOCHEY_TRIP
    // Le temps de la boule : toute sa trajectoire ralentit ou presse ensemble,
    // et le reste tant que la loi dure. Le vaisseau garde son propre temps.
    const float DtBoule = Trip.actif ? Dt * Trip.rythme : Dt;
#else
    const float DtBoule = Dt;
#endif
#ifdef RICOCHEY_VOYAGE_VIRAGE
    if(DebutVirage>0.){
        using namespace viragevoyage;
        const double r=FRicocheyOriginalArtSpec::BallGameplayRadius;
        const double w=WorldHalfExtents.X-r,h=WorldHalfExtents.Y-r;
        const auto s=State.Travel-State.Speed*FixedDeltaSeconds+BallDepth-DebutVirage;
        const auto f=pose(s);
        const auto p=f.monde(Ball.X*w,Ball.Y*h);
        const auto v=f.droite*(BallVelocity.X*w*lateral)+f.haut*(BallVelocity.Y*h*lateral)+f.avant*BallDepthVelocity;
        const auto vol=avancer(p,v,FixedDeltaSeconds,.92f*w,.78f*h);
        const auto suite=abscisse(vol.position);
        const auto g=pose(suite);
        const auto q=vol.position-g.centre;
        Ball=FVector2D(q.dot(g.droite)/w,q.y/h);
        BallDepth=float(DebutVirage+suite-State.Travel);
        BallVelocity=FVector2D(vol.vitesse.dot(g.droite)/(w*lateral),vol.vitesse.y/(h*lateral));
        BallDepthVelocity=float(vol.vitesse.dot(g.avant));
        BallSpin=FVector2D::ZeroVector;
        AxesMur=vol.axes;
    }else{
#endif
    if (!BallSpin.IsNearlyZero(0.0001f))
    {
        const float BallRadiusSpin = FRicocheyOriginalArtSpec::BallGameplayRadius;
        const float MaxSideX = 1300.0f / FMath::Max(40.0f, WorldHalfExtents.X - BallRadiusSpin);
        const float MaxSideY = 1300.0f / FMath::Max(40.0f, WorldHalfExtents.Y - BallRadiusSpin);
        BallVelocity += BallSpin * DtBoule;
        BallVelocity.X = FMath::Clamp(BallVelocity.X, -MaxSideX, MaxSideX);
        BallVelocity.Y = FMath::Clamp(BallVelocity.Y, -MaxSideY, MaxSideY);
#ifdef RICOCHEY_TRIP
        BallSpin *= DtBoule == Dt ? 0.965f : std::pow(0.965f, DtBoule / Dt);
#else
        BallSpin *= 0.965f;
#endif
    }
    else
    {
        BallSpin = FVector2D::ZeroVector;
    }
#ifdef RICOCHEY_TRIP
    const float BallScale = 0.52f + (Trip.actif ? FMath::Min(State.Speed, 500.0f) : State.Speed) * 0.00022f;
#else
    const float BallScale = 0.52f + State.Speed * 0.00022f;
#endif
    Ball += BallVelocity * (BallScale * DtBoule);
    if (Ball.X < -0.92f || Ball.X > 0.92f)
    {
        Ball.X = FMath::Clamp(Ball.X, -0.92f, 0.92f);
        BallVelocity.X *= -1.0f;
        AxesMur |= 1;
    }
    if (Ball.Y < -0.78f || Ball.Y > 0.78f)
    {
        Ball.Y = FMath::Clamp(Ball.Y, -0.78f, 0.78f);
        BallVelocity.Y *= -1.0f;
        AxesMur |= 2;
    }
#ifdef RICOCHEY_VOYAGE_VIRAGE
    }
#endif
    if (AxesMur!=0)
    {
        ++State.Bounces;
        Emit(ERicocheySimEvent::WallBounce, Ball, BallDepth,
            FMath::Clamp(0.30f + State.Speed / 2800.0f, 0.30f, 0.85f), false, AxesMur);
    }

    // BallDepth est RELATIF au joueur ; BallDepthVelocity est absolue, on
    // retranche donc l'avance du joueur. Le virage l'a déjà retranchée.
    constexpr float Fond = 3400.0f;
#ifdef RICOCHEY_VOYAGE_VIRAGE
    if(DebutVirage==0.)
#endif
    {
#ifdef RICOCHEY_TRIP
        if (Trip.actif) {
            float pas = BallDepthVelocity * DtBoule - LoisTrip::portage(State.Speed) * Dt;
            // L'allure peut avoir changé depuis le calcul du ralenti. Une
            // secondaire plus lente doit elle aussi continuer à s'éloigner.
            if(BallDepthVelocity>0.f)pas=FMath::Max(pas,FMath::Min(LoisTrip::avanceMinimale,BallDepthVelocity)*Dt);
            if(BallDepthVelocity<0.f){
                // Quand le joueur traverse un anneau, la caméra peut avancer
                // plus vite que le retour. Le même mur ne doit pas compter
                // comme une nouvelle collision à chacun des pas de la ruée.
                pas=FMath::Min(pas,-(State.Speed+60.f)*Dt);
                // Un renvoi très court garde un temps de réaction. Étaler
                // les derniers centimètres sans inverser la trajectoire.
                if(State.ExtraBalls.IsEmpty() && BallDepth>0.f){
                    const double reste=.315-(double(State.Tick)-Trip.dernierRenvoi)*FixedDeltaSeconds;
                    if(reste>Dt) pas=FMath::Max(pas,-BallDepth*float(Dt/reste));
                }
            }
            BallDepth += LoisTrip::pasLibre(BallDepth,pas);
            return; // Trip : seules les collisions avec la scène ou une cible renvoient la boule.
        }
        else
#endif
        BallDepth += (BallDepthVelocity - State.Speed) * Dt;
    }
#ifdef RICOCHEY_TRIP
    if (Trip.actif) return; // un virage a déjà intégré sa trajectoire
#endif
    if (BallDepth >= Fond)
    {
        BallDepth = Fond;
        BallDepthVelocity = -FMath::Abs(BallDepthVelocity);
        ++State.Bounces;
        Emit(ERicocheySimEvent::FarBounce, Ball, BallDepth, 0.55f);
    }
}

void FRicocheySimulation::PlainReturn(
    FVector2D& Ball,
    FVector2D& BallVelocity,
    float& BallDepth,
    float& BallDepthVelocity,
    FVector2D& BallSpin,
    const FVector2D& PaddleWorld)
{
    // Renvoi NU (branche isTwin de _hit_ball, game.gd:1670-1701) : biseau
    // lineaire PAD_SIDE_MULT=10 clampe ±1300 monde, profondeur relancee a
    // min(cap, max(LaunchSpeed, |vz|)). AUCUN lift/spin/chanfrein/anti-pin,
    // aucun combo/volley/score/bounce : simplicite phase A, fidele a l'esprit
    // du renvoi twin de l'oracle qui zappe tout le juice.
    const float BallR = FRicocheyOriginalArtSpec::BallGameplayRadius;
    const float ScaleX = FMath::Max(40.0f, static_cast<float>(WorldHalfExtents.X) - BallR);
    const float ScaleY = FMath::Max(40.0f, static_cast<float>(WorldHalfExtents.Y) - BallR);
    const FVector2D Offset = BallWorldPositionOf(Ball) - PaddleWorld;
    const float VxWorld = FMath::Clamp(static_cast<float>(Offset.X) * 10.0f, -1300.0f, 1300.0f);
    const float VyWorld = FMath::Clamp(static_cast<float>(Offset.Y) * 10.0f, -1300.0f, 1300.0f);
    BallVelocity.X = VxWorld / ScaleX;
    BallVelocity.Y = VyWorld / ScaleY;
    BallSpin = FVector2D::ZeroVector;
    BallDepth = 1.0f;
    BallDepthVelocity = FMath::Min(
        BallSpeedCap(State.Stage),
        FMath::Max(LaunchSpeed(State.Stage), FMath::Abs(BallDepthVelocity)));
    Emit(ERicocheySimEvent::PaddleCatch, Ball, BallDepth, 0.45f);
}

namespace {
bool ContactPermis(const FRicocheyInputFrame& in,FVector2D avant,double z0,FVector2D point,double z1){
#if defined(RICOCHEY_FERRO_CORE)
    return !in.ContactRaquette||in.ContactRaquette(in.ContexteRaquette,avant,z0,point,z1);
#else
    (void)in;(void)avant;(void)z0;(void)point;(void)z1;
    return true;
#endif
}
}

void FRicocheySimulation::StepExtraBalls(const float Dt,const FRicocheyInputFrame& Input,const double PreviousTravel)
{
    if (State.ExtraBalls.IsEmpty())
    {
        return;
    }
    const FVector2D PaddleWorld = PaddleWorldPosition();
    const FVector2D TwinWorld = TwinWorldPosition();
#ifdef RICOCHEY_TRIP
    int32 origine = 0;
#endif
    for (int32 Index = 0; Index < State.ExtraBalls.Num(); )
    {
        FRicocheySimExtraBall& Extra = State.ExtraBalls[Index];
#ifdef RICOCHEY_TRIP
        Extra.origineTrip = origine++;
#endif
        const auto ancien=Extra.Ball;
        const double z0=PreviousTravel+Extra.BallDepth;
        StepBallPhysics(
            Extra.Ball, Extra.BallVelocity, Extra.BallDepth,
            Extra.BallDepthVelocity, Extra.BallSpin, Dt);
        if (Extra.BallDepth > 0.0f)
        {
            ++Index;
            continue;
        }
        const FVector2D BallWorld = BallWorldPositionOf(Extra.Ball);
        const bool permis=ContactPermis(Input,ancien,z0,Extra.Ball,State.Travel+1.);
        if (permis && PaddleCoversPoint(PaddleWorld, BallWorld))
        {
            // Raquette principale : renvoi NU. Pas de colle sur les extras
            // en phase A (l'oracle collerait via _hit_ball, choix documente
            // de simplicite : GlueArmTime reste reserve a la primaire).
            PlainReturn(
                Extra.Ball, Extra.BallVelocity, Extra.BallDepth,
                Extra.BallDepthVelocity, Extra.BallSpin, PaddleWorld);
#ifdef RICOCHEY_TRIP
            MarquerRenvoiTrip();
#endif
            ++Index;
        }
        else if (permis && State.bTwinActive && PaddleCoversPoint(TwinWorld, BallWorld))
        {
            // Twin (game.gd:1665-1666) : elle couvre avec la MEME
            // demi-raquette effective et ne colle jamais.
            PlainReturn(
                Extra.Ball, Extra.BallVelocity, Extra.BallDepth,
                Extra.BallDepthVelocity, Extra.BallSpin, TwinWorld);
#ifdef RICOCHEY_TRIP
            MarquerRenvoiTrip();
#endif
            ++Index;
        }
#ifdef RICOCHEY_TRIP
        else if (permis && RenvoiJumelleTrip(&Extra))
        {
            ++Index;
        }
#endif
        else
        {
            // Extra ratee : elle DISPARAIT sans perte de vie ni event Miss.
            // Oracle : la vie ne tombe que quand balls est VIDE
            // (game.gd:740-741) ; ici la primaire existe toujours.
            State.ExtraBalls.RemoveAt(Index);
        }
    }
}

uint32 FRicocheySimulation::NextRandom()
{
    uint32 Value = (State.RandomState += 0x6D2B79F5u);
    Value = (Value ^ (Value >> 15u)) * (Value | 1u);
    Value ^= Value + ((Value ^ (Value >> 7u)) * (Value | 61u));
    return Value ^ (Value >> 14u);
}

float FRicocheySimulation::NextSignedUnit()
{
    return static_cast<float>(NextRandom() & 0x00ffffffu) / 8388607.5f - 1.0f;
}

void FRicocheySimulation::StepFixed(const FRicocheyInputFrame& Input)
{
    ++State.Tick;
#ifdef RICOCHEY_TRIP
    Trip.releve = -1;
#endif
    constexpr float Dt = static_cast<float>(FixedDeltaSeconds);
    const FVector2D PreviousPaddle = State.Paddle;
    // Cibles absolues (souris/tactile) : positions normalisees, toujours
    // bornees a [-1,1]. Axes RELATIFS (clavier/manette) : borne elargie a
    // +-2 pour laisser la sensibilite utilisateur (x0.25..x2.0, appliquee
    // cote controleur) s'exprimer au-dela de la pleine deflexion — les
    // entrees historiques restent dans [-1,1], trajectoire inchangee.
    const float InputBound = Input.bPaddleAbsolute ? 1.0f : 2.0f;
    const FVector2D PaddleInput(
        FMath::Clamp(Input.PaddleX, -InputBound, InputBound),
        FMath::Clamp(Input.PaddleY, -InputBound, InputBound));
    if (Input.bPaddleAbsolute)
    {
        // Touch and mouse coordinates are targets, exactly like
        // Paddle.set_from_normalized() in the Godot reference.
        State.Paddle = PaddleInput;
    }
    else
    {
        // Keyboard/gamepad axes remain relative movement controls.
        State.Paddle += PaddleInput * (1.65f * Dt);
    }
    State.Paddle.X = FMath::Clamp(State.Paddle.X, -1.0f, 1.0f);
    State.Paddle.Y = FMath::Clamp(State.Paddle.Y, -1.0f, 1.0f);
    // Approximation deterministe du delta raquette PAR FRAME DE RENDU : la
    // souris n'actualise l'entree qu'une frame sur deux a 60 fps ; la somme
    // geometrique (alpha 0,5) converge vers le delta de frame comme pad.vx
    // dans l'oracle. Sert au lift et au spin du catch.
    State.SmoothedPaddleDelta =
        State.SmoothedPaddleDelta * 0.5f + (State.Paddle - PreviousPaddle);

    // Meme echelle que les stages Godot : avance 500, boost x2.8.
    const float DifficultySpeed = Difficulty == 0 ? 0.90f : Difficulty == 2 ? 1.12f : 1.0f;
    float Croisiere=500.0f;
#if defined(RICOCHEY_FERRO_CORE)
    if(CroisiereRapide)Croisiere=525.0f;
#endif
#ifdef RICOCHEY_TRIP
    // Envol : le vaisseau avance seul, sans à-coup ; la boule est à l'abri.
    const bool bVolSeul = Trip.actif && Trip.croisiere >= 0.0f;
    const float AllureBoule = Trip.actif ? Trip.rythme : 1.0f;
    // Quand le temps ralentit (Dub), il ralentit pour la boule et pour le
    // vaisseau : en avançant, on ne rattrape pas une boule devenue lente.
    const float TargetSpeed = bVolSeul ? Trip.croisiere
        : (Input.bBoost ? 1400.0f : (Input.bAdvance ? Croisiere : 0.0f)) * DifficultySpeed * AllureBoule;
    const float Acceleration = bVolSeul ? Trip.acceleration : (Input.bBoost ? 2100.0f : 1300.0f) * DifficultySpeed;
#else
    const float TargetSpeed = (Input.bBoost ? 1400.0f : (Input.bAdvance ? Croisiere : 0.0f)) * DifficultySpeed;
    const float Acceleration = (Input.bBoost ? 2100.0f : 1300.0f) * DifficultySpeed;
    constexpr float AllureBoule = 1.0f;
#endif
    State.Speed = FMath::FInterpConstantTo(State.Speed, TargetSpeed, Dt, Acceleration);
    if (State.BallDepth > 0.0f && State.BallDepth < 320.0f && State.BallDepthVelocity > 0.0f
#ifdef RICOCHEY_TRIP
        && !Trip.actif // la boule est emportée avec lui (LoisTrip::portage) : il ne la rattrape jamais
#endif
        )
    {
        // The player may not overtake an outgoing ball and force repeated
        // contacts at the paddle plane.  This is the original 85% near-ball
        // cap from Game._advance_forward().
        State.Speed = FMath::Min(State.Speed, State.BallDepthVelocity * AllureBoule * 0.85f);
    }
#if defined(RICOCHEY_FERRO_CORE)
    if(Input.TravelLimit>=0.0){
        const double libre=FMath::Max(0.0, Input.TravelLimit-State.Travel);
        State.Speed=FMath::Min(State.Speed,float(libre/FixedDeltaSeconds));
    }
#endif
    const double PreviousTravel = State.Travel;
    const double ancienneProfondeur=PreviousTravel+State.BallDepth;
    const auto ancienneBalle=State.Ball;
    State.Travel += static_cast<double>(State.Speed) * FixedDeltaSeconds;
    // Même distance physique et même report; le barème FERRO compte les
    // mètres plutôt que les centimètres de l'oracle.
    const double DistanceCm = State.Travel - PreviousTravel;
    State.DistanceScoreCarry += static_cast<float>(ScoreFerro() ? DistanceCm / 100.0 : DistanceCm);
    if (State.DistanceScoreCarry >= 1.0f)
    {
        const int32 Earned = FMath::FloorToInt(State.DistanceScoreCarry);
        State.DistanceScoreCarry -= static_cast<float>(Earned);
        State.Score += Earned;
    }

    // Timers de l'oracle : combo perime en 3 s, x2 et fog decomptent.
    if (State.Combo > 0)
    {
        State.ComboTimer -= Dt;
        if (State.ComboTimer <= 0.0f)
        {
            State.Combo = 0;
            State.ComboTimer = 0.0f;
        }
    }
    State.ScoreMultiplierTime = FMath::Max(0.0f, State.ScoreMultiplierTime - Dt);
    State.FogTime = FMath::Max(0.0f, State.FogTime - Dt);
    State.GlueArmTime = FMath::Max(0.0f, State.GlueArmTime - Dt);
    State.PierceTime = FMath::Max(0.0f, State.PierceTime - Dt);
    State.FastTime = FMath::Max(0.0f, State.FastTime - Dt);

    // Timer de stage avec consequence (game.gd:666-671) : le budget repart
    // AVANT la sanction ; grace de deux timeouts sur les stages 1-2.
#ifdef RICOCHEY_TRIP
    if (!Trip.actif) // l'essai n'a pas de chronomètre
#endif
    State.StageTime -= Dt;
    if (State.StageTime <= 0.0f)
    {
        const float DifficultyTime = Difficulty == 0 ? 1.18f : Difficulty == 2 ? 0.88f : 1.0f;
        State.StageTime = StageTimeBudget(State.Stage) * DifficultyTime;
        ++State.TimeoutCount;
        Emit(ERicocheySimEvent::Timeout, 1.0f);
        if ((State.Stage >= 2 || State.TimeoutCount > 2) && !Input.bGodMode)
        {
            LoseLifeGuarded();
            // Oracle (_lose_life) : TOUTE perte de vie RE-SERT la balle.
            // Sans ce re-service, une geometrie degeneree (balle coincee
            // contre un mur a bout portant) survivait aux morts du timer.
            State.bBallStuck = false;
            State.StuckHoldTime = 0.0f;
            ServirEnZoneLibre(Input);
        }
    }

    // Twin (game.gd:672-675 et 691-692) : TTL et poursuite au pas fixe, AVANT
    // l'integration des balles et Y COMPRIS quand la primaire est collee —
    // l'oracle met la twin a jour hors de la boucle des balles.
    UpdateTwin(Dt);

#ifdef RICOCHEY_TRIP
    if (Trip.actif && Trip.abri)
    {
        // Le sommet marque une pause entre deux services.
        State.bAdvanceWasHeld = Input.bAdvance;
        return;
    }
    if (Trip.actif && State.bServiceDiffere && Trip.attente > 0.0f)
    {
        // Après un raté : la vitre reste vide un instant, puis porte une boule.
        Trip.attente -= Dt;
        State.Ball = PositionServiceRaquette();
        State.BallDepth = 1.0f;
        State.BallDepthVelocity = 0.0f;
        State.BallVelocity = FVector2D::ZeroVector;
        State.BallSpin = FVector2D::ZeroVector;
        State.bAdvanceWasHeld = Input.bAdvance;
        if (Trip.attente <= 0.0f)
        {
            // La boule n'est posée sur la vitre que là où elle tient hors de la cloison :
            // posée dans la matière, elle n'en repartait plus jamais (contrôle, 13 parties sur 40).
            // Elle paraît dès que la vitre passe devant l'ouverture.
            if (!Input.SortieSphereLibre || Input.SortieSphereLibre(Input.ContexteRaquette, PositionServiceRaquette(), State.Travel + 1.)) tenirBouleTrip();
            else Trip.attente = Dt * 0.5f;
        }
        return;
    }
#endif
    if (State.bServiceDiffere)
    {
        ServirEnZoneLibre(Input);
        State.bAdvanceWasHeld = Input.bAdvance;
        // La pause du service concerne uniquement la principale :
        // extras, jumelle, joueur et horloge poursuivent leur pas normal.
        StepExtraBalls(Dt,Input,PreviousTravel);
        CollectPowerUps();
        return;
    }

    if (State.bBallStuck)
    {
        // La raquette peut toujours bouger, mais elle ne peut pas faire
        // traverser une paroi à la bille tenue. Tester avant de publier
        // la position : tester seulement à la relance ouvrait un passage
        // en laissant la bille franchir la matière au tick précédent.
        auto voulue=PositionServiceRaquette();
        bool deplacementLibre=true;
#if defined(RICOCHEY_FERRO_CORE)
        if(Input.ContactBilleCollee)
            deplacementLibre=Input.ContactBilleCollee(Input.ContexteRaquette,
                ancienneBalle,ancienneProfondeur,voulue,State.Travel+1.);
#endif
        State.Ball=voulue;
        State.BallDepth = 1.0f;
        State.BallDepthVelocity = 0.0f;
        State.BallVelocity = FVector2D::ZeroVector;
        State.BallSpin = FVector2D::ZeroVector;
        State.StuckHoldTime += Dt;
        const bool bLaunchTap = Input.bLaunch || (Input.bAdvance && !State.bAdvanceWasHeld);
#ifdef RICOCHEY_TRIP
        const float Tenue = Trip.actif ? Trip.tenue : 2.0f;
#else
        constexpr float Tenue = 2.0f;
#endif
        if ((bLaunchTap || State.StuckHoldTime >= Tenue) && deplacementLibre &&
            ContactPermis(Input,ancienneBalle,ancienneProfondeur,State.Ball,State.Travel+1.))
        {
            State.bBallStuck = false;
            State.StuckHoldTime = 0.0f;
            State.BallVelocity = FVector2D(State.Lives % 2 == 0 ? -0.48f : 0.48f, 0.36f);
#ifdef RICOCHEY_TRIP
            // Sans vies, c'est le compte des échanges qui alterne le côté du départ.
            if (Trip.actif)
            {
                // La boule servie ne part jamais droit, et jamais deux fois pareil : une vitre
                // qui ne bouge pas finit par la manquer (avant, elle rattrapait sa propre boule
                // et ne perdait jamais). Le biais reste petit : un geste court suffit.
                const uint32 n = static_cast<uint32>(Trip.services++);
                const float tour = 2.3999632f * static_cast<float>(n) + 0.7f; // angle d'or : aucune suite ne se répète
                // Elle part du côté où il y a de la place : contre un mur, elle rebondirait
                // et reviendrait d'elle-même sur la vitre.
                // La toute première part vers la droite, où le premier mur est plein (essai/trip/MursTrip.hpp).
                const float sens = n == 0 && State.Paddle.X < 0.5 ? 1.0f : State.Paddle.X > 0.08 ? -1.0f : State.Paddle.X < -0.08 ? 1.0f : (n % 2 == 0 ? 1.0f : -1.0f);
                State.BallVelocity = FVector2D(sens * (Trip.biais + 0.05f * FMath::Sin(tour)), 0.24f * FMath::Sin(tour * 1.7f + 1.0f));
            }
#endif
            State.BallDepthVelocity = LaunchSpeed(State.Stage);
            Emit(ERicocheySimEvent::PaddleCatch, 0.55f);
        }
        State.bAdvanceWasHeld = Input.bAdvance;
        // Les extras du bonus Multi continuent de voler pendant que la
        // primaire est collee (balles independantes dans l'oracle).
        StepExtraBalls(Dt,Input,PreviousTravel);
        CollectPowerUps();
        return;
    }
    State.bAdvanceWasHeld = Input.bAdvance;
    ApplyMagnets(Dt);
    // Physique factorisee (vague 3) : spin persistant (ball.gd:49-53), derive
    // laterale, rebonds parois, profondeur et far bounce — appliquee a la
    // primaire ici, puis a chaque ExtraBall dans StepExtraBalls.
    // Les aimants (ApplyMagnets, au-dessus) ne s'appliquent qu'a la PRIMAIRE :
    // fidele a l'esprit, simplicite phase A.
    StepBallPhysics(
        State.Ball, State.BallVelocity, State.BallDepth,
        State.BallDepthVelocity, State.BallSpin, Dt);
    bool bPrimaryMissed = false;
    if (State.BallDepth <= 0.0f)
    {
        bool decolleEnZoneLibre=true;
#if defined(RICOCHEY_FERRO_CORE)
        if(Input.SortieSphereLibre)decolleEnZoneLibre=Input.SortieSphereLibre(
            Input.ContexteRaquette,State.Ball,State.Travel+1.);
#endif
#ifdef RICOCHEY_TRIP
        // Le dernier trajet de la boule traverse-t-il de la matière ?
        const bool cheminLibre=ContactPermis(
            Input,ancienneBalle,ancienneProfondeur,State.Ball,State.Travel+1.);
        // Dans l'essai, une vitre bien placée ne perd jamais : même quand le
        // plan de la vitre est dans l'épaisseur d'une cloison, elle renvoie.
        // La partie replace ensuite la boule hors de la matière, comme pour
        // tout rebond sur cette cloison.
        const bool gene=!(decolleEnZoneLibre&&cheminLibre);
        const bool permis=Trip.actif||!gene;
#else
        const bool permis=decolleEnZoneLibre&&ContactPermis(
            Input,ancienneBalle,ancienneProfondeur,State.Ball,State.Travel+1.);
#endif
        bool prise = permis && PaddleCoversBall() && State.GlueArmTime > 0.0f;
#if defined(RICOCHEY_FERRO_CORE)
        if(prise&&Input.ContactBilleCollee){
            // Au dernier pas de retour, le centre peut encore passer mais
            // le bord empiéter sur la caisse. Vérifier également l'appui
            // précédent à la profondeur de prise. Sans point sûr, garder
            // la Colle armée pour la suite et faire le renvoi ordinaire.
            const auto autorisee=[&](FVector2D& cible){
                return Input.ContactBilleCollee(Input.ContexteRaquette,
                    ancienneBalle,ancienneProfondeur,cible,State.Travel+1.);
            };
            auto cible=State.Ball;
            if(!autorisee(cible)){
                auto appui=cible; // le refus propose le dernier point tenu
                prise=autorisee(appui)&&PaddleCoversPoint(PaddleWorldPosition(),BallWorldPositionOf(appui));
                if(prise)State.Ball=appui;
            }
        }
#endif
        if (prise)
        {
            // COLLE consommee a la capture (game.gd:1677-1680) : la balle
            // se colle a la raquette AU LIEU du renvoi — pas de volley, pas
            // de combo, relance par appui ou 2 s de maintien.
            State.GlueArmTime = 0.0f;
            State.bBallStuck = true;
            State.StuckHoldTime = 0.0f;
            State.BallDepth = 1.0f;
            State.BallDepthVelocity = 0.0f;
            State.BallVelocity = FVector2D::ZeroVector;
            State.BallSpin = FVector2D::ZeroVector;
            Emit(ERicocheySimEvent::PaddleCatch, 0.62f, true);
        }
        else if (permis && PaddleCoversBall())
        {
            // Refonte fidele du catch de l'oracle (game.gd:1670-1719) :
            // biseau lineaire PAD_SIDE_MULT=10, lift PAD_LIFT=1.6, spin
            // persistant PAD_SPIN=4.2, chanfrein 45 degres au bord (>0,72),
            // coup anti-blocage deterministe, vitesses par stage.
            const FVector2D Offset = BallWorldPosition() - PaddleWorldPosition();
            const float PaddleHalf = GetEffectivePaddleHalf(WorldHalfExtents);
            const float Coverage = FMath::Max(
                1.0f,
                PaddleHalf + FRicocheyOriginalArtSpec::BallGameplayRadius);
            const float BallR = FRicocheyOriginalArtSpec::BallGameplayRadius;
            const float ScaleX = FMath::Max(40.0f, WorldHalfExtents.X - BallR);
            const float ScaleY = FMath::Max(40.0f, WorldHalfExtents.Y - BallR);
            const float FrameDeltaX = static_cast<float>(State.SmoothedPaddleDelta.X)
                * FMath::Max(0.0f, static_cast<float>(WorldHalfExtents.X) - PaddleHalf);
            const float FrameDeltaY = static_cast<float>(State.SmoothedPaddleDelta.Y)
                * FMath::Max(0.0f, static_cast<float>(WorldHalfExtents.Y) - PaddleHalf);
            float VxWorld = FMath::Clamp(
                static_cast<float>(Offset.X) * 10.0f + FrameDeltaX * 1.6f, -1300.0f, 1300.0f);
            float VyWorld = FMath::Clamp(
                static_cast<float>(Offset.Y) * 10.0f + FrameDeltaY * 1.6f, -1300.0f, 1300.0f);
            const float EdgeX = static_cast<float>(Offset.X) / Coverage;
            const float EdgeY = static_cast<float>(Offset.Y) / Coverage;
            const float AbsDepthSpeed = FMath::Abs(State.BallDepthVelocity);
            if (FMath::Abs(EdgeX) > 0.72f)
            {
                VxWorld = FMath::Clamp(
                    VxWorld + FMath::Sign(EdgeX) * AbsDepthSpeed
                        * FMath::SmoothStep(0.72f, 1.0f, FMath::Abs(EdgeX)),
                    -FMath::Max(1300.0f, AbsDepthSpeed),
                    FMath::Max(1300.0f, AbsDepthSpeed));
            }
            if (FMath::Abs(EdgeY) > 0.72f)
            {
                VyWorld = FMath::Clamp(
                    VyWorld + FMath::Sign(EdgeY) * AbsDepthSpeed
                        * FMath::SmoothStep(0.72f, 1.0f, FMath::Abs(EdgeY)),
                    -FMath::Max(1300.0f, AbsDepthSpeed),
                    FMath::Max(1300.0f, AbsDepthSpeed));
            }
            State.BallDepth = 1.0f;
            State.BallDepthVelocity = FMath::Min(
                BallSpeedCap(State.Stage),
                FMath::Max(LaunchSpeed(State.Stage), AbsDepthSpeed));
            // Anti-blocage : un volley parfait au centre a vitesse plafond
            // recoit un coup lateral de 320, alterne par parite des volleys.
            if (State.BallDepthVelocity >= BallSpeedCap(State.Stage) * 0.985f
                && FMath::Abs(VxWorld) < 140.0f && FMath::Abs(VyWorld) < 140.0f)
            {
                VxWorld += State.Volleys % 2 == 0 ? 320.0f : -320.0f;
            }
            State.BallVelocity.X = VxWorld / ScaleX;
            State.BallVelocity.Y = VyWorld / ScaleY;
            State.BallSpin.X = FrameDeltaX * 4.2f / ScaleX;
            State.BallSpin.Y = FrameDeltaY * 4.2f / ScaleY;
            ++State.Volleys;
            ++State.Bounces;
            ++State.Combo;
            State.ComboTimer = 3.0f;
            State.Score += Gain(ScoreFerro() ? 2 * FMath::Min(State.Combo, 3) : 50 * FMath::Min(State.Combo, 20));
            // Attrape in extremis pres du bord du cadre : seuil ET bonus de
            // l'oracle (game.gd:1683-1689, PERFECT = +120).
            // Garder exactement le calcul double/float historique pour que le
            // seuil PERFECT et les fingerprints restent bit-identiques.
            const double ContactMagnitude =
                FMath::Max(FMath::Abs(Offset.X), FMath::Abs(Offset.Y));
            const bool bClutch = ContactMagnitude > Coverage * 0.78f;
            if (bClutch)
            {
                State.Score += Gain(ScoreFerro() ? 6 : 120);
            }
            const ERicocheyPaddleCatchQuality CatchQuality = bClutch
                ? ERicocheyPaddleCatchQuality::ClutchEdge
                : ContactMagnitude <= Coverage * 0.20f
                    ? ERicocheyPaddleCatchQuality::CleanCenter
                    : ERicocheyPaddleCatchQuality::Standard;
            Emit(
                ERicocheySimEvent::PaddleCatch,
                FMath::Clamp(0.55f + FMath::Abs(State.BallDepthVelocity) / 5200.0f, 0.55f, 1.0f),
                bClutch,
                static_cast<int32>(CatchQuality));
#ifdef RICOCHEY_TRIP
            if (Trip.actif)
            {
                // Angle de renvoi adouci : la boule part moins de côté.
                State.BallVelocity *= Trip.angle;
                State.BallSpin *= Trip.angle;
            }
            MarquerRenvoiTrip();
#endif
        }
        else if (permis && State.bTwinActive
            && PaddleCoversPoint(TwinWorldPosition(), BallWorldPosition()))
        {
            // Twin sur la primaire (game.gd:1665-1666) : renvoi NU meme si la
            // raquette principale ne couvre pas. La twin NE CONSOMME PAS la
            // colle armee (game.gd:1677 : glue ignoree quand isTwin) et ne
            // colle jamais — GlueArmTime reste intact.
            PlainReturn(
                State.Ball, State.BallVelocity, State.BallDepth,
                State.BallDepthVelocity, State.BallSpin, TwinWorldPosition());
#ifdef RICOCHEY_TRIP
            MarquerRenvoiTrip();
#endif
        }
#ifdef RICOCHEY_TRIP
        else if (permis && RenvoiJumelleTrip())
        {
            // Prisme : une vitre jumelle a renvoyé la boule.
        }
        else if (Trip.actif && (Trip.filet || !cheminLibre))
        {
            // La boule a fini dans la matière d'une cloison, pas dans le vide :
            // un mur plein n'est jamais traversé, elle y rebondit et repart.
            State.BallDepth = 1.0f;
            State.BallDepthVelocity = FMath::Abs(State.BallDepthVelocity);
            ++State.Bounces;
            // Rebond de paroi, sans axe latéral (Aux = 4 : cloison au plan de la vitre).
            Emit(ERicocheySimEvent::WallBounce, State.Ball, State.BallDepth, 0.6f, false, cheminLibre ? 5 : 4);
        }
#endif
        else
        {
            // Resolution DIFFEREE apres le pas des extras : une extra encore
            // vivante promeut au lieu de couter une vie (oracle : on ne perd
            // une vie que quand balls est vide, game.gd:740-741).
            bPrimaryMissed = true;
        }
#ifdef RICOCHEY_TRIP
        // Essais : contacts qu'une cloison gênait et que le jeu d'origine aurait comptés perdus.
        if (Trip.actif && gene && !bPrimaryMissed) ++Trip.contactsGenes;
#endif
    }

    StepExtraBalls(Dt,Input,PreviousTravel);

    if (bPrimaryMissed)
    {
        if (!State.ExtraBalls.IsEmpty())
        {
            // PROMOTION : la premiere ExtraBall (deja avancee ce tick, comme
            // les survivantes de l'oracle) devient la primaire — pas de perte
            // de vie, pas d'event Miss, combo intact.
            const FRicocheySimExtraBall Promoted = State.ExtraBalls[0];
            State.ExtraBalls.RemoveAt(0);
#ifdef RICOCHEY_TRIP
            if (Trip.actif) Trip.releve = Promoted.origineTrip;
#endif
            State.Ball = Promoted.Ball;
            State.BallVelocity = Promoted.BallVelocity;
            State.BallDepth = Promoted.BallDepth;
            State.BallDepthVelocity = Promoted.BallDepthVelocity;
            State.BallSpin = Promoted.BallSpin;
        }
#ifdef RICOCHEY_TRIP
        else if (Trip.actif)
        {
            // Raté sans vie perdue. L'évènement porte le point exact où la
            // boule a traversé le plan de la vitre ; une boule revient ensuite.
            const double Depuis = ancienneProfondeur - State.Travel;
            const double Vers = static_cast<double>(State.BallDepth);
            const double Alpha = Depuis > Vers ? FMath::Clamp(Depuis / (Depuis - Vers), 0.0, 1.0) : 1.0;
            const FVector2D Traversee = FMath::Lerp(ancienneBalle, State.Ball, static_cast<float>(Alpha));
            State.Combo = 0;
            State.ComboTimer = 0.0f;
            Emit(ERicocheySimEvent::PaddleMiss, Traversee, 0.0f, 1.0f);
            State.bServiceDiffere = true;
            Trip.attente = Trip.pause;
            State.Ball = PositionServiceRaquette();
            State.BallDepth = 1.0f;
            State.BallDepthVelocity = 0.0f;
            State.BallVelocity = FVector2D::ZeroVector;
            State.BallSpin = FVector2D::ZeroVector;
        }
#endif
        else
        {
            if (!Input.bGodMode)
            {
                LoseLifeGuarded();
            }
            else
            {
                State.Combo = 0;
                State.ComboTimer = 0.0f;
            }
            ServirEnZoneLibre(Input);
            Emit(ERicocheySimEvent::PaddleMiss, 1.0f);
        }
    }

    CollectPowerUps();

    if (State.Tick % 600 == 0)
    {
        const auto variation=FVector2D(NextSignedUnit(), NextSignedUnit()) * 0.035f;
#ifdef RICOCHEY_VOYAGE_VIRAGE
        // Conserver le tirage qui cadence la campagne sans imprimer
        // de changement de cap artificiel à la bille monde.
        if(DebutVirage>0.)return;
#endif
        State.BallVelocity += variation;
        State.BallVelocity.X = FMath::Clamp(State.BallVelocity.X, -0.72f, 0.72f);
        State.BallVelocity.Y = FMath::Clamp(State.BallVelocity.Y, -0.62f, 0.62f);
    }
    // L'ancienne formule relationnelle max(travel+bounces*50+stage*1000) est
    // remplacee par le score de distance exact de l'oracle (plus haut).
}

void FRicocheySimulation::SetWorldHalfExtents(const FVector2D& InWorldHalfExtents)
{
    const float Minimum = FRicocheyOriginalArtSpec::BallGameplayRadius + 1.0f;
    WorldHalfExtents.X = FMath::Max(Minimum, InWorldHalfExtents.X);
    WorldHalfExtents.Y = FMath::Max(Minimum, InWorldHalfExtents.Y);
}

float FRicocheySimulation::GetEffectivePaddleHalf(const FVector2D& InWorldHalfExtents) const
{
    const float DifficultyScale = Difficulty == 0 ? 2.0f : Difficulty == 2 ? 0.5f : 1.0f;
#ifdef RICOCHEY_TRIP
    if (Trip.actif && Trip.vitre > 0.0f)
    {
        return FMath::Clamp(
            Trip.vitre * 0.5f,
            45.0f,
            FMath::Min(
                static_cast<float>(FMath::Max(45.0, InWorldHalfExtents.X)),
                static_cast<float>(FMath::Max(45.0, InWorldHalfExtents.Y))));
    }
    const int32 StagePourTaille = Trip.actif ? Trip.palier : State.Stage;
#else
    const int32 StagePourTaille = State.Stage;
#endif
    const float StageScale = FMath::Max(
        0.45f,
        1.0f - 0.01f * FMath::FloorToFloat(static_cast<float>(StagePourTaille) / 2.0f));
    // PaddleBonusScale = bonus bigger/smaller de l'oracle ; plancher absolu 45
    // pour que la raquette reste jouable, rendu = hitbox comme toujours.
    return FMath::Clamp(
        FRicocheyOriginalArtSpec::PaddleHalfExtent * DifficultyScale * StageScale * State.PaddleBonusScale,
        45.0f,
        FMath::Min(
            static_cast<float>(FMath::Max(45.0, InWorldHalfExtents.X)),
            static_cast<float>(FMath::Max(45.0, InWorldHalfExtents.Y))));
}

FVector2D FRicocheySimulation::BallWorldPosition() const
{
    return BallWorldPositionOf(State.Ball);
}

FVector2D FRicocheySimulation::BallWorldPositionOf(const FVector2D& NormalizedBall) const
{
    const float BallRadius = FRicocheyOriginalArtSpec::BallGameplayRadius;
    return FVector2D(
        NormalizedBall.X * FMath::Max(40.0f, WorldHalfExtents.X - BallRadius),
        NormalizedBall.Y * FMath::Max(40.0f, WorldHalfExtents.Y - BallRadius));
}

FVector2D FRicocheySimulation::PaddleWorldPosition() const
{
    const float PaddleHalf = GetEffectivePaddleHalf(WorldHalfExtents);
    return FVector2D(
        State.Paddle.X * FMath::Max(0.0f, WorldHalfExtents.X - PaddleHalf),
        State.Paddle.Y * FMath::Max(0.0f, WorldHalfExtents.Y - PaddleHalf));
}

FVector2D FRicocheySimulation::TwinWorldPosition() const
{
    // La twin partage la demi-raquette EFFECTIVE de la principale (meme
    // Paddle.new() dans l'oracle) : meme mapping normalise -> monde.
    const float PaddleHalf = GetEffectivePaddleHalf(WorldHalfExtents);
    return FVector2D(
        State.TwinPaddle.X * FMath::Max(0.0f, WorldHalfExtents.X - PaddleHalf),
        State.TwinPaddle.Y * FMath::Max(0.0f, WorldHalfExtents.Y - PaddleHalf));
}

bool FRicocheySimulation::PaddleCoversBall() const
{
    return PaddleCoversPoint(PaddleWorldPosition(), BallWorldPosition());
}

bool FRicocheySimulation::PaddleCoversPoint(
    const FVector2D& PaddleWorld,
    const FVector2D& BallWorld) const
{
    // Meme formule de couverture pour la principale, la twin et les extras.
    const FVector2D Delta = BallWorld - PaddleWorld;
    const float Coverage = GetEffectivePaddleHalf(WorldHalfExtents)
        + FRicocheyOriginalArtSpec::BallGameplayRadius;
    return FMath::Abs(Delta.X) <= Coverage && FMath::Abs(Delta.Y) <= Coverage;
}

FVector2D FRicocheySimulation::PositionServiceRaquette() const
{
    const FVector2D PaddleWorld = PaddleWorldPosition();
    const float r = FRicocheyOriginalArtSpec::BallGameplayRadius;
    return FVector2D(
        FMath::Clamp(PaddleWorld.X / FMath::Max(40.0f, WorldHalfExtents.X-r), -0.92f, 0.92f),
        FMath::Clamp(PaddleWorld.Y / FMath::Max(40.0f, WorldHalfExtents.Y-r), -0.78f, 0.78f));
}

void FRicocheySimulation::ServirEnZoneLibre(const FRicocheyInputFrame& Input)
{
    const auto point=PositionServiceRaquette();
    const double z=State.Travel+1.;
    bool volumeLibre=true;
#if defined(RICOCHEY_FERRO_CORE)
    if(Input.SortieSphereLibre)volumeLibre=Input.SortieSphereLibre(Input.ContexteRaquette,point,z);
#ifdef RICOCHEY_VOYAGE_VIRAGE
    if(volumeLibre&&Input.ServiceHorsObstacle)
        volumeLibre=Input.ServiceHorsObstacle(Input.ContexteRaquette,point,z);
#endif
#endif
    if (volumeLibre&&ContactPermis(Input,point,z,point,z))
    {
        ResetBallOnPaddle();
        return;
    }
    State.bServiceDiffere=true;
    State.Ball = point;
    State.BallDepth = 1.0f;
    State.BallDepthVelocity = 0.0f;
    State.BallVelocity = FVector2D::ZeroVector;
    State.BallSpin = FVector2D::ZeroVector;
}

#ifdef RICOCHEY_TRIP
void FRicocheySimulation::tenirBouleTrip()
{
    Trip.attente = 0.0f;
    State.bServiceDiffere = false;
    State.bBallStuck = true;
    State.StuckHoldTime = 0.0f;
    State.Ball = PositionServiceRaquette();
    State.BallDepth = 1.0f;
    State.BallDepthVelocity = 0.0f;
    State.BallVelocity = FVector2D::ZeroVector;
    State.BallSpin = FVector2D::ZeroVector;
}

FVector2D FRicocheySimulation::vitreJumelleTrip(const int32 i) const
{
    // Miroirs par rapport au centre du couloir : gauche-droite, puis haut-bas.
    return FVector2D(i == 2 ? State.Paddle.X : -State.Paddle.X, i == 1 ? State.Paddle.Y : -State.Paddle.Y);
}

void FRicocheySimulation::MarquerRenvoiTrip()
{
    if (!Events.IsEmpty() && Events.Last().Type == ERicocheySimEvent::PaddleCatch)
    {
        Events.Last().bVraiRenvoi = true;
        Trip.dernierRenvoi = double(State.Tick);
    }
}

extern "C" bool trip_miroir(int32 Nombre, double Bx, double By, float Portee, double& X, double& Y);

bool FRicocheySimulation::RenvoiJumelleTrip(FRicocheySimExtraBall* Extra)
{
    if (!Trip.actif || Trip.vitres < 2)
    {
        return false;
    }
    FVector2D& Balle = Extra ? Extra->Ball : State.Ball;
    const FVector2D Point = BallWorldPositionOf(Balle);
    FVector2D Centre = PaddleWorldPosition();
    const float Portee = GetEffectivePaddleHalf(WorldHalfExtents) + FRicocheyOriginalArtSpec::BallGameplayRadius;
    if (!trip_miroir(Trip.vitres, Point.X, Point.Y, Portee, Centre.X, Centre.Y))
    {
        return false;
    }
    FVector2D& Vitesse = Extra ? Extra->BallVelocity : State.BallVelocity;
    PlainReturn(Balle, Vitesse,
        Extra ? Extra->BallDepth : State.BallDepth,
        Extra ? Extra->BallDepthVelocity : State.BallDepthVelocity,
        Extra ? Extra->BallSpin : State.BallSpin, Centre);
    Vitesse *= Trip.angle;
    MarquerRenvoiTrip();
    // Une boule supplémentaire ne modifie pas les compteurs de la principale.
    if (!Extra)
    {
        ++State.Volleys;
        ++State.Bounces;
    }
    return true;
}
#endif

void FRicocheySimulation::ResetBallOnPaddle()
{
    State.bServiceDiffere=false;
    State.Ball = PositionServiceRaquette();
    State.BallVelocity = FVector2D(State.Lives % 2 == 0 ? -0.48f : 0.48f, 0.36f);
    State.BallDepth = 1.0f;
    State.BallDepthVelocity = LaunchSpeed(State.Stage);
    State.BallSpin = FVector2D::ZeroVector;
}

void FRicocheySimulation::ResetStage(const int32 StageIndex, const bool bKeepScore)
{
    // Ne pas vider Events ici : AdvanceStage() passe par ce chemin alors que
    // le GatePass final du stage n'a pas encore ete draine par le pawn.
    const int32 SavedScore = State.Score;
    const int32 SavedLives = State.Lives;
    State.Stage = FMath::Max(0, StageIndex);
    const float DifficultyTime = Difficulty == 0 ? 1.18f : Difficulty == 2 ? 0.88f : 1.0f;
    State.StageTime = StageTimeBudget(State.Stage) * DifficultyTime;
    State.Travel = 0.0;
    State.Speed = 0.0f;
    State.Paddle = FVector2D::ZeroVector;
    State.Ball = FVector2D(NextSignedUnit() * 0.22f, NextSignedUnit() * 0.18f);
    State.BallVelocity = FVector2D(0.48f, 0.36f);
    State.BallDepth = 0.0f;
    State.BallDepthVelocity = LaunchSpeed(State.Stage);
    State.BallSpin = FVector2D::ZeroVector;
    State.SmoothedPaddleDelta = FVector2D::ZeroVector;
    State.Combo = 0;
    State.ComboTimer = 0.0f;
    State.Score = bKeepScore ? SavedScore : 0;
    State.Lives = bKeepScore ? SavedLives : 5;
    if (!bKeepScore)
    {
        // Run neuf : les etats de bonus et la grace de timeout repartent a zero.
        State.TimeoutCount = 0;
        State.ScoreMultiplierTime = 0.0f;
        State.FogTime = 0.0f;
        State.PaddleBonusScale = 1.0f;
        State.DistanceScoreCarry = 0.0f;
        State.bShield = false;
        State.Volleys = 0;
        State.GlueArmTime = 0.0f;
        State.PierceTime = 0.0f;
        State.FastTime = 0.0f;
        // Run neuf : la twin repart desarmee (vague 3).
        State.bTwinActive = false;
        State.TwinTime = 0.0f;
        State.TwinPaddle = FVector2D::ZeroVector;
    }
    // La balle est reposee : elle ne peut pas rester collee.
    State.bBallStuck = false;
    State.bServiceDiffere = false;
    State.StuckHoldTime = 0.0f;
    // Les balles sont reposees dans TOUS les cas : les extras du bonus Multi
    // ne survivent pas a un ResetStage direct. AdvanceToStage (enchainement
    // continu) les sauve et les restaure explicitement, comme la primaire.
    State.ExtraBalls.Reset();
    PowerUpTaken.Init(false, PowerUps.Num());
}

void FRicocheySimulation::RegisterGateHit(const bool /*bGodMode*/)
{
    // Toucher un mur NE COUTE PAS de vie (les vies ne tombent que sur balle
    // passee derriere soi, timeout, ou mecanique dediee).
    //
    // CORRECTIF 18/07 (un rebond sur un mur donnait un coup d'arret
    // a l'avance). On coupait ici l'avance du joueur (Speed = 0) et le
    // combo. AUCUN des deux n'existe dans l'oracle : _resolve_gate_hit
    // (game.gd:1320) se contente d'emettre l'evenement, et _advance_forward
    // (game.gd:764) recalcule la vitesse depuis le throttle a CHAQUE frame —
    // percuter un mur ne freine donc jamais le joueur. Le combo, lui, n'est
    // remis a zero que sur perte de vie / expiration du timer / continue.
    // Avec la rampe d'acceleration UE (1300 u/s^2), remettre Speed a 0 imposait
    // ~0,38 s pour retrouver 500 : exactement le « coup de stop » ressenti.
    Emit(ERicocheySimEvent::GateHit, 1.0f);
}

void FRicocheySimulation::RegisterGatePass()
{
    ++State.Combo;
    State.ComboTimer = 3.0f;
    State.Score += Gain(ScoreFerro() ? 20 + FMath::Min(State.Combo, 5) * 3 : 100 + State.Combo * 25);
    Emit(ERicocheySimEvent::GatePass, 0.40f);
}

void FRicocheySimulation::RegisterBrickDamage(const bool bBroken)
{
    // Bareme de l'oracle : 75 points par impact de brique, 100 a la casse.
    State.Score += Gain(ScoreFerro() ? (bBroken ? 12 : 6) : (bBroken ? 100 : 75));
}

int32 FRicocheySimulation::BonusTemps() const
{
    const int32 Secondes = FMath::Max(0, FMath::FloorToInt(State.StageTime));
    return ScoreFerro() ? FMath::Min(Secondes, 25) * 2 : Secondes * 100;
}

void FRicocheySimulation::AdvanceToStage(const int32 StageIndex,double avance)
{
    // Passage de stage vivant (game.gd:743-754) : les secondes restantes
    // rapportent 100 points chacune (sans x2), 35 % du reliquat est reporte
    // (plafonne a 12 s), et la fin de chapitre recharge les vies jusqu'a 5.
    const int32 CompletedStage = State.Stage;
    State.Score += BonusTemps();
    const float Carryover = FMath::Clamp(FMath::FloorToFloat(State.StageTime * 0.35f), 0.0f, 12.0f);

    // ENCHAINEMENT CONTINU (16/07 : les niveaux s'enchainent, sans
    // nouvelle scene) : dans l'oracle, stage() derive de
    // playerZ — on TRAVERSE la frontiere en vol. La balle, la raquette,
    // l'avance et le combo survivent au passage ; seul le decor change.
    const FVector2D SavedBall = State.Ball;
    const FVector2D SavedBallVelocity = State.BallVelocity;
    const float SavedBallDepth = State.BallDepth;
    const float SavedBallDepthVelocity = State.BallDepthVelocity;
    const FVector2D SavedBallSpin = State.BallSpin;
    const FVector2D SavedPaddle = State.Paddle;
    const FVector2D SavedSmoothedDelta = State.SmoothedPaddleDelta;
    const float SavedSpeed = State.Speed;
    const int32 SavedVolleys = State.Volleys;
    const int32 SavedCombo = State.Combo;
    const float SavedComboTimer = State.ComboTimer;
    const bool bSavedStuck = State.bBallStuck;
    const bool bSavedService = State.bServiceDiffere;
    const float SavedStuckHold = State.StuckHoldTime;
    // Vague 3 : les extras traversent la frontiere en vol comme la primaire.
    // La twin (bTwinActive/TwinTime/TwinPaddle) n'est PAS touchee par
    // ResetStage(bKeepScore=true) : elle survit sans sauvegarde.
    TArray<FRicocheySimExtraBall> SavedExtraBalls = State.ExtraBalls;

    const int32 SavedScore = State.Score;
    const int32 SavedLives = State.Lives;
    ResetStage(StageIndex, true);
    State.Travel = avance;
    State.Score = SavedScore;
    State.Lives = SavedLives;
    State.StageTime += Carryover;

    State.Ball = SavedBall;
    State.BallVelocity = SavedBallVelocity;
    State.BallDepth = SavedBallDepth;
    State.BallDepthVelocity = FMath::Clamp(
        SavedBallDepthVelocity, -BallSpeedCap(State.Stage), BallSpeedCap(State.Stage));
    State.BallSpin = SavedBallSpin;
    State.Paddle = SavedPaddle;
    State.SmoothedPaddleDelta = SavedSmoothedDelta;
    State.Speed = SavedSpeed;
    State.Volleys = SavedVolleys;
    State.Combo = SavedCombo;
    State.ComboTimer = SavedComboTimer;
    // Les timers de bonus (colle armee, perce, fast) traversent la frontiere
    // avec le reste de l'etat vivant — ils sont deja preserves par
    // ResetStage(bKeepScore=true) ; seule la balle collee est relachee par
    // le repositionnement, on lui rend son etat.
    State.bBallStuck = bSavedStuck;
    State.bServiceDiffere = bSavedService;
    State.StuckHoldTime = SavedStuckHold;
    // Extras re-injectes avec le meme clamp de profondeur que la primaire :
    // le plafond du nouveau stage s'applique a toutes les balles.
    State.ExtraBalls = MoveTemp(SavedExtraBalls);
    for (FRicocheySimExtraBall& Extra : State.ExtraBalls)
    {
        Extra.BallDepthVelocity = FMath::Clamp(
            Extra.BallDepthVelocity, -BallSpeedCap(State.Stage), BallSpeedCap(State.Stage));
    }

    // Recovery de campagne : chapitre de 4 stages termine -> +2 vies jusqu'au
    // stage 10, +1 jusqu'au 20, plus rien ensuite ; jamais au-dela de 5 ni de
    // reduction d'un stock superieur.
    const int32 CompletedNumber = CompletedStage + 1;
    if (CompletedNumber % 4 == 0 && State.Lives < 5)
    {
        const int32 RecoveryGain = CompletedNumber <= 10 ? 2 : CompletedNumber <= 20 ? 1 : 0;
        State.Lives = FMath::Min(5, State.Lives + RecoveryGain);
    }
}

void FRicocheySimulation::RegisterRunWin()
{
    // Victoire "Ultimate Light" : franchir le dernier stage de l'episode.
    State.Score += BonusTemps();
    Emit(ERicocheySimEvent::Win, 1.0f);
}

float FRicocheySimulation::ProfondeurImpact(const double centre) const
{
    const float relative = static_cast<float>(centre - State.Travel);
#ifdef RICOCHEY_TRIP
    // La position du choc vient de la géométrie réellement touchée,
    // y compris si le tir a traversé plusieurs ouvertures.
    if (Trip.actif) return FMath::Max(relative, 0.0f);
#endif
    return FMath::Clamp(relative, 0.0f, 3400.0f);
}

void FRicocheySimulation::ResolveGateLongitudinalHit(
    const double AbsoluteCenterDepth,
    const bool bReflectForward)
{
    State.BallDepth = ProfondeurImpact(AbsoluteCenterDepth);
#ifdef RICOCHEY_TRIP
    // Essai : la boule garde sa vitesse en rebondissant sur une cloison. Le plancher du jeu
    // (1 120 cm/s) la relançait de 24 % près d'un obstacle (contrôle : 558 vers 694 cm/s en Dub).
    const float Magnitude = Trip.actif && Trip.vitesse > 0.0f
        ? Trip.vitesse : FMath::Max(1120.0f, FMath::Abs(State.BallDepthVelocity));
#else
    const float Magnitude = FMath::Max(1120.0f, FMath::Abs(State.BallDepthVelocity));
#endif
    State.BallDepthVelocity = bReflectForward ? Magnitude : -Magnitude;
    // Anti-deadlock a BOUT PORTANT : renvoyee a <60 unites de la raquette,
    // la balle n'a aucun temps lateral et rejouerait EXACTEMENT le meme
    // point a l'infini (41k hits/tick observes au stage 3 en QA). Kick
    // deterministe dans l'esprit de l'anti-pin de l'oracle (±320, parites).
    if (!bReflectForward && State.BallDepth < 60.0f)
    {
        const float BallR = FRicocheyOriginalArtSpec::BallGameplayRadius;
        const float ScaleX = FMath::Max(40.0f, static_cast<float>(WorldHalfExtents.X) - BallR);
        const float ScaleY = FMath::Max(40.0f, static_cast<float>(WorldHalfExtents.Y) - BallR);
        const float MaxSideX = 1300.0f / ScaleX;
        const float MaxSideY = 1300.0f / ScaleY;
        const float KickX = (State.Bounces % 2 == 0 ? 320.0f : -320.0f) / ScaleX;
        const float KickY = (State.Volleys % 2 == 0 ? 192.0f : -192.0f) / ScaleY;
        State.BallVelocity.X = FMath::Clamp(State.BallVelocity.X + KickX, -MaxSideX, MaxSideX);
        State.BallVelocity.Y = FMath::Clamp(State.BallVelocity.Y + KickY, -MaxSideY, MaxSideY);
    }
}

void FRicocheySimulation::ResolveExtraBallLongitudinalHit(
    const int32 ExtraIndex,
    const double AbsoluteCenterDepth,
    const bool bReflectForward,
    const bool bBumper)
{
    if (!State.ExtraBalls.IsValidIndex(ExtraIndex))
    {
        return;
    }
    FRicocheySimExtraBall& Extra = State.ExtraBalls[ExtraIndex];
    Extra.BallDepth = ProfondeurImpact(AbsoluteCenterDepth);
    float Magnitude = FMath::Max(1120.0f, FMath::Abs(Extra.BallDepthVelocity));
    if (bBumper)
    {
        Magnitude = FMath::Min(BallSpeedCap(State.Stage), Magnitude * 1.12f + 150.0f);
        State.Score += ScoreFerro() ? 3 : 50;
    }
    Extra.BallDepthVelocity = bReflectForward ? Magnitude : -Magnitude;
}

float FRicocheySimulation::ProximityReturn(const float Speed, const double AbsolutePlaneDepth) const
{
    static constexpr float ProxReact = 950.0f;
    static constexpr float ProxReturn = 0.32f;

    // Reproduit l'oracle Godot _prox_return (game.gd:320).
    const float Cap = BallSpeedCap(State.Stage);
    const float Ahead = static_cast<float>(AbsolutePlaneDepth - State.Travel);
    if (Ahead <= 0.0f)
    {
        return FMath::Min(Cap, Speed);
    }
    const float Prox = FMath::Max(0.0f, 1.0f - Ahead / ProxReact);
    return FMath::Min(Cap, Speed * (1.0f + ProxReturn * Prox));
}

void FRicocheySimulation::ResolveObstacleLongitudinalHit(
    const double AbsoluteCenterDepth,
    const bool bReflectForward,
    const bool bBumper)
{
    State.BallDepth = ProfondeurImpact(AbsoluteCenterDepth);
    // CORRECTIF 18/07 (un rebond ralentissait un instant, comme si la
    // balle tapait la raquette). L'ancien code FORCAIT la vitesse a au moins
    // 1120 (plancher absent de l'oracle) : un rebond d'obstacle relancait donc
    // la balle comme une prise de raquette. L'oracle (_rebound_from_plane,
    // game.gd:1564) CONSERVE |vz| et applique seulement le retour de proximite
    // quand le plan est proche du joueur.
    // ATTENTION au sens : ici bReflectForward=true signifie que la balle repart
    // VERS LE FOND (profondeur croissante) ; bReflectForward=false = elle revient
    // VERS LE JOUEUR. C'est l'inverse du nom `forward` de l'oracle, ou forward
    // veut dire « elle allait vers le fond et rebondit donc vers le joueur ».
    // Le retour de proximite ne s'applique qu'au renvoi VERS LE JOUEUR.
    const float Magnitude = FMath::Abs(State.BallDepthVelocity);
    if (bBumper)
    {
        // Bumper : boost dedie de l'oracle (game.gd:1528), inchange.
        const float Boosted = FMath::Min(BallSpeedCap(State.Stage), Magnitude * 1.12f + 150.0f);
        State.Score += ScoreFerro() ? 3 : 50;
        State.BallDepthVelocity = bReflectForward ? Boosted : -Boosted;
    }
    else if (!bReflectForward)
    {
        // Vers le joueur = `forward` de l'oracle : proximite active.
        State.BallDepthVelocity = -ProximityReturn(Magnitude, AbsoluteCenterDepth);
    }
    else
    {
        // Vers le fond : simple plafonnement, aucune relance (oracle l.1576).
        State.BallDepthVelocity = FMath::Min(BallSpeedCap(State.Stage), Magnitude);
    }
    // Le combo n'est PLUS casse par un obstacle : l'oracle ne le fait pas
    // (seule une balle ratee/porte le remet a zero).
    ++State.Bounces;
    Emit(bBumper ? ERicocheySimEvent::BumperHit : ERicocheySimEvent::ObstacleHit, bBumper ? 0.92f : 0.80f);
}

#if !UE_BUILD_SHIPPING
void FRicocheySimulation::SetQaState(
    const double Travel,
    const float BallDepth,
    const int32 Score,
    const float StageTime)
{
    State.Travel = FMath::Max(0.0, Travel);
    State.Speed = 0.0f;
    State.BallDepth = FMath::Clamp(BallDepth, 0.0f, 3400.0f);
    State.BallDepthVelocity = 1120.0f;
    State.bServiceDiffere = false;
    State.Ball = FVector2D(0.02f, -0.015f);
    State.Paddle = FVector2D(0.03f, 0.26f);
    State.Score = FMath::Max(0, Score);
    State.StageTime = FMath::Max(0.0f, StageTime);
}

void FRicocheySimulation::SetQaPaddleCollisionState(
    const FVector2D& Ball,
    const FVector2D& Paddle,
    const float BallDepth,
    const float BallDepthVelocity)
{
    State.Speed = 0.0f;
    State.Ball = Ball;
    State.Paddle = Paddle;
    State.BallVelocity = FVector2D::ZeroVector;
    State.BallDepth = BallDepth;
    State.BallDepthVelocity = BallDepthVelocity;
    State.bServiceDiffere = false;
    State.Combo = 0;
}
#endif

uint64 FRicocheySimulation::Fingerprint() const
{
    uint64 Hash = 0xcbf29ce484222325ULL;
    Hash = MixFingerprint(Hash, static_cast<uint64>(State.Tick));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt64(State.Travel * 1000000.0)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.Speed * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.StageTime * 1000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.Paddle.X * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.Paddle.Y * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.Ball.X * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.Ball.Y * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.BallDepth * 1000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.BallDepthVelocity * 1000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(State.Score));
    Hash = MixFingerprint(Hash, static_cast<uint64>(State.Bounces));
    Hash = MixFingerprint(Hash, static_cast<uint64>(State.Stage));
    Hash = MixFingerprint(Hash, static_cast<uint64>(State.Lives));
    Hash = MixFingerprint(Hash, static_cast<uint64>(State.Combo));
    Hash = MixFingerprint(Hash, static_cast<uint64>(State.RandomState));
    Hash = MixFingerprint(Hash, static_cast<uint64>(Difficulty));
    // Bases vague 1 : tout etat de jeu nouveau entre dans l'empreinte complete.
    Hash = MixFingerprint(Hash, static_cast<uint64>(State.TimeoutCount));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.ComboTimer * 1000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.ScoreMultiplierTime * 1000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.FogTime * 1000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.PaddleBonusScale * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.DistanceScoreCarry * 100000.0f)));
    Hash = MixFingerprint(Hash, State.bShield ? 1ULL : 0ULL);
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.BallSpin.X * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.BallSpin.Y * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.SmoothedPaddleDelta.X * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.SmoothedPaddleDelta.Y * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(State.Volleys));
    // Phase 2 : colle/perce/fast et l'etat de balle collee.
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.GlueArmTime * 1000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.PierceTime * 1000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.FastTime * 1000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.StuckHoldTime * 1000.0f)));
    Hash = MixFingerprint(Hash, State.bBallStuck ? 1ULL : 0ULL);
    for (int32 Index = 0; Index < PowerUpTaken.Num(); ++Index)
    {
        Hash = MixFingerprint(Hash, PowerUpTaken[Index] ? static_cast<uint64>(Index) * 2ULL + 3ULL : 1ULL);
    }
    // Vague 3 (multi-balle + twin), APRES tous les champs actuels : on mixe
    // UNIQUEMENT si la twin est active ou si des extras existent — un etat
    // inactif/vide ne contribue RIEN, pour preserver les empreintes goldens
    // des scenarios single-ball anterieurs (choix documente, phase A).
    // TwinPaddle residuelle apres expiration n'est volontairement pas mixee :
    // elle n'a aucun effet gameplay quand la twin est inactive.
    if (State.bTwinActive || !State.ExtraBalls.IsEmpty())
    {
        Hash = MixFingerprint(Hash, State.bTwinActive ? 1ULL : 0ULL);
        Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.TwinTime * 1000.0f)));
        Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.TwinPaddle.X * 100000.0f)));
        Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.TwinPaddle.Y * 100000.0f)));
        Hash = MixFingerprint(Hash, static_cast<uint64>(State.ExtraBalls.Num()));
        for (const FRicocheySimExtraBall& Extra : State.ExtraBalls)
        {
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.Ball.X * 100000.0f)));
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.Ball.Y * 100000.0f)));
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.BallVelocity.X * 100000.0f)));
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.BallVelocity.Y * 100000.0f)));
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.BallDepth * 1000.0f)));
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.BallDepthVelocity * 1000.0f)));
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.BallSpin.X * 100000.0f)));
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.BallSpin.Y * 100000.0f)));
        }
    }
    return Hash;
}

uint64 FRicocheySimulation::TrajectoryFingerprint() const
{
    // Trajectoire pure : stable tant que la physique de la balle, la raquette
    // et le RNG ne changent pas — les refontes de bareme n'y touchent pas.
    uint64 Hash = 0x9e3779b97f4a7c15ULL;
    Hash = MixFingerprint(Hash, static_cast<uint64>(State.Tick));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt64(State.Travel * 1000000.0)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.Speed * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.Paddle.X * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.Paddle.Y * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.Ball.X * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.Ball.Y * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.BallVelocity.X * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.BallVelocity.Y * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.BallDepth * 1000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.BallDepthVelocity * 1000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(State.Stage));
    Hash = MixFingerprint(Hash, static_cast<uint64>(State.RandomState));
    Hash = MixFingerprint(Hash, static_cast<uint64>(Difficulty));
    // Vague 2 : le spin, le delta raquette lisse et la parite de volleys
    // pilotent la trajectoire — ils appartiennent a l'empreinte trajectoire.
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.BallSpin.X * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.BallSpin.Y * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.SmoothedPaddleDelta.X * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.SmoothedPaddleDelta.Y * 100000.0f)));
    Hash = MixFingerprint(Hash, static_cast<uint64>(State.Volleys));
    // Vague 3 : la twin et les extras PILOTENT la trajectoire (renvois nus,
    // promotion). Meme regle que Fingerprint() : contribution UNIQUEMENT si
    // actifs, pour ne pas invalider les empreintes single-ball existantes.
    if (State.bTwinActive || !State.ExtraBalls.IsEmpty())
    {
        Hash = MixFingerprint(Hash, State.bTwinActive ? 1ULL : 0ULL);
        Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.TwinTime * 1000.0f)));
        Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.TwinPaddle.X * 100000.0f)));
        Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(State.TwinPaddle.Y * 100000.0f)));
        Hash = MixFingerprint(Hash, static_cast<uint64>(State.ExtraBalls.Num()));
        for (const FRicocheySimExtraBall& Extra : State.ExtraBalls)
        {
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.Ball.X * 100000.0f)));
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.Ball.Y * 100000.0f)));
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.BallVelocity.X * 100000.0f)));
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.BallVelocity.Y * 100000.0f)));
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.BallDepth * 1000.0f)));
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.BallDepthVelocity * 1000.0f)));
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.BallSpin.X * 100000.0f)));
            Hash = MixFingerprint(Hash, static_cast<uint64>(FMath::RoundToInt(Extra.BallSpin.Y * 100000.0f)));
        }
    }
    return Hash;
}
