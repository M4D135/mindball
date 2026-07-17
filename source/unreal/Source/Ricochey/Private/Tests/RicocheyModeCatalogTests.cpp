#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheyModeCatalog.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyModeCatalogTest,
    "Ricochey.Modes.Catalog",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyModeCatalogTest::RunTest(const FString& Parameters)
{
    const TArray<FRicocheyModeDefinition>& Modes = FRicocheyModeCatalog::MainModes();
    TestEqual(TEXT("The main menu exposes exactly four choices"), Modes.Num(), 4);

    for (int32 Index = 0; Index < 3; ++Index)
    {
        TestEqual(
            *FString::Printf(TEXT("Episode %d contains 50 curated stages"), Index + 1),
            Modes[Index].PackSize,
            FRicocheyModeCatalog::FixedEpisodeSize);
        TestFalse(
            *FString::Printf(TEXT("Episode %d is not procedural"), Index + 1),
            Modes[Index].bProcedural);
    }

    const FRicocheyModeDefinition& Infinite = FRicocheyModeCatalog::Definition(ERicocheyRunMode::Infinite);
    TestTrue(TEXT("Infinite is procedural"), Infinite.bProcedural);
    TestEqual(TEXT("Infinite has no fixed pack size"), Infinite.PackSize, 0);
    TestEqual(
        TEXT("Right navigation wraps after Infinite"),
        static_cast<int32>(FRicocheyModeCatalog::Step(ERicocheyRunMode::Infinite, 1)),
        static_cast<int32>(ERicocheyRunMode::Episode1));
    TestEqual(
        TEXT("Left navigation wraps before Episode 1"),
        static_cast<int32>(FRicocheyModeCatalog::Step(ERicocheyRunMode::Episode1, -1)),
        static_cast<int32>(ERicocheyRunMode::Infinite));
    // Regle David (17/07) : en Development TOUT est deverrouille (outil de
    // travail : il faut pouvoir jouer et tuner les packs generes) ; c'est la
    // version PUBLIQUE (Shipping) qui verrouille. Ce test tourne en
    // Development, donc on verifie ici la face ouverte...
    TestTrue(
        TEXT("Episode 2 is playable in Development once its generated pack exists"),
        FRicocheyModeCatalog::CanStart(ERicocheyRunMode::Episode2));
    // ...et on verifie l'INTENTION publique via le drapeau lui-meme : tant que
    // le pack n'est pas retouche a la main, bAvailable reste faux, donc le
    // Shipping le refusera. Ce drapeau ne doit passer a true qu'apres l'edition.
    TestFalse(
        TEXT("Episode 2 is not flagged curated yet, so the public build stays locked"),
        FRicocheyModeCatalog::Definition(ERicocheyRunMode::Episode2).bAvailable);
    TestFalse(
        TEXT("Episode 3 is not flagged curated yet, so the public build stays locked"),
        FRicocheyModeCatalog::Definition(ERicocheyRunMode::Episode3).bAvailable);
    TestTrue(TEXT("Episode 1 can start"), FRicocheyModeCatalog::CanStart(ERicocheyRunMode::Episode1));
    TestTrue(TEXT("Daily remains a separate playable shortcut"), FRicocheyModeCatalog::CanStart(ERicocheyRunMode::Daily));
    return true;
}

#endif
