#include "RicocheyStrings.h"

#include "RicocheyUserSettings.h"

namespace
{
struct FRicocheyTextRow
{
    const TCHAR* Fr;
    const TCHAR* En;
    const TCHAR* Es;
};

// L'ordre des lignes DOIT suivre exactement l'ordre de ERicocheyText.
// Les chaines FR reprennent l'existant a l'identique ; EN/ES traduites
// en majuscules sans accent (surete police, voir RicocheyStrings.h).
const FRicocheyTextRow GRicocheyTexts[] = {
    // Communs
    {TEXT("JOUER"), TEXT("PLAY"), TEXT("JUGAR")},                                                    // Play
    {TEXT("BIENTOT"), TEXT("SOON"), TEXT("PRONTO")},                                                 // Soon
    {TEXT("DISPONIBLE BIENTOT"), TEXT("AVAILABLE SOON"), TEXT("DISPONIBLE PRONTO")},                 // AvailableSoon
    {TEXT("RETOUR"), TEXT("BACK"), TEXT("VOLVER")},                                                  // Back
    {TEXT("FERMER"), TEXT("CLOSE"), TEXT("CERRAR")},                                                 // Close
    {TEXT("MENU"), TEXT("MENU"), TEXT("MENU")},                                                      // Menu
    {TEXT("REJOUER"), TEXT("REPLAY"), TEXT("REINTENTAR")},                                           // Retry
    {TEXT("NOUVEAU RECORD"), TEXT("NEW RECORD"), TEXT("NUEVO RECORD")},                              // NewRecord
    {TEXT("RECORD {0}"), TEXT("RECORD {0}"), TEXT("RECORD {0}")},                                    // RecordFormat

    // Ecran titre
    {TEXT("EPISODE 1 · {0}/50  ·  INFINI {1}"),
        TEXT("EPISODE 1 · {0}/50  ·  ENDLESS {1}"),
        TEXT("EPISODIO 1 · {0}/50  ·  INFINITO {1}")},                                     // TitleStatsFormat
    {TEXT("EPISODE 1"), TEXT("EPISODE 1"), TEXT("EPISODIO 1")},                                      // ModeEpisode1
    {TEXT("EPISODE 2"), TEXT("EPISODE 2"), TEXT("EPISODIO 2")},                                      // ModeEpisode2
    {TEXT("EPISODE 3"), TEXT("EPISODE 3"), TEXT("EPISODIO 3")},                                      // ModeEpisode3
    {TEXT("INFINI"), TEXT("ENDLESS"), TEXT("INFINITO")},                                             // ModeInfinite
    {TEXT("DEFI DU JOUR"), TEXT("DAILY CHALLENGE"), TEXT("RETO DEL DIA")},                           // ModeDaily
    {TEXT("PACK FIXE · 1 / 3"), TEXT("FIXED PACK · 1 / 3"), TEXT("PACK FIJO · 1 / 3")}, // KickerEpisode1
    {TEXT("PACK FIXE · 2 / 3"), TEXT("FIXED PACK · 2 / 3"), TEXT("PACK FIJO · 2 / 3")}, // KickerEpisode2
    {TEXT("PACK FIXE · 3 / 3"), TEXT("FIXED PACK · 3 / 3"), TEXT("PACK FIJO · 3 / 3")}, // KickerEpisode3
    {TEXT("MODE PROCEDURAL"), TEXT("PROCEDURAL MODE"), TEXT("MODO PROCEDURAL")},                     // KickerInfinite
    {TEXT("RUN QUOTIDIEN · 5 STAGES"), TEXT("DAILY RUN · 5 STAGES"),
        TEXT("RUN DIARIO · 5 NIVELES")},                                                        // KickerDaily
    {TEXT("50 STAGES · EN PREPARATION"), TEXT("50 STAGES · IN PREPARATION"),
        TEXT("50 NIVELES · EN PREPARACION")},                                                   // DetailInPreparation
    {TEXT("UN TUNNEL DIFFERENT A CHAQUE RUN · RECORD {0}"),
        TEXT("A DIFFERENT TUNNEL EVERY RUN · RECORD {0}"),
        TEXT("UN TUNEL DISTINTO EN CADA RUN · RECORD {0}")},                                    // DetailInfiniteRecordFormat
    {TEXT("UN TUNNEL DIFFERENT A CHAQUE RUN"), TEXT("A DIFFERENT TUNNEL EVERY RUN"),
        TEXT("UN TUNEL DISTINTO EN CADA RUN")},                                                      // DetailInfinite
    {TEXT("DISPONIBLE DANS LE JEU COMPLET"), TEXT("AVAILABLE IN THE FULL GAME"),
        TEXT("DISPONIBLE EN EL JUEGO COMPLETO")},                                                    // DetailFullGameOnly
    {TEXT("REPRISE AU STAGE {0} · PACK DE 50"), TEXT("RESUME AT STAGE {0} · PACK OF 50"),
        TEXT("RETOMA EN NIVEL {0} · PACK DE 50")},                                              // DetailResumeFormat
    {TEXT("VISE LES OUVERTURES · PACK DE 50"), TEXT("AIM FOR THE OPENINGS · PACK OF 50"),
        TEXT("APUNTA A LAS ABERTURAS · PACK DE 50")},                                           // DetailAimOpenings
    {TEXT("TUTO"), TEXT("TUTORIAL"), TEXT("TUTO")},                                                  // FooterTutorial
    {TEXT("CARTE"), TEXT("MAP"), TEXT("MAPA")},                                                      // FooterMap
    {TEXT("OPTIONS"), TEXT("OPTIONS"), TEXT("OPCIONES")},                                            // FooterOptions

    // HUD gameplay
    {TEXT("STAGE {0}"), TEXT("STAGE {0}"), TEXT("NIVEL {0}")},                                       // StageFormat
    {TEXT("x2 · {0} s"), TEXT("x2 · {0} s"), TEXT("x2 · {0} s")},                     // MultiplierFormat
    {TEXT("PERFECT"), TEXT("PERFECT"), TEXT("PERFECTO")},                                            // Perfect
    {TEXT("COLLE"), TEXT("STICKY"), TEXT("PEGA")},                                                   // ChipGlue
    {TEXT("PERCE"), TEXT("PIERCE"), TEXT("PERFORA")},                                                // ChipPierce
    {TEXT("RAPIDE"), TEXT("FAST"), TEXT("RAPIDO")},                                                  // ChipFast
    {TEXT("2e RAQ"), TEXT("2ND PAD"), TEXT("2A PALA")},                                              // ChipTwin
    {TEXT("DEMO"), TEXT("DEMO"), TEXT("DEMO")},                                                      // Demo
    {TEXT("APPUYEZ SUR UNE TOUCHE POUR JOUER"), TEXT("PRESS ANY KEY TO PLAY"),
        TEXT("PULSA UNA TECLA PARA JUGAR")},                                                         // DemoPressKey
    {TEXT("QUIT"), TEXT("QUIT"), TEXT("SALIR")},                                                     // Quit
    {TEXT("PAUSE"), TEXT("PAUSE"), TEXT("PAUSA")},                                                   // Pause
    {TEXT("REPRENDRE"), TEXT("RESUME"), TEXT("REANUDAR")},                                           // Resume
    {TEXT("BOOST"), TEXT("BOOST"), TEXT("BOOST")},                                                   // Boost
    {TEXT("AVANCE"), TEXT("FORWARD"), TEXT("AVANZA")},                                               // Advance

    // Fins de partie
    {TEXT("ULTIMATE LIGHT"), TEXT("ULTIMATE LIGHT"), TEXT("ULTIMATE LIGHT")},                        // VictoryTitle
    {TEXT("EPISODE TERMINE · 50 STAGES"), TEXT("EPISODE COMPLETE · 50 STAGES"),
        TEXT("EPISODIO COMPLETADO · 50 NIVELES")},                                              // VictorySubtitle
    {TEXT("BRAVO"), TEXT("WELL DONE"), TEXT("BRAVO")},                                               // WellDone
    {TEXT("GAME OVER"), TEXT("GAME OVER"), TEXT("GAME OVER")},                                       // GameOver

    // Carte
    {TEXT("CARTE · EPISODE 1"), TEXT("MAP · EPISODE 1"), TEXT("MAPA · EPISODIO 1")},  // MapTitle
    {TEXT("13 CHAPITRES  ·  50 STAGES  ·  {0} TERMINES"),
        TEXT("13 CHAPTERS  ·  50 STAGES  ·  {0} CLEARED"),
        TEXT("13 CAPITULOS  ·  50 NIVELES  ·  {0} COMPLETADOS")},                          // MapStatsFormat
    {TEXT("CH {0}"), TEXT("CH {0}"), TEXT("CAP {0}")},                                               // MapChapterFormat
    {TEXT("CH {0}  ·  PROCHAIN S{1}  ·  RECORD {2}"),
        TEXT("CH {0}  ·  NEXT S{1}  ·  RECORD {2}"),
        TEXT("CAP {0}  ·  PROXIMO S{1}  ·  RECORD {2}")},                                  // MapFooterFormat
    {TEXT("JOUER S{0}"), TEXT("PLAY S{0}"), TEXT("JUGAR S{0}")},                                     // MapPlayFormat

    // Menu Options
    {TEXT("OPTIONS"), TEXT("OPTIONS"), TEXT("OPCIONES")},                                            // OptionsTitle
    {TEXT("RESTORE"), TEXT("RESTORE"), TEXT("RESTAURAR")},                                           // TabRestore
    {TEXT("STYLE"), TEXT("STYLE"), TEXT("ESTILO")},                                                  // TabStyle
    {TEXT("DONNEES"), TEXT("DATA"), TEXT("DATOS")},                                                  // TabData
    {TEXT("SORTIR"), TEXT("EXIT"), TEXT("SALIR")},                                                   // TabExit
    {TEXT("SON OUI"), TEXT("SOUND ON"), TEXT("SONIDO SI")},                                          // SoundOn
    {TEXT("SON NON"), TEXT("SOUND OFF"), TEXT("SONIDO NO")},                                         // SoundOff
    {TEXT("MUSIQUE OUI"), TEXT("MUSIC ON"), TEXT("MUSICA SI")},                                      // MusicOn
    {TEXT("MUSIQUE NON"), TEXT("MUSIC OFF"), TEXT("MUSICA NO")},                                     // MusicOff
    {TEXT("VIBRE OUI"), TEXT("RUMBLE ON"), TEXT("VIBRA SI")},                                        // VibrationOn
    {TEXT("VIBRE NON"), TEXT("RUMBLE OFF"), TEXT("VIBRA NO")},                                       // VibrationOff
    {TEXT("COULEURS"), TEXT("COLORS"), TEXT("COLORES")},                                             // ColorStandardShort
    {TEXT("DALTONIEN"), TEXT("COLORBLIND"), TEXT("DALTONICO")},                                      // ColorAssistShort
    {TEXT("COULEURS STANDARD"), TEXT("STANDARD COLORS"), TEXT("COLORES ESTANDAR")},                  // ColorStandardLong
    {TEXT("MODE DALTONIEN"), TEXT("COLORBLIND MODE"), TEXT("MODO DALTONICO")},                       // ColorAssistLong
    {TEXT("HUD 100%"), TEXT("HUD 100%"), TEXT("HUD 100%")},                                          // HudNormal
    {TEXT("HUD 124%"), TEXT("HUD 124%"), TEXT("HUD 124%")},                                          // HudLarge
    {TEXT("FX CONFORT"), TEXT("COMFORT FX"), TEXT("FX CONFORT")},                                    // FxComfort
    {TEXT("FX NEON"), TEXT("NEON FX"), TEXT("FX NEON")},                                             // FxNeon
    {TEXT("1 DOIGT"), TEXT("1 FINGER"), TEXT("1 DEDO")},                                             // ControlsOneFingerShort
    {TEXT("NORMAL"), TEXT("NORMAL"), TEXT("NORMAL")},                                                // ControlsNormalShort
    {TEXT("CONTROLE 1 DOIGT"), TEXT("1-FINGER CONTROLS"), TEXT("CONTROL 1 DEDO")},                   // ControlsOneFingerLong
    {TEXT("CONTROLE NORMAL"), TEXT("NORMAL CONTROLS"), TEXT("CONTROL NORMAL")},                      // ControlsNormalLong
    {TEXT("FLUIDE"), TEXT("SMOOTH"), TEXT("FLUIDO")},                                                // QualityFluid
    {TEXT("QUALITE"), TEXT("QUALITY"), TEXT("CALIDAD")},                                             // QualityHigh
    {TEXT("COOL"), TEXT("COOL"), TEXT("COOL")},                                                      // DifficultyCool
    {TEXT("NORMAL"), TEXT("NORMAL"), TEXT("NORMAL")},                                                // DifficultyNormal
    {TEXT("DUR"), TEXT("HARD"), TEXT("DURO")},                                                       // DifficultyHard
    {TEXT("MUSIQUE"), TEXT("MUSIC"), TEXT("MUSICA")},                                                // SliderMusic
    {TEXT("EFFETS"), TEXT("SFX"), TEXT("EFECTOS")},                                                  // SliderSfx
    {TEXT("SENSIBILITE"), TEXT("SENSITIVITY"), TEXT("SENSIBILIDAD")},                                // SliderSensitivity
    {TEXT("CLAVIER · MANETTE"), TEXT("KEYBOARD · GAMEPAD"), TEXT("TECLADO · MANDO")}, // SensitivityHint
    {TEXT("GLISSE POUR VISER · MAINTIENS AVANCE OU BOOST"),
        TEXT("DRAG TO AIM · HOLD FORWARD OR BOOST"),
        TEXT("DESLIZA PARA APUNTAR · MANTEN AVANZA O BOOST")},                         // TouchOneFingerHint
    {TEXT("1 DOIGT VISE · 2 AVANCE · 3 BOOST"), TEXT("1 FINGER AIMS · 2 ADVANCE · 3 BOOST"),
        TEXT("1 DEDO APUNTA · 2 AVANZA · 3 BOOST")},                                    // TouchGestureHint
    {TEXT("LANGUE"), TEXT("LANGUAGE"), TEXT("IDIOMA")},                                              // LanguageLabel
    {TEXT("FRANCAIS"), TEXT("FRANCAIS"), TEXT("FRANCAIS")},                                          // LanguageFrench
    {TEXT("ENGLISH"), TEXT("ENGLISH"), TEXT("ENGLISH")},                                             // LanguageEnglish
    {TEXT("ESPANOL"), TEXT("ESPANOL"), TEXT("ESPANOL")},                                             // LanguageSpanish

    // Panneau Style
    {TEXT("STYLE · 0 ECLATS"), TEXT("STYLE · 0 SHARDS"), TEXT("ESTILO · 0 ESQUIRLAS")}, // StyleTitle
    {TEXT("PROCHAIN CYAN · 0/150 · ECLATS GAGNES EN JOUANT"),
        TEXT("NEXT CYAN · 0/150 · SHARDS EARNED BY PLAYING"),
        TEXT("PROXIMO CIAN · 0/150 · ESQUIRLAS GANADAS JUGANDO")},                         // StyleNextHint
    {TEXT("BILLE"), TEXT("BALL"), TEXT("BOLA")},                                                     // StyleBall
    {TEXT("RAQUETTE"), TEXT("PADDLE"), TEXT("PALA")},                                                // StylePaddle
    {TEXT("ACIER"), TEXT("STEEL"), TEXT("ACERO")},                                                   // BallSteel
    {TEXT("OR"), TEXT("GOLD"), TEXT("ORO")},                                                         // BallGold
    {TEXT("BOIS"), TEXT("WOOD"), TEXT("MADERA")},                                                    // BallWood
    {TEXT("VERRE"), TEXT("GLASS"), TEXT("VIDRIO")},                                                  // BallGlass
    {TEXT("PLASMA"), TEXT("PLASMA"), TEXT("PLASMA")},                                                // BallPlasma
    {TEXT("BLANC"), TEXT("WHITE"), TEXT("BLANCO")},                                                  // PaddleWhite
    {TEXT("CYAN"), TEXT("CYAN"), TEXT("CIAN")},                                                      // PaddleCyan
    {TEXT("AMBRE"), TEXT("AMBER"), TEXT("AMBAR")},                                                   // PaddleAmber
    {TEXT("BOIS"), TEXT("WOOD"), TEXT("MADERA")},                                                    // PaddleWood
    {TEXT("VERT"), TEXT("GREEN"), TEXT("VERDE")},                                                    // PaddleGreen
    {TEXT("EQUIPE"), TEXT("EQUIPPED"), TEXT("EQUIPADO")},                                            // StyleEquipped
    {TEXT("ACQUIS"), TEXT("OWNED"), TEXT("ADQUIRIDO")},                                              // StyleOwned
    {TEXT("{0} E"), TEXT("{0} E"), TEXT("{0} E")},                                                   // StylePriceFormat

    // Panneau Donnees locales
    {TEXT("DONNEES LOCALES"), TEXT("LOCAL DATA"), TEXT("DATOS LOCALES")},                            // DataTitle
    {TEXT("DESACTIVEES PAR DEFAUT · AUCUN ENVOI"), TEXT("OFF BY DEFAULT · NOTHING SENT"),
        TEXT("DESACTIVADO POR DEFECTO · SIN ENVIOS")},                                          // DataSubtitle
    {TEXT("0 / 256 RESUMES"), TEXT("0 / 256 SUMMARIES"), TEXT("0 / 256 RESUMENES")},                 // DataCount
    {TEXT("MESURES OUI"), TEXT("METRICS ON"), TEXT("MEDIDAS SI")},                                   // DataMeasuresOn
    {TEXT("MESURES NON"), TEXT("METRICS OFF"), TEXT("MEDIDAS NO")},                                  // DataMeasuresOff
    {TEXT("COPIE OK"), TEXT("COPIED OK"), TEXT("COPIA OK")},                                         // DataCopied
    {TEXT("COPIER JSON"), TEXT("COPY JSON"), TEXT("COPIAR JSON")},                                   // DataCopyJson
    {TEXT("CONFIRMER"), TEXT("CONFIRM"), TEXT("CONFIRMAR")},                                         // DataConfirm
    {TEXT("EFFACER"), TEXT("CLEAR"), TEXT("BORRAR")},                                                // DataClear

    // Sous-couche titre de l'ecran Options (portrait)
    {TEXT("{0} / 50 TERMINES · PACK DE 50"), TEXT("{0} / 50 CLEARED · PACK OF 50"),
        TEXT("{0} / 50 COMPLETADOS · PACK DE 50")},                                             // UnderlayProgressFormat
    {TEXT("VISE · AVANCE · RICOCHET"), TEXT("AIM · ADVANCE · RICOCHET"),
        TEXT("APUNTA · AVANZA · REBOTA")},                                                 // UnderlayHint
    {TEXT("EPISODE 1 · {0}/50"), TEXT("EPISODE 1 · {0}/50"),
        TEXT("EPISODIO 1 · {0}/50")},                                                           // UnderlayEpisodeFormat
};

static_assert(static_cast<int32>(UE_ARRAY_COUNT(GRicocheyTexts)) == static_cast<int32>(ERicocheyText::Count),
    "La table 3 langues doit couvrir exactement ERicocheyText::Count entrees");
}

const TCHAR* FRicocheyStrings::Get(const ERicocheyText Text)
{
    return Get(Text, FRicocheyUserSettings::LanguageIndex);
}

const TCHAR* FRicocheyStrings::Get(const ERicocheyText Text, const int32 LanguageIndex)
{
    const int32 SafeText = FMath::Clamp(
        static_cast<int32>(Text), 0, static_cast<int32>(ERicocheyText::Count) - 1);
    const FRicocheyTextRow& Row = GRicocheyTexts[SafeText];
    switch (FMath::Clamp(LanguageIndex, 0, LanguageCount - 1))
    {
    case 1: return Row.En;
    case 2: return Row.Es;
    default: return Row.Fr;
    }
}

const TCHAR* FRicocheyStrings::ModeLabel(const ERicocheyRunMode Mode)
{
    switch (Mode)
    {
    case ERicocheyRunMode::Episode2: return Get(ERicocheyText::ModeEpisode2);
    case ERicocheyRunMode::Episode3: return Get(ERicocheyText::ModeEpisode3);
    case ERicocheyRunMode::Infinite: return Get(ERicocheyText::ModeInfinite);
    case ERicocheyRunMode::Daily: return Get(ERicocheyText::ModeDaily);
    case ERicocheyRunMode::Episode1:
    default: return Get(ERicocheyText::ModeEpisode1);
    }
}

const TCHAR* FRicocheyStrings::ModeKicker(const ERicocheyRunMode Mode)
{
    switch (Mode)
    {
    case ERicocheyRunMode::Episode2: return Get(ERicocheyText::KickerEpisode2);
    case ERicocheyRunMode::Episode3: return Get(ERicocheyText::KickerEpisode3);
    case ERicocheyRunMode::Infinite: return Get(ERicocheyText::KickerInfinite);
    case ERicocheyRunMode::Daily: return Get(ERicocheyText::KickerDaily);
    case ERicocheyRunMode::Episode1:
    default: return Get(ERicocheyText::KickerEpisode1);
    }
}
