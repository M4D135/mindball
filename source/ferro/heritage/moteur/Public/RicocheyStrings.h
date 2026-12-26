#pragma once

#include "CoreMinimal.h"
#include "RicocheyModeCatalog.h"

// Table centralisee des chaines UI joueur en 3 langues (FR / EN / ES),
// pilotee par FRicocheyUserSettings::LanguageIndex (0 = FR, 1 = EN, 2 = ES).
// Perimetre : menus, options, HUD, chips, game over, victoire, demo, carte.
// Les logs, la telemetrie et les outils dev (editeur/admin) restent en dur.
// Convention : MAJUSCULES SANS ACCENT (la police par defaut n'affiche aucun
// accent dans le jeu existant, on garde cette surete dans les 3 langues).
// Les entrees suffixees "Format" utilisent les placeholders {0}/{1}/{2} de
// FString::Format (FString::Printf refuse un format non litteral).
enum class ERicocheyText : uint8
{
    // Communs
    Play,
    Soon,
    AvailableSoon,
    Back,
    Close,
    Menu,
    Retry,
    NewRecord,
    RecordFormat,

    // Ecran titre
    TitleStatsFormat,
    ModeEpisode1,
    ModeEpisode2,
    ModeEpisode3,
    ModeInfinite,
    ModeDaily,
    KickerEpisode1,
    KickerEpisode2,
    KickerEpisode3,
    KickerInfinite,
    KickerDaily,
    DetailInPreparation,
    DetailInfiniteRecordFormat,
    DetailInfinite,
    DetailFullGameOnly,
    DetailResumeFormat,
    DetailAimOpenings,
    FooterTutorial,
    FooterMap,
    FooterOptions,

    // HUD gameplay
    StageFormat,
    MultiplierFormat,
    Perfect,
    ChipGlue,
    ChipPierce,
    ChipFast,
    ChipTwin,
    Demo,
    DemoPressKey,
    Quit,
    Pause,
    Resume,
    Boost,
    Advance,

    // Fins de partie
    VictoryTitle,
    VictorySubtitle,
    WellDone,
    GameOver,

    // Carte
    MapTitle,
    MapStatsFormat,
    MapChapterFormat,
    MapFooterFormat,
    MapPlayFormat,

    // Menu Options
    OptionsTitle,
    TabRestore,
    TabStyle,
    TabData,
    TabExit,
    SoundOn,
    SoundOff,
    MusicOn,
    MusicOff,
    VibrationOn,
    VibrationOff,
    ColorStandardShort,
    ColorAssistShort,
    ColorStandardLong,
    ColorAssistLong,
    HudNormal,
    HudLarge,
    FxComfort,
    FxNeon,
    ControlsOneFingerShort,
    ControlsNormalShort,
    ControlsOneFingerLong,
    ControlsNormalLong,
    QualityFluid,
    QualityHigh,
    DifficultyCool,
    DifficultyNormal,
    DifficultyHard,
    SliderMusic,
    SliderSfx,
    SliderSensitivity,
    SensitivityHint,
    TouchOneFingerHint,
    TouchGestureHint,
    LanguageLabel,
    LanguageFrench,
    LanguageEnglish,
    LanguageSpanish,

    // Panneau Style
    StyleTitle,
    StyleNextHint,
    StyleBall,
    StylePaddle,
    BallSteel,
    BallGold,
    BallWood,
    BallGlass,
    BallPlasma,
    PaddleWhite,
    PaddleCyan,
    PaddleAmber,
    PaddleWood,
    PaddleGreen,
    StyleEquipped,
    StyleOwned,
    StylePriceFormat,

    // Panneau Donnees locales
    DataTitle,
    DataSubtitle,
    DataCount,
    DataMeasuresOn,
    DataMeasuresOff,
    DataCopied,
    DataCopyJson,
    DataConfirm,
    DataClear,

    // Sous-couche titre de l'ecran Options (portrait)
    UnderlayProgressFormat,
    UnderlayHint,
    UnderlayEpisodeFormat,

    Count
};

struct RICOCHEY_API FRicocheyStrings
{
    static constexpr int32 LanguageCount = 3; // 0 = FR, 1 = EN, 2 = ES

    // Chaine dans la langue active (FRicocheyUserSettings::LanguageIndex,
    // clampee dans [0, LanguageCount-1]). Jamais nullptr.
    static const TCHAR* Get(ERicocheyText Text);

    // Acces avec langue explicite : pour les tests d'exhaustivite.
    static const TCHAR* Get(ERicocheyText Text, int32 LanguageIndex);

    // Libelles traduits du catalogue de modes (le catalogue lui-meme reste
    // la source des couleurs/regles ; seuls les textes affiches passent ici).
    static const TCHAR* ModeLabel(ERicocheyRunMode Mode);
    static const TCHAR* ModeKicker(ERicocheyRunMode Mode);
};
