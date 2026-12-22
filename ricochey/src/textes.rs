//! Textes du jeu dans ses trois langues, traduits de RicocheyStrings.cpp.
//!
//! Les clés gardent leurs noms d'origine, que les menus emploient tels quels.
//! Majuscules sans accent : la police d'origine n'en affichait aucun. Les clés
//! en `Format` contiennent les repères `{0}`, `{1}` et `{2}`, remplis par l'appelant.
use crate::modes::Mode;

pub const LANGUES: i32 = 3;

/// Une seule liste donne l'énumération et la table : leur ordre ne peut pas diverger.
macro_rules! textes {
    ($($cle:ident: $fr:literal, $en:literal, $es:literal;)*) => {
        #[repr(u8)]
        #[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
        pub enum Texte { $($cle),* }

        impl Texte {
            pub const TOUS: &'static [Self] = &[$(Self::$cle),*];
        }

        /// Français, anglais, espagnol.
        static TABLE: &[[&str; LANGUES as usize]] = &[$([$fr, $en, $es]),*];
    };
}

textes! {
    // Communs
    Play: "JOUER", "PLAY", "JUGAR";
    Soon: "BIENTOT", "SOON", "PRONTO";
    AvailableSoon: "DISPONIBLE BIENTOT", "AVAILABLE SOON", "DISPONIBLE PRONTO";
    Back: "RETOUR", "BACK", "VOLVER";
    Close: "FERMER", "CLOSE", "CERRAR";
    Menu: "MENU", "MENU", "MENU";
    Retry: "REJOUER", "REPLAY", "REINTENTAR";
    NewRecord: "NOUVEAU RECORD", "NEW RECORD", "NUEVO RECORD";
    RecordFormat: "RECORD {0}", "RECORD {0}", "RECORD {0}";

    // Ecran titre
    TitleStatsFormat:
        "EPISODE 1 · {0}/50  ·  INFINI {1}",
        "EPISODE 1 · {0}/50  ·  ENDLESS {1}",
        "EPISODIO 1 · {0}/50  ·  INFINITO {1}";
    ModeEpisode1: "EPISODE 1", "EPISODE 1", "EPISODIO 1";
    ModeEpisode2: "EPISODE 2", "EPISODE 2", "EPISODIO 2";
    ModeEpisode3: "EPISODE 3", "EPISODE 3", "EPISODIO 3";
    ModeInfinite: "INFINI", "ENDLESS", "INFINITO";
    ModeDaily: "DEFI DU JOUR", "DAILY CHALLENGE", "RETO DEL DIA";
    KickerEpisode1: "PACK FIXE · 1 / 3", "FIXED PACK · 1 / 3", "PACK FIJO · 1 / 3";
    KickerEpisode2: "PACK FIXE · 2 / 3", "FIXED PACK · 2 / 3", "PACK FIJO · 2 / 3";
    KickerEpisode3: "PACK FIXE · 3 / 3", "FIXED PACK · 3 / 3", "PACK FIJO · 3 / 3";
    KickerInfinite: "MODE PROCEDURAL", "PROCEDURAL MODE", "MODO PROCEDURAL";
    KickerDaily: "RUN QUOTIDIEN · 5 STAGES", "DAILY RUN · 5 STAGES", "RUN DIARIO · 5 NIVELES";
    DetailInPreparation:
        "50 STAGES · EN PREPARATION",
        "50 STAGES · IN PREPARATION",
        "50 NIVELES · EN PREPARACION";
    DetailInfiniteRecordFormat:
        "UN TUNNEL DIFFERENT A CHAQUE RUN · RECORD {0}",
        "A DIFFERENT TUNNEL EVERY RUN · RECORD {0}",
        "UN TUNEL DISTINTO EN CADA RUN · RECORD {0}";
    DetailInfinite:
        "UN TUNNEL DIFFERENT A CHAQUE RUN",
        "A DIFFERENT TUNNEL EVERY RUN",
        "UN TUNEL DISTINTO EN CADA RUN";
    DetailFullGameOnly:
        "DISPONIBLE DANS LE JEU COMPLET",
        "AVAILABLE IN THE FULL GAME",
        "DISPONIBLE EN EL JUEGO COMPLETO";
    DetailResumeFormat:
        "REPRISE AU STAGE {0} · PACK DE 50",
        "RESUME AT STAGE {0} · PACK OF 50",
        "RETOMA EN NIVEL {0} · PACK DE 50";
    DetailAimOpenings:
        "VISE LES OUVERTURES · PACK DE 50",
        "AIM FOR THE OPENINGS · PACK OF 50",
        "APUNTA A LAS ABERTURAS · PACK DE 50";
    FooterTutorial: "TUTO", "TUTORIAL", "TUTO";
    FooterMap: "CARTE", "MAP", "MAPA";
    FooterOptions: "OPTIONS", "OPTIONS", "OPCIONES";

    // HUD gameplay
    StageFormat: "STAGE {0}", "STAGE {0}", "NIVEL {0}";
    MultiplierFormat: "x2 · {0} s", "x2 · {0} s", "x2 · {0} s";
    Perfect: "PERFECT", "PERFECT", "PERFECTO";
    ChipGlue: "COLLE", "STICKY", "PEGA";
    ChipPierce: "PERCE", "PIERCE", "PERFORA";
    ChipFast: "RAPIDE", "FAST", "RAPIDO";
    ChipTwin: "2e RAQ", "2ND PAD", "2A PALA";
    Demo: "DEMO", "DEMO", "DEMO";
    DemoPressKey:
        "APPUYEZ SUR UNE TOUCHE POUR JOUER",
        "PRESS ANY KEY TO PLAY",
        "PULSA UNA TECLA PARA JUGAR";
    Quit: "QUIT", "QUIT", "SALIR";
    Pause: "PAUSE", "PAUSE", "PAUSA";
    Resume: "REPRENDRE", "RESUME", "REANUDAR";
    Boost: "BOOST", "BOOST", "BOOST";
    Advance: "AVANCE", "FORWARD", "AVANZA";

    // Fins de partie
    VictoryTitle: "ULTIMATE LIGHT", "ULTIMATE LIGHT", "ULTIMATE LIGHT";
    VictorySubtitle:
        "EPISODE TERMINE · 50 STAGES",
        "EPISODE COMPLETE · 50 STAGES",
        "EPISODIO COMPLETADO · 50 NIVELES";
    WellDone: "BRAVO", "WELL DONE", "BRAVO";
    GameOver: "GAME OVER", "GAME OVER", "GAME OVER";

    // Carte
    MapTitle: "CARTE · EPISODE 1", "MAP · EPISODE 1", "MAPA · EPISODIO 1";
    MapStatsFormat:
        "13 CHAPITRES  ·  50 STAGES  ·  {0} TERMINES",
        "13 CHAPTERS  ·  50 STAGES  ·  {0} CLEARED",
        "13 CAPITULOS  ·  50 NIVELES  ·  {0} COMPLETADOS";
    MapChapterFormat: "CH {0}", "CH {0}", "CAP {0}";
    MapFooterFormat:
        "CH {0}  ·  PROCHAIN S{1}  ·  RECORD {2}",
        "CH {0}  ·  NEXT S{1}  ·  RECORD {2}",
        "CAP {0}  ·  PROXIMO S{1}  ·  RECORD {2}";
    MapPlayFormat: "JOUER S{0}", "PLAY S{0}", "JUGAR S{0}";

    // Menu Options
    OptionsTitle: "OPTIONS", "OPTIONS", "OPCIONES";
    TabRestore: "RESTORE", "RESTORE", "RESTAURAR";
    TabStyle: "STYLE", "STYLE", "ESTILO";
    TabData: "DONNEES", "DATA", "DATOS";
    TabExit: "SORTIR", "EXIT", "SALIR";
    SoundOn: "SON OUI", "SOUND ON", "SONIDO SI";
    SoundOff: "SON NON", "SOUND OFF", "SONIDO NO";
    MusicOn: "MUSIQUE OUI", "MUSIC ON", "MUSICA SI";
    MusicOff: "MUSIQUE NON", "MUSIC OFF", "MUSICA NO";
    VibrationOn: "VIBRE OUI", "RUMBLE ON", "VIBRA SI";
    VibrationOff: "VIBRE NON", "RUMBLE OFF", "VIBRA NO";
    ColorStandardShort: "COULEURS", "COLORS", "COLORES";
    ColorAssistShort: "DALTONIEN", "COLORBLIND", "DALTONICO";
    ColorStandardLong: "COULEURS STANDARD", "STANDARD COLORS", "COLORES ESTANDAR";
    ColorAssistLong: "MODE DALTONIEN", "COLORBLIND MODE", "MODO DALTONICO";
    HudNormal: "HUD 100%", "HUD 100%", "HUD 100%";
    HudLarge: "HUD 124%", "HUD 124%", "HUD 124%";
    FxComfort: "FX CONFORT", "COMFORT FX", "FX CONFORT";
    FxNeon: "FX NEON", "NEON FX", "FX NEON";
    ControlsOneFingerShort: "1 DOIGT", "1 FINGER", "1 DEDO";
    ControlsNormalShort: "NORMAL", "NORMAL", "NORMAL";
    ControlsOneFingerLong: "CONTROLE 1 DOIGT", "1-FINGER CONTROLS", "CONTROL 1 DEDO";
    ControlsNormalLong: "CONTROLE NORMAL", "NORMAL CONTROLS", "CONTROL NORMAL";
    QualityFluid: "FLUIDE", "SMOOTH", "FLUIDO";
    QualityHigh: "QUALITE", "QUALITY", "CALIDAD";
    DifficultyCool: "COOL", "COOL", "COOL";
    DifficultyNormal: "NORMAL", "NORMAL", "NORMAL";
    DifficultyHard: "DUR", "HARD", "DURO";
    SliderMusic: "MUSIQUE", "MUSIC", "MUSICA";
    SliderSfx: "EFFETS", "SFX", "EFECTOS";
    SliderSensitivity: "SENSIBILITE", "SENSITIVITY", "SENSIBILIDAD";
    SensitivityHint: "CLAVIER · MANETTE", "KEYBOARD · GAMEPAD", "TECLADO · MANDO";
    TouchOneFingerHint:
        "GLISSE POUR VISER · MAINTIENS AVANCE OU BOOST",
        "DRAG TO AIM · HOLD FORWARD OR BOOST",
        "DESLIZA PARA APUNTAR · MANTEN AVANZA O BOOST";
    TouchGestureHint:
        "1 DOIGT VISE · 2 AVANCE · 3 BOOST",
        "1 FINGER AIMS · 2 ADVANCE · 3 BOOST",
        "1 DEDO APUNTA · 2 AVANZA · 3 BOOST";
    LanguageLabel: "LANGUE", "LANGUAGE", "IDIOMA";
    LanguageFrench: "FRANCAIS", "FRANCAIS", "FRANCAIS";
    LanguageEnglish: "ENGLISH", "ENGLISH", "ENGLISH";
    LanguageSpanish: "ESPANOL", "ESPANOL", "ESPANOL";

    // Panneau Style
    StyleTitle: "STYLE · 0 ECLATS", "STYLE · 0 SHARDS", "ESTILO · 0 ESQUIRLAS";
    StyleNextHint:
        "PROCHAIN CYAN · 0/150 · ECLATS GAGNES EN JOUANT",
        "NEXT CYAN · 0/150 · SHARDS EARNED BY PLAYING",
        "PROXIMO CIAN · 0/150 · ESQUIRLAS GANADAS JUGANDO";
    StyleBall: "BILLE", "BALL", "BOLA";
    StylePaddle: "RAQUETTE", "PADDLE", "PALA";
    BallSteel: "ACIER", "STEEL", "ACERO";
    BallGold: "OR", "GOLD", "ORO";
    BallWood: "BOIS", "WOOD", "MADERA";
    BallGlass: "VERRE", "GLASS", "VIDRIO";
    BallPlasma: "PLASMA", "PLASMA", "PLASMA";
    PaddleWhite: "BLANC", "WHITE", "BLANCO";
    PaddleCyan: "CYAN", "CYAN", "CIAN";
    PaddleAmber: "AMBRE", "AMBER", "AMBAR";
    PaddleWood: "BOIS", "WOOD", "MADERA";
    PaddleGreen: "VERT", "GREEN", "VERDE";
    StyleEquipped: "EQUIPE", "EQUIPPED", "EQUIPADO";
    StyleOwned: "ACQUIS", "OWNED", "ADQUIRIDO";
    StylePriceFormat: "{0} E", "{0} E", "{0} E";

    // Panneau Donnees locales
    DataTitle: "DONNEES LOCALES", "LOCAL DATA", "DATOS LOCALES";
    DataSubtitle:
        "DESACTIVEES PAR DEFAUT · AUCUN ENVOI",
        "OFF BY DEFAULT · NOTHING SENT",
        "DESACTIVADO POR DEFECTO · SIN ENVIOS";
    DataCount: "0 / 256 RESUMES", "0 / 256 SUMMARIES", "0 / 256 RESUMENES";
    DataMeasuresOn: "MESURES OUI", "METRICS ON", "MEDIDAS SI";
    DataMeasuresOff: "MESURES NON", "METRICS OFF", "MEDIDAS NO";
    DataCopied: "COPIE OK", "COPIED OK", "COPIA OK";
    DataCopyJson: "COPIER JSON", "COPY JSON", "COPIAR JSON";
    DataConfirm: "CONFIRMER", "CONFIRM", "CONFIRMAR";
    DataClear: "EFFACER", "CLEAR", "BORRAR";

    // Sous-couche titre de l'ecran Options (portrait)
    UnderlayProgressFormat:
        "{0} / 50 TERMINES · PACK DE 50",
        "{0} / 50 CLEARED · PACK OF 50",
        "{0} / 50 COMPLETADOS · PACK DE 50";
    UnderlayHint:
        "VISE · AVANCE · RICOCHET",
        "AIM · ADVANCE · RICOCHET",
        "APUNTA · AVANZA · REBOTA";
    UnderlayEpisodeFormat: "EPISODE 1 · {0}/50", "EPISODE 1 · {0}/50", "EPISODIO 1 · {0}/50";
}

impl Texte {
    /// Un numéro trop grand désigne le dernier texte, comme dans l'original.
    pub fn depuis_numero(numero: u8) -> Self {
        Self::TOUS[usize::from(numero).min(Self::TOUS.len() - 1)]
    }
}

/// 0 = français, 1 = anglais, 2 = espagnol. Un autre indice est ramené au plus proche.
pub fn texte(cle: Texte, langue: i32) -> &'static str {
    TABLE[cle as usize][langue.clamp(0, LANGUES - 1) as usize]
}

/// Nom traduit d'un mode. Les règles et les couleurs restent dans le catalogue.
pub fn nom_mode(mode: Mode, langue: i32) -> &'static str {
    let cle = match mode {
        Mode::EPISODE_2 => Texte::ModeEpisode2,
        Mode::EPISODE_3 => Texte::ModeEpisode3,
        Mode::INFINI => Texte::ModeInfinite,
        Mode::DEFI => Texte::ModeDaily,
        _ => Texte::ModeEpisode1,
    };
    texte(cle, langue)
}

/// Surtitre traduit d'un mode.
pub fn genre_mode(mode: Mode, langue: i32) -> &'static str {
    let cle = match mode {
        Mode::EPISODE_2 => Texte::KickerEpisode2,
        Mode::EPISODE_3 => Texte::KickerEpisode3,
        Mode::INFINI => Texte::KickerInfinite,
        Mode::DEFI => Texte::KickerDaily,
        _ => Texte::KickerEpisode1,
    };
    texte(cle, langue)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn table_complete_et_sans_accent() {
        assert_eq!(TABLE.len(), Texte::TOUS.len());
        for (i, ligne) in TABLE.iter().enumerate() {
            assert_eq!(Texte::TOUS[i] as usize, i);
            for t in ligne {
                assert!(
                    !t.is_empty() && t.chars().all(|c| c.is_ascii() || c == '·'),
                    "{t}"
                );
            }
        }
    }

    #[test]
    fn langue_hors_bornes() {
        assert_eq!(texte(Texte::Play, i32::MIN), "JOUER");
        assert_eq!(texte(Texte::Play, 1), "PLAY");
        assert_eq!(texte(Texte::Play, i32::MAX), "JUGAR");
        assert_eq!(Texte::depuis_numero(255), Texte::UnderlayEpisodeFormat);
    }

    #[test]
    fn mode_inconnu() {
        assert_eq!(nom_mode(Mode(9), 2), "EPISODIO 1");
        assert_eq!(genre_mode(Mode::DEFI, 1), "DAILY RUN · 5 STAGES");
    }
}
