#include "RicocheyModeCatalog.h"

#include "RicocheyLevelData.h"

namespace
{
const TArray<FRicocheyModeDefinition> GMainModes = {
    {
        ERicocheyRunMode::Episode1,
        TEXT("EPISODE 1"),
        TEXT("PACK FIXE · 1 / 3"),
        TEXT("50 STAGES GENERES, RETOUCHES ET VALIDES A LA MAIN"),
        FLinearColor(0.10f, 0.92f, 1.00f),
        FRicocheyModeCatalog::FixedEpisodeSize,
        true,
        false,
    },
    {
        ERicocheyRunMode::Episode2,
        TEXT("EPISODE 2"),
        TEXT("PACK FIXE · 2 / 3"),
        // Pack GENERE et prouve passable (50 stages x 4 profils), mais pas
        // encore RETOUCHE A LA MAIN : il reste verrouille tant que David n'a
        // pas fait la passe d'edition (regle du dossier de reprise).
        TEXT("50 STAGES GENERES · RETOUCHE A LA MAIN A FAIRE"),
        FLinearColor(0.42f, 1.00f, 0.28f),
        FRicocheyModeCatalog::FixedEpisodeSize,
        false,
        false,
    },
    {
        ERicocheyRunMode::Episode3,
        TEXT("EPISODE 3"),
        TEXT("PACK FIXE · 3 / 3"),
        TEXT("50 STAGES · EN PREPARATION"),
        FLinearColor(1.00f, 0.52f, 0.12f),
        FRicocheyModeCatalog::FixedEpisodeSize,
        false,
        false,
    },
    {
        ERicocheyRunMode::Infinite,
        TEXT("INFINI"),
        TEXT("MODE PROCEDURAL"),
        TEXT("UN TUNNEL DIFFERENT A CHAQUE RUN"),
        FLinearColor(0.82f, 0.30f, 1.00f),
        0,
        true,
        true,
    },
};

const FRicocheyModeDefinition GDailyMode = {
    ERicocheyRunMode::Daily,
    TEXT("DEFI DU JOUR"),
    TEXT("RUN QUOTIDIEN · 5 STAGES"),
    TEXT("MEME SEED POUR TOUS · CHANGE DEMAIN"),
    FLinearColor(1.00f, 0.72f, 0.10f),
    5,
    true,
    false,
};
}

const TArray<FRicocheyModeDefinition>& FRicocheyModeCatalog::MainModes()
{
    return GMainModes;
}

const FRicocheyModeDefinition& FRicocheyModeCatalog::Definition(const ERicocheyRunMode Mode)
{
    if (Mode == ERicocheyRunMode::Daily)
    {
        return GDailyMode;
    }

    const int32 Index = static_cast<int32>(Mode);
    return GMainModes.IsValidIndex(Index) ? GMainModes[Index] : GMainModes[0];
}

ERicocheyRunMode FRicocheyModeCatalog::Step(const ERicocheyRunMode Current, const int32 Delta)
{
    int32 Index = Current == ERicocheyRunMode::Daily ? 0 : static_cast<int32>(Current);
    Index = ((Index + Delta) % GMainModes.Num() + GMainModes.Num()) % GMainModes.Num();
    return GMainModes[Index].Mode;
}

bool FRicocheyModeCatalog::CanStart(const ERicocheyRunMode Mode, const bool bFullGameUnlocked)
{
    const FRicocheyModeDefinition& Data = Definition(Mode);

    // Un episode fixe n'est JAMAIS jouable sans son pack, quelle que soit la
    // configuration : le menu ne doit pas ouvrir un couloir vide.
    if (Mode == ERicocheyRunMode::Episode2 && !FRicocheyLevelPack::IsEpisodeAvailable(2))
    {
        return false;
    }
    if (Mode == ERicocheyRunMode::Episode3 && !FRicocheyLevelPack::IsEpisodeAvailable(3))
    {
        return false;
    }

#if !UE_BUILD_SHIPPING
    // Regle David (17/07) : dans CETTE version (Development), tout est ouvert —
    // c'est l'outil de travail, il faut pouvoir jouer/tuner les packs generes.
    // Le verrouillage est le probleme de la version PUBLIQUE, ci-dessous.
    return true;
#else
    // Version publique : comportement inchange. Un episode reste verrouille
    // tant que son pack n'est pas retouche a la main (bAvailable), et Infini
    // reste derriere le deblocage de progression.
    if (!Data.bAvailable)
    {
        return false;
    }
    return Mode != ERicocheyRunMode::Infinite || bFullGameUnlocked;
#endif
}
