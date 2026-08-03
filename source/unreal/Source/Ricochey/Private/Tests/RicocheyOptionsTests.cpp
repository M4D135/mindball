#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheyPlayerController.h"
#include "RicocheyProgress.h"
#include "RicocheyStrings.h"
#include "RicocheyUserSettings.h"

namespace
{
// Les reglages sont des statiques partagees : chaque test les sauvegarde et
// les restaure pour ne jamais polluer les autres tests de la session.
struct FScopedUserSettings
{
    float Music;
    float Sfx;
    float Sensitivity;
    int32 Language;

    FScopedUserSettings()
        : Music(FRicocheyUserSettings::MusicVolume)
        , Sfx(FRicocheyUserSettings::SfxVolume)
        , Sensitivity(FRicocheyUserSettings::Sensitivity)
        , Language(FRicocheyUserSettings::LanguageIndex)
    {
    }

    ~FScopedUserSettings()
    {
        FRicocheyUserSettings::MusicVolume = Music;
        FRicocheyUserSettings::SfxVolume = Sfx;
        FRicocheyUserSettings::Sensitivity = Sensitivity;
        FRicocheyUserSettings::LanguageIndex = Language;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyAttractMusicPolicyTest,
    "Ricochey.Audio.AttractMusicPolicy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyAttractMusicPolicyTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("La musique joue au titre"),
        ARicocheyPlayerController::ShouldPlayAttractMusic(
            ERicocheyScreen::Title, false, true));
    TestTrue(TEXT("La musique continue dans la demo attract"),
        ARicocheyPlayerController::ShouldPlayAttractMusic(
            ERicocheyScreen::Gameplay, true, true));
    TestFalse(TEXT("La musique est coupee dans la partie joueur"),
        ARicocheyPlayerController::ShouldPlayAttractMusic(
            ERicocheyScreen::Gameplay, false, true));
    TestFalse(TEXT("L'option utilisateur coupe titre et demo"),
        ARicocheyPlayerController::ShouldPlayAttractMusic(
            ERicocheyScreen::Gameplay, true, false));
    TestFalse(TEXT("Les overlays ne relancent pas la musique"),
        ARicocheyPlayerController::ShouldPlayAttractMusic(
            ERicocheyScreen::Options, false, true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyOptionsSettingsRoundtripTest,
    "Ricochey.Options.SettingsRoundtrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyOptionsSettingsRoundtripTest::RunTest(const FString& Parameters)
{
    const FScopedUserSettings Guard;

    TestTrue(TEXT("Bornes de sensibilite coherentes (min < 1 < max)"),
        FRicocheyProgress::SensitivityMin < 1.0f && 1.0f < FRicocheyProgress::SensitivityMax);

    // Serialisation : les 4 reglages partent avec la progression.
    FRicocheyUserSettings::MusicVolume = 0.30f;
    FRicocheyUserSettings::SfxVolume = 0.85f;
    FRicocheyUserSettings::Sensitivity = 1.50f;
    FRicocheyUserSettings::LanguageIndex = 2;
    FRicocheyProgress Progress;
    Progress.RegisterStageClear(ERicocheyRunMode::Episode1, 3, 111);
    const FString Data = Progress.ToCompactString();
    TestTrue(TEXT("Le segment SET porte les 4 reglages en pourcents"),
        Data.EndsWith(TEXT("|SET:30,85,150,2"), ESearchCase::CaseSensitive));

    // Rechargement : les statiques sont restaurees depuis la chaine.
    FRicocheyUserSettings::MusicVolume = 1.0f;
    FRicocheyUserSettings::SfxVolume = 1.0f;
    FRicocheyUserSettings::Sensitivity = 1.0f;
    FRicocheyUserSettings::LanguageIndex = 0;
    FRicocheyProgress Loaded;
    TestTrue(TEXT("La chaine avec SET se recharge"), Loaded.FromCompactString(Data));
    TestEqual(TEXT("Volume musique restaure"), FRicocheyUserSettings::MusicVolume, 0.30f, 0.005f);
    TestEqual(TEXT("Volume effets restaure"), FRicocheyUserSettings::SfxVolume, 0.85f, 0.005f);
    TestEqual(TEXT("Sensibilite restauree"), FRicocheyUserSettings::Sensitivity, 1.50f, 0.005f);
    TestEqual(TEXT("Langue restauree"), FRicocheyUserSettings::LanguageIndex, 2);
    TestEqual(TEXT("La progression accompagne bien les reglages"),
        Loaded.BestStageScore(ERicocheyRunMode::Episode1, 3), 111);
    TestEqual(TEXT("Reserialisation stable avec SET"), Loaded.ToCompactString(), Data);

    // Compatibilite : une sauvegarde historique a 6 segments (sans SET)
    // se charge toujours et ne touche pas aux reglages courants.
    const int32 SetStart = Data.Find(TEXT("|SET:"), ESearchCase::CaseSensitive);
    TestTrue(TEXT("Le segment SET est bien en fin de chaine"), SetStart != INDEX_NONE);
    const FString Legacy = Data.Left(SetStart);
    FRicocheyUserSettings::MusicVolume = 0.50f;
    FRicocheyUserSettings::SfxVolume = 0.60f;
    FRicocheyUserSettings::Sensitivity = 0.75f;
    FRicocheyUserSettings::LanguageIndex = 1;
    TestTrue(TEXT("La sauvegarde historique sans SET se recharge"), Loaded.FromCompactString(Legacy));
    TestEqual(TEXT("Musique intacte apres chargement historique"), FRicocheyUserSettings::MusicVolume, 0.50f, 0.005f);
    TestEqual(TEXT("Effets intacts apres chargement historique"), FRicocheyUserSettings::SfxVolume, 0.60f, 0.005f);
    TestEqual(TEXT("Sensibilite intacte apres chargement historique"), FRicocheyUserSettings::Sensitivity, 0.75f, 0.005f);
    TestEqual(TEXT("Langue intacte apres chargement historique"), FRicocheyUserSettings::LanguageIndex, 1);

    // Segment SET malformes : rejet complet, reglages et progression intacts.
    const FString BadCases[] = {
        Legacy + TEXT("|SET:30,85,150"),        // token manquant
        Legacy + TEXT("|SET:30,85,150,2,7"),    // token en trop
        Legacy + TEXT("|SET:30,85,150,x"),      // non numerique
        Legacy + TEXT("|SET:30,85,-150,2"),     // signe interdit
        Legacy + TEXT("|SETX:30,85,150,2"),     // prefixe inattendu
        Data + TEXT("|SET:30,85,150,2"),        // deux segments SET
    };
    for (const FString& BadCase : BadCases)
    {
        TestFalse(*FString::Printf(TEXT("Rejet du SET malforme : %s"), *BadCase.Right(28)),
            Loaded.FromCompactString(BadCase));
        TestEqual(TEXT("Reglage musique intact apres rejet"), FRicocheyUserSettings::MusicVolume, 0.50f, 0.005f);
        TestEqual(TEXT("Langue intacte apres rejet"), FRicocheyUserSettings::LanguageIndex, 1);
    }

    // Valeurs hors bornes : clampees, jamais fatales pour la progression.
    TestTrue(TEXT("Un SET hors bornes se charge quand meme"),
        Loaded.FromCompactString(Legacy + TEXT("|SET:400,500,999,9")));
    TestEqual(TEXT("Volume musique clampe a 100%"), FRicocheyUserSettings::MusicVolume, 1.0f, 0.005f);
    TestEqual(TEXT("Volume effets clampe a 100%"), FRicocheyUserSettings::SfxVolume, 1.0f, 0.005f);
    TestEqual(TEXT("Sensibilite clampee au maximum"),
        FRicocheyUserSettings::Sensitivity, FRicocheyProgress::SensitivityMax, 0.005f);
    TestEqual(TEXT("Langue clampee au dernier index"), FRicocheyUserSettings::LanguageIndex, 2);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyOptionsStringsTableTest,
    "Ricochey.Options.StringsTable",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyOptionsStringsTableTest::RunTest(const FString& Parameters)
{
    const FScopedUserSettings Guard;

    // Exhaustivite : aucune entree vide dans aucune des 3 langues.
    for (int32 Language = 0; Language < FRicocheyStrings::LanguageCount; ++Language)
    {
        for (int32 Index = 0; Index < static_cast<int32>(ERicocheyText::Count); ++Index)
        {
            const TCHAR* Value = FRicocheyStrings::Get(static_cast<ERicocheyText>(Index), Language);
            if (Value == nullptr || *Value == 0)
            {
                AddError(FString::Printf(
                    TEXT("Entree vide dans la table : texte %d, langue %d"), Index, Language));
            }
        }
    }

    // La langue active pilote bien Get() sans argument.
    FRicocheyUserSettings::LanguageIndex = 1;
    TestEqual(TEXT("Get() suit la langue active (EN)"),
        FString(FRicocheyStrings::Get(ERicocheyText::Play)),
        FString(FRicocheyStrings::Get(ERicocheyText::Play, 1)));
    FRicocheyUserSettings::LanguageIndex = 2;
    TestEqual(TEXT("Get() suit la langue active (ES)"),
        FString(FRicocheyStrings::Get(ERicocheyText::Play)),
        FString(FRicocheyStrings::Get(ERicocheyText::Play, 2)));
    // Une langue hors bornes retombe sur le FR sans planter.
    TestEqual(TEXT("Langue hors bornes clampee"),
        FString(FRicocheyStrings::Get(ERicocheyText::Play, -7)),
        FString(FRicocheyStrings::Get(ERicocheyText::Play, 0)));

    // Les libelles du carrousel de modes existent pour les 5 modes.
    const ERicocheyRunMode Modes[] = {ERicocheyRunMode::Episode1, ERicocheyRunMode::Episode2,
        ERicocheyRunMode::Episode3, ERicocheyRunMode::Infinite, ERicocheyRunMode::Daily};
    for (const ERicocheyRunMode Mode : Modes)
    {
        TestTrue(TEXT("Libelle de mode non vide"),
            FCString::Strlen(FRicocheyStrings::ModeLabel(Mode)) > 0);
        TestTrue(TEXT("Kicker de mode non vide"),
            FCString::Strlen(FRicocheyStrings::ModeKicker(Mode)) > 0);
    }

    // Les 3 traductions d'un meme texte traduit different bien (controle
    // anti copier-coller ; les libelles volontairement communs comme DEMO
    // ou FRANCAIS ne sont pas concernes).
    TestNotEqual(TEXT("FR et EN different sur REJOUER"),
        FString(FRicocheyStrings::Get(ERicocheyText::Retry, 0)),
        FString(FRicocheyStrings::Get(ERicocheyText::Retry, 1)));
    TestNotEqual(TEXT("FR et ES different sur REJOUER"),
        FString(FRicocheyStrings::Get(ERicocheyText::Retry, 0)),
        FString(FRicocheyStrings::Get(ERicocheyText::Retry, 2)));

    return true;
}

#endif
