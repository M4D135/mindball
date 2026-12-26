#line 24 "RicocheyLevelData.cpp"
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
#line 179 "RicocheyLevelData.cpp"
bool IsOfficialEpisodeOnePack(const FString& PackTitle, const TArray<FRicocheyStageData>& Stages)
{
    return PackTitle.Equals(TEXT("Ricochey Episode 1"), ESearchCase::CaseSensitive)
        && Stages.Num() == 50
        && Stages[8].Gates.Num() >= 5
        && Stages[8].Gates[4].Id.Equals(TEXT("l09_g04"), ESearchCase::CaseSensitive);
}

// COURBE DE DIFFICULTE PROGRESSIVE (03/08 : des premiers niveaux simples,
// puis une montee reguliere, pas une difficulte d'entree).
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

        // MONTEE VISUELLE (03/08 : simple et sobre au debut, puis de plus
        // en plus delirant). L'ambiance suit la meme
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
        // Premier sas du pack 1 : le contour ne doit plus se confondre
        // avec l'angle toit/panneau. Déplacer ensemble l'ouverture et son
        // passage réel ; le chant plus court ne forme plus un retour visuel.
        auto* Entree=Stages[0].Gates.FindByPredicate([](const FRicocheyGateData& Porte){
            return Porte.Id.Equals(TEXT("l01_g00"),ESearchCase::CaseSensitive);
        });
        if(Entree&&Entree->Holes.Num()==1){
            auto& Coupe=Entree->Holes[0];
            Coupe.X=-96.f;
            Coupe.Y=-25.f;
            Entree->Thickness=60.f;
        }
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

#line 773 "RicocheyLevelData.cpp"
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

#line 811 "RicocheyLevelData.cpp"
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

FRicocheyHoleData FRicocheyLevelPack::EffectiveOpening(
    const FRicocheyHoleData& Hole,
    const float TimeSeconds)
{
    return EffectiveOpening(Hole, TimeSeconds, FVector2D(PortraitHalfWidth, PortraitHalfHeight));
}

bool FRicocheyLevelPack::LoadBundledEpisode(int32 numero) {
    if (!IsEpisodeAvailable(numero)) return false;
    const Objet Root = JsonObject(episodes[numero - 1]);
#line 428 "RicocheyLevelData.cpp"
    const auto Levels = ArrayField(Root, TEXT("levels"));
    if (!Levels || Levels->empty())
    {
        return false;
    }

    TArray<FRicocheyStageData> ParsedStages;
    ParsedStages.Reserve(static_cast<int32>(Levels->size()));
    for (int32 StageIndex = 0; StageIndex < static_cast<int32>(Levels->size()); ++StageIndex)
    {
        const Objet StageObject = JsonObject((*Levels)[StageIndex]);
        if (!StageObject.IsValid())
        {
            continue;
        }
        FRicocheyStageData Stage;
        Stage.Name = String(StageObject, TEXT("name"), FString::Printf(TEXT("EPISODE 1 - STAGE %02d"), StageIndex + 1));
        Stage.Status = String(StageObject, TEXT("status"), TEXT("brouillon"));
        Stage.AuthorTime = Number(StageObject, TEXT("author_time"), 0.0f);
        Stage.Span = FMath::Clamp(Number(StageObject, TEXT("span"), 14400.0f), 4800.0f, 43200.0f);

        const Objet Theme = ObjectField(StageObject, TEXT("theme"));
        Stage.Theme.Hue = Number(Theme, TEXT("hue"), Stage.Theme.Hue);
        Stage.Theme.Saturation = Number(Theme, TEXT("sat"), Stage.Theme.Saturation);
        Stage.Theme.ValueScale = Number(Theme, TEXT("valK"), Stage.Theme.ValueScale);
        Stage.Theme.bRainbow = Boolean(Theme, TEXT("rainbow"), false);
        Stage.Theme.Floor = String(Theme, TEXT("floor"), Stage.Theme.Floor);
        Stage.Theme.Light = String(Theme, TEXT("light"), Stage.Theme.Light);
        Stage.Theme.Wall = String(Theme, TEXT("wall"), Stage.Theme.Wall);

        const Objet Orientation = ObjectField(StageObject, TEXT("orientation"));
        Stage.OrientationPreference = String(Orientation, TEXT("pref"), TEXT("neutral"));
        Stage.OrientationHint = String(Orientation, TEXT("hint"));

        if (const auto Gates = ArrayField(StageObject, TEXT("gates")))
        {
            for (const Champ& GateValue : *Gates)
            {
                const Objet GateObject = JsonObject(GateValue);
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
                if (const auto Holes = ArrayField(GateObject, TEXT("holes")))
                {
                    for (const Champ& HoleValue : *Holes)
                    {
                        const Objet HoleObject = JsonObject(HoleValue);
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

        if (const auto Obstacles = ArrayField(StageObject, TEXT("obstacles")))
        {
            for (const Champ& ObstacleValue : *Obstacles)
            {
                const Objet Object = JsonObject(ObstacleValue);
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

        if (const auto Powers = ArrayField(StageObject, TEXT("powerups")))
        {
            for (const Champ& PowerValue : *Powers)
            {
                const Objet Object = JsonObject(PowerValue);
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

        if (const auto Magnets = ArrayField(StageObject, TEXT("magnets")))
        {
            for (const Champ& MagnetValue : *Magnets)
            {
                const Objet Object = JsonObject(MagnetValue);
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

        if (const auto Finishes = ArrayField(StageObject, TEXT("finishes")))
        {
            for (const Champ& FinishValue : *Finishes)
            {
                const Objet Object = JsonObject(FinishValue);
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
        for(auto& Porte:Stage.Gates){
            if(Porte.Holes.Num()!=1)continue;
            auto& Coupe=Porte.Holes[0];
            Coupe.bContourEntier=OpeningCornerRadius(Coupe)>0.f&&
                Coupe.Mode.Equals(TEXT("fixed"),ESearchCase::IgnoreCase);
            if(Coupe.bContourEntier&&FMath::Abs(Coupe.Y)+Coupe.Height*.5f>235.f){
                // Une dalle amincie, pas un tunnel supplémentaire projeté
                // comme un montant saillant au bord de l'ouverture.
                Porte.Thickness=FMath::Min(Porte.Thickness,86.f);
            }
        }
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
    return true;
}
