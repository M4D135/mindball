#include "Misc/AutomationTest.h"
#include "RicocheyTraversalValidator.h"
#include <set>

#if !WITH_DEV_AUTOMATION_TESTS || UE_BUILD_SHIPPING
#error "Build tests with -DWITH_DEV_AUTOMATION_TESTS=1 -DUE_BUILD_SHIPPING=0"
#endif

// Les recherches de trajectoire restent exclusivement dans le binaire de test.
using FIntPoint = std::pair<int32, int32>;
template<class T> struct TSet {
    std::set<T> elements;
    void Add(T value) { elements.insert(value); }
    bool Contains(T value) const { return elements.contains(value); }
};
#include "../../unreal/Source/Ricochey/Private/RicocheyTraversalValidator.cpp"

FRicocheyPassabilityReport FRicocheyLevelPack::AuditStagePassability(
    const FRicocheyStageData& stage, const FVector2D& demiTaille) {
    return FRicocheyTraversalValidator::AuditStagePassability(stage, demiTaille);
}

#include "../../unreal/Source/Ricochey/Private/Tests/RicocheyLevelDataTests.cpp"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(PacksFerro, "Ricochey.Ferro.Packs", 0)
bool PacksFerro::RunTest(const FString&) {
    // Relevés sur les JSON, après ajout du bouclier l07_p_safety officiel.
    struct Inventaire {
        int portes, ouvertures, obstacles, bonus, aimants;
        float distance;
    };
    constexpr Inventaire attendus[] = {
        {374, 395, 325,  71, 16, 686430},
        {410, 410, 375, 125, 42, 735000},
        {410, 410, 375, 125, 38, 735000},
    };
    FRicocheyLevelPack pack;
    for (int n = 1; n <= 3; ++n) {
        if (!TestTrue("Chargement du pack", pack.LoadBundledEpisode(n))) return false;
        if (!TestEqual("Nombre de niveaux", pack.Num(), 50)) return false;
        TestEqual("Titre", pack.Title, FString::Printf("Ricochey Episode %d", n));
        Inventaire actuel{};
        const auto& attendu = attendus[n - 1];
        for (int i = 0; i < pack.Num(); ++i) {
            const auto& stage = pack.Stage(i);
            TestEqual("Début du niveau", pack.StageStart(i), actuel.distance);
            actuel.distance += stage.Span;
            actuel.portes += stage.Gates.Num();
            for (const auto& porte : stage.Gates) actuel.ouvertures += porte.Holes.Num();
            actuel.obstacles += stage.Obstacles.Num();
            actuel.bonus += stage.PowerUps.Num();
            actuel.aimants += stage.Magnets.Num();
            TestEqual("Arrivée unique au niveau 50", stage.Finishes.Num(), i == 49 ? 1 : 0);
        }
        TestEqual("Portes", actuel.portes, attendu.portes);
        TestEqual("Ouvertures", actuel.ouvertures, attendu.ouvertures);
        TestEqual("Obstacles", actuel.obstacles, attendu.obstacles);
        TestEqual("Bonus", actuel.bonus, attendu.bonus);
        TestEqual("Aimants", actuel.aimants, attendu.aimants);
        // Le cumul des 50 longueurs float32 peut s'écarter d'une unité du
        // dernier chiffre binaire (0,0625 cm) de la somme des décimaux JSON.
        TestEqual("Longueur du pack", pack.TotalSpan(), attendu.distance, 0.0625f);
    }
    TestFalse("Pas de pack 4", pack.LoadBundledEpisode(4));
    TestFalse("Pas de pack 0", pack.LoadBundledEpisode(0));
    TestEqual("Pack conservé en cas d'erreur", pack.Title, FString("Ricochey Episode 3"));
    return true;
}

int main() { return runRicocheyTests(); }
