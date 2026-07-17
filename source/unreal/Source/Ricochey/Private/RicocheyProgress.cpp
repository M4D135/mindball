#include "RicocheyProgress.h"

#include "Misc/ConfigCacheIni.h"
#include "RicocheyUserSettings.h"

// Persistance : section [RicocheyProgress], cle unique "Data" dans GGameUserSettingsIni.
// La valeur stockee est exactement ToCompactString() (format documente dans le .h).

namespace
{
const TCHAR* ProgressSection = TEXT("RicocheyProgress");
const TCHAR* ProgressKey = TEXT("Data");

// Index interne pour les modes a progression par stage, INDEX_NONE sinon.
int32 EpisodeIndexFor(const ERicocheyRunMode Mode)
{
    switch (Mode)
    {
    case ERicocheyRunMode::Episode1:
        return 0;
    case ERicocheyRunMode::Episode2:
        return 1;
    case ERicocheyRunMode::Episode3:
        return 2;
    default:
        return INDEX_NONE;
    }
}

// Garantit les 50 emplacements de records par stage.
void EnsureStageScores(FRicocheyEpisodeProgress& Episode)
{
    if (Episode.BestStageScores.Num() != FRicocheyProgress::StagesPerEpisode)
    {
        Episode.BestStageScores.SetNumZeroed(FRicocheyProgress::StagesPerEpisode);
    }
}

// Entier decimal strict : non vide, chiffres uniquement, pas de signe, borne a int32.
bool ParseNonNegativeInt(const FString& Token, int32& OutValue)
{
    if (Token.IsEmpty() || Token.Len() > 10)
    {
        return false;
    }
    for (int32 Index = 0; Index < Token.Len(); ++Index)
    {
        if (!FChar::IsDigit(Token[Index]))
        {
            return false;
        }
    }
    const int64 Value = FCString::Atoi64(*Token);
    if (Value > MAX_int32)
    {
        return false;
    }
    OutValue = static_cast<int32>(Value);
    return true;
}

// Segment "E<n>:<highest>,<best>,<s0>,...,<s49>" : exactement 52 nombres attendus.
bool ParseEpisodeSegment(const FString& Segment, const FString& ExpectedPrefix, FRicocheyEpisodeProgress& OutEpisode)
{
    if (!Segment.StartsWith(ExpectedPrefix, ESearchCase::CaseSensitive))
    {
        return false;
    }
    TArray<FString> Tokens;
    Segment.Mid(ExpectedPrefix.Len()).ParseIntoArray(Tokens, TEXT(","), false);
    if (Tokens.Num() != FRicocheyProgress::StagesPerEpisode + 2)
    {
        return false;
    }
    int32 Highest = 0;
    int32 Best = 0;
    if (!ParseNonNegativeInt(Tokens[0], Highest) || Highest > FRicocheyProgress::StagesPerEpisode)
    {
        return false;
    }
    if (!ParseNonNegativeInt(Tokens[1], Best))
    {
        return false;
    }
    OutEpisode.HighestStageCleared = Highest;
    OutEpisode.BestScore = Best;
    OutEpisode.BestStageScores.SetNumZeroed(FRicocheyProgress::StagesPerEpisode);
    for (int32 Stage = 0; Stage < FRicocheyProgress::StagesPerEpisode; ++Stage)
    {
        if (!ParseNonNegativeInt(Tokens[Stage + 2], OutEpisode.BestStageScores[Stage]))
        {
            return false;
        }
    }
    return true;
}

// Segment "INF:<best>" ou "DAY:<best>".
bool ParseScoreSegment(const FString& Segment, const FString& ExpectedPrefix, int32& OutScore)
{
    if (!Segment.StartsWith(ExpectedPrefix, ESearchCase::CaseSensitive))
    {
        return false;
    }
    return ParseNonNegativeInt(Segment.Mid(ExpectedPrefix.Len()), OutScore);
}

// Segment optionnel "SET:<musique>,<effets>,<sensibilite>,<langue>" :
// exactement 4 entiers stricts (pourcents pour les 3 premiers, index langue).
bool ParseSettingsSegment(
    const FString& Segment, int32& OutMusic, int32& OutSfx, int32& OutSensitivity, int32& OutLanguage)
{
    const FString Prefix = TEXT("SET:");
    if (!Segment.StartsWith(Prefix, ESearchCase::CaseSensitive))
    {
        return false;
    }
    TArray<FString> Tokens;
    Segment.Mid(Prefix.Len()).ParseIntoArray(Tokens, TEXT(","), false);
    if (Tokens.Num() != 4)
    {
        return false;
    }
    return ParseNonNegativeInt(Tokens[0], OutMusic)
        && ParseNonNegativeInt(Tokens[1], OutSfx)
        && ParseNonNegativeInt(Tokens[2], OutSensitivity)
        && ParseNonNegativeInt(Tokens[3], OutLanguage);
}
}

void FRicocheyProgress::Load()
{
    ResetAll();
    if (GConfig == nullptr)
    {
        return;
    }
    FString Data;
    if (GConfig->GetString(ProgressSection, ProgressKey, Data, GGameUserSettingsIni))
    {
        // Cle corrompue : FromCompactString echoue et on reste sur l'etat vierge.
        FromCompactString(Data);
    }
}

void FRicocheyProgress::Save() const
{
    if (GConfig == nullptr)
    {
        return;
    }
    GConfig->SetString(ProgressSection, ProgressKey, *ToCompactString(), GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

void FRicocheyProgress::ResetAll()
{
    for (FRicocheyEpisodeProgress& Episode : Episodes)
    {
        Episode = FRicocheyEpisodeProgress();
        EnsureStageScores(Episode);
    }
    BestScoreInfinite = 0;
    BestScoreDaily = 0;
}

int32 FRicocheyProgress::HighestStageCleared(const ERicocheyRunMode Mode) const
{
    const int32 Episode = EpisodeIndexFor(Mode);
    return Episode != INDEX_NONE ? Episodes[Episode].HighestStageCleared : 0;
}

int32 FRicocheyProgress::BestScore(const ERicocheyRunMode Mode) const
{
    const int32 Episode = EpisodeIndexFor(Mode);
    if (Episode != INDEX_NONE)
    {
        return Episodes[Episode].BestScore;
    }
    if (Mode == ERicocheyRunMode::Infinite)
    {
        return BestScoreInfinite;
    }
    if (Mode == ERicocheyRunMode::Daily)
    {
        return BestScoreDaily;
    }
    return 0;
}

int32 FRicocheyProgress::BestStageScore(const ERicocheyRunMode Mode, const int32 StageIndex) const
{
    const int32 Episode = EpisodeIndexFor(Mode);
    if (Episode == INDEX_NONE)
    {
        return 0;
    }
    const int32 SafeStage = FMath::Clamp(StageIndex, 0, StagesPerEpisode - 1);
    const TArray<int32>& Scores = Episodes[Episode].BestStageScores;
    return Scores.IsValidIndex(SafeStage) ? Scores[SafeStage] : 0;
}

int32 FRicocheyProgress::TotalStagesCleared() const
{
    int32 Total = 0;
    for (const FRicocheyEpisodeProgress& Episode : Episodes)
    {
        Total += Episode.HighestStageCleared;
    }
    return Total;
}

bool FRicocheyProgress::RegisterStageClear(const ERicocheyRunMode Mode, const int32 StageIndex, const int32 Score)
{
    const int32 SafeScore = FMath::Max(Score, 0);
    const int32 Episode = EpisodeIndexFor(Mode);
    if (Episode != INDEX_NONE)
    {
        FRicocheyEpisodeProgress& State = Episodes[Episode];
        EnsureStageScores(State);
        const int32 SafeStage = FMath::Clamp(StageIndex, 0, StagesPerEpisode - 1);
        bool bImproved = false;
        if (SafeStage + 1 > State.HighestStageCleared)
        {
            State.HighestStageCleared = SafeStage + 1;
            bImproved = true;
        }
        if (SafeScore > State.BestStageScores[SafeStage])
        {
            State.BestStageScores[SafeStage] = SafeScore;
            bImproved = true;
        }
        if (SafeScore > State.BestScore)
        {
            State.BestScore = SafeScore;
            bImproved = true;
        }
        return bImproved;
    }
    // Modes proceduraux : pas de progression par stage, seul le meilleur score compte.
    // Les modes hors catalogue (futur tutoriel) sont ignores par RegisterRunEnd.
    return RegisterRunEnd(Mode, SafeScore);
}

bool FRicocheyProgress::RegisterRunEnd(const ERicocheyRunMode Mode, const int32 Score)
{
    const int32 SafeScore = FMath::Max(Score, 0);
    const int32 Episode = EpisodeIndexFor(Mode);
    if (Episode != INDEX_NONE)
    {
        if (SafeScore > Episodes[Episode].BestScore)
        {
            Episodes[Episode].BestScore = SafeScore;
            return true;
        }
        return false;
    }
    if (Mode == ERicocheyRunMode::Infinite)
    {
        if (SafeScore > BestScoreInfinite)
        {
            BestScoreInfinite = SafeScore;
            return true;
        }
        return false;
    }
    if (Mode == ERicocheyRunMode::Daily)
    {
        if (SafeScore > BestScoreDaily)
        {
            BestScoreDaily = SafeScore;
            return true;
        }
        return false;
    }
    // Mode hors catalogue (ex. tutoriel) : rien n'est memorise.
    return false;
}

FString FRicocheyProgress::ToCompactString() const
{
    FString Result = TEXT("v1");
    for (int32 EpisodeIndex = 0; EpisodeIndex < 3; ++EpisodeIndex)
    {
        const FRicocheyEpisodeProgress& Episode = Episodes[EpisodeIndex];
        Result += FString::Printf(TEXT("|E%d:%d,%d"), EpisodeIndex + 1, Episode.HighestStageCleared, Episode.BestScore);
        for (int32 Stage = 0; Stage < StagesPerEpisode; ++Stage)
        {
            const int32 StageScore = Episode.BestStageScores.IsValidIndex(Stage) ? Episode.BestStageScores[Stage] : 0;
            Result += FString::Printf(TEXT(",%d"), StageScore);
        }
    }
    Result += FString::Printf(TEXT("|INF:%d|DAY:%d"), BestScoreInfinite, BestScoreDaily);
    // Reglages utilisateur (menu Options) : embarques avec la progression pour
    // partager le meme cycle Load/Save. Pourcents entiers, bornes garanties.
    Result += FString::Printf(TEXT("|SET:%d,%d,%d,%d"),
        FMath::Clamp(FMath::RoundToInt(FRicocheyUserSettings::MusicVolume * 100.0f), 0, 100),
        FMath::Clamp(FMath::RoundToInt(FRicocheyUserSettings::SfxVolume * 100.0f), 0, 100),
        FMath::Clamp(FMath::RoundToInt(FRicocheyUserSettings::Sensitivity * 100.0f),
            FMath::RoundToInt(SensitivityMin * 100.0f), FMath::RoundToInt(SensitivityMax * 100.0f)),
        FMath::Clamp(FRicocheyUserSettings::LanguageIndex, 0, 2));
    return Result;
}

bool FRicocheyProgress::FromCompactString(const FString& Data)
{
    TArray<FString> Segments;
    Data.ParseIntoArray(Segments, TEXT("|"), false);
    // 6 segments = sauvegarde historique sans reglages ; 7 = avec segment SET.
    const bool bHasSettings = Segments.Num() == 7;
    if ((Segments.Num() != 6 && !bHasSettings)
        || !Segments[0].Equals(TEXT("v1"), ESearchCase::CaseSensitive))
    {
        return false;
    }
    // Parse complet dans des temporaires : l'etat courant n'est jamais corrompu.
    FRicocheyEpisodeProgress ParsedEpisodes[3];
    for (int32 EpisodeIndex = 0; EpisodeIndex < 3; ++EpisodeIndex)
    {
        const FString Prefix = FString::Printf(TEXT("E%d:"), EpisodeIndex + 1);
        if (!ParseEpisodeSegment(Segments[EpisodeIndex + 1], Prefix, ParsedEpisodes[EpisodeIndex]))
        {
            return false;
        }
    }
    int32 ParsedInfinite = 0;
    int32 ParsedDaily = 0;
    if (!ParseScoreSegment(Segments[4], TEXT("INF:"), ParsedInfinite)
        || !ParseScoreSegment(Segments[5], TEXT("DAY:"), ParsedDaily))
    {
        return false;
    }
    int32 ParsedMusic = 0;
    int32 ParsedSfx = 0;
    int32 ParsedSensitivity = 0;
    int32 ParsedLanguage = 0;
    if (bHasSettings
        && !ParseSettingsSegment(Segments[6], ParsedMusic, ParsedSfx, ParsedSensitivity, ParsedLanguage))
    {
        return false;
    }
    for (int32 EpisodeIndex = 0; EpisodeIndex < 3; ++EpisodeIndex)
    {
        Episodes[EpisodeIndex] = MoveTemp(ParsedEpisodes[EpisodeIndex]);
    }
    BestScoreInfinite = ParsedInfinite;
    BestScoreDaily = ParsedDaily;
    if (bHasSettings)
    {
        // Restauration des statiques du menu Options. Contrairement aux
        // records, une valeur hors bornes est CLAMPEE plutot que rejetee :
        // un reglage aberrant ne doit jamais couter la progression du joueur.
        FRicocheyUserSettings::MusicVolume = FMath::Clamp(ParsedMusic, 0, 100) / 100.0f;
        FRicocheyUserSettings::SfxVolume = FMath::Clamp(ParsedSfx, 0, 100) / 100.0f;
        FRicocheyUserSettings::Sensitivity = FMath::Clamp(
            ParsedSensitivity / 100.0f, SensitivityMin, SensitivityMax);
        FRicocheyUserSettings::LanguageIndex = FMath::Clamp(ParsedLanguage, 0, 2);
    }
    return true;
}
