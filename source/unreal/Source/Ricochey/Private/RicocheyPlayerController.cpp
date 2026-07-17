#include "RicocheyPlayerController.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProperties.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "RHI.h"
#include "RenderCore.h"
#include "ShaderCompiler.h"
#include "RicocheyPerformanceProfile.h"
#include "RicocheyUserSettings.h"
#include "TimerManager.h"
#include "UI/RicocheyMenuWidget.h"
#include "UnrealClient.h"
#include "Widgets/SWeakWidget.h"

namespace
{
#if !UE_BUILD_SHIPPING
constexpr const TCHAR* AdminCodeHash = TEXT("9ab4572156bc032ee44cf6bc84377eb3357c028582eb009c8bfc56b59138f1aa");
#endif
constexpr const TCHAR* OptionsSection = TEXT("Ricochey.Options");
}

ARicocheyPlayerController::ARicocheyPlayerController()
{
    PrimaryActorTick.bCanEverTick = true;
    bEnableClickEvents = true;
    bEnableTouchEvents = true;
    bEnableMouseOverEvents = true;
}

void ARicocheyPlayerController::BeginPlay()
{
    Super::BeginPlay();
    LoadOptions();
    Progress.Load();
    if (GetPawn() == nullptr && GetWorld() != nullptr)
    {
        FActorSpawnParameters SpawnParameters;
        SpawnParameters.Owner = this;
        if (ARicocheyTunnelPawn* Tunnel = GetWorld()->SpawnActor<ARicocheyTunnelPawn>(
                ARicocheyTunnelPawn::StaticClass(), FTransform::Identity, SpawnParameters))
        {
            Possess(Tunnel);
        }
    }
    ApplyOptionsToRuntime();

    if (IsLocalController() && GEngine != nullptr && GEngine->GameViewport != nullptr)
    {
        SAssignNew(MenuWidget, SRicocheyMenuWidget).PlayerController(this);
        GEngine->GameViewport->AddViewportWidgetContent(MenuWidget.ToSharedRef(), 100);
    }
    Screen = ERicocheyScreen::Title;
    ApplyScreenInputMode();

#if !UE_BUILD_SHIPPING
    // Harnais de performance reproductible : joue la boucle reelle (pilote
    // honnete + god mode pour ne jamais interrompre la fenetre de mesure)
    // avec un vrai RHI, echantillonne le frametime CPU/GPU/render/game et la
    // VRAM, derive 1% low / stabilite, ecrit un rapport puis sort. NON Shipping.
    if (FParse::Param(FCommandLine::Get(), TEXT("RicocheyBench")))
    {
        int32 BenchStage = 1;
        FParse::Value(FCommandLine::Get(), TEXT("RicocheyBenchStage="), BenchStage);
        BenchPendingStage = FMath::Clamp(BenchStage, 1, 50) - 1;
        BenchWindowSeconds = 60.0f;
        FParse::Value(FCommandLine::Get(), TEXT("RicocheyBenchSeconds="), BenchWindowSeconds);
        BenchWindowSeconds = FMath::Clamp(BenchWindowSeconds, 10.0f, 1800.0f);
        BenchWarmupSeconds = 5.0f;
        FParse::Value(FCommandLine::Get(), TEXT("RicocheyBenchWarmup="), BenchWarmupSeconds);
        BenchWarmupSeconds = FMath::Clamp(BenchWarmupSeconds, 0.0f, 120.0f);
        // Le run ne doit jamais s'arreter pendant la mesure : vies infinies,
        // AUCUNE triche de traversee (le pilote reste honnete).
        bGodMode = true;
        bBenchPending = true;
        UE_LOG(LogTemp, Display,
            TEXT("Ricochey bench: stage %d, warmup %.0f s, fenetre %.0f s (armement differe)"),
            BenchStage, BenchWarmupSeconds, BenchWindowSeconds);
        return;
    }
    // Pilote automatique de QA : joue reellement la boucle complete en
    // NullRHI (portes, obstacles, aimants, timer) et sort un resume chiffre.
    if (FParse::Param(FCommandLine::Get(), TEXT("RicocheyAutoPilot")))
    {
        int32 AutoPilotStage = 1;
        FParse::Value(FCommandLine::Get(), TEXT("RicocheyAutoPilotStage="), AutoPilotStage);
        AutoPilotStage = FMath::Clamp(AutoPilotStage, 1, 50);
        float AutoPilotSeconds = 90.0f;
        FParse::Value(FCommandLine::Get(), TEXT("RicocheyAutoPilotSeconds="), AutoPilotSeconds);
        AutoPilotSeconds = FMath::Clamp(AutoPilotSeconds, 10.0f, 14400.0f);
        // Vies infinies pour le run complet : la balle se remet sur la
        // raquette a chaque rate, AUCUNE traversee de mur (autorise par
        // David pour finir l'episode ; le reste du jeu est honnete).
        bGodMode = FParse::Param(FCommandLine::Get(), TEXT("RicocheyAutoPilotGod"));
        // L'armement reel se fait au premier PlayerTick : a ce stade du
        // BeginPlay le pawn n'a pas encore charge son pack de niveaux
        // (l'ordre BeginPlay controleur < pawn ecrasait la mise en place).
        // -RicocheyAutoPilotEpisode=2|3 : prouver un pack genere au meme
        // standard que l'Episode 1 (le bot honnete doit le finir).
        int32 AutoPilotEpisode = 1;
        FParse::Value(FCommandLine::Get(), TEXT("RicocheyAutoPilotEpisode="), AutoPilotEpisode);
        switch (FMath::Clamp(AutoPilotEpisode, 1, 3))
        {
        case 2: SelectedMode = ERicocheyRunMode::Episode2; break;
        case 3: SelectedMode = ERicocheyRunMode::Episode3; break;
        default: SelectedMode = ERicocheyRunMode::Episode1; break;
        }
        bAutoPilotPending = true;
        AutoPilotPendingStage = AutoPilotStage - 1;
        AutoPilotPendingSeconds = AutoPilotSeconds;
        UE_LOG(LogTemp, Display,
            TEXT("Ricochey autopilot: episode %d, stage %d, %.0f s (armement differe)"),
            AutoPilotEpisode, AutoPilotStage, AutoPilotSeconds);
        return;
    }
    // Headless audio QA starts a real simulation immediately.  This avoids
    // relying on X11 focus/keyboard injection and lets NullRHI exercise the
    // procedural impacts and corridor echoes without consuming RTX VRAM.
    if (FParse::Param(FCommandLine::Get(), TEXT("RicocheyAudioQa")))
    {
        int32 AudioQaStage = 1;
        FParse::Value(FCommandLine::Get(), TEXT("RicocheyAudioQaStage="), AudioQaStage);
        AudioQaStage = FMath::Clamp(AudioQaStage, 1, 50);
        StartSelectedMode();
        if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
        {
            Tunnel->SetStageForAdmin(AudioQaStage - 1);
        }
        bAdvanceHeld = true;
        UE_LOG(LogTemp, Display, TEXT("Ricochey audio QA started: stage %d"), AudioQaStage);
    }
    else
    {
        bCaptureSetEnabled = FParse::Param(FCommandLine::Get(), TEXT("RicocheyCaptureSet"));
        bExitAfterCaptureSet = FParse::Param(FCommandLine::Get(), TEXT("RicocheyCaptureExit"));
        if (bCaptureSetEnabled)
        {
            FParse::Value(FCommandLine::Get(), TEXT("RicocheyCaptureStage="), CaptureStage);
            CaptureStage = FMath::Clamp(CaptureStage, 1, 50);
            bCaptureEditorOnly = FParse::Param(FCommandLine::Get(), TEXT("RicocheyCaptureEditorOnly"));
            if (bCaptureEditorOnly)
            {
                ApplyDesktopResolution(FIntPoint(1376, 1032));
                CaptureStep = 4;
            }
            else if (FParse::Param(FCommandLine::Get(), TEXT("RicocheyCaptureGameplayOnly")))
            {
                CaptureStep = 12;
            }
            QueueCaptureStep(8.0f);
        }
    }
#endif
}

void ARicocheyPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (MenuWidget.IsValid() && GEngine != nullptr && GEngine->GameViewport != nullptr)
    {
        GEngine->GameViewport->RemoveViewportWidgetContent(MenuWidget.ToSharedRef());
    }
#if !UE_BUILD_SHIPPING
    GetWorldTimerManager().ClearTimer(CaptureTimer);
#endif
    MenuWidget.Reset();
    Super::EndPlay(EndPlayReason);
}

void ARicocheyPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    if (InputComponent == nullptr)
    {
        return;
    }
    InputComponent->BindAction(TEXT("Advance"), IE_Pressed, this, &ARicocheyPlayerController::HandleAdvancePressed);
    InputComponent->BindAction(TEXT("Advance"), IE_Released, this, &ARicocheyPlayerController::HandleAdvanceReleased);
    InputComponent->BindAction(TEXT("Boost"), IE_Pressed, this, &ARicocheyPlayerController::HandleBoostPressed);
    InputComponent->BindAction(TEXT("Boost"), IE_Released, this, &ARicocheyPlayerController::HandleBoostReleased);
    InputComponent->BindAction(TEXT("ToggleLayout"), IE_Pressed, this, &ARicocheyPlayerController::ToggleDesktopLayout);
#if !UE_BUILD_SHIPPING
    InputComponent->BindKey(EKeys::F8, IE_Pressed, this, &ARicocheyPlayerController::ToggleAdminPanel);
#endif
    InputComponent->BindAction(TEXT("MenuLeft"), IE_Pressed, this, &ARicocheyPlayerController::HandleMenuLeft);
    InputComponent->BindAction(TEXT("MenuRight"), IE_Pressed, this, &ARicocheyPlayerController::HandleMenuRight);
    InputComponent->BindAction(TEXT("MenuConfirm"), IE_Pressed, this, &ARicocheyPlayerController::HandleMenuConfirm);
    InputComponent->BindAction(TEXT("MenuBack"), IE_Pressed, this, &ARicocheyPlayerController::ReturnToMainMenu);
    InputComponent->BindAxis(TEXT("PaddleX"), this, &ARicocheyPlayerController::HandlePaddleX);
    InputComponent->BindAxis(TEXT("PaddleY"), this, &ARicocheyPlayerController::HandlePaddleY);
}

void ARicocheyPlayerController::PlayerTick(const float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    if (Screen == ERicocheyScreen::Gameplay)
    {
        ApplyGameplayInput();
    }
    ARicocheyTunnelPawn* Tunnel = GetTunnelPawn();
    if (Tunnel == nullptr)
    {
        return;
    }
#if !UE_BUILD_SHIPPING
    if (bBenchPending && Tunnel->GetLevelPack().Num() > 0)
    {
        ArmBench();
    }
    if (bBenchActive)
    {
        // Le harnais possede la boucle : on mesure puis on sort, sans laisser
        // l'attract/la demo/le suivi souris perturber les frametimes.
        TickBench(DeltaSeconds);
        return;
    }
    if (bAutoPilotPending && Tunnel->GetLevelPack().Num() > 0)
    {
        bAutoPilotPending = false;
        bAutoPilotActive = true;
        StartSelectedMode();
        Tunnel->SetStageForAdmin(AutoPilotPendingStage);
        Tunnel->SetAutoPilot(true);
        Tunnel->SetAutoPilotSabotage(
            FParse::Param(FCommandLine::Get(), TEXT("RicocheyAutoPilotSabotage")));
        Tunnel->SetAudioEnabled(false);
        Tunnel->SetMusicEnabled(false);
        UE_LOG(LogTemp, Display,
            TEXT("Ricochey autopilot armed: pack=%d simStage=%d pawnStage=%d"),
            Tunnel->GetLevelPack().Num(),
            Tunnel->GetSimulationState().Stage,
            Tunnel->GetCurrentStageIndex());
        FTimerHandle ExitTimer;
        GetWorldTimerManager().SetTimer(
            ExitTimer,
            FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                if (ARicocheyTunnelPawn* ExitTunnel = GetTunnelPawn())
                {
                    ExitTunnel->LogAutoPilotSummary();
                }
                FPlatformMisc::RequestExit(false);
            }),
            AutoPilotPendingSeconds,
            false);
        // Captures periodiques offscreen (QA visuelle sans toucher l'ecran) :
        // -RicocheyAutoPilotShotEvery=0.8 avec -RenderOffscreen.
        float ShotEvery = 0.0f;
        FParse::Value(FCommandLine::Get(), TEXT("RicocheyAutoPilotShotEvery="), ShotEvery);
        if (ShotEvery > 0.05f)
        {
            GetWorldTimerManager().SetTimer(
                AutoPilotShotTimer,
                FTimerDelegate::CreateWeakLambda(this, [this]()
                {
                    CaptureFrame(*FString::Printf(TEXT("ap_%04d"), AutoPilotShotIndex++));
                }),
                ShotEvery,
                true);
        }
    }
    if (bAutoPilotActive)
    {
        // Run complet : la victoire ULTIMATE LIGHT termine le harnais avec
        // un marqueur explicite ; un game over est trace puis le run repart
        // de lui-meme (la simulation s'est deja remise a neuf).
        int32 EventScore = 0;
        int32 EventStage = 0;
        if (Tunnel->ConsumeVictoryEvent(EventScore, EventStage))
        {
            UE_LOG(LogTemp, Display,
                TEXT("RICOCHEY_AUTOPILOT WIN score=%d stage=%d"), EventScore, EventStage + 1);
            Tunnel->LogAutoPilotSummary();
            // L'ecran ULTIMATE LIGHT reste affiche 10 s (captures/video de
            // demo) — affichage pur, AUCUNE ecriture de progression. Sortie
            // via le core ticker : les timers du monde ne tickent PAS pendant
            // SetPause(true) (lecon : 33 min d'ecran fige enregistrees).
            GameOverScore = EventScore;
            GameOverStage = EventStage;
            bVictoryActive = true;
            bGameplayPaused = true;
            SetPause(true);
            RefreshMenu();
            FTSTicker::GetCoreTicker().AddTicker(
                FTickerDelegate::CreateLambda([](float)
                {
                    FPlatformMisc::RequestExit(false);
                    return false;
                }),
                10.0f);
        }
        else if (Tunnel->ConsumeGameOverEvent(EventScore, EventStage))
        {
            UE_LOG(LogTemp, Display,
                TEXT("RICOCHEY_AUTOPILOT gameover score=%d stage=%d"), EventScore, EventStage + 1);
        }
    }
#endif
    // Attract : declenchement apres 30 s d'inactivite au titre ; la demo
    // rend la main au titre apres 45 s (et se re-armera d'elle-meme).
    if (Screen == ERicocheyScreen::Title && !bDemoActive)
    {
        if (LastUserInputSeconds <= 0.0)
        {
            NoteUserInput();
        }
        else if (GetWorld() != nullptr
            && GetWorld()->GetRealTimeSeconds() - LastUserInputSeconds > 30.0)
        {
            StartDemo();
        }
    }
    else if (bDemoActive)
    {
        DemoElapsedSeconds += DeltaSeconds;
        // Les evenements de fin latches par le pawn sont PURGES ici pour ne
        // jamais fuir vers un vrai run ; un game over coupe l'attract net.
        int32 DummyScore = 0;
        int32 DummyStage = 0;
        Tunnel->ConsumeVictoryEvent(DummyScore, DummyStage);
        const bool bDemoGameOver = Tunnel->ConsumeGameOverEvent(DummyScore, DummyStage);
        if (bDemoGameOver || DemoElapsedSeconds > 45.0f)
        {
            EndDemo();
        }
    }
    // Pause, game over, victoire, demo ou RESIZE (plein ecran) changent
    // l'etat souris sans passer par un changement d'ecran : re-appliquer.
    FIntPoint ViewportNow(0, 0);
    if (GEngine != nullptr && GEngine->GameViewport != nullptr && GEngine->GameViewport->Viewport != nullptr)
    {
        ViewportNow = GEngine->GameViewport->Viewport->GetSizeXY();
    }
    if (IsLiveGameplayInput() != bLastLiveInputState || ViewportNow != LastViewportSize)
    {
        LastViewportSize = ViewportNow;
        ApplyScreenInputMode();
    }
    // Bouger la souris compte comme une entree : ca re-arme le compte a
    // rebours de l'attract au titre et ca rend la main pendant la demo.
    {
        float MouseX = 0.0f;
        float MouseY = 0.0f;
        if (GetMousePosition(MouseX, MouseY))
        {
            const FVector2D Mouse(MouseX, MouseY);
            if (LastMouseSample.X >= 0.0 && !Mouse.Equals(LastMouseSample, 4.0))
            {
                if (bDemoActive)
                {
                    EndDemo();
                }
                else
                {
                    NoteUserInput();
                }
            }
            LastMouseSample = Mouse;
        }
    }
    // MOBILE : un TOUCHER compte aussi comme entrée. Sans souris, l'attract se
    // déclenchait après 30 s ET ne pouvait pas être stoppé au doigt -> le jeu
    // « avançait tout seul » sans reprise possible. Tout contact ré-arme le
    // compte à rebours au titre et rend la main pendant la démo.
    {
        bool bAnyTouch = false;
        for (int32 Finger = ETouchIndex::Touch1; Finger <= ETouchIndex::Touch10 && !bAnyTouch; ++Finger)
        {
            float TX = 0.0f;
            float TY = 0.0f;
            bool bTP = false;
            GetInputTouchState(static_cast<ETouchIndex::Type>(Finger), TX, TY, bTP);
            bAnyTouch = bAnyTouch || bTP;
        }
        if (bAnyTouch)
        {
            if (bDemoActive)
            {
                EndDemo();
            }
            else
            {
                NoteUserInput();
            }
        }
    }
    // Progression : un changement de stage en cours de run signifie que le
    // stage precedent est termine ; le game over est consomme depuis le pawn.
    // Ni le pilote de QA ni la DEMO n'ecrivent la progression du joueur.
    if (Screen == ERicocheyScreen::Gameplay && !bTestingEditor && !IsAdminActive()
        && !bDemoActive
#if !UE_BUILD_SHIPPING
        && !bAutoPilotActive
#endif
        )
    {
        const FRicocheySimulationState& State = Tunnel->GetSimulationState();
        if (!bGameOverActive && LastSeenStage >= 0 && State.Stage != LastSeenStage)
        {
            Progress.RegisterStageClear(SelectedMode, LastSeenStage, State.Score);
            Progress.Save();
        }
        LastSeenStage = State.Stage;
        int32 WinScore = 0;
        int32 WinStage = 0;
        if (!bVictoryActive && Tunnel->ConsumeVictoryEvent(WinScore, WinStage))
        {
            // ULTIMATE LIGHT : l'episode est termine. Le dernier stage est
            // enregistre, le record de run aussi, puis l'ecran de victoire.
            Progress.RegisterStageClear(SelectedMode, WinStage, WinScore);
            bGameOverRecord = Progress.RegisterRunEnd(SelectedMode, WinScore);
            Progress.Save();
            GameOverScore = WinScore;
            GameOverStage = WinStage;
            bVictoryActive = true;
            bGameplayPaused = true;
            SetPause(true);
            if (MenuWidget.IsValid())
            {
                MenuWidget->CancelTouchActions();
            }
            RefreshMenu();
        }
        int32 FinalScore = 0;
        int32 FinalStage = 0;
        if (Tunnel->ConsumeGameOverEvent(FinalScore, FinalStage))
        {
            // Choregraphie Shufflepuck : la boule TRAVERSE la vitre (0,35 s
            // d'approche), fracas + explosion 3D, PUIS le panneau GAME OVER.
            bGameOverRecord = Progress.RegisterRunEnd(SelectedMode, FinalScore);
            Progress.Save();
            GameOverScore = FinalScore;
            GameOverStage = FinalStage;
            GetWorldTimerManager().SetTimer(
                GameOverIntroTimer,
                FTimerDelegate::CreateWeakLambda(this, [this]()
                {
                    bGameOverActive = true;
                    bGameplayPaused = true;
                    SetPause(true);
                    if (MenuWidget.IsValid())
                    {
                        MenuWidget->CancelTouchActions();
                    }
                    RefreshMenu();
                }),
                1.6f,
                false);
        }
    }
    // Vibration : l'option VIBRE pilote enfin un vrai force feedback.
    VibrationScratch.Reset();
    Tunnel->ConsumeVibrationPulses(VibrationScratch);
    if (bVibrationEnabled && Screen == ERicocheyScreen::Gameplay && !VibrationScratch.IsEmpty())
    {
        float Amplitude = 0.0f;
        float Seconds = 0.0f;
        for (const FRicocheyVibrationPulse& Pulse : VibrationScratch)
        {
            Amplitude = FMath::Max(Amplitude, Pulse.Amplitude);
            Seconds = FMath::Max(Seconds, Pulse.Seconds);
        }
        if (Amplitude > 0.02f)
        {
            PlayDynamicForceFeedback(
                Amplitude,
                Seconds,
                true,
                true,
                true,
                true,
                EDynamicForceFeedbackAction::Start,
                FLatentActionInfo());
        }
    }
}

void ARicocheyPlayerController::NoteUserInput()
{
    LastUserInputSeconds = GetWorld() != nullptr ? GetWorld()->GetRealTimeSeconds() : 0.0;
}

bool ARicocheyPlayerController::ConsumeInputDuringDemo()
{
    NoteUserInput();
    if (!bDemoActive)
    {
        return false;
    }
    EndDemo();
    return true;
}

void ARicocheyPlayerController::StartDemo()
{
    // Attract de l'oracle : le pilote honnete joue un stage tournant, sans
    // jamais toucher la progression du joueur.
    bDemoActive = true;
    DemoElapsedSeconds = 0.0f;
    bGameplayPaused = false;
    bGameOverActive = false;
    bVictoryActive = false;
    SetPause(false);
    Screen = ERicocheyScreen::Gameplay;
    static const int32 DemoStages[] = {0, 4, 9, 14, 19};
    const int32 DemoStage = DemoStages[DemoStageCursor % UE_ARRAY_COUNT(DemoStages)];
    ++DemoStageCursor;
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->SetEditorActive(false);
        Tunnel->SetRunActive(true, ERicocheyRunMode::Episode1, DemoStage);
        Tunnel->SetAutoPilot(true);
    }
    ApplyScreenInputMode();
    RefreshMenu();
}

void ARicocheyPlayerController::EndDemo()
{
    // Tout passe par ReturnToMainMenu, qui sait couper le pilote et ne
    // surtout pas enregistrer le score de la demo comme fin de run.
    if (bDemoActive)
    {
        ReturnToMainMenu();
    }
}

void ARicocheyPlayerController::DismissGameOver(const bool bRetry)
{
    if (bVictoryActive)
    {
        // Sortie de l'ecran ULTIMATE LIGHT : rejouer repart au stage 1 d'un
        // run neuf, sinon retour au titre.
        bVictoryActive = false;
        if (bRetry)
        {
            ReturnToMainMenu();
            bForceFirstStageOnce = true;
            StartSelectedMode();
        }
        else
        {
            ReturnToMainMenu();
        }
        return;
    }
    if (!bGameOverActive)
    {
        return;
    }
    bGameOverActive = false;
    if (bRetry)
    {
        // La simulation a deja remis le stage a neuf (5 vies, score 0) :
        // reprendre consiste simplement a lever la pause.
        bGameplayPaused = false;
        SetPause(false);
        LastSeenStage = -1;
        RefreshMenu();
    }
    else
    {
        ReturnToMainMenu();
    }
}

ARicocheyTunnelPawn* ARicocheyPlayerController::GetTunnelPawn() const
{
    return Cast<ARicocheyTunnelPawn>(GetPawn());
}

bool ARicocheyPlayerController::IsAdminAvailable() const
{
#if UE_BUILD_SHIPPING
    return false;
#else
    return true;
#endif
}

bool ARicocheyPlayerController::CanUseEditorTools() const
{
#if UE_BUILD_SHIPPING
    return false;
#else
    return Screen == ERicocheyScreen::Editor && (bAdminActive || bCaptureSetEnabled);
#endif
}

void ARicocheyPlayerController::SelectMode(const ERicocheyRunMode Mode)
{
    if (Screen != ERicocheyScreen::Title || Mode == ERicocheyRunMode::Daily)
    {
        return;
    }
    SelectedMode = Mode;
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->SetPreviewMode(SelectedMode);
    }
    RefreshMenu();
}

void ARicocheyPlayerController::StepMode(const int32 Delta)
{
    if (Screen == ERicocheyScreen::Title)
    {
        SelectedMode = FRicocheyModeCatalog::Step(SelectedMode, Delta);
        if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
        {
            Tunnel->SetPreviewMode(SelectedMode);
        }
        RefreshMenu();
    }
}

void ARicocheyPlayerController::SelectDaily()
{
    if (Screen == ERicocheyScreen::Title)
    {
        SelectedMode = ERicocheyRunMode::Daily;
        if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
        {
            Tunnel->SetPreviewMode(SelectedMode);
        }
        RefreshMenu();
    }
}

void ARicocheyPlayerController::StartTutorial()
{
    if (Screen != ERicocheyScreen::Title)
    {
        return;
    }
    SelectedMode = ERicocheyRunMode::Episode1;
    bForceFirstStageOnce = true;
    StartSelectedMode();
}

void ARicocheyPlayerController::StartSelectedMode()
{
    if (Screen != ERicocheyScreen::Title || !FRicocheyModeCatalog::CanStart(SelectedMode, bFullGameUnlocked))
    {
        RefreshMenu();
        return;
    }
    bTestingEditor = false;
    bGameplayPaused = false;
    bGameOverActive = false;
    bVictoryActive = false;
    SetPause(false);
    Screen = ERicocheyScreen::Gameplay;
    // Reprise : l'episode redemarre au premier stage non termine plutot
    // qu'au stage 1, la preuve de passabilite couvrant chaque stage isolement.
    const bool bEpisode = SelectedMode == ERicocheyRunMode::Episode1
        || SelectedMode == ERicocheyRunMode::Episode2
        || SelectedMode == ERicocheyRunMode::Episode3;
    const int32 ResumeStage = bEpisode && !bForceFirstStageOnce
        ? FMath::Clamp(Progress.HighestStageCleared(SelectedMode), 0, FRicocheyProgress::StagesPerEpisode - 1)
        : 0;
    bForceFirstStageOnce = false;
    LastSeenStage = ResumeStage;
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->SetEditorActive(false);
        Tunnel->SetGodMode(bGodMode);
        Tunnel->SetRunActive(true, SelectedMode, ResumeStage);
    }
    ApplyScreenInputMode();
    RefreshMenu();
}

void ARicocheyPlayerController::ReturnToMainMenu()
{
    const bool bWasDemo = bDemoActive;
    if (bDemoActive)
    {
        bDemoActive = false;
        if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
        {
            Tunnel->SetAutoPilot(false);
        }
        NoteUserInput();
    }
    bGameplayPaused = false;
    bGameOverActive = false;
    bVictoryActive = false;
    GetWorldTimerManager().ClearTimer(GameOverIntroTimer);
    SetPause(false);
    if (Screen == ERicocheyScreen::Admin)
    {
        CloseOverlay();
        return;
    }
    if (Screen == ERicocheyScreen::Gameplay && bTestingEditor)
    {
        bTestingEditor = false;
        ShowEditor();
        return;
    }
    // Quitter en cours de run vaut fin de run pour le record du mode —
    // jamais pour la DEMO, dont le score n'appartient pas au joueur.
    if (Screen == ERicocheyScreen::Gameplay && !IsAdminActive() && !bWasDemo)
    {
        if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
        {
            Progress.RegisterRunEnd(SelectedMode, Tunnel->GetSimulationState().Score);
            Progress.Save();
        }
    }
    LastSeenStage = -1;
    Screen = ERicocheyScreen::Title;
    bAdvanceHeld = false;
    bBoostHeld = false;
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->SetAdvancePressed(false);
        Tunnel->SetBoostPressed(false);
        Tunnel->SetRunActive(false, SelectedMode);
        Tunnel->SetEditorActive(false);
    }
    ApplyScreenInputMode();
    RefreshMenu();
}

void ARicocheyPlayerController::ShowMap()
{
    bGameplayPaused = false;
    SetPause(false);
    Screen = ERicocheyScreen::Map;
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->SetRunActive(false, SelectedMode);
        Tunnel->SetEditorActive(false);
    }
    ApplyScreenInputMode();
    RefreshMenu();
}

void ARicocheyPlayerController::ShowOptions()
{
    bGameplayPaused = false;
    SetPause(false);
    Screen = ERicocheyScreen::Options;
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->SetRunActive(false, SelectedMode);
        Tunnel->SetEditorActive(false);
    }
    ApplyScreenInputMode();
    RefreshMenu();
}

void ARicocheyPlayerController::ShowEditor()
{
#if UE_BUILD_SHIPPING
    return;
#else
    if (!bAdminActive && !bCaptureSetEnabled)
    {
        return;
    }
    bGameplayPaused = false;
    SetPause(false);
    Screen = ERicocheyScreen::Editor;
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->SetRunActive(false, SelectedMode);
        Tunnel->SetEditorActive(true);
    }
    ApplyScreenInputMode();
    RefreshMenu();
#endif
}

void ARicocheyPlayerController::ShowAdmin()
{
    if (!IsAdminAvailable())
    {
        return;
    }
    if (Screen != ERicocheyScreen::Admin)
    {
        ScreenBeforeAdmin = Screen;
    }
    Screen = ERicocheyScreen::Admin;
    ApplyScreenInputMode();
    RefreshMenu();
}

void ARicocheyPlayerController::CloseOverlay()
{
    if (Screen == ERicocheyScreen::Admin)
    {
        Screen = ScreenBeforeAdmin;
        ApplyScreenInputMode();
        RefreshMenu();
        return;
    }
    ReturnToMainMenu();
}

bool ARicocheyPlayerController::SubmitAdminCode(const FString& Code)
{
#if UE_BUILD_SHIPPING
    static_cast<void>(Code);
    return false;
#else
    if (!IsAdminAvailable())
    {
        return false;
    }
    FString Normalized = Code;
    Normalized.TrimStartAndEndInline();
    Normalized.ToUpperInline();
    const FTCHARToUTF8 Utf8(*Normalized);
    FSHA256Signature Signature{};
    if (!FPlatformMisc::GetSHA256Signature(Utf8.Get(), static_cast<uint32>(Utf8.Length()), Signature)
        || !Signature.ToString().Equals(AdminCodeHash, ESearchCase::IgnoreCase))
    {
        return false;
    }
    bAdminActive = true;
    bGodMode = true;
    bFullGameUnlocked = true;
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->SetGodMode(true);
    }
    RefreshMenu();
    return true;
#endif
}

void ARicocheyPlayerController::ToggleGodMode()
{
    if (!bAdminActive)
    {
        return;
    }
    bGodMode = !bGodMode;
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->SetGodMode(bGodMode);
    }
    RefreshMenu();
}

void ARicocheyPlayerController::StepAdminStage(const int32 Delta)
{
    AdminStage = FMath::Clamp(AdminStage + Delta, 1, 50);
    RefreshMenu();
}

void ARicocheyPlayerController::TestAdminStage()
{
    if (!bAdminActive)
    {
        return;
    }
    Screen = ERicocheyScreen::Gameplay;
    bTestingEditor = false;
    bGameplayPaused = false;
    SetPause(false);
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->SetEditorActive(false);
        Tunnel->SetGodMode(bGodMode);
        Tunnel->SetRunActive(true, ERicocheyRunMode::Episode1, AdminStage - 1);
    }
    ApplyScreenInputMode();
    RefreshMenu();
}

void ARicocheyPlayerController::DeactivateAdmin()
{
    bAdminActive = false;
    bGodMode = false;
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->SetGodMode(false);
    }
    ReturnToMainMenu();
}

void ARicocheyPlayerController::ChooseEditorTool(const ERicocheyEditorTool Tool)
{
    if (!CanUseEditorTools())
    {
        return;
    }
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->SetEditorTool(Tool);
    }
    RefreshMenu();
}

void ARicocheyPlayerController::EditorCanvasClick(const FVector2D& NormalizedPosition)
{
    if (!CanUseEditorTools())
    {
        return;
    }
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->EditorInteract(NormalizedPosition);
    }
    RefreshMenu();
}

void ARicocheyPlayerController::EditorUndo()
{
    if (!CanUseEditorTools())
    {
        return;
    }
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->EditorUndo();
    }
    RefreshMenu();
}

void ARicocheyPlayerController::EditorRedo()
{
    if (!CanUseEditorTools())
    {
        return;
    }
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->EditorRedo();
    }
    RefreshMenu();
}

void ARicocheyPlayerController::EditorSave()
{
    if (!CanUseEditorTools())
    {
        return;
    }
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->EditorSave();
    }
    RefreshMenu();
}

void ARicocheyPlayerController::EditorStepStage(const int32 Delta)
{
    if (!CanUseEditorTools())
    {
        return;
    }
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->StepEditorStage(Delta);
    }
    RefreshMenu();
}

void ARicocheyPlayerController::EditorStepDepth(const float Delta)
{
    if (!CanUseEditorTools())
    {
        return;
    }
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->StepEditorDepth(Delta);
    }
    RefreshMenu();
}

void ARicocheyPlayerController::EditorAdjustSelection(const ERicocheyEditorAdjustment Adjustment)
{
    if (!CanUseEditorTools())
    {
        return;
    }
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->EditorAdjustSelection(Adjustment);
    }
    RefreshMenu();
}

void ARicocheyPlayerController::TestEditorStage()
{
    if (!CanUseEditorTools())
    {
        return;
    }
    ARicocheyTunnelPawn* Tunnel = GetTunnelPawn();
    if (Tunnel == nullptr)
    {
        return;
    }
    const int32 Stage = Tunnel->GetEditorStageIndex();
    bTestingEditor = true;
    bGameplayPaused = false;
    SetPause(false);
    Screen = ERicocheyScreen::Gameplay;
    Tunnel->SetEditorActive(false);
    Tunnel->SetRunActive(true, ERicocheyRunMode::Episode1, Stage);
    Tunnel->SetGodMode(bGodMode);
    ApplyScreenInputMode();
    RefreshMenu();
}

void ARicocheyPlayerController::ToggleGameplayPause()
{
    if (Screen != ERicocheyScreen::Gameplay)
    {
        return;
    }
    bGameplayPaused = !bGameplayPaused;
    if (bGameplayPaused)
    {
        if (MenuWidget.IsValid())
        {
            MenuWidget->CancelTouchActions();
        }
    }
    SetPause(bGameplayPaused);
    RefreshMenu();
}

void ARicocheyPlayerController::LoadOptions()
{
    if (GConfig == nullptr)
    {
        return;
    }
    GConfig->GetBool(OptionsSection, TEXT("Sound"), bSoundEnabled, GGameUserSettingsIni);
    GConfig->GetBool(OptionsSection, TEXT("Music"), bMusicEnabled, GGameUserSettingsIni);
    GConfig->GetBool(OptionsSection, TEXT("Vibration"), bVibrationEnabled, GGameUserSettingsIni);
    GConfig->GetBool(OptionsSection, TEXT("ColorAssist"), bColorAssistEnabled, GGameUserSettingsIni);
    GConfig->GetBool(OptionsSection, TEXT("LargeHud"), bLargeHudEnabled, GGameUserSettingsIni);
    GConfig->GetBool(OptionsSection, TEXT("ComfortFx"), bComfortFxEnabled, GGameUserSettingsIni);
    GConfig->GetBool(OptionsSection, TEXT("OneFingerControls"), bOneFingerControlsEnabled, GGameUserSettingsIni);
    GConfig->GetBool(OptionsSection, TEXT("HighQuality"), bHighQualityEnabled, GGameUserSettingsIni);
    GConfig->GetInt(OptionsSection, TEXT("Difficulty"), Difficulty, GGameUserSettingsIni);
    GConfig->GetInt(OptionsSection, TEXT("BallStyle"), CosmeticBallStyle, GGameUserSettingsIni);
    GConfig->GetInt(OptionsSection, TEXT("PaddleStyle"), CosmeticPaddleStyle, GGameUserSettingsIni);
    Difficulty = FMath::Clamp(Difficulty, 0, 2);
    CosmeticBallStyle = FMath::Clamp(CosmeticBallStyle, 0, 4);
    CosmeticPaddleStyle = FMath::Clamp(CosmeticPaddleStyle, 0, 4);
}

void ARicocheyPlayerController::SaveOptions() const
{
    if (GConfig == nullptr)
    {
        return;
    }
    GConfig->SetBool(OptionsSection, TEXT("Sound"), bSoundEnabled, GGameUserSettingsIni);
    GConfig->SetBool(OptionsSection, TEXT("Music"), bMusicEnabled, GGameUserSettingsIni);
    GConfig->SetBool(OptionsSection, TEXT("Vibration"), bVibrationEnabled, GGameUserSettingsIni);
    GConfig->SetBool(OptionsSection, TEXT("ColorAssist"), bColorAssistEnabled, GGameUserSettingsIni);
    GConfig->SetBool(OptionsSection, TEXT("LargeHud"), bLargeHudEnabled, GGameUserSettingsIni);
    GConfig->SetBool(OptionsSection, TEXT("ComfortFx"), bComfortFxEnabled, GGameUserSettingsIni);
    GConfig->SetBool(OptionsSection, TEXT("OneFingerControls"), bOneFingerControlsEnabled, GGameUserSettingsIni);
    GConfig->SetBool(OptionsSection, TEXT("HighQuality"), bHighQualityEnabled, GGameUserSettingsIni);
    GConfig->SetInt(OptionsSection, TEXT("Difficulty"), Difficulty, GGameUserSettingsIni);
    GConfig->SetInt(OptionsSection, TEXT("BallStyle"), CosmeticBallStyle, GGameUserSettingsIni);
    GConfig->SetInt(OptionsSection, TEXT("PaddleStyle"), CosmeticPaddleStyle, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

void ARicocheyPlayerController::ApplyQualityOption()
{
    if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
    {
        Settings->SetOverallScalabilityLevel(bHighQualityEnabled ? 3 : 1);
        Settings->ApplyNonResolutionSettings();
        Settings->SaveSettings();
    }
    if (bHighQualityEnabled)
    {
        FRicocheyPerformanceProfile::ApplyHighProfile();
    }
    else
    {
        FRicocheyPerformanceProfile::ApplyFluidProfile();
    }
}

void ARicocheyPlayerController::ApplyOptionsToRuntime()
{
    FApp::SetVolumeMultiplier(bSoundEnabled ? 1.0f : 0.0f);
    ApplyQualityOption();
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->SetAudioEnabled(bSoundEnabled);
        Tunnel->SetMusicEnabled(bMusicEnabled);
        Tunnel->SetHighQuality(bHighQualityEnabled);
        Tunnel->SetColorAssist(bColorAssistEnabled);
        Tunnel->SetComfortFx(bComfortFxEnabled);
        Tunnel->SetDifficulty(Difficulty);
        Tunnel->SetCosmeticStyles(CosmeticBallStyle, CosmeticPaddleStyle);
    }
}

void ARicocheyPlayerController::ApplyOption(const ERicocheyOptionSetting Setting)
{
    // Les reglages utilisateur (statiques FRicocheyUserSettings) sont persistes
    // dans la chaine de progression : on ne sauve celle-ci que s'ils changent.
    bool bUserSettingsChanged = false;
    switch (Setting)
    {
    case ERicocheyOptionSetting::ResetDefaults:
        bSoundEnabled = true;
        bMusicEnabled = true;
        bVibrationEnabled = true;
        bColorAssistEnabled = false;
        bLargeHudEnabled = false;
        bComfortFxEnabled = false;
        bOneFingerControlsEnabled = false;
        bHighQualityEnabled = true;
        Difficulty = 1;
        FRicocheyUserSettings::MusicVolume = 1.0f;
        FRicocheyUserSettings::SfxVolume = 1.0f;
        FRicocheyUserSettings::Sensitivity = 1.0f;
        FRicocheyUserSettings::LanguageIndex = 0;
        bUserSettingsChanged = true;
        break;
    case ERicocheyOptionSetting::ToggleSound: bSoundEnabled = !bSoundEnabled; break;
    case ERicocheyOptionSetting::ToggleMusic: bMusicEnabled = !bMusicEnabled; break;
    case ERicocheyOptionSetting::ToggleVibration: bVibrationEnabled = !bVibrationEnabled; break;
    case ERicocheyOptionSetting::ColorStandard: bColorAssistEnabled = false; break;
    case ERicocheyOptionSetting::ColorAssist: bColorAssistEnabled = true; break;
    case ERicocheyOptionSetting::HudNormal: bLargeHudEnabled = false; break;
    case ERicocheyOptionSetting::HudLarge: bLargeHudEnabled = true; break;
    case ERicocheyOptionSetting::FxComfort: bComfortFxEnabled = true; break;
    case ERicocheyOptionSetting::FxNeon: bComfortFxEnabled = false; break;
    case ERicocheyOptionSetting::ControlsOneFinger: bOneFingerControlsEnabled = true; break;
    case ERicocheyOptionSetting::ControlsNormal: bOneFingerControlsEnabled = false; break;
    case ERicocheyOptionSetting::QualityFluid: bHighQualityEnabled = false; break;
    case ERicocheyOptionSetting::QualityHigh: bHighQualityEnabled = true; break;
    case ERicocheyOptionSetting::DifficultyCool: Difficulty = 0; break;
    case ERicocheyOptionSetting::DifficultyNormal: Difficulty = 1; break;
    case ERicocheyOptionSetting::DifficultyHard: Difficulty = 2; break;
    case ERicocheyOptionSetting::LanguageFrench:
        FRicocheyUserSettings::LanguageIndex = 0;
        bUserSettingsChanged = true;
        break;
    case ERicocheyOptionSetting::LanguageEnglish:
        FRicocheyUserSettings::LanguageIndex = 1;
        bUserSettingsChanged = true;
        break;
    case ERicocheyOptionSetting::LanguageSpanish:
        FRicocheyUserSettings::LanguageIndex = 2;
        bUserSettingsChanged = true;
        break;
    }
    if (!bOneFingerControlsEnabled)
    {
        if (MenuWidget.IsValid())
        {
            MenuWidget->CancelTouchActions();
        }
    }
    ApplyOptionsToRuntime();
    SaveOptions();
    if (bUserSettingsChanged)
    {
        Progress.Save();
    }
    RefreshMenu();
}

void ARicocheyPlayerController::SetOptionSliderNormalized(
    const ERicocheyOptionSlider Slider, const float NormalizedValue)
{
    const float T = FMath::Clamp(NormalizedValue, 0.0f, 1.0f);
    switch (Slider)
    {
    case ERicocheyOptionSlider::MusicVolume:
        FRicocheyUserSettings::MusicVolume = T;
        break;
    case ERicocheyOptionSlider::SfxVolume:
        FRicocheyUserSettings::SfxVolume = T;
        break;
    case ERicocheyOptionSlider::Sensitivity:
        FRicocheyUserSettings::Sensitivity = FMath::Lerp(
            FRicocheyProgress::SensitivityMin, FRicocheyProgress::SensitivityMax, T);
        break;
    }
    // Pas d'ApplyOptionsToRuntime ici : les statiques SONT la valeur runtime
    // (l'audio et l'input les lisent en direct), et re-appliquer le profil
    // graphique a chaque clic de barre provoquerait des accrocs inutiles.
    Progress.Save();
    RefreshMenu();
}

void ARicocheyPlayerController::StepOptionSlider(const ERicocheyOptionSlider Slider, const int32 Direction)
{
    // Pas de 5 % avec accrochage sur la grille : un clic-barre a 37 % suivi
    // d'un + donne 40 %, pas 42 %.
    const int32 Step = Direction >= 0 ? 1 : -1;
    auto SnapStep = [Step](const float Value, const float Minimum, const float Maximum)
    {
        const int32 Ticks = FMath::RoundToInt(Value * 20.0f) + Step;
        return FMath::Clamp(Ticks / 20.0f, Minimum, Maximum);
    };
    switch (Slider)
    {
    case ERicocheyOptionSlider::MusicVolume:
        FRicocheyUserSettings::MusicVolume = SnapStep(FRicocheyUserSettings::MusicVolume, 0.0f, 1.0f);
        break;
    case ERicocheyOptionSlider::SfxVolume:
        FRicocheyUserSettings::SfxVolume = SnapStep(FRicocheyUserSettings::SfxVolume, 0.0f, 1.0f);
        break;
    case ERicocheyOptionSlider::Sensitivity:
        FRicocheyUserSettings::Sensitivity = SnapStep(FRicocheyUserSettings::Sensitivity,
            FRicocheyProgress::SensitivityMin, FRicocheyProgress::SensitivityMax);
        break;
    }
    // Meme logique que SetOptionSliderNormalized : statiques lues en direct.
    Progress.Save();
    RefreshMenu();
}

void ARicocheyPlayerController::SelectCosmeticStyle(const bool bBall, const int32 StyleIndex)
{
    const int32 Clamped = FMath::Clamp(StyleIndex, 0, 4);
    // Le profil neuf ne possède que les styles de base. Le mode admin retrouve
    // comme dans Godot l'accès immédiat à toute la collection pour la QA.
    if (Clamped != 0 && !IsAdminActive())
    {
        return;
    }
    if (bBall)
    {
        CosmeticBallStyle = Clamped;
    }
    else
    {
        CosmeticPaddleStyle = Clamped;
    }
    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        Tunnel->SetCosmeticStyles(CosmeticBallStyle, CosmeticPaddleStyle);
    }
    SaveOptions();
    RefreshMenu();
}

void ARicocheyPlayerController::RefreshMenu()
{
    if (MenuWidget.IsValid())
    {
        MenuWidget->Refresh();
    }
}

void ARicocheyPlayerController::ApplyScreenInputMode()
{
    const bool bGameplay = Screen == ERicocheyScreen::Gameplay;
    if (!bGameplay)
    {
        if (MenuWidget.IsValid())
        {
            MenuWidget->CancelTouchActions();
        }
    }
    // Jeu VIF (ni pause, ni overlay) : le pointeur est CACHE — la raquette
    // est le curseur (David 16/07 : « on voit encore le pointeur, c pas
    // bon »). JAMAIS de confinement souris : LockAlways gardait un rectangle
    // perime apres le passage en plein ecran (fenetre 1280x720 = moitie du
    // 2560x1440 → « souris bloquee moitie ecran »). Le viewport n'a JAMAIS
    // le droit de capturer de lui-meme (perte de controle au clic droit) ;
    // le HUD ne capture plus non plus (raquette gelee au clic maintenu).
    const bool bLive = IsLiveGameplayInput();
    bShowMouseCursor = !bLive;
    if (GEngine != nullptr && GEngine->GameViewport != nullptr)
    {
        GEngine->GameViewport->SetMouseCaptureMode(EMouseCaptureMode::NoCapture);
        GEngine->GameViewport->SetMouseLockMode(EMouseLockMode::DoNotLock);
        GEngine->GameViewport->SetHideCursorDuringCapture(false);
    }
    // The gameplay HUD owns touch hit regions (pause/quit and the explicit
    // one-finger AVANCE/BOOST holds), so Slate must remain in the input route.
    // Unhandled keyboard/touch input still falls through to the game.
    FInputModeGameAndUI InputMode;
    InputMode.SetHideCursorDuringCapture(false);
    InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    if (MenuWidget.IsValid())
    {
        InputMode.SetWidgetToFocus(MenuWidget);
    }
    SetInputMode(InputMode);
    bLastLiveInputState = bLive;
}

bool ARicocheyPlayerController::IsLiveGameplayInput() const
{
    // « Vif » = le JOUEUR tient la raquette. Demo/attract et autopilot QA
    // jouent seuls : pas question de cacher ou confiner SA souris.
    return Screen == ERicocheyScreen::Gameplay
        && !bGameplayPaused && !bGameOverActive && !bVictoryActive
        && !bDemoActive
#if !UE_BUILD_SHIPPING
        && !bAutoPilotActive
#endif
        ;
}

void ARicocheyPlayerController::HandleMenuLeft()
{
    if (ConsumeInputDuringDemo())
    {
        return;
    }
    if (Screen == ERicocheyScreen::Title)
    {
        StepMode(-1);
    }
    else if (Screen == ERicocheyScreen::Editor)
    {
        EditorStepDepth(-300.0f);
    }
}

void ARicocheyPlayerController::HandleMenuRight()
{
    if (ConsumeInputDuringDemo())
    {
        return;
    }
    if (Screen == ERicocheyScreen::Title)
    {
        StepMode(1);
    }
    else if (Screen == ERicocheyScreen::Editor)
    {
        EditorStepDepth(300.0f);
    }
}

void ARicocheyPlayerController::HandleMenuConfirm()
{
    if (ConsumeInputDuringDemo())
    {
        return;
    }
    if (Screen == ERicocheyScreen::Title)
    {
        StartSelectedMode();
    }
}

void ARicocheyPlayerController::HandlePaddleX(const float Value)
{
    if (FMath::Abs(Value) > 0.15f && ConsumeInputDuringDemo())
    {
        KeyboardPaddleX = 0.0f;
        return;
    }
    KeyboardPaddleX = Value;
}

void ARicocheyPlayerController::HandlePaddleY(const float Value)
{
    if (FMath::Abs(Value) > 0.15f && ConsumeInputDuringDemo())
    {
        KeyboardPaddleY = 0.0f;
        return;
    }
    KeyboardPaddleY = Value;
}

void ARicocheyPlayerController::HandleAdvancePressed()
{
    if (ConsumeInputDuringDemo())
    {
        return;
    }
    if (Screen == ERicocheyScreen::Gameplay)
    {
        bAdvanceHeld = true;
    }
}

void ARicocheyPlayerController::HandleAdvanceReleased()
{
    bAdvanceHeld = false;
}

void ARicocheyPlayerController::HandleBoostPressed()
{
    if (ConsumeInputDuringDemo())
    {
        return;
    }
    if (Screen == ERicocheyScreen::Gameplay)
    {
        bBoostHeld = true;
    }
}

void ARicocheyPlayerController::HandleBoostReleased()
{
    bBoostHeld = false;
}

void ARicocheyPlayerController::ToggleAdminPanel()
{
    if (!IsAdminAvailable())
    {
        return;
    }
    if (Screen == ERicocheyScreen::Admin)
    {
        CloseOverlay();
    }
    else
    {
        ShowAdmin();
    }
}

void ARicocheyPlayerController::ToggleDesktopLayout()
{
    if (!FPlatformProperties::SupportsWindowedMode())
    {
        return;
    }
    FIntPoint CurrentSize(1280, 720);
    if (GEngine != nullptr && GEngine->GameViewport != nullptr && GEngine->GameViewport->Viewport != nullptr)
    {
        CurrentSize = GEngine->GameViewport->Viewport->GetSizeXY();
    }
    const bool bCurrentlyPortrait = CurrentSize.Y > CurrentSize.X;
    const FIntPoint TargetSize = bCurrentlyPortrait ? FIntPoint(1280, 720) : FIntPoint(720, 1280);
    ApplyDesktopResolution(TargetSize);
}

void ARicocheyPlayerController::SetTouchAdvancePressed(const bool bPressed)
{
    bTouchAdvanceHeld = bPressed && Screen == ERicocheyScreen::Gameplay;
}

void ARicocheyPlayerController::SetTouchBoostPressed(const bool bPressed)
{
    bTouchBoostHeld = bPressed && Screen == ERicocheyScreen::Gameplay;
}

void ARicocheyPlayerController::ApplyDesktopResolution(const FIntPoint& TargetSize)
{
    if (!FPlatformProperties::SupportsWindowedMode())
    {
        return;
    }
    if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
    {
        Settings->SetFullscreenMode(EWindowMode::Windowed);
        Settings->SetScreenResolution(TargetSize);
        Settings->ApplyResolutionSettings(false);
        Settings->SaveSettings();
    }
}

void ARicocheyPlayerController::ApplyGameplayInput()
{
    ARicocheyTunnelPawn* Tunnel = GetTunnelPawn();
    if (Tunnel == nullptr)
    {
        return;
    }
    int32 TouchCount = 0;
    FVector2D PrimaryTouch = FVector2D::ZeroVector;
    for (int32 Finger = ETouchIndex::Touch1; Finger <= ETouchIndex::Touch10; ++Finger)
    {
        float X = 0.0f;
        float Y = 0.0f;
        bool bPressed = false;
        GetInputTouchState(static_cast<ETouchIndex::Type>(Finger), X, Y, bPressed);
        if (bPressed)
        {
            if (TouchCount == 0)
            {
                PrimaryTouch = FVector2D(X, Y);
            }
            ++TouchCount;
        }
    }
    if (TouchCount == 0)
    {
        // Plus aucun doigt : la prochaine séquence sera réévaluée.
        bTouchDragActive = false;
        bTouchEvaluated = false;
    }
    FVector2D PaddleInput(KeyboardPaddleX, KeyboardPaddleY);
    bool bAbsolutePaddle = false;
    if (TouchCount > 0)
    {
        int32 ViewWidth = 1;
        int32 ViewHeight = 1;
        GetViewportSize(ViewWidth, ViewHeight);
        if (!bTouchEvaluated)
        {
            // Jugé UNE fois par séquence de contact : on n'engage la raquette
            // QUE si le doigt PART sur elle (zone-cible projetée à l'écran, +
            // marge). Un contact hors raquette (HUD, décor) ne la bouge pas.
            bTouchEvaluated = true;
            FVector2D GrabCenter(0.0f, 0.0f);
            float GrabRadius = 0.0f;
            const bool bZoneOk = Tunnel->GetPaddleGrabZone(this, GrabCenter, GrabRadius);
            // Si la projection écran est indisponible, on AUTORISE (jamais de
            // raquette morte) ; sinon on exige le contact dans la zone + marge.
            const bool bOnPaddle = !bZoneOk
                || FVector2D::Distance(PrimaryTouch, GrabCenter) <= GrabRadius * 1.35f;
            if (bOnPaddle)
            {
                // Ancre : point de contact + raquette là où elle est. Aucun
                // déplacement sur l'appui (jamais de recentrage/téléport).
                TouchDragStartScreen = PrimaryTouch;
                TouchDragStartPaddle = Tunnel->GetSimulationState().Paddle;
                bTouchDragActive = true;
            }
        }
        if (bTouchDragActive)
        {
            // Glissé RELATIF fidèle à l'oracle Godot (main.gd:178) : raquette =
            // ancre + (doigt - départ) / viewport x 3. X : droite = droite ;
            // Y : bas = bas (repère raquette +Y = haut, d'où le signe -). La
            // sensibilité (Options) module le gain, défaut 3.
            const float Gain = 3.0f * FRicocheyUserSettings::Sensitivity;
            PaddleInput.X = FMath::Clamp(
                TouchDragStartPaddle.X + (PrimaryTouch.X - TouchDragStartScreen.X) / FMath::Max(1, ViewWidth) * Gain,
                -1.0f, 1.0f);
            PaddleInput.Y = FMath::Clamp(
                TouchDragStartPaddle.Y - (PrimaryTouch.Y - TouchDragStartScreen.Y) / FMath::Max(1, ViewHeight) * Gain,
                -1.0f, 1.0f);
            bAbsolutePaddle = true;
        }
        // Contact hors raquette : bAbsolutePaddle reste faux et PaddleInput=0
        // (clavier), donc la raquette NE BOUGE PAS ; l'avance 2/3 doigts marche.
    }
    else if (FMath::IsNearlyZero(KeyboardPaddleX) && FMath::IsNearlyZero(KeyboardPaddleY))
    {
        float MouseX = 0.0f;
        float MouseY = 0.0f;
        int32 ViewWidth = 1;
        int32 ViewHeight = 1;
        GetViewportSize(ViewWidth, ViewHeight);
        if (GetMousePosition(MouseX, MouseY))
        {
            PaddleInput.X = FMath::Clamp((MouseX / FMath::Max(1, ViewWidth)) * 2.0f - 1.0f, -1.0f, 1.0f);
            PaddleInput.Y = FMath::Clamp(1.0f - (MouseY / FMath::Max(1, ViewHeight)) * 2.0f, -1.0f, 1.0f);
            bAbsolutePaddle = true;
        }
    }
    if (!bAbsolutePaddle)
    {
        // SENSIBILITE (menu Options) : multiplie UNIQUEMENT les axes RELATIFS
        // clavier/manette. Souris et tactile sont des CIBLES absolues : les
        // multiplier deplacerait la cible visee, jamais la vitesse — interdit.
        PaddleInput *= FRicocheyUserSettings::Sensitivity;
    }
    // Contrôle unique : 1 doigt VISE (glissé relatif), 2 doigts AVANCENT,
    // 3 doigts BOOSTENT. Jamais d'auto-avance : sans 2e doigt, on n'avance pas.
    const bool bTouchAdvance = TouchCount >= 2;
    const bool bTouchBoost = TouchCount >= 3;
    Tunnel->SetPaddleInput(PaddleInput.X, PaddleInput.Y, bAbsolutePaddle);
    Tunnel->SetAdvancePressed(bAdvanceHeld || bTouchAdvanceHeld || bTouchAdvance);
    Tunnel->SetBoostPressed(bBoostHeld || bTouchBoostHeld || bTouchBoost);
}

#if !UE_BUILD_SHIPPING
void ARicocheyPlayerController::QueueCaptureStep(const float DelaySeconds)
{
    if (GetWorld() != nullptr)
    {
        GetWorldTimerManager().SetTimer(CaptureTimer, this, &ARicocheyPlayerController::RunCaptureStep, DelaySeconds, false);
    }
}

void ARicocheyPlayerController::RunCaptureStep()
{
    switch (CaptureStep++)
    {
    case 0:
        CaptureFrame(TEXT("01_title_wide"));
        QueueCaptureStep(2.0f);
        break;
    case 1:
        ApplyDesktopResolution(FIntPoint(1376, 1032));
        QueueCaptureStep(2.5f);
        break;
    case 2:
        ShowMap();
        QueueCaptureStep(1.0f);
        break;
    case 3:
        CaptureFrame(TEXT("02_map_wide"));
        QueueCaptureStep(1.0f);
        break;
    case 4:
        ShowEditor();
        if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
        {
            Tunnel->ConfigureQaEditorCaptureStage();
        }
        QueueCaptureStep(3.0f);
        break;
    case 5:
        CaptureFrame(TEXT("03_editor_wide"));
        QueueCaptureStep(1.0f);
        break;
    case 6:
        if (bCaptureEditorOnly && bExitAfterCaptureSet)
        {
            FPlatformMisc::RequestExit(false);
            break;
        }
        if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
        {
            Tunnel->RestoreQaEditorCaptureStage();
        }
        ReturnToMainMenu();
        ApplyDesktopResolution(FIntPoint(440, 956));
        QueueCaptureStep(2.5f);
        break;
    case 7:
        CaptureFrame(TEXT("05_title_portrait"));
        QueueCaptureStep(1.0f);
        break;
    case 8:
        ApplyDesktopResolution(FIntPoint(1032, 1376));
        QueueCaptureStep(2.5f);
        break;
    case 9:
        ShowOptions();
        QueueCaptureStep(1.0f);
        break;
    case 10:
        CaptureFrame(TEXT("04_options_portrait"));
        QueueCaptureStep(1.0f);
        break;
    case 11:
        ReturnToMainMenu();
        ApplyDesktopResolution(FIntPoint(956, 440));
        QueueCaptureStep(2.5f);
        break;
    case 12:
        StartSelectedMode();
#if !UE_BUILD_SHIPPING
        if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
        {
            Tunnel->SetStageForAdmin(CaptureStage - 1);
            // Référence Godot : caméra au départ, bille à z=1250. Le premier
            // mur reste à moyenne distance et la petite sphère reste visible.
            Tunnel->SetQaCaptureState(0.0, 1250.0f, 1000, 139.0f, true);
        }
#endif
        QueueCaptureStep(3.0f);
        break;
    case 13:
        CaptureFrame(TEXT("06_gameplay_advance"));
        QueueCaptureStep(1.0f);
        break;
    case 14:
#if !UE_BUILD_SHIPPING
        if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
        {
            Tunnel->SetQaCaptureState(0.0, 1250.0f, 1000, 139.0f, true);
        }
#endif
        bAdvanceHeld = true;
        bBoostHeld = true;
        QueueCaptureStep(2.0f);
        break;
    case 15:
        CaptureFrame(TEXT("07_gameplay_boost"));
        QueueCaptureStep(1.0f);
        break;
    case 16:
        bAdvanceHeld = false;
        bBoostHeld = false;
        ApplyDesktopResolution(FIntPoint(1376, 774));
#if !UE_BUILD_SHIPPING
        if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
        {
            // Gros plan sans superposition au premier mur : la silhouette de
            // la sphere doit prouver qu'aucun ancien tore n'est encore importe.
            Tunnel->SetQaCaptureState(1250.0, 100.0f, 8888, 42.0f, true);
        }
#endif
        QueueCaptureStep(3.0f);
        break;
    case 17:
        CaptureFrame(TEXT("08_ball_art_closeup"));
        QueueCaptureStep(1.0f);
        break;
    case 18:
        if (bExitAfterCaptureSet)
        {
            FPlatformMisc::RequestExit(false);
        }
        break;
    default:
        break;
    }
}

void ARicocheyPlayerController::CaptureFrame(const TCHAR* Name) const
{
    const FString CaptureDirectory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots"), TEXT("RicocheyQA"));
    IFileManager::Get().MakeDirectory(*CaptureDirectory, true);
    const FString Filename = FPaths::Combine(CaptureDirectory, FString(Name) + TEXT(".png"));
    UE_LOG(LogTemp, Display, TEXT("Ricochey QA capture: %s"), *Filename);
    FScreenshotRequest::RequestScreenshot(Filename, true, false);
}

namespace
{
    // Statistiques de distribution d'un lot de frametimes (ms).
    struct FRicocheyBenchStats
    {
        double Avg = 0.0;
        double Median = 0.0;
        double P95 = 0.0;
        double P99 = 0.0;
        double Min = 0.0;
        double Max = 0.0;
        double StdDev = 0.0;
        double Low1Pct = 0.0; // moyenne du 1% des frames les plus lentes
    };

    FRicocheyBenchStats ComputeRicocheyBenchStats(const TArray<float>& Samples)
    {
        FRicocheyBenchStats Out;
        const int32 N = Samples.Num();
        if (N == 0)
        {
            return Out;
        }
        TArray<float> Sorted = Samples;
        Sorted.Sort();
        double Sum = 0.0;
        for (float V : Samples)
        {
            Sum += V;
        }
        Out.Avg = Sum / N;
        double VarSum = 0.0;
        for (float V : Samples)
        {
            const double D = double(V) - Out.Avg;
            VarSum += D * D;
        }
        Out.StdDev = FMath::Sqrt(VarSum / N);
        Out.Min = Sorted[0];
        Out.Max = Sorted[N - 1];
        auto Percentile = [&Sorted, N](double P) -> double
        {
            const int32 Idx = FMath::Clamp(int32(P * (N - 1) + 0.5), 0, N - 1);
            return Sorted[Idx];
        };
        Out.Median = Percentile(0.50);
        Out.P95 = Percentile(0.95);
        Out.P99 = Percentile(0.99);
        // 1% low = moyenne du centile le plus lent (haut du tableau trie).
        const int32 LowCount = FMath::Max(1, N / 100);
        double LowSum = 0.0;
        for (int32 i = N - LowCount; i < N; ++i)
        {
            LowSum += Sorted[i];
        }
        Out.Low1Pct = LowSum / LowCount;
        return Out;
    }
}

void ARicocheyPlayerController::ArmBench()
{
    bBenchPending = false;
    bBenchActive = true;
    ARicocheyTunnelPawn* Tunnel = GetTunnelPawn();
    if (Tunnel == nullptr)
    {
        bBenchActive = false;
        return;
    }
    StartSelectedMode();
    Tunnel->SetStageForAdmin(BenchPendingStage);
    Tunnel->SetAutoPilot(true);
    Tunnel->SetAutoPilotSabotage(false);
    // -RicocheyBenchStatic : bench en regime permanent sur UN stage (queue de
    // latence stable). Sans ce flag le pilote traverse les stages, ce qui est
    // representatif du vrai jeu mais rend p99/1% low variables d'un run a l'autre.
    Tunnel->SetAutoPilotHold(FParse::Param(FCommandLine::Get(), TEXT("RicocheyBenchStatic")));
    // Audio/musique coupes : evite la variance d'un device audio headless et
    // isole le cout rendu/CPU jeu. (Cout audio negligeable et separable.)
    Tunnel->SetAudioEnabled(false);
    Tunnel->SetMusicEnabled(false);

    // Boucle non bornee : desactiver cap/vsync/lissage pour lire le vrai
    // frametime (souvent GPU-limite). Development-only, aucune persistance.
    if (IConsoleVariable* MaxFps = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
    {
        MaxFps->Set(TEXT("0"), ECVF_SetByCode);
    }
    if (IConsoleVariable* VSync = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync")))
    {
        VSync->Set(TEXT("0"), ECVF_SetByCode);
    }
    if (GEngine != nullptr)
    {
        GEngine->bSmoothFrameRate = false;
        GEngine->bUseFixedFrameRate = false;
    }

    const int32 CurrentStage = Tunnel->GetSimulationState().Stage;
    BenchStageMin = CurrentStage;
    BenchStageMax = CurrentStage;
    BenchTexVramMinMiB = TNumericLimits<double>::Max();
    BenchTexVramMaxMiB = 0.0;
    BenchTexVramSumMiB = 0.0;
    BenchRejectedSeconds = 0.0;
    BenchRejectedFrames = 0;
    BenchFrameMs.Reset();
    BenchGameMs.Reset();
    BenchRenderMs.Reset();
    BenchGpuMs.Reset();
    bBenchMeasuring = false;
    BenchArmTime = FPlatformTime::Seconds();
    UE_LOG(LogTemp, Display,
        TEXT("Ricochey bench armed: pack=%d stage=%d — warmup %.0f s puis fenetre %.0f s"),
        Tunnel->GetLevelPack().Num(), CurrentStage + 1, BenchWarmupSeconds, BenchWindowSeconds);
}

void ARicocheyPlayerController::TickBench(float /*DeltaSeconds*/)
{
    const double Now = FPlatformTime::Seconds();
    if (!bBenchMeasuring)
    {
        // Le warmup absorbe la compilation de shaders et le streaming initial :
        // ces hitches de premiere frappe ne doivent pas polluer les stats. On
        // exige le plancher de temps ET la fin de la compilation de shaders
        // (cache PSO froid), avec un plafond dur pour ne jamais bloquer.
        const bool bShadersReady =
            (GShaderCompilingManager == nullptr) || !GShaderCompilingManager->IsCompiling();
        const double Elapsed = Now - BenchArmTime;
        if (Elapsed >= BenchWarmupSeconds && (bShadersReady || Elapsed >= BenchWarmupSeconds + 30.0))
        {
            bBenchMeasuring = true;
            BenchMeasureStartTime = Now;
            BenchLastSampleTime = Now;
            UE_LOG(LogTemp, Display,
                TEXT("Ricochey bench: mesure demarree (%.0f s, shaders %s)"),
                BenchWindowSeconds, bShadersReady ? TEXT("prets") : TEXT("plafond atteint"));
        }
        return;
    }

    // Frametime reel = temps mur entre deux ticks jeu (1 tick == 1 frame).
    const double PrevSampleTime = BenchLastSampleTime;
    BenchLastSampleTime = Now;
    const float FrameMs = float((Now - PrevSampleTime) * 1000.0);
    if (FrameMs >= 10000.0f)
    {
        // Stall catastrophique (TDR, compile PSO tardif, suspend) : on ne le
        // range NULLE PART dans la distribution, mais on retranche sa duree de
        // la fenetre pour garder avgFps == 1000/avgMs, et on le compte a part.
        BenchRejectedSeconds += (Now - PrevSampleTime);
        ++BenchRejectedFrames;
    }
    else if (FrameMs > 0.0f)
    {
        BenchFrameMs.Add(FrameMs);
        // Memes compteurs que `stat unit` : cycles -> ms. Le GPU passe par
        // RHIGetGPUFrameCycles (0 si le timing GPU est indisponible).
        BenchGameMs.Add(float(FPlatformTime::ToMilliseconds(GGameThreadTime)));
        BenchRenderMs.Add(float(FPlatformTime::ToMilliseconds(GRenderThreadTime)));
        BenchGpuMs.Add(float(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles())));

        FTextureMemoryStats MemStats;
        RHIGetTextureMemoryStats(MemStats);
        const uint64 TexBytes = MemStats.StreamingMemorySize + MemStats.NonStreamingMemorySize;
        if (TexBytes > 0)
        {
            const double TexMiB = double(TexBytes) / (1024.0 * 1024.0);
            BenchTexVramSumMiB += TexMiB;
            BenchTexVramMinMiB = FMath::Min(BenchTexVramMinMiB, TexMiB);
            BenchTexVramMaxMiB = FMath::Max(BenchTexVramMaxMiB, TexMiB);
        }
    }

    if (ARicocheyTunnelPawn* Tunnel = GetTunnelPawn())
    {
        const int32 CurrentStage = Tunnel->GetSimulationState().Stage;
        BenchStageMin = FMath::Min(BenchStageMin, CurrentStage);
        BenchStageMax = FMath::Max(BenchStageMax, CurrentStage);
        // God mode : pas de game over attendu, mais on purge les evenements
        // latches par securite pour ne rien laisser fuir apres le bench.
        int32 DummyScore = 0;
        int32 DummyStage = 0;
        Tunnel->ConsumeVictoryEvent(DummyScore, DummyStage);
        Tunnel->ConsumeGameOverEvent(DummyScore, DummyStage);
    }

    if (Now - BenchMeasureStartTime >= BenchWindowSeconds)
    {
        FinalizeBench();
    }
}

void ARicocheyPlayerController::FinalizeBench()
{
    bBenchActive = false;
    bBenchMeasuring = false;

    const int32 N = BenchFrameMs.Num();
    if (N < 2)
    {
        // Jeton d'ERREUR distinct de RICOCHEY_BENCH_SUMMARY : le wrapper ne
        // doit jamais prendre un run degenere pour une ligne de zeros valide.
        UE_LOG(LogTemp, Error, TEXT("RICOCHEY_BENCH_ERROR error=no_frames frames=%d"), N);
        // Sortie forcee : le teardown gracieux de l'editeur -game prend des
        // minutes ; les rapports sont deja ecrits, on coupe net.
        FPlatformMisc::RequestExit(true);
        return;
    }

    const FRicocheyBenchStats Frame = ComputeRicocheyBenchStats(BenchFrameMs);
    const FRicocheyBenchStats Game = ComputeRicocheyBenchStats(BenchGameMs);
    const FRicocheyBenchStats Render = ComputeRicocheyBenchStats(BenchRenderMs);
    // Le GPU renvoie 0 cycle quand le timing GPU est indisponible : ces zeros
    // ne sont PAS de vraies frames a 0 ms, on les exclut de la moyenne. Si
    // aucun echantillon valide, on emet un sentinel (-1) au lieu d'un faux 0.
    TArray<float> BenchGpuValid;
    BenchGpuValid.Reserve(BenchGpuMs.Num());
    for (float V : BenchGpuMs)
    {
        if (V > 0.0f)
        {
            BenchGpuValid.Add(V);
        }
    }
    const bool bGpuTimingValid = BenchGpuValid.Num() > 0;
    const FRicocheyBenchStats Gpu = ComputeRicocheyBenchStats(BenchGpuValid);
    const double GpuAvgOut = bGpuTimingValid ? Gpu.Avg : -1.0;
    const double GpuP99Out = bGpuTimingValid ? Gpu.P99 : -1.0;
    const double GpuMaxOut = bGpuTimingValid ? Gpu.Max : -1.0;

    // Fenetre reellement mesuree = span - temps des frames rejetees (>10 s),
    // pour que avgFps reste coherent avec la distribution conservee.
    const double MeasuredSeconds =
        FMath::Max(0.0, (BenchLastSampleTime - BenchMeasureStartTime) - BenchRejectedSeconds);
    const double AvgFps = MeasuredSeconds > 0.0 ? double(N) / MeasuredSeconds : 0.0;
    const double Low1PctFps = Frame.Low1Pct > 0.0 ? 1000.0 / Frame.Low1Pct : 0.0;

    // Stabilite longue : derive = moyenne(dernier 20%) - moyenne(premier 20%),
    // en % de la moyenne globale ; hitches = frames > 2x la mediane.
    const int32 Fifth = FMath::Max(1, N / 5);
    double FirstSum = 0.0;
    double LastSum = 0.0;
    for (int32 i = 0; i < Fifth; ++i)
    {
        FirstSum += BenchFrameMs[i];
    }
    for (int32 i = N - Fifth; i < N; ++i)
    {
        LastSum += BenchFrameMs[i];
    }
    const double FirstAvg = FirstSum / Fifth;
    const double LastAvg = LastSum / Fifth;
    const double DriftPct = Frame.Avg > 0.0 ? (LastAvg - FirstAvg) / Frame.Avg * 100.0 : 0.0;
    const double HitchThreshold = Frame.Median * 2.0;
    int32 Hitches = 0;
    for (float V : BenchFrameMs)
    {
        if (V > HitchThreshold)
        {
            ++Hitches;
        }
    }

    const double AvgTexVramMiB = BenchTexVramSumMiB / N;
    const double MinTexVramMiB = (BenchTexVramMinMiB == TNumericLimits<double>::Max()) ? 0.0 : BenchTexVramMinMiB;

    FIntPoint Res(0, 0);
    if (GEngine != nullptr && GEngine->GameViewport != nullptr && GEngine->GameViewport->Viewport != nullptr)
    {
        Res = GEngine->GameViewport->Viewport->GetSizeXY();
    }

    // Ligne machine-parsable (le wrapper bench_linux.sh la recolte).
    UE_LOG(LogTemp, Display,
        TEXT("RICOCHEY_BENCH_SUMMARY res=%dx%d stageStart=%d stageEnd=%d frames=%d seconds=%.2f ")
        TEXT("avgFps=%.1f avgMs=%.2f medMs=%.2f p95Ms=%.2f p99Ms=%.2f low1pctMs=%.2f low1pctFps=%.1f ")
        TEXT("minMs=%.2f maxMs=%.2f stddevMs=%.2f gameMs=%.2f renderMs=%.2f gpuMs=%.2f gpuMaxMs=%.2f ")
        TEXT("gpuTimingValid=%d hitches=%d rejected=%d driftPct=%.2f texVramMiB=%.0f"),
        Res.X, Res.Y, BenchStageMin + 1, BenchStageMax + 1, N, MeasuredSeconds,
        AvgFps, Frame.Avg, Frame.Median, Frame.P95, Frame.P99, Frame.Low1Pct, Low1PctFps,
        Frame.Min, Frame.Max, Frame.StdDev, Game.Avg, Render.Avg, GpuAvgOut, GpuMaxOut,
        bGpuTimingValid ? 1 : 0, Hitches, BenchRejectedFrames, DriftPct, AvgTexVramMiB);

    // Rapport durable : JSON de synthese + CSV brut (re-derivation/plot).
    const FString BenchDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Bench"));
    IFileManager::Get().MakeDirectory(*BenchDir, true);
    const FString Tag = FString::Printf(TEXT("%dx%d_stage%d"), Res.X, Res.Y, BenchStageMin + 1);

    FString Json;
    Json += TEXT("{\n");
    Json += FString::Printf(TEXT("  \"resolution\": \"%dx%d\",\n"), Res.X, Res.Y);
    Json += FString::Printf(TEXT("  \"stageStart\": %d,\n"), BenchStageMin + 1);
    Json += FString::Printf(TEXT("  \"stageEnd\": %d,\n"), BenchStageMax + 1);
    Json += FString::Printf(TEXT("  \"frames\": %d,\n"), N);
    Json += FString::Printf(TEXT("  \"seconds\": %.3f,\n"), MeasuredSeconds);
    Json += FString::Printf(TEXT("  \"avgFps\": %.2f,\n"), AvgFps);
    Json += FString::Printf(TEXT("  \"low1pctFps\": %.2f,\n"), Low1PctFps);
    Json += FString::Printf(
        TEXT("  \"frameMs\": { \"avg\": %.3f, \"median\": %.3f, \"p95\": %.3f, \"p99\": %.3f, \"min\": %.3f, \"max\": %.3f, \"stddev\": %.3f, \"low1pct\": %.3f },\n"),
        Frame.Avg, Frame.Median, Frame.P95, Frame.P99, Frame.Min, Frame.Max, Frame.StdDev, Frame.Low1Pct);
    Json += FString::Printf(TEXT("  \"gameThreadMs\": %.3f,\n"), Game.Avg);
    Json += FString::Printf(TEXT("  \"renderThreadMs\": %.3f,\n"), Render.Avg);
    Json += FString::Printf(TEXT("  \"gpuTimingValid\": %s,\n"), bGpuTimingValid ? TEXT("true") : TEXT("false"));
    Json += FString::Printf(TEXT("  \"gpuMs\": { \"avg\": %.3f, \"p99\": %.3f, \"max\": %.3f },\n"), GpuAvgOut, GpuP99Out, GpuMaxOut);
    Json += FString::Printf(TEXT("  \"hitches\": %d,\n"), Hitches);
    Json += FString::Printf(TEXT("  \"rejectedFrames\": %d,\n"), BenchRejectedFrames);
    Json += FString::Printf(TEXT("  \"driftPct\": %.3f,\n"), DriftPct);
    Json += FString::Printf(TEXT("  \"texVramMiB\": { \"avg\": %.1f, \"min\": %.1f, \"max\": %.1f }\n"),
        AvgTexVramMiB, MinTexVramMiB, BenchTexVramMaxMiB);
    Json += TEXT("}\n");
    FFileHelper::SaveStringToFile(Json, *FPaths::Combine(BenchDir, FString::Printf(TEXT("bench_%s.json"), *Tag)));

    FString Csv = TEXT("frame,frameMs,gameMs,renderMs,gpuMs\n");
    for (int32 i = 0; i < N; ++i)
    {
        Csv += FString::Printf(TEXT("%d,%.3f,%.3f,%.3f,%.3f\n"),
            i,
            BenchFrameMs[i],
            BenchGameMs.IsValidIndex(i) ? BenchGameMs[i] : 0.0f,
            BenchRenderMs.IsValidIndex(i) ? BenchRenderMs[i] : 0.0f,
            BenchGpuMs.IsValidIndex(i) ? BenchGpuMs[i] : 0.0f);
    }
    FFileHelper::SaveStringToFile(Csv, *FPaths::Combine(BenchDir, FString::Printf(TEXT("bench_%s.csv"), *Tag)));

    UE_LOG(LogTemp, Display, TEXT("Ricochey bench: rapport ecrit -> %s (bench_%s.json / .csv)"), *BenchDir, *Tag);
    // Sortie forcee : evite le teardown lent de l'editeur -game (rapports
    // deja flushes sur disque juste au-dessus).
    FPlatformMisc::RequestExit(true);
}
#endif
