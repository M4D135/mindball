#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheyProgress.h"

namespace
{
const ERicocheyRunMode EpisodeModes[] = {
    ERicocheyRunMode::Episode1,
    ERicocheyRunMode::Episode2,
    ERicocheyRunMode::Episode3,
};

// Comparaison champ a champ via l'API publique : 3 episodes complets + INF + DAY.
bool SameState(const FRicocheyProgress& A, const FRicocheyProgress& B)
{
    for (const ERicocheyRunMode Mode : EpisodeModes)
    {
        if (A.HighestStageCleared(Mode) != B.HighestStageCleared(Mode)
            || A.BestScore(Mode) != B.BestScore(Mode))
        {
            return false;
        }
        for (int32 Stage = 0; Stage < FRicocheyProgress::StagesPerEpisode; ++Stage)
        {
            if (A.BestStageScore(Mode, Stage) != B.BestStageScore(Mode, Stage))
            {
                return false;
            }
        }
    }
    return A.BestScore(ERicocheyRunMode::Infinite) == B.BestScore(ERicocheyRunMode::Infinite)
        && A.BestScore(ERicocheyRunMode::Daily) == B.BestScore(ERicocheyRunMode::Daily);
}

// Etat rempli representatif pour le roundtrip et les tests de corruption.
FRicocheyProgress MakeSampleProgress()
{
    FRicocheyProgress Progress;
    Progress.RegisterStageClear(ERicocheyRunMode::Episode1, 0, 120);
    Progress.RegisterStageClear(ERicocheyRunMode::Episode1, 1, 340);
    Progress.RegisterStageClear(ERicocheyRunMode::Episode1, 49, 55);
    Progress.RegisterStageClear(ERicocheyRunMode::Episode2, 9, 800);
    Progress.RegisterStageClear(ERicocheyRunMode::Episode3, 24, 15);
    Progress.RegisterRunEnd(ERicocheyRunMode::Episode1, 900);
    Progress.RegisterStageClear(ERicocheyRunMode::Infinite, 0, 4321);
    Progress.RegisterRunEnd(ERicocheyRunMode::Daily, 777);
    return Progress;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyProgressStageClearRecordsTest,
    "Ricochey.Progress.StageClearRecords",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyProgressStageClearRecordsTest::RunTest(const FString& Parameters)
{
    FRicocheyProgress Progress;
    TestEqual(TEXT("Etat vierge : aucun stage franchi"), Progress.TotalStagesCleared(), 0);

    TestTrue(TEXT("Premier clear = record"),
        Progress.RegisterStageClear(ERicocheyRunMode::Episode1, 0, 100));
    TestEqual(TEXT("Highest passe a 1"), Progress.HighestStageCleared(ERicocheyRunMode::Episode1), 1);
    TestEqual(TEXT("Record du stage 0 enregistre"), Progress.BestStageScore(ERicocheyRunMode::Episode1, 0), 100);
    TestEqual(TEXT("Best de l'episode suit le stage"), Progress.BestScore(ERicocheyRunMode::Episode1), 100);

    TestFalse(TEXT("Score plus bas : aucun record"),
        Progress.RegisterStageClear(ERicocheyRunMode::Episode1, 0, 50));
    TestEqual(TEXT("Le record du stage ne regresse pas"), Progress.BestStageScore(ERicocheyRunMode::Episode1, 0), 100);
    TestEqual(TEXT("Le best de l'episode ne regresse pas"), Progress.BestScore(ERicocheyRunMode::Episode1), 100);
    TestEqual(TEXT("Highest ne regresse pas"), Progress.HighestStageCleared(ERicocheyRunMode::Episode1), 1);

    TestFalse(TEXT("Score egal : pas un record"),
        Progress.RegisterStageClear(ERicocheyRunMode::Episode1, 0, 100));

    TestTrue(TEXT("Score superieur : record de stage"),
        Progress.RegisterStageClear(ERicocheyRunMode::Episode1, 0, 150));
    TestEqual(TEXT("Record du stage mis a jour"), Progress.BestStageScore(ERicocheyRunMode::Episode1, 0), 150);
    TestEqual(TEXT("Best de l'episode mis a jour"), Progress.BestScore(ERicocheyRunMode::Episode1), 150);

    TestTrue(TEXT("Nouveau stage franchi = progression"),
        Progress.RegisterStageClear(ERicocheyRunMode::Episode1, 4, 40));
    TestEqual(TEXT("Highest saute a 5"), Progress.HighestStageCleared(ERicocheyRunMode::Episode1), 5);
    TestEqual(TEXT("Record du stage 4 enregistre"), Progress.BestStageScore(ERicocheyRunMode::Episode1, 4), 40);
    TestEqual(TEXT("Best de l'episode reste 150"), Progress.BestScore(ERicocheyRunMode::Episode1), 150);

    TestTrue(TEXT("Record de stage sans progression"),
        Progress.RegisterStageClear(ERicocheyRunMode::Episode1, 2, 60));
    TestEqual(TEXT("Highest reste 5"), Progress.HighestStageCleared(ERicocheyRunMode::Episode1), 5);

    TestTrue(TEXT("Fin de run superieure = record d'episode"),
        Progress.RegisterRunEnd(ERicocheyRunMode::Episode1, 500));
    TestEqual(TEXT("Best de run stocke"), Progress.BestScore(ERicocheyRunMode::Episode1), 500);
    TestFalse(TEXT("Fin de run inferieure ignoree"),
        Progress.RegisterRunEnd(ERicocheyRunMode::Episode1, 400));
    TestEqual(TEXT("Best de run conserve"), Progress.BestScore(ERicocheyRunMode::Episode1), 500);
    TestEqual(TEXT("La fin de run ne touche pas les stages"), Progress.BestStageScore(ERicocheyRunMode::Episode1, 0), 150);

    TestEqual(TEXT("Episode 2 independant"), Progress.HighestStageCleared(ERicocheyRunMode::Episode2), 0);
    TestTrue(TEXT("Clear en episode 2"),
        Progress.RegisterStageClear(ERicocheyRunMode::Episode2, 9, 70));
    TestEqual(TEXT("Episode 1 inchange par l'episode 2"), Progress.HighestStageCleared(ERicocheyRunMode::Episode1), 5);
    TestEqual(TEXT("Total = somme des episodes"), Progress.TotalStagesCleared(), 15);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyProgressScoreModesTest,
    "Ricochey.Progress.ScoreModes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyProgressScoreModesTest::RunTest(const FString& Parameters)
{
    FRicocheyProgress Progress;

    TestTrue(TEXT("Premier score infini = record"),
        Progress.RegisterStageClear(ERicocheyRunMode::Infinite, 3, 200));
    TestEqual(TEXT("Best infini stocke"), Progress.BestScore(ERicocheyRunMode::Infinite), 200);
    TestEqual(TEXT("Pas de progression par stage en infini"), Progress.HighestStageCleared(ERicocheyRunMode::Infinite), 0);
    TestEqual(TEXT("Pas de record par stage en infini"), Progress.BestStageScore(ERicocheyRunMode::Infinite, 3), 0);
    TestEqual(TEXT("Les episodes restent vierges"), Progress.TotalStagesCleared(), 0);

    TestFalse(TEXT("Score infini inferieur ignore"),
        Progress.RegisterStageClear(ERicocheyRunMode::Infinite, 5, 150));
    TestTrue(TEXT("Fin de run infinie superieure = record"),
        Progress.RegisterRunEnd(ERicocheyRunMode::Infinite, 250));
    TestFalse(TEXT("Fin de run infinie egale ignoree"),
        Progress.RegisterRunEnd(ERicocheyRunMode::Infinite, 250));

    TestTrue(TEXT("Best du daily independant"),
        Progress.RegisterRunEnd(ERicocheyRunMode::Daily, 90));
    TestEqual(TEXT("Best daily stocke"), Progress.BestScore(ERicocheyRunMode::Daily), 90);
    TestEqual(TEXT("Best infini intact"), Progress.BestScore(ERicocheyRunMode::Infinite), 250);
    TestTrue(TEXT("Clear daily superieur = record du daily"),
        Progress.RegisterStageClear(ERicocheyRunMode::Daily, 0, 120));
    TestEqual(TEXT("Best daily mis a jour"), Progress.BestScore(ERicocheyRunMode::Daily), 120);
    TestEqual(TEXT("Best episode 1 intact"), Progress.BestScore(ERicocheyRunMode::Episode1), 0);

    // L'enum du catalogue n'expose pas de mode Tutorial : tout mode hors
    // catalogue (futur tutoriel) doit etre integralement ignore.
    const ERicocheyRunMode UnknownMode = static_cast<ERicocheyRunMode>(250);
    TestFalse(TEXT("Clear en mode inconnu ignore"),
        Progress.RegisterStageClear(UnknownMode, 0, 999));
    TestFalse(TEXT("Fin de run en mode inconnu ignoree"),
        Progress.RegisterRunEnd(UnknownMode, 999));
    TestEqual(TEXT("Aucun best pour un mode inconnu"), Progress.BestScore(UnknownMode), 0);
    TestEqual(TEXT("Le mode inconnu ne touche pas l'infini"), Progress.BestScore(ERicocheyRunMode::Infinite), 250);
    TestEqual(TEXT("Le mode inconnu ne touche pas les episodes"), Progress.TotalStagesCleared(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyProgressCompactRoundtripTest,
    "Ricochey.Progress.CompactRoundtrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyProgressCompactRoundtripTest::RunTest(const FString& Parameters)
{
    const FRicocheyProgress Source = MakeSampleProgress();
    const FString Data = Source.ToCompactString();
    TestTrue(TEXT("La chaine compacte porte la version v1"), Data.StartsWith(TEXT("v1|"), ESearchCase::CaseSensitive));

    FRicocheyProgress Loaded;
    TestTrue(TEXT("La chaine produite se recharge"), Loaded.FromCompactString(Data));
    TestTrue(TEXT("Roundtrip : etat identique champ a champ"), SameState(Source, Loaded));

    TestEqual(TEXT("Highest episode 1 restaure"), Loaded.HighestStageCleared(ERicocheyRunMode::Episode1), 50);
    TestEqual(TEXT("Best episode 1 restaure"), Loaded.BestScore(ERicocheyRunMode::Episode1), 900);
    TestEqual(TEXT("Record du stage 1 restaure"), Loaded.BestStageScore(ERicocheyRunMode::Episode1, 1), 340);
    TestEqual(TEXT("Record du stage 49 restaure"), Loaded.BestStageScore(ERicocheyRunMode::Episode1, 49), 55);
    TestEqual(TEXT("Episode 2 restaure"), Loaded.BestStageScore(ERicocheyRunMode::Episode2, 9), 800);
    TestEqual(TEXT("Episode 3 restaure"), Loaded.HighestStageCleared(ERicocheyRunMode::Episode3), 25);
    TestEqual(TEXT("Best infini restaure"), Loaded.BestScore(ERicocheyRunMode::Infinite), 4321);
    TestEqual(TEXT("Best daily restaure"), Loaded.BestScore(ERicocheyRunMode::Daily), 777);
    TestEqual(TEXT("Reserialisation stable"), Loaded.ToCompactString(), Data);

    const FRicocheyProgress Empty;
    FRicocheyProgress EmptyLoaded = MakeSampleProgress();
    TestTrue(TEXT("L'etat vierge se recharge aussi"), EmptyLoaded.FromCompactString(Empty.ToCompactString()));
    TestTrue(TEXT("Roundtrip de l'etat vierge"), SameState(Empty, EmptyLoaded));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyProgressMalformedDataTest,
    "Ricochey.Progress.MalformedData",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyProgressMalformedDataTest::RunTest(const FString& Parameters)
{
    FRicocheyProgress Progress = MakeSampleProgress();
    const FString Snapshot = Progress.ToCompactString();

    FString FiftyZeroes;
    for (int32 Stage = 0; Stage < FRicocheyProgress::StagesPerEpisode; ++Stage)
    {
        FiftyZeroes += TEXT(",0");
    }

    struct FBadCase
    {
        const TCHAR* Label;
        FString Data;
    };
    const FBadCase BadCases[] = {
        {TEXT("chaine vide"), FString()},
        {TEXT("version inconnue"), Snapshot.Replace(TEXT("v1|"), TEXT("v9|"), ESearchCase::CaseSensitive)},
        {TEXT("segment final manquant"), Snapshot.Left(Snapshot.Find(TEXT("|DAY:")))},
        {TEXT("segment en trop"), Snapshot + TEXT("|XX:1")},
        {TEXT("nombres manquants"), FString(TEXT("v1|E1:1,2,3|E2:0,0|E3:0,0|INF:0|DAY:0"))},
        {TEXT("valeur non numerique"), Snapshot.Replace(TEXT("|INF:"), TEXT("|INF:x"), ESearchCase::CaseSensitive)},
        {TEXT("valeur negative"), Snapshot.Replace(TEXT("|DAY:"), TEXT("|DAY:-"), ESearchCase::CaseSensitive)},
        {TEXT("prefixe de segment inattendu"), Snapshot.Replace(TEXT("|E2:"), TEXT("|EX:"), ESearchCase::CaseSensitive)},
        {TEXT("highest hors bornes"), FString::Printf(
            TEXT("v1|E1:51,0%s|E2:0,0%s|E3:0,0%s|INF:0|DAY:0"), *FiftyZeroes, *FiftyZeroes, *FiftyZeroes)},
    };

    for (const FBadCase& BadCase : BadCases)
    {
        TestFalse(*FString::Printf(TEXT("Rejet : %s"), BadCase.Label),
            Progress.FromCompactString(BadCase.Data));
        TestEqual(*FString::Printf(TEXT("Etat intact apres : %s"), BadCase.Label),
            Progress.ToCompactString(), Snapshot);
    }

    // Controle positif : la meme chaine non corrompue reste acceptee.
    FRicocheyProgress Fresh;
    TestTrue(TEXT("La chaine valide de reference se charge"), Fresh.FromCompactString(Snapshot));
    TestTrue(TEXT("Le chargement de reference reproduit l'etat"), SameState(Fresh, Progress));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyProgressClampTest,
    "Ricochey.Progress.Clamps",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyProgressClampTest::RunTest(const FString& Parameters)
{
    FRicocheyProgress Progress;

    TestTrue(TEXT("Index negatif clampe vers le stage 0"),
        Progress.RegisterStageClear(ERicocheyRunMode::Episode1, -5, 100));
    TestEqual(TEXT("Le stage 0 recoit le score"), Progress.BestStageScore(ERicocheyRunMode::Episode1, 0), 100);
    TestEqual(TEXT("Highest passe a 1"), Progress.HighestStageCleared(ERicocheyRunMode::Episode1), 1);
    TestEqual(TEXT("La lecture clampe aussi l'index negatif"), Progress.BestStageScore(ERicocheyRunMode::Episode1, -12), 100);

    TestTrue(TEXT("Index trop grand clampe vers le stage 49"),
        Progress.RegisterStageClear(ERicocheyRunMode::Episode1, 999, 70));
    TestEqual(TEXT("Highest plafonne a 50"), Progress.HighestStageCleared(ERicocheyRunMode::Episode1), 50);
    TestEqual(TEXT("Le stage 49 recoit le score"), Progress.BestStageScore(ERicocheyRunMode::Episode1, 49), 70);
    TestEqual(TEXT("La lecture clampe aussi l'index trop grand"), Progress.BestStageScore(ERicocheyRunMode::Episode1, 999), 70);
    TestEqual(TEXT("Total plafonne a 50 pour un episode"), Progress.TotalStagesCleared(), 50);

    FRicocheyProgress Negative;
    TestTrue(TEXT("Score negatif traite comme 0, la progression compte"),
        Negative.RegisterStageClear(ERicocheyRunMode::Episode2, 0, -50));
    TestEqual(TEXT("Le record du stage reste 0"), Negative.BestStageScore(ERicocheyRunMode::Episode2, 0), 0);
    TestEqual(TEXT("Le best de l'episode reste 0"), Negative.BestScore(ERicocheyRunMode::Episode2), 0);
    TestEqual(TEXT("La progression est bien retenue"), Negative.HighestStageCleared(ERicocheyRunMode::Episode2), 1);
    TestFalse(TEXT("Second score negatif : plus rien ne progresse"),
        Negative.RegisterStageClear(ERicocheyRunMode::Episode2, 0, -3));
    TestFalse(TEXT("Fin de run negative ignoree"),
        Negative.RegisterRunEnd(ERicocheyRunMode::Episode2, -10));
    TestEqual(TEXT("Best d'episode toujours 0"), Negative.BestScore(ERicocheyRunMode::Episode2), 0);
    TestFalse(TEXT("Fin de run infinie negative ignoree"),
        Negative.RegisterRunEnd(ERicocheyRunMode::Infinite, -1));
    TestEqual(TEXT("Best infini toujours 0"), Negative.BestScore(ERicocheyRunMode::Infinite), 0);
    return true;
}

#endif
