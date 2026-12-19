#pragma once

#include "CoreMinimal.h"
#include "RicocheyModeCatalog.h"

// Progression et records persistants du joueur (episodes fixes, infini, defi du jour).
// Format compact v1, une seule ligne versionnee pour evolution future :
//   v1|E1:<highest>,<best>,<s0>,<s1>,...,<s49>|E2:...|E3:...|INF:<best>|DAY:<best>|SET:<mus>,<fx>,<sens>,<lang>
// Le segment SET (reglages utilisateur du menu Options) est OPTIONNEL : les
// sauvegardes historiques a 6 segments restent acceptees telles quelles et
// laissent alors FRicocheyUserSettings sur ses valeurs par defaut. Volumes et
// sensibilite sont stockes en pourcents entiers, la langue en index 0..2.

struct RICOCHEY_API FRicocheyEpisodeProgress
{
    int32 HighestStageCleared = 0;      // nombre de stages terminés (0 = aucun), max 50
    int32 BestScore = 0;                // meilleur score de run sur l'épisode
    TArray<int32> BestStageScores;      // record par stage, taille 50, 0 = jamais joué
};

class RICOCHEY_API FRicocheyProgress
{
public:
    static constexpr int32 StagesPerEpisode = 50;

    // Bornes de la sensibilite persistee, partagees menu Options / serialisation
    // (RicocheyUserSettings.h est une API commune : on ne la modifie pas).
    static constexpr float SensitivityMin = 0.25f;
    static constexpr float SensitivityMax = 2.00f;

    void Load();
    void Save() const;
    // Remet la progression a zero ; les reglages utilisateur (segment SET)
    // ne sont volontairement PAS touches : progression != preferences.
    void ResetAll();

    int32 HighestStageCleared(ERicocheyRunMode Mode) const;
    int32 BestScore(ERicocheyRunMode Mode) const;                       // pour Infinite/Daily : meilleur score de run
    int32 BestStageScore(ERicocheyRunMode Mode, int32 StageIndex) const;
    int32 TotalStagesCleared() const;                                    // somme des 3 épisodes

    // Retourne true si un record (stage ou épisode) a été battu.
    bool RegisterStageClear(ERicocheyRunMode Mode, int32 StageIndex, int32 Score);
    // Fin de run (game over ou sortie) : met à jour le meilleur score du mode.
    bool RegisterRunEnd(ERicocheyRunMode Mode, int32 Score);

    // Sérialisation pure testable sans GConfig.
    FString ToCompactString() const;
    bool FromCompactString(const FString& Data);

private:
    // Etat des episodes 1/2/3 ; les modes proceduraux ne gardent qu'un meilleur score.
    FRicocheyEpisodeProgress Episodes[3];
    int32 BestScoreInfinite = 0;
    int32 BestScoreDaily = 0;
};
