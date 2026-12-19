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
#include "../heritage/moteur/Private/RicocheyTraversalValidator.cpp"

FRicocheyPassabilityReport FRicocheyLevelPack::AuditStagePassability(
    const FRicocheyStageData& stage, const FVector2D& demiTaille) {
    return FRicocheyTraversalValidator::AuditStagePassability(stage, demiTaille);
}

#include "../heritage/moteur/Private/Tests/RicocheyLevelDataTests.cpp"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(PremierSasDecale, "Ricochey.Ferro.PremierSasDecale", 0)
bool PremierSasDecale::RunTest(const FString&) {
    FRicocheyLevelPack pack;
    if(!TestTrue("Premier pack",pack.LoadBundledEpisode(1)))return false;
    const auto& g=pack.Stage(0).Gates[0];
    if(!TestTrue("Premier sas identifié",g.Id=="l01_g00"&&g.Holes.Num()==1))return false;
    TestTrue("Chant court",g.Thickness==60.f);
    for(const auto w:{FVector2D{624,260},FVector2D{390,260},FVector2D{360,480}}){
        const auto h=FRicocheyLevelPack::EffectiveOpening(g.Holes[0],0.f,w);
        TestTrue("Ouverture détachée du mur et du plafond",
            w.X-std::abs(h.X)-h.Width*.5f>=50.f&&w.Y-std::abs(h.Y)-h.Height*.5f>=50.f);
        TestTrue("Même ouverture accessible à la bille",
            FRicocheyLevelPack::OpeningAdmits(h,{h.X,h.Y},40.f));
        const auto ancien=FRicocheyLevelPack::EffectiveOpening(
            [] (FRicocheyHoleData a){a.X=-158.73f;a.Y=-162.15f;return a;}(g.Holes[0]),0.f,w);
        TestTrue("Le haut de l'ancienne découpe redevient solide",
            !FRicocheyLevelPack::OpeningAdmits(h,{ancien.X,ancien.Y-ancien.Height*.5f+6.f},0.f));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(ContoursEntiers, "Ricochey.Ferro.ContoursEntiers", 0)
bool ContoursEntiers::RunTest(const FString&) {
    int compte=0;
    for(int ep=1;ep<=3;++ep){
        FRicocheyLevelPack pack;
        if(!TestTrue("Pack lisible",pack.LoadBundledEpisode(ep)))return false;
        for(int i=0;i<pack.Num();++i)for(const auto& g:pack.Stage(i).Gates)
            for(const auto& source:g.Holes){
                if(!source.bContourEntier)continue;
                ++compte;
                for(const auto w:{FVector2D{624,260},FVector2D{390,260},FVector2D{360,480}}){
                    const auto h=FRicocheyLevelPack::EffectiveOpening(source,0.f,w);
                    const float angle=FMath::DegreesToRadians(h.Rotation);
                    const float c=FMath::Abs(FMath::Cos(angle)),s=FMath::Abs(FMath::Sin(angle));
                    const float dx=.5f*(h.Width*c+h.Height*s),dy=.5f*(h.Height*c+h.Width*s);
                    if(!TestTrue("Les quatre côtés restent dans la cloison",
                        std::abs(h.X)+dx<=w.X-37.9f&&std::abs(h.Y)+dy<=w.Y-37.9f))return false;
                    if(!TestTrue("Une bille avec marge tient au centre",
                        FRicocheyLevelPack::OpeningAdmits(h,{h.X,h.Y},64.f)))return false;
                }
            }
    }
    printf("Contours entiers : %d ouvertures sous trois formats, jamais collées au plafond ou au bord.\n",compte);
    return TestTrue("Office et épisodes procéduraux couverts",compte>100);
}

int main() { return runRicocheyTests(); }
