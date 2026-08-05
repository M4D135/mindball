#include "RicocheyLevelData.h"

#include "RicocheyTraversalValidator.h"

#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

// Rampe de montee en difficulte, partagee avec les tests (declaree dans le
// header) pour qu'il n'existe qu'UNE table : elle etait recopiee des deux
// cotes, si bien que le test validait sa propre copie et non le code.
//
// La rampe s'arretait au stage 16 et passait ensuite a ILLIMITE : une marche
// d'escalier, pas une progression — le stage 17 lachait d'un coup tout ce que
// le pack contenait, et la campagne de mesure y relevait justement les pics de
// morts (stages 17-18, 20, 23, 28). Elle couvre desormais cette zone palier par
// palier, puis SE RETIRE : au-dela du stage 29 le pack reprend la main. C'est
// delibere — la meme campagne montre zero mort du bot du stage 30 au stage 50,
// donc brider la fin de jeu l'aurait rendue plus molle encore.
int32 RicocheyMovingHoleBudget(const int32 StageNumber)
{
    if (StageNumber <= 4)  { return 0; }
    if (StageNumber <= 8)  { return 1; }
    if (StageNumber <= 12) { return 2; }
    if (StageNumber <= 16) { return 3; }
    if (StageNumber <= 21) { return 4; }
    if (StageNumber <= 25) { return 5; }
    if (StageNumber <= 29) { return 6; }
    return TNumericLimits<int32>::Max();
}

// Meme forme pour les obstacles. Sur l'episode 1 ce dosage ne mord nulle part
// (le pack ne depasse jamais ces budgets) : il est la pour les episodes
// generes, ou rien ne garantit la moderation des premiers stages.
int32 RicocheyMovingObstacleBudget(const int32 StageNumber)
{
    if (StageNumber <= 6)  { return 0; }
    if (StageNumber <= 10) { return 1; }
    if (StageNumber <= 14) { return 2; }
    if (StageNumber <= 19) { return 3; }
    if (StageNumber <= 25) { return 4; }
    return TNumericLimits<int32>::Max();
}

namespace
{
constexpr float PortraitHalfWidth = 360.0f;
constexpr float PortraitHalfHeight = 480.0f;
constexpr float BallRadius = 40.0f;
constexpr float AimMargin = 64.0f;
constexpr float PassageRadius = BallRadius + AimMargin;
constexpr float PaddleWidth = 210.0f;
constexpr float PaddleHeight = 210.0f;
constexpr float ReachMargin = 90.0f;
constexpr float TriangleMinimumWidth = 400.0f;
constexpr float TriangleMinimumHeight = 360.0f;
constexpr float SliderEdgeBuffer = 4.0f;

float Number(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, const float Fallback)
{
    double Value = Fallback;
    return Object.IsValid() && Object->TryGetNumberField(Key, Value) ? static_cast<float>(Value) : Fallback;
}

int32 Integer(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, const int32 Fallback)
{
    return FMath::RoundToInt(Number(Object, Key, static_cast<float>(Fallback)));
}

bool Boolean(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, const bool Fallback)
{
    bool Value = Fallback;
    return Object.IsValid() && Object->TryGetBoolField(Key, Value) ? Value : Fallback;
}

FString String(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, const FString& Fallback = FString())
{
    FString Value;
    return Object.IsValid() && Object->TryGetStringField(Key, Value) ? Value : Fallback;
}

TSharedPtr<FJsonObject> ObjectField(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key)
{
    const TSharedPtr<FJsonObject>* Value = nullptr;
    return Object.IsValid() && Object->TryGetObjectField(Key, Value) && Value != nullptr ? *Value : nullptr;
}

const TArray<TSharedPtr<FJsonValue>>* ArrayField(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key)
{
    const TArray<TSharedPtr<FJsonValue>>* Value = nullptr;
    return Object.IsValid() && Object->TryGetArrayField(Key, Value) ? Value : nullptr;
}

TSharedPtr<FJsonObject> JsonObject(const TSharedPtr<FJsonValue>& Value)
{
    return Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
}

TSharedPtr<FJsonObject> HoleToJson(const FRicocheyHoleData& Hole)
{
    TSharedPtr<FJsonObject> Out = MakeShared<FJsonObject>();
    Out->SetStringField(TEXT("shape"), Hole.Shape);
    Out->SetNumberField(TEXT("rot"), Hole.Rotation);
    Out->SetNumberField(TEXT("x"), Hole.X);
    Out->SetNumberField(TEXT("y"), Hole.Y);
    Out->SetNumberField(TEXT("w"), Hole.Width);
    Out->SetNumberField(TEXT("h"), Hole.Height);
    Out->SetStringField(TEXT("mode"), Hole.Mode);
    Out->SetStringField(TEXT("axis"), Hole.Axis);
    Out->SetNumberField(TEXT("period"), Hole.Period);
    Out->SetNumberField(TEXT("amp"), Hole.Amplitude);
    Out->SetNumberField(TEXT("phase"), Hole.Phase);
    Out->SetNumberField(TEXT("open_t"), Hole.OpenTime);
    Out->SetNumberField(TEXT("close_t"), Hole.CloseTime);
    Out->SetNumberField(TEXT("trans_t"), Hole.TransitionTime);
    return Out;
}

TSharedPtr<FJsonObject> GateToJson(const FRicocheyGateData& Gate)
{
    TSharedPtr<FJsonObject> Out = MakeShared<FJsonObject>();
    Out->SetStringField(TEXT("id"), Gate.Id);
    Out->SetNumberField(TEXT("z"), Gate.Z);
    Out->SetBoolField(TEXT("opaque"), Gate.bOpaque);
    TArray<TSharedPtr<FJsonValue>> Holes;
    for (const FRicocheyHoleData& Hole : Gate.Holes)
    {
        Holes.Add(MakeShared<FJsonValueObject>(HoleToJson(Hole)));
    }
    Out->SetArrayField(TEXT("holes"), Holes);
    Out->SetBoolField(TEXT("cassable"), Gate.bBreakable);
    Out->SetNumberField(TEXT("hp"), Gate.HitPoints);
    Out->SetNumberField(TEXT("thick"), Gate.Thickness);
    Out->SetStringField(TEXT("cover"), Gate.Cover);
    Out->SetStringField(TEXT("color"), Gate.Color);
    Out->SetNumberField(TEXT("x"), Gate.X);
    Out->SetNumberField(TEXT("y"), Gate.Y);
    Out->SetNumberField(TEXT("w"), Gate.Width);
    Out->SetNumberField(TEXT("h"), Gate.Height);
    return Out;
}

TSharedPtr<FJsonObject> ObstacleToJson(const FRicocheyObstacleData& Obstacle)
{
    TSharedPtr<FJsonObject> Out = MakeShared<FJsonObject>();
    Out->SetStringField(TEXT("id"), Obstacle.Id);
    Out->SetNumberField(TEXT("z"), Obstacle.Z);
    Out->SetNumberField(TEXT("x"), Obstacle.X);
    Out->SetNumberField(TEXT("y"), Obstacle.Y);
    Out->SetNumberField(TEXT("w"), Obstacle.Width);
    Out->SetNumberField(TEXT("h"), Obstacle.Height);
    Out->SetNumberField(TEXT("d"), Obstacle.Depth);
    Out->SetStringField(TEXT("kind"), Obstacle.Kind);
    Out->SetStringField(TEXT("mode"), Obstacle.Mode);
    Out->SetNumberField(TEXT("amp"), Obstacle.Amplitude);
    Out->SetNumberField(TEXT("speed"), Obstacle.Speed);
    Out->SetNumberField(TEXT("phase"), Obstacle.Phase);
    Out->SetNumberField(TEXT("hp"), Obstacle.HitPoints);
    Out->SetStringField(TEXT("drop"), Obstacle.Drop);
    Out->SetNumberField(TEXT("angle"), Obstacle.Angle);
    Out->SetNumberField(TEXT("rx"), Obstacle.RotationX);
    Out->SetNumberField(TEXT("ry"), Obstacle.RotationY);
    Out->SetBoolField(TEXT("cube"), Obstacle.bCube);
    Out->SetStringField(TEXT("shape"), Obstacle.Shape);
    Out->SetBoolField(TEXT("locked"), Obstacle.bLocked);
    Out->SetNumberField(TEXT("x2"), Obstacle.X2);
    Out->SetNumberField(TEXT("y2"), Obstacle.Y2);
    Out->SetNumberField(TEXT("travel_t"), Obstacle.TravelTime);
    Out->SetNumberField(TEXT("pause_t"), Obstacle.PauseTime);
    Out->SetBoolField(TEXT("cassable"), Obstacle.bBreakable);
    Out->SetStringField(TEXT("color"), Obstacle.Color);
    return Out;
}

bool IsOfficialEpisodeOnePack(const FString& PackTitle, const TArray<FRicocheyStageData>& Stages)
{
    return PackTitle.Equals(TEXT("Ricochey Episode 1"), ESearchCase::CaseSensitive)
        && Stages.Num() == 50
        && Stages[8].Gates.Num() >= 5
        && Stages[8].Gates[4].Id.Equals(TEXT("l09_g04"), ESearchCase::CaseSensitive);
}

// COURBE DE DIFFICULTE PROGRESSIVE (David 03/08 : « simplicite des premiers
// niveaux, on doit faire du progressif, pas difficile d'entree et lineaire »).
//
// Mesure sur l'Episode 1 AVANT correctif : les stages 1 a 5 sont rigoureusement
// identiques (4 portes, 2 obstacles, 0 mobile), puis le stage 6 lache d'un coup
// TROIS trous mobiles sur quatre portes, et le stage 8 en met quatre sur cinq.
// Les mecaniques n'etaient donc pas dosees : elles arrivaient en bloc.
//
// Ce passage plafonne le NOMBRE de mecaniques avancees simultanees selon le
// stage. Il ne supprime rien du level design : il neutralise seulement le
// surplus (un trou mobile redevient fixe, un obstacle mobile se fige), et la
// contrainte se leve completement passe la phase d'apprentissage.
void ApplyProgressiveIntroduction(TArray<FRicocheyStageData>& Stages)
{
    for (int32 StageIndex = 0; StageIndex < Stages.Num(); ++StageIndex)
    {
        const int32 StageNumber = StageIndex + 1;
        FRicocheyStageData& Stage = Stages[StageIndex];

        const int32 MovingHoleBudget = RicocheyMovingHoleBudget(StageNumber);
        const int32 MovingObstacleBudget = RicocheyMovingObstacleBudget(StageNumber);

        if (MovingHoleBudget < TNumericLimits<int32>::Max())
        {
            int32 Used = 0;
            for (FRicocheyGateData& Gate : Stage.Gates)
            {
                for (FRicocheyHoleData& Hole : Gate.Holes)
                {
                    const bool bMoving = !Hole.Mode.Equals(TEXT("fixed"), ESearchCase::IgnoreCase);
                    if (!bMoving)
                    {
                        continue;
                    }
                    if (Used < MovingHoleBudget)
                    {
                        ++Used;
                        continue;
                    }
                    // Au-dela du budget : le trou se fige (amplitude annulee).
                    Hole.Mode = TEXT("fixed");
                    Hole.Amplitude = 0.0f;
                }
            }
        }

        if (MovingObstacleBudget < TNumericLimits<int32>::Max())
        {
            int32 Used = 0;
            for (FRicocheyObstacleData& Obstacle : Stage.Obstacles)
            {
                const bool bMoving = !Obstacle.Mode.Equals(TEXT("fixed"), ESearchCase::IgnoreCase);
                if (!bMoving)
                {
                    continue;
                }
                if (Used < MovingObstacleBudget)
                {
                    ++Used;
                    continue;
                }
                Obstacle.Mode = TEXT("fixed");
                Obstacle.Amplitude = 0.0f;
            }
        }

        // Les aimants sont une mecanique a part entiere : jamais avant le
        // stage 10, pour ne pas brouiller l'apprentissage du rebond.
        if (StageNumber <= 9)
        {
            Stage.Magnets.Reset();
        }

        // MONTEE VISUELLE (David 03/08 : « simple sobre au debut puis on part
        // en delire petit a petit, disco etc »). L'ambiance suit la meme
        // courbe que la difficulte : on commence lisible et sobre, puis le
        // jeu se lache. Sans ca, un stage 2 pouvait deja tomber en STROBE.
        if (StageNumber <= 6)
        {
            // Apprentissage : eclairage stable, sol calme, teinte posee.
            // ATTENTION : « bright » est un choix DELIBERE du level design
            // (stage d'ouverture volontairement le plus lisible du jeu). On ne
            // rabat donc que les profils AGITES, jamais un profil plus clair.
            if (!Stage.Theme.Light.Equals(TEXT("bright"), ESearchCase::IgnoreCase))
            {
                Stage.Theme.Light = TEXT("normal");
            }
            if (Stage.Theme.Floor.Equals(TEXT("disco"), ESearchCase::IgnoreCase)
                || Stage.Theme.Floor.Equals(TEXT("casino"), ESearchCase::IgnoreCase)
                || Stage.Theme.Floor.Equals(TEXT("lava"), ESearchCase::IgnoreCase))
            {
                Stage.Theme.Floor = TEXT("grid");
            }
            Stage.Theme.Saturation = FMath::Min(Stage.Theme.Saturation, 0.72f);
            Stage.Theme.bRainbow = false;
        }
        else if (StageNumber <= 14)
        {
            // Montee : la pulsation arrive, mais pas encore le stroboscope.
            if (Stage.Theme.Light.Equals(TEXT("strobe"), ESearchCase::IgnoreCase)
                || Stage.Theme.Light.Equals(TEXT("disco"), ESearchCase::IgnoreCase))
            {
                Stage.Theme.Light = TEXT("pulse");
            }
            Stage.Theme.bRainbow = false;
        }
        else if (StageNumber <= 24)
        {
            // Le disco est autorise, le stroboscope reste reserve a la fin.
            if (Stage.Theme.Light.Equals(TEXT("strobe"), ESearchCase::IgnoreCase))
            {
                Stage.Theme.Light = TEXT("disco");
            }
        }
        // Stage 25+ : plus aucune bride, le jeu part en delire.
    }
}

void ApplyOfficialMobileFirstCorrections(TArray<FRicocheyStageData>& Stages)
{
    // Le premier contact avec Ricochey doit etre lumineux et rassurant.
    // Cette correction reste strictement limitee au stage 1 officiel ; les
    // stages suivants gardent leur progression de couleurs et de materiaux.
    if (!Stages.IsEmpty())
    {
        FRicocheyStageTheme& OpeningTheme = Stages[0].Theme;
        OpeningTheme.Saturation = 0.62f;
        OpeningTheme.ValueScale = 0.62f;
        OpeningTheme.Light = TEXT("bright");
        OpeningTheme.Wall = TEXT("brushed_steel");
    }

    auto PlaceSafeObstacle = [&Stages](
        const int32 StageIndex,
        const TCHAR* ObstacleId,
        const float SafeZ,
        const float SafeDepth)
    {
        if (!Stages.IsValidIndex(StageIndex))
        {
            return;
        }
        if (FRicocheyObstacleData* Obstacle = Stages[StageIndex].Obstacles.FindByPredicate(
                [ObstacleId](const FRicocheyObstacleData& Candidate)
                {
                    return Candidate.Id.Equals(ObstacleId, ESearchCase::CaseSensitive);
                }))
        {
            Obstacle->Z = SafeZ;
            Obstacle->Depth = SafeDepth;
        }
    };

    if (Stages.Num() >= 7)
    {
        TArray<FRicocheyPowerUpData>& Powers = Stages[6].PowerUps;
        const bool bAlreadyPresent = Powers.ContainsByPredicate([](const FRicocheyPowerUpData& Power)
        {
            return Power.Id.Equals(TEXT("l07_p_safety"), ESearchCase::CaseSensitive);
        });
        if (!bAlreadyPresent)
        {
            FRicocheyPowerUpData SafetyPower;
            SafetyPower.Id = TEXT("l07_p_safety");
            SafetyPower.Z = 7300.0f;
            SafetyPower.X = -85.0f;
            SafetyPower.Y = -20.0f;
            SafetyPower.Kind = TEXT("shield");
            Powers.Add(MoveTemp(SafetyPower));
        }
    }

    if (Stages.Num() >= 9 && Stages[8].Gates.Num() >= 5 && !Stages[8].Gates[4].Holes.IsEmpty())
    {
        FRicocheyHoleData& Hole = Stages[8].Gates[4].Holes[0];
        Hole.Y = FMath::Min(Hole.Y, 235.0f);
        Hole.Width = FMath::Max(Hole.Width, 400.0f);
        Hole.Height = FMath::Max(Hole.Height, 370.0f);
    }

    // Les stages 37 et 39 formaient des chaînes Z transitives : le rayon de
    // la bille reliait plusieurs murs et obstacles en un seul volume, sans
    // témoin transverse commun. Ces profondeurs plus courtes et ces écarts
    // supérieurs au diamètre de la bille conservent le rythme visuel tout en
    // garantissant que chaque décision de passage peut être prise séparément.
    PlaceSafeObstacle(36, TEXT("l37_o09"), 4840.0f, 230.0f);
    PlaceSafeObstacle(36, TEXT("l37_o03"), 5160.0f, 230.0f);
    PlaceSafeObstacle(36, TEXT("l37_o10"), 6060.0f, 230.0f);
    PlaceSafeObstacle(36, TEXT("l37_o04"), 6380.0f, 230.0f);
    PlaceSafeObstacle(38, TEXT("l39_o10"), 6350.0f, 230.0f);
    PlaceSafeObstacle(38, TEXT("l39_o04"), 6670.0f, 230.0f);
}

}

FLinearColor FRicocheyStageTheme::MainColor(const float Value) const
{
    return FLinearColor::MakeFromHSV8(
        static_cast<uint8>(FMath::RoundToInt(FMath::Frac(Hue) * 255.0f)),
        static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Saturation * 255.0f), 0, 255)),
        static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Value * 255.0f), 0, 255)));
}

bool FRicocheyLevelPack::LoadBundledEpisodeOne()
{
    return LoadFromFile(BundledEpisodeOnePath());
}

bool FRicocheyLevelPack::LoadBundledEpisode(const int32 EpisodeNumber)
{
    return LoadFromFile(BundledEpisodePath(EpisodeNumber));
}

bool FRicocheyLevelPack::LoadDraftOrBundled()
{
#if !UE_BUILD_SHIPPING
    if (FPaths::FileExists(DraftPath()) && LoadFromFile(DraftPath()))
    {
        return true;
    }
#endif
    return LoadBundledEpisodeOne();
}

bool FRicocheyLevelPack::LoadFromFile(const FString& Path)
{
    FString Source;
    if (!FFileHelper::LoadFileToString(Source, *Path))
    {
        UE_LOG(LogTemp, Error, TEXT("Ricochey pack missing: %s"), *Path);
        return false;
    }

    TSharedPtr<FJsonObject> Root;
    const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Source);
    if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("Ricochey pack invalid JSON: %s"), *Path);
        return false;
    }

    const TArray<TSharedPtr<FJsonValue>>* Levels = ArrayField(Root, TEXT("levels"));
    if (Levels == nullptr || Levels->IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("Ricochey pack has no levels: %s"), *Path);
        return false;
    }

    TArray<FRicocheyStageData> ParsedStages;
    ParsedStages.Reserve(Levels->Num());
    for (int32 StageIndex = 0; StageIndex < Levels->Num(); ++StageIndex)
    {
        const TSharedPtr<FJsonObject> StageObject = JsonObject((*Levels)[StageIndex]);
        if (!StageObject.IsValid())
        {
            continue;
        }
        FRicocheyStageData Stage;
        Stage.Name = String(StageObject, TEXT("name"), FString::Printf(TEXT("EPISODE 1 - STAGE %02d"), StageIndex + 1));
        Stage.Status = String(StageObject, TEXT("status"), TEXT("brouillon"));
        Stage.AuthorTime = Number(StageObject, TEXT("author_time"), 0.0f);
        Stage.Span = FMath::Clamp(Number(StageObject, TEXT("span"), 14400.0f), 4800.0f, 43200.0f);

        const TSharedPtr<FJsonObject> Theme = ObjectField(StageObject, TEXT("theme"));
        Stage.Theme.Hue = Number(Theme, TEXT("hue"), Stage.Theme.Hue);
        Stage.Theme.Saturation = Number(Theme, TEXT("sat"), Stage.Theme.Saturation);
        Stage.Theme.ValueScale = Number(Theme, TEXT("valK"), Stage.Theme.ValueScale);
        Stage.Theme.bRainbow = Boolean(Theme, TEXT("rainbow"), false);
        Stage.Theme.Floor = String(Theme, TEXT("floor"), Stage.Theme.Floor);
        Stage.Theme.Light = String(Theme, TEXT("light"), Stage.Theme.Light);
        Stage.Theme.Wall = String(Theme, TEXT("wall"), Stage.Theme.Wall);

        const TSharedPtr<FJsonObject> Orientation = ObjectField(StageObject, TEXT("orientation"));
        Stage.OrientationPreference = String(Orientation, TEXT("pref"), TEXT("neutral"));
        Stage.OrientationHint = String(Orientation, TEXT("hint"));

        if (const TArray<TSharedPtr<FJsonValue>>* Gates = ArrayField(StageObject, TEXT("gates")))
        {
            for (const TSharedPtr<FJsonValue>& GateValue : *Gates)
            {
                const TSharedPtr<FJsonObject> GateObject = JsonObject(GateValue);
                if (!GateObject.IsValid())
                {
                    continue;
                }
                FRicocheyGateData Gate;
                Gate.Id = String(GateObject, TEXT("id"), FString::Printf(TEXT("g%d"), Stage.Gates.Num()));
                Gate.Z = Number(GateObject, TEXT("z"), Gate.Z);
                Gate.bOpaque = Boolean(GateObject, TEXT("opaque"), true);
                Gate.bBreakable = Boolean(GateObject, TEXT("cassable"), false);
                Gate.HitPoints = Integer(GateObject, TEXT("hp"), Gate.HitPoints);
                Gate.Thickness = Number(GateObject, TEXT("thick"), Gate.Thickness);
                Gate.Cover = String(GateObject, TEXT("cover"), Gate.Cover);
                Gate.Color = String(GateObject, TEXT("color"));
                Gate.X = Number(GateObject, TEXT("x"), Gate.X);
                Gate.Y = Number(GateObject, TEXT("y"), Gate.Y);
                Gate.Width = Number(GateObject, TEXT("w"), Gate.Width);
                Gate.Height = Number(GateObject, TEXT("h"), Gate.Height);
                if (const TArray<TSharedPtr<FJsonValue>>* Holes = ArrayField(GateObject, TEXT("holes")))
                {
                    for (const TSharedPtr<FJsonValue>& HoleValue : *Holes)
                    {
                        const TSharedPtr<FJsonObject> HoleObject = JsonObject(HoleValue);
                        if (!HoleObject.IsValid())
                        {
                            continue;
                        }
                        FRicocheyHoleData Hole;
                        Hole.Shape = String(HoleObject, TEXT("shape"), Hole.Shape);
                        Hole.Mode = String(HoleObject, TEXT("mode"), Hole.Mode);
                        Hole.Axis = String(HoleObject, TEXT("axis"), Hole.Axis);
                        Hole.Rotation = Number(HoleObject, TEXT("rot"), Hole.Rotation);
                        Hole.X = Number(HoleObject, TEXT("x"), Hole.X);
                        Hole.Y = Number(HoleObject, TEXT("y"), Hole.Y);
                        Hole.Width = Number(HoleObject, TEXT("w"), Hole.Width);
                        Hole.Height = Number(HoleObject, TEXT("h"), Hole.Height);
                        Hole.Period = Number(HoleObject, TEXT("period"), Hole.Period);
                        Hole.Amplitude = Number(HoleObject, TEXT("amp"), Hole.Amplitude);
                        Hole.Phase = Number(HoleObject, TEXT("phase"), Hole.Phase);
                        Hole.OpenTime = Number(HoleObject, TEXT("open_t"), Hole.OpenTime);
                        Hole.CloseTime = Number(HoleObject, TEXT("close_t"), Hole.CloseTime);
                        Hole.TransitionTime = Number(HoleObject, TEXT("trans_t"), Hole.TransitionTime);
                        Gate.Holes.Add(MoveTemp(Hole));
                    }
                }
                Stage.Gates.Add(MoveTemp(Gate));
            }
        }

        if (const TArray<TSharedPtr<FJsonValue>>* Obstacles = ArrayField(StageObject, TEXT("obstacles")))
        {
            for (const TSharedPtr<FJsonValue>& ObstacleValue : *Obstacles)
            {
                const TSharedPtr<FJsonObject> Object = JsonObject(ObstacleValue);
                if (!Object.IsValid())
                {
                    continue;
                }
                FRicocheyObstacleData Obstacle;
                Obstacle.Id = String(Object, TEXT("id"), FString::Printf(TEXT("o%d"), Stage.Obstacles.Num()));
                Obstacle.Z = Number(Object, TEXT("z"), Obstacle.Z);
                Obstacle.X = Number(Object, TEXT("x"), Obstacle.X);
                Obstacle.Y = Number(Object, TEXT("y"), Obstacle.Y);
                Obstacle.X2 = Number(Object, TEXT("x2"), Obstacle.X);
                Obstacle.Y2 = Number(Object, TEXT("y2"), Obstacle.Y);
                Obstacle.Width = Number(Object, TEXT("w"), Obstacle.Width);
                Obstacle.Height = Number(Object, TEXT("h"), Obstacle.Height);
                Obstacle.Depth = Number(Object, TEXT("d"), Obstacle.Depth);
                Obstacle.Kind = String(Object, TEXT("kind"), Obstacle.Kind);
                Obstacle.Mode = String(Object, TEXT("mode"), Obstacle.Mode);
                Obstacle.Shape = String(Object, TEXT("shape"), Obstacle.Shape);
                Obstacle.Drop = String(Object, TEXT("drop"));
                Obstacle.Color = String(Object, TEXT("color"));
                Obstacle.Amplitude = Number(Object, TEXT("amp"), Obstacle.Amplitude);
                Obstacle.Speed = Number(Object, TEXT("speed"), Obstacle.Speed);
                Obstacle.Phase = Number(Object, TEXT("phase"), Obstacle.Phase);
                Obstacle.Angle = Number(Object, TEXT("angle"), Obstacle.Angle);
                Obstacle.RotationX = Number(Object, TEXT("rx"), Obstacle.RotationX);
                Obstacle.RotationY = Number(Object, TEXT("ry"), Obstacle.RotationY);
                Obstacle.TravelTime = Number(Object, TEXT("travel_t"), Obstacle.TravelTime);
                Obstacle.PauseTime = Number(Object, TEXT("pause_t"), Obstacle.PauseTime);
                Obstacle.HitPoints = Integer(Object, TEXT("hp"), Obstacle.HitPoints);
                Obstacle.bCube = Boolean(Object, TEXT("cube"), false);
                Obstacle.bLocked = Boolean(Object, TEXT("locked"), false);
                Obstacle.bBreakable = Boolean(Object, TEXT("cassable"), false);
                Stage.Obstacles.Add(MoveTemp(Obstacle));
            }
        }

        if (const TArray<TSharedPtr<FJsonValue>>* Powers = ArrayField(StageObject, TEXT("powerups")))
        {
            for (const TSharedPtr<FJsonValue>& PowerValue : *Powers)
            {
                const TSharedPtr<FJsonObject> Object = JsonObject(PowerValue);
                if (!Object.IsValid())
                {
                    continue;
                }
                FRicocheyPowerUpData Power;
                Power.Id = String(Object, TEXT("id"), FString::Printf(TEXT("p%d"), Stage.PowerUps.Num()));
                Power.Kind = String(Object, TEXT("kind"), Power.Kind);
                Power.Z = Number(Object, TEXT("z"), Power.Z);
                Power.X = Number(Object, TEXT("x"), Power.X);
                Power.Y = Number(Object, TEXT("y"), Power.Y);
                Stage.PowerUps.Add(MoveTemp(Power));
            }
        }

        if (const TArray<TSharedPtr<FJsonValue>>* Magnets = ArrayField(StageObject, TEXT("magnets")))
        {
            for (const TSharedPtr<FJsonValue>& MagnetValue : *Magnets)
            {
                const TSharedPtr<FJsonObject> Object = JsonObject(MagnetValue);
                if (!Object.IsValid())
                {
                    continue;
                }
                FRicocheyMagnetData Magnet;
                Magnet.Id = String(Object, TEXT("id"), FString::Printf(TEXT("m%d"), Stage.Magnets.Num()));
                Magnet.Z = Number(Object, TEXT("z"), Magnet.Z);
                Magnet.Side = Integer(Object, TEXT("side"), Magnet.Side);
                float DefaultX = 0.0f;
                float DefaultY = 0.0f;
                float DefaultRotationZ = 0.0f;
                switch (FMath::Clamp(Magnet.Side, 0, 3))
                {
                case 0:
                    DefaultX = -PortraitHalfWidth;
                    DefaultRotationZ = 90.0f;
                    break;
                case 1:
                    DefaultX = PortraitHalfWidth;
                    DefaultRotationZ = -90.0f;
                    break;
                case 2:
                    DefaultY = -PortraitHalfHeight;
                    DefaultRotationZ = 180.0f;
                    break;
                case 3:
                default:
                    DefaultY = PortraitHalfHeight;
                    break;
                }
                Magnet.X = Number(Object, TEXT("x"), DefaultX);
                Magnet.Y = Number(Object, TEXT("y"), DefaultY);
                Magnet.RotationX = Number(Object, TEXT("rx"), Magnet.RotationX);
                Magnet.RotationY = Number(Object, TEXT("ry"), Magnet.RotationY);
                Magnet.RotationZ = Number(Object, TEXT("rz"), DefaultRotationZ);
                Magnet.Size = Number(Object, TEXT("size"), Magnet.Size);
                Magnet.Thickness = Number(Object, TEXT("thick"), Magnet.Thickness);
                Magnet.Reach = Number(Object, TEXT("zr"), Magnet.Reach);
                Magnet.Strength = Number(Object, TEXT("strength"), Magnet.Strength);
                Magnet.bLocked = Boolean(Object, TEXT("locked"), false);
                Stage.Magnets.Add(MoveTemp(Magnet));
            }
        }

        if (const TArray<TSharedPtr<FJsonValue>>* Finishes = ArrayField(StageObject, TEXT("finishes")))
        {
            for (const TSharedPtr<FJsonValue>& FinishValue : *Finishes)
            {
                const TSharedPtr<FJsonObject> Object = JsonObject(FinishValue);
                if (!Object.IsValid())
                {
                    continue;
                }
                FRicocheyFinishData Finish;
                Finish.Id = String(Object, TEXT("id"), FString::Printf(TEXT("f%d"), Stage.Finishes.Num()));
                Finish.Z = Number(Object, TEXT("z"), Finish.Z);
                Finish.bLocked = Boolean(Object, TEXT("locked"), false);
                Stage.Finishes.Add(MoveTemp(Finish));
            }
        }
        Stage.Gates.Sort([](const FRicocheyGateData& A, const FRicocheyGateData& B) { return A.Z < B.Z; });
        Stage.Obstacles.Sort([](const FRicocheyObstacleData& A, const FRicocheyObstacleData& B) { return A.Z < B.Z; });
        ApplyPassageComfort(Stage);
        ParsedStages.Add(MoveTemp(Stage));
    }

    if (ParsedStages.IsEmpty())
    {
        return false;
    }
    const FString LoadedTitle = String(Root, TEXT("title"), Title);
    if (IsOfficialEpisodeOnePack(LoadedTitle, ParsedStages))
    {
        ApplyOfficialMobileFirstCorrections(ParsedStages);
    }
    // Dosage progressif applique a TOUS les packs (Episode 1 comme packs
    // generes) : la courbe d'apprentissage doit etre la meme partout.
    ApplyProgressiveIntroduction(ParsedStages);
    {
    }
    Title = LoadedTitle;
    Stages = MoveTemp(ParsedStages);
    UE_LOG(LogTemp, Display, TEXT("Ricochey pack loaded: %d stages from %s"), Stages.Num(), *Path);
    return true;
}

bool FRicocheyLevelPack::SaveDraft() const
{
    return SaveToFile(DraftPath());
}

bool FRicocheyLevelPack::SaveToFile(const FString& Path) const
{
    TSharedPtr<FJsonObject> Root = MakeShared<FJsonObject>();
    Root->SetNumberField(TEXT("version"), FormatVersion);
    Root->SetStringField(TEXT("title"), Title);
    TArray<TSharedPtr<FJsonValue>> Levels;
    Levels.Reserve(Stages.Num());
    for (const FRicocheyStageData& Stage : Stages)
    {
        TSharedPtr<FJsonObject> StageObject = MakeShared<FJsonObject>();
        StageObject->SetStringField(TEXT("name"), Stage.Name);
        StageObject->SetStringField(TEXT("status"), Stage.Status);
        StageObject->SetNumberField(TEXT("author_time"), Stage.AuthorTime);
        StageObject->SetNumberField(TEXT("span"), Stage.Span);

        TSharedPtr<FJsonObject> Theme = MakeShared<FJsonObject>();
        Theme->SetNumberField(TEXT("hue"), Stage.Theme.Hue);
        Theme->SetNumberField(TEXT("sat"), Stage.Theme.Saturation);
        Theme->SetNumberField(TEXT("valK"), Stage.Theme.ValueScale);
        Theme->SetBoolField(TEXT("rainbow"), Stage.Theme.bRainbow);
        Theme->SetStringField(TEXT("floor"), Stage.Theme.Floor);
        Theme->SetStringField(TEXT("light"), Stage.Theme.Light);
        Theme->SetStringField(TEXT("wall"), Stage.Theme.Wall);
        StageObject->SetObjectField(TEXT("theme"), Theme);
        TSharedPtr<FJsonObject> Orientation = MakeShared<FJsonObject>();
        Orientation->SetStringField(TEXT("pref"), Stage.OrientationPreference);
        Orientation->SetStringField(TEXT("hint"), Stage.OrientationHint);
        StageObject->SetObjectField(TEXT("orientation"), Orientation);

        TArray<TSharedPtr<FJsonValue>> Gates;
        for (const FRicocheyGateData& Gate : Stage.Gates)
        {
            Gates.Add(MakeShared<FJsonValueObject>(GateToJson(Gate)));
        }
        StageObject->SetArrayField(TEXT("gates"), Gates);

        TArray<TSharedPtr<FJsonValue>> Obstacles;
        for (const FRicocheyObstacleData& Obstacle : Stage.Obstacles)
        {
            Obstacles.Add(MakeShared<FJsonValueObject>(ObstacleToJson(Obstacle)));
        }
        StageObject->SetArrayField(TEXT("obstacles"), Obstacles);

        TArray<TSharedPtr<FJsonValue>> Powers;
        for (const FRicocheyPowerUpData& Power : Stage.PowerUps)
        {
            TSharedPtr<FJsonObject> Object = MakeShared<FJsonObject>();
            Object->SetStringField(TEXT("id"), Power.Id);
            Object->SetNumberField(TEXT("z"), Power.Z);
            Object->SetNumberField(TEXT("x"), Power.X);
            Object->SetNumberField(TEXT("y"), Power.Y);
            Object->SetStringField(TEXT("kind"), Power.Kind);
            Powers.Add(MakeShared<FJsonValueObject>(Object));
        }
        StageObject->SetArrayField(TEXT("powerups"), Powers);

        TArray<TSharedPtr<FJsonValue>> Magnets;
        for (const FRicocheyMagnetData& Magnet : Stage.Magnets)
        {
            TSharedPtr<FJsonObject> Object = MakeShared<FJsonObject>();
            Object->SetStringField(TEXT("id"), Magnet.Id);
            Object->SetNumberField(TEXT("z"), Magnet.Z);
            Object->SetNumberField(TEXT("side"), Magnet.Side);
            Object->SetNumberField(TEXT("x"), Magnet.X);
            Object->SetNumberField(TEXT("y"), Magnet.Y);
            Object->SetNumberField(TEXT("rx"), Magnet.RotationX);
            Object->SetNumberField(TEXT("ry"), Magnet.RotationY);
            Object->SetNumberField(TEXT("rz"), Magnet.RotationZ);
            Object->SetNumberField(TEXT("size"), Magnet.Size);
            Object->SetNumberField(TEXT("thick"), Magnet.Thickness);
            Object->SetNumberField(TEXT("zr"), Magnet.Reach);
            Object->SetNumberField(TEXT("strength"), Magnet.Strength);
            Object->SetBoolField(TEXT("locked"), Magnet.bLocked);
            Magnets.Add(MakeShared<FJsonValueObject>(Object));
        }
        StageObject->SetArrayField(TEXT("magnets"), Magnets);

        TArray<TSharedPtr<FJsonValue>> Finishes;
        for (const FRicocheyFinishData& Finish : Stage.Finishes)
        {
            TSharedPtr<FJsonObject> Object = MakeShared<FJsonObject>();
            Object->SetStringField(TEXT("id"), Finish.Id);
            Object->SetNumberField(TEXT("z"), Finish.Z);
            Object->SetBoolField(TEXT("locked"), Finish.bLocked);
            Finishes.Add(MakeShared<FJsonValueObject>(Object));
        }
        StageObject->SetArrayField(TEXT("finishes"), Finishes);
        Levels.Add(MakeShared<FJsonValueObject>(StageObject));
    }
    Root->SetArrayField(TEXT("levels"), Levels);
    Root->SetArrayField(TEXT("library"), TArray<TSharedPtr<FJsonValue>>());

    FString Output;
    const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Output);
    if (!FJsonSerializer::Serialize(Root.ToSharedRef(), Writer))
    {
        return false;
    }
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
    return FFileHelper::SaveStringToFile(Output, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

float FRicocheyLevelPack::StageStart(const int32 Index) const
{
    float Start = 0.0f;
    for (int32 StageIndex = 0; StageIndex < FMath::Clamp(Index, 0, Stages.Num()); ++StageIndex)
    {
        Start += Stages[StageIndex].Span;
    }
    return Start;
}

float FRicocheyLevelPack::TotalSpan() const
{
    return StageStart(Stages.Num());
}

FString FRicocheyLevelPack::BundledEpisodeOnePath()
{
    return BundledEpisodePath(1);
}

FString FRicocheyLevelPack::BundledEpisodePath(const int32 EpisodeNumber)
{
    const int32 Clamped = FMath::Clamp(EpisodeNumber, 1, 3);
    return FPaths::Combine(
        FPaths::ProjectContentDir(),
        FString::Printf(TEXT("Ricochey/Data/episode%d.json"), Clamped));
}

bool FRicocheyLevelPack::IsEpisodeAvailable(const int32 EpisodeNumber)
{
    return FPaths::FileExists(BundledEpisodePath(EpisodeNumber));
}

FString FRicocheyLevelPack::DraftPath()
{
    return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Ricochey/episode1_draft.json"));
}

FLinearColor FRicocheyLevelPack::ParseHexColor(const FString& Value, const FLinearColor& Fallback)
{
    FString Hex = Value;
    Hex.TrimStartAndEndInline();
    Hex.RemoveFromStart(TEXT("#"));
    if (Hex.Len() != 6)
    {
        return Fallback;
    }
    const FColor Color = FColor::FromHex(Hex + TEXT("FF"));
    return FLinearColor::FromSRGBColor(Color);
}

void FRicocheyLevelPack::ApplyPassageComfort(FRicocheyStageData& Stage)
{
    for (FRicocheyGateData& Gate : Stage.Gates)
    {
        for (FRicocheyHoleData& Hole : Gate.Holes)
        {
            if (Hole.Shape.Equals(TEXT("triangle"), ESearchCase::CaseSensitive))
            {
                Hole.Width = FMath::Max(Hole.Width, TriangleMinimumWidth);
                Hole.Height = FMath::Max(Hole.Height, TriangleMinimumHeight);
            }

            for (int32 Attempt = 0; Attempt < 14; ++Attempt)
            {
                const FVector2D Center = OpeningPassCenter(Hole);
                if (OpeningAdmits(Hole, Center, PassageRadius))
                {
                    break;
                }
                Hole.Width = FMath::Min(PortraitHalfWidth * 2.0f, Hole.Width * 1.08f + 4.0f);
                Hole.Height = FMath::Min(PortraitHalfHeight * 2.0f, Hole.Height * 1.08f + 4.0f);
            }

            const FVector2D PassCenter = OpeningPassCenter(Hole);
            const float LimitX = FMath::Max(
                0.0f,
                PortraitHalfWidth - PaddleWidth * 0.5f - ReachMargin);
            const float LimitY = FMath::Max(
                0.0f,
                PortraitHalfHeight - PaddleHeight * 0.5f - ReachMargin);
            const FVector2D Reachable(
                FMath::Clamp(static_cast<float>(PassCenter.X), -LimitX, LimitX),
                FMath::Clamp(static_cast<float>(PassCenter.Y), -LimitY, LimitY));
            Hole.X += static_cast<float>(Reachable.X - PassCenter.X);
            Hole.Y += static_cast<float>(Reachable.Y - PassCenter.Y);

            if (Hole.Mode.Equals(TEXT("slider"), ESearchCase::CaseSensitive))
            {
                const FVector2D CenteredPass = OpeningPassCenter(Hole);
                const bool bVertical = Hole.Axis.Equals(TEXT("y"), ESearchCase::CaseSensitive);
                const float TravelLimit = bVertical
                    ? LimitY - FMath::Abs(static_cast<float>(CenteredPass.Y))
                    : LimitX - FMath::Abs(static_cast<float>(CenteredPass.X));
                Hole.Amplitude = FMath::Min(
                    Hole.Amplitude,
                    FMath::Max(0.0f, TravelLimit - SliderEdgeBuffer));
            }
        }
    }
}

FRicocheyHoleData FRicocheyLevelPack::AdaptOpeningToWorld(
    const FRicocheyHoleData& Hole,
    const FVector2D& WorldHalf)
{
    FRicocheyHoleData Adapted = Hole;
    const float HalfWorldWidth = static_cast<float>(WorldHalf.X);
    const float HalfWorldHeight = static_cast<float>(WorldHalf.Y);
    const float Scale = HalfWorldWidth / PortraitHalfWidth;
    const float HalfOpeningWidth = Hole.Width * 0.5f;
    const float HalfOpeningHeight = Hole.Height * 0.5f;
    const float MaximumCenterX = FMath::Max(
        0.0f,
        HalfWorldWidth - FMath::Min(HalfOpeningWidth, HalfWorldWidth));
    const float MaximumCenterY = FMath::Max(
        0.0f,
        HalfWorldHeight - FMath::Min(HalfOpeningHeight, HalfWorldHeight));
    Adapted.X = FMath::Clamp(Hole.X * Scale, -MaximumCenterX, MaximumCenterX);
    Adapted.Y = FMath::Clamp(Hole.Y, -MaximumCenterY, MaximumCenterY);
    if (Hole.Axis.Equals(TEXT("x"), ESearchCase::IgnoreCase))
    {
        const float MaximumAmplitude = FMath::Max(0.0f, MaximumCenterX - FMath::Abs(Adapted.X));
        Adapted.Amplitude = FMath::Min(Hole.Amplitude * Scale, MaximumAmplitude);
    }
    else if (Hole.Axis.Equals(TEXT("y"), ESearchCase::IgnoreCase))
    {
        const float MaximumAmplitude = FMath::Max(0.0f, MaximumCenterY - FMath::Abs(Adapted.Y));
        Adapted.Amplitude = FMath::Min(Hole.Amplitude, MaximumAmplitude);
    }
    return Adapted;
}

FRicocheyHoleData FRicocheyLevelPack::EffectiveOpening(
    const FRicocheyHoleData& Hole,
    const float TimeSeconds)
{
    return EffectiveOpening(Hole, TimeSeconds, FVector2D(PortraitHalfWidth, PortraitHalfHeight));
}

FRicocheyHoleData FRicocheyLevelPack::EffectiveOpening(
    const FRicocheyHoleData& Hole,
    const float TimeSeconds,
    const FVector2D& WorldHalf)
{
    FRicocheyHoleData Effective = AdaptOpeningToWorld(Hole, WorldHalf);
    const float Period = Hole.Period != 0.0f ? Hole.Period : 3.0f;
    const float AngularSpeed = 2.0f * PI / Period;
    const float Wave = FMath::Sin(AngularSpeed * TimeSeconds + Hole.Phase);

    if (Hole.Mode.Equals(TEXT("elevator"), ESearchCase::IgnoreCase)
        || Hole.Mode.Equals(TEXT("iris"), ESearchCase::IgnoreCase))
    {
        const float Factor = 0.08f + 0.92f * (0.5f + 0.5f * Wave);
        if (Hole.Axis.Equals(TEXT("y"), ESearchCase::IgnoreCase))
        {
            Effective.Height *= Factor;
        }
        else
        {
            Effective.Width *= Factor;
        }
    }
    else if (Hole.Mode.Equals(TEXT("slider"), ESearchCase::IgnoreCase)
        || Hole.Mode.Equals(TEXT("slide"), ESearchCase::IgnoreCase))
    {
        const float Offset = Effective.Amplitude * Wave;
        if (Hole.Axis.Equals(TEXT("y"), ESearchCase::IgnoreCase))
        {
            Effective.Y += Offset;
        }
        else
        {
            Effective.X += Offset;
        }
    }
    else if (Hole.Mode.Equals(TEXT("grow"), ESearchCase::IgnoreCase))
    {
        const float Factor = 1.0f - 0.62f * (0.5f + 0.5f * Wave);
        Effective.Width *= Factor;
        Effective.Height *= Factor;
    }
    else if (Hole.Mode.Equals(TEXT("porte"), ESearchCase::IgnoreCase)
        || Hole.Mode.Equals(TEXT("door"), ESearchCase::IgnoreCase))
    {
        const float OpenTime = FMath::Max(0.1f, Hole.OpenTime);
        const float CloseTime = FMath::Max(0.1f, Hole.CloseTime);
        const float TransitionTime = FMath::Max(0.05f, Hole.TransitionTime);
        const float Cycle = OpenTime + CloseTime + TransitionTime * 2.0f;
        float CycleTime = FMath::Fmod(TimeSeconds + Hole.Phase, Cycle);
        if (CycleTime < 0.0f)
        {
            CycleTime += Cycle;
        }
        float Factor = 1.0f;
        if (CycleTime < OpenTime)
        {
            Factor = 1.0f;
        }
        else if (CycleTime < OpenTime + TransitionTime)
        {
            Factor = 1.0f - (CycleTime - OpenTime) / TransitionTime;
        }
        else if (CycleTime < OpenTime + TransitionTime + CloseTime)
        {
            Factor = 0.0f;
        }
        else
        {
            Factor = (CycleTime - OpenTime - TransitionTime - CloseTime) / TransitionTime;
        }
        Factor = FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp(Factor, 0.0f, 1.0f));
        if (Hole.Axis.Equals(TEXT("y"), ESearchCase::IgnoreCase))
        {
            Effective.Height *= Factor;
        }
        else
        {
            Effective.Width *= Factor;
        }
    }
    return Effective;
}

bool FRicocheyLevelPack::OpeningAdmits(
    const FRicocheyHoleData& Hole,
    const FVector2D& Point,
    const float Radius)
{
    float DX = Point.X - Hole.X;
    float DY = Point.Y - Hole.Y;
    if (!FMath::IsNearlyZero(Hole.Rotation))
    {
        const float Angle = FMath::DegreesToRadians(-Hole.Rotation);
        const float Cos = FMath::Cos(Angle);
        const float Sin = FMath::Sin(Angle);
        const float RotatedX = DX * Cos - DY * Sin;
        DY = DX * Sin + DY * Cos;
        DX = RotatedX;
    }

    const float HalfWidth = Hole.Width * 0.5f;
    const float HalfHeight = Hole.Height * 0.5f;
    if (Hole.Shape.Equals(TEXT("round"), ESearchCase::IgnoreCase))
    {
        const float AxisX = HalfWidth - Radius;
        const float AxisY = HalfHeight - Radius;
        return AxisX > 0.0f && AxisY > 0.0f
            && DX * DX / (AxisX * AxisX) + DY * DY / (AxisY * AxisY) <= 1.0f;
    }
    if (Hole.Shape.Equals(TEXT("triangle"), ESearchCase::IgnoreCase))
    {
        if (DY > HalfHeight - Radius)
        {
            return false;
        }
        const float EdgeLength = FMath::Sqrt(HalfWidth * HalfWidth + 4.0f * HalfHeight * HalfHeight);
        return (-2.0f * HalfHeight * DX + HalfWidth * (DY + HalfHeight)) / EdgeLength >= Radius
            && (2.0f * HalfHeight * DX + HalfWidth * (DY + HalfHeight)) / EdgeLength >= Radius;
    }
    if (Hole.Shape.Equals(TEXT("losange"), ESearchCase::IgnoreCase)
        || Hole.Shape.Equals(TEXT("diamond"), ESearchCase::IgnoreCase))
    {
        return FMath::Abs(DX) * HalfHeight + FMath::Abs(DY) * HalfWidth
            <= HalfWidth * HalfHeight - Radius * FMath::Sqrt(HalfWidth * HalfWidth + HalfHeight * HalfHeight);
    }
    return FMath::Abs(DX) <= HalfWidth - Radius && FMath::Abs(DY) <= HalfHeight - Radius;
}

FVector2D FRicocheyLevelPack::OpeningPassCenter(const FRicocheyHoleData& Hole)
{
    FVector2D Offset = Hole.Shape.Equals(TEXT("triangle"), ESearchCase::IgnoreCase)
        ? FVector2D(0.0f, Hole.Height / 6.0f) : FVector2D::ZeroVector;
    if (!FMath::IsNearlyZero(Hole.Rotation))
    {
        Offset = Offset.GetRotated(Hole.Rotation);
    }
    return FVector2D(Hole.X, Hole.Y) + Offset;
}

FVector2D FRicocheyLevelPack::EffectiveObstacleCenter(
    const FRicocheyObstacleData& Obstacle,
    const float TimeSeconds,
    const FVector2D& WorldHalf)
{
    const float ScaleX = static_cast<float>(WorldHalf.X) / PortraitHalfWidth;
    const float MaximumX = FMath::Max(
        0.0f,
        static_cast<float>(WorldHalf.X) - FMath::Min(Obstacle.Width * 0.5f, static_cast<float>(WorldHalf.X)));
    const float MaximumY = FMath::Max(
        0.0f,
        static_cast<float>(WorldHalf.Y) - FMath::Min(Obstacle.Height * 0.5f, static_cast<float>(WorldHalf.Y)));
    auto Adapt = [ScaleX, MaximumX, MaximumY](const float X, const float Y)
    {
        return FVector2D(
            FMath::Clamp(X * ScaleX, -MaximumX, MaximumX),
            FMath::Clamp(Y, -MaximumY, MaximumY));
    };

    const FVector2D Start = Adapt(Obstacle.X, Obstacle.Y);
    FVector2D Center = Start;
    if (Obstacle.Mode.Equals(TEXT("move_ab"), ESearchCase::IgnoreCase))
    {
        const FVector2D End = Adapt(Obstacle.X2, Obstacle.Y2);
        const float Travel = FMath::Max(0.1f, Obstacle.TravelTime);
        const float Pause = FMath::Max(0.0f, Obstacle.PauseTime);
        const float Cycle = 2.0f * (Travel + Pause);
        float CycleTime = FMath::Fmod(TimeSeconds + Obstacle.Phase, Cycle);
        if (CycleTime < 0.0f)
        {
            CycleTime += Cycle;
        }
        float Alpha = 0.0f;
        if (CycleTime < Travel)
        {
            Alpha = CycleTime / Travel;
        }
        else if (CycleTime < Travel + Pause)
        {
            Alpha = 1.0f;
        }
        else if (CycleTime < Travel + Pause + Travel)
        {
            Alpha = 1.0f - (CycleTime - Travel - Pause) / Travel;
        }
        Alpha = FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp(Alpha, 0.0f, 1.0f));
        Center = FMath::Lerp(Start, End, Alpha);
    }
    else if (Obstacle.Mode.Equals(TEXT("move_x"), ESearchCase::IgnoreCase))
    {
        Center.X += Obstacle.Amplitude * ScaleX
            * FMath::Sin(Obstacle.Speed * TimeSeconds + Obstacle.Phase);
    }
    else if (Obstacle.Mode.Equals(TEXT("move_y"), ESearchCase::IgnoreCase))
    {
        Center.Y += Obstacle.Amplitude
            * FMath::Sin(Obstacle.Speed * TimeSeconds + Obstacle.Phase);
    }
    Center.X = FMath::Clamp(static_cast<float>(Center.X), -MaximumX, MaximumX);
    Center.Y = FMath::Clamp(static_cast<float>(Center.Y), -MaximumY, MaximumY);
    return Center;
}

bool FRicocheyLevelPack::ObstacleContainsBall(
    const FRicocheyObstacleData& Obstacle,
    const FVector2D& BallCenter,
    const float TimeSeconds,
    const FVector2D& WorldHalf,
    const float Radius)
{
    const FVector2D Center = EffectiveObstacleCenter(Obstacle, TimeSeconds, WorldHalf);
    float DX = static_cast<float>(BallCenter.X - Center.X);
    float DY = static_cast<float>(BallCenter.Y - Center.Y);
    if (!FMath::IsNearlyZero(Obstacle.Angle))
    {
        const float Angle = FMath::DegreesToRadians(-Obstacle.Angle);
        const float Cos = FMath::Cos(Angle);
        const float Sin = FMath::Sin(Angle);
        const float RotatedX = DX * Cos - DY * Sin;
        DY = DX * Sin + DY * Cos;
        DX = RotatedX;
    }

    const float HalfWidth = FMath::Max(1.0f, Obstacle.Width * 0.5f + Radius);
    const float HalfHeight = FMath::Max(1.0f, Obstacle.Height * 0.5f + Radius);
    const bool bRounded = Obstacle.Shape.Equals(TEXT("sphere"), ESearchCase::IgnoreCase)
        || Obstacle.Shape.Equals(TEXT("cylinder"), ESearchCase::IgnoreCase)
        || Obstacle.Shape.Equals(TEXT("cone"), ESearchCase::IgnoreCase);
    if (bRounded)
    {
        return DX * DX / (HalfWidth * HalfWidth) + DY * DY / (HalfHeight * HalfHeight) <= 1.0f;
    }
    return FMath::Abs(DX) <= HalfWidth && FMath::Abs(DY) <= HalfHeight;
}

FRicocheyPassabilityReport FRicocheyLevelPack::AuditStagePassability(
    const FRicocheyStageData& Stage,
    const FVector2D& WorldHalf)
{
    return FRicocheyTraversalValidator::AuditStagePassability(Stage, WorldHalf);
}
