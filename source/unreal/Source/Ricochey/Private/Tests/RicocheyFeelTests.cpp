#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheySimulation.h"

// Feel de l'oracle (vague 2) : spin persistant, chanfrein 45 degres,
// anti-blocage deterministe, rampes de vitesse par stage.

namespace
{
FRicocheySimulation MakeFeelSimulation(const int32 StageIndex, const int32 Difficulty = 1)
{
    FRicocheySimulation Simulation;
    Simulation.SetDifficulty(Difficulty);
    Simulation.Reset(TEXT("RICOCHEY-FEEL"), ERicocheyRunMode::Episode1);
    Simulation.ResetStage(StageIndex, false);
    Simulation.SetWorldHalfExtents(FVector2D(564.0f, 260.0f));
    Simulation.ClearEvents();
    return Simulation;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySpeedRampTest,
    "Ricochey.Feel.SpeedRamps",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySpeedRampTest::RunTest(const FString& Parameters)
{
    // Table exacte de l'oracle (_ball_speed_cap / _launch_speed).
    FRicocheySimulation Normal = MakeFeelSimulation(0);
    TestEqual(TEXT("Cap stage 1 normal"), Normal.BallSpeedCap(0), 1300.0f, 0.01f);
    TestEqual(TEXT("Cap stage 3 normal"), Normal.BallSpeedCap(2), 1400.0f, 0.01f);
    TestEqual(TEXT("Cap stage 8 normal"), Normal.BallSpeedCap(7), 1700.0f, 0.01f);
    TestEqual(TEXT("Cap stage 20 normal"), Normal.BallSpeedCap(19), 2180.0f, 0.01f);
    TestEqual(TEXT("Cap stage 50 normal"), Normal.BallSpeedCap(49), 2630.0f, 0.01f);
    TestEqual(TEXT("Launch stage 1 normal"), Normal.LaunchSpeed(0), 1120.0f, 0.01f);
    TestEqual(TEXT("Launch stage 8 normal"), Normal.LaunchSpeed(7), 1440.0f, 0.01f);
    // 1900 est le plafond de la BASE ; l'oracle applique ensuite l'escalade par
    // decennie (game.gd:562). Cette attente figeait un bug de portage : le terme
    // manquait, donc la vitesse ne bougeait plus du stage 28 au stage 50.
    TestEqual(TEXT("Launch stage 50 = base plafonnee x escalade decennie"),
        Normal.LaunchSpeed(49), 1900.0f * 1.05f, 0.01f);

    FRicocheySimulation Cool = MakeFeelSimulation(0, 0);
    TestEqual(TEXT("Cap stage 50 cool = x0.90"), Cool.BallSpeedCap(49), 2630.0f * 0.90f, 0.01f);
    FRicocheySimulation Hard = MakeFeelSimulation(0, 2);
    TestEqual(TEXT("Cap stage 50 dur = x1.08 borne 2950"),
        Hard.BallSpeedCap(49), FMath::Min(2630.0f * 1.08f, 2950.0f), 0.01f);
    TestEqual(TEXT("Launch stage 1 cool = x0.8"), Cool.LaunchSpeed(0), 1120.0f * 0.8f, 0.01f);

    // La relance apres un rate utilise la vitesse de lancement du stage.
    FRicocheySimulation Late = MakeFeelSimulation(9);
    Late.SetQaPaddleCollisionState(
        FVector2D(0.90f, 0.70f), FVector2D(-1.0f, -1.0f), 0.5f, -2000.0f);
    Late.StepFixed(FRicocheyInputFrame{});
    TestEqual(TEXT("Un rate relance a la vitesse de lancement du stage"),
        Late.GetState().BallDepthVelocity, Late.LaunchSpeed(9), 0.01f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySpinTest,
    "Ricochey.Feel.SpinAndLift",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySpinTest::RunTest(const FString& Parameters)
{
    // Une raquette en mouvement au moment de la prise transmet lift + spin ;
    // le spin decroit a 0,965 par tick et courbe la trajectoire.
    FRicocheySimulation Simulation = MakeFeelSimulation(0);
    // Trois ticks de mouvement raquette vers +X pour construire le delta lisse.
    for (int32 Tick = 0; Tick < 3; ++Tick)
    {
        FRicocheyInputFrame Move;
        Move.bPaddleAbsolute = true;
        Move.PaddleX = 0.05f * (Tick + 1);
        Move.PaddleY = 0.0f;
        Simulation.StepFixed(Move);
    }
    // Prise : balle posee sur la raquette en mouvement.
    Simulation.SetQaPaddleCollisionState(
        FVector2D(0.15f, 0.0f), FVector2D(0.15f, 0.0f), 0.5f, -1120.0f);
    // SetQaPaddleCollisionState ne touche pas SmoothedPaddleDelta : la prise
    // du tick suivant doit heriter du mouvement accumule.
    FRicocheyInputFrame Hold;
    Hold.bPaddleAbsolute = true;
    Hold.PaddleX = 0.15f;
    Hold.PaddleY = 0.0f;
    Simulation.StepFixed(Hold);
    TestTrue(TEXT("Un catch en mouvement transmet un spin positif"),
        Simulation.GetState().BallSpin.X > 0.0f);
    const float SpinAfterCatch = static_cast<float>(Simulation.GetState().BallSpin.X);

    // Decroissance : 0,965^30 apres 30 ticks de vol.
    FRicocheyInputFrame Idle;
    for (int32 Tick = 0; Tick < 30; ++Tick)
    {
        Simulation.StepFixed(Idle);
    }
    const float ExpectedDecay = SpinAfterCatch * FMath::Pow(0.965f, 30.0f);
    TestEqual(TEXT("Le spin decroit a 0,965 par tick"),
        static_cast<float>(Simulation.GetState().BallSpin.X), ExpectedDecay,
        FMath::Max(0.0005f, ExpectedDecay * 0.02f));

    // Raquette immobile : zero spin (visee propre).
    FRicocheySimulation Still = MakeFeelSimulation(0);
    for (int32 Tick = 0; Tick < 4; ++Tick)
    {
        FRicocheyInputFrame Freeze;
        Freeze.bPaddleAbsolute = true;
        Simulation.StepFixed(Freeze);
    }
    Still.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D::ZeroVector, 0.5f, -1120.0f);
    FRicocheyInputFrame FreezeCatch;
    FreezeCatch.bPaddleAbsolute = true;
    Still.StepFixed(FreezeCatch);
    TestEqual(TEXT("Un catch immobile ne transmet aucun spin"),
        static_cast<float>(Still.GetState().BallSpin.X), 0.0f, 0.0001f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyChamferTest,
    "Ricochey.Feel.ChamferAndAntiPin",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyChamferTest::RunTest(const FString& Parameters)
{
    // Chanfrein 45 degres : taper le bord extreme du cadre devie la balle
    // au-dela du plafond lateral standard, proportionnellement a |vz| — le
    // depassement de 1300 n'est possible que si la balle va plus vite que ca
    // en profondeur (clamp oracle : ±max(1300, |vz|)). Stage tardif, vz 2000.
    // Stage 20 : raquette retrecie a 0,91x — 0,24 reste couvert de justesse.
    FRicocheySimulation Simulation = MakeFeelSimulation(19);
    Simulation.SetQaPaddleCollisionState(
        FVector2D(0.24f, 0.0f), FVector2D::ZeroVector, 0.5f, -2000.0f);
    Simulation.StepFixed(FRicocheyInputFrame{});
    const float ScaleX = 564.0f - 40.0f;
    const float VxWorld = static_cast<float>(Simulation.GetState().BallVelocity.X) * ScaleX;
    TestTrue(TEXT("Un catch au bord extreme depasse le biseau lineaire (chanfrein actif)"),
        VxWorld > 1300.0f);
    TestTrue(TEXT("Le chanfrein reste borne par la vitesse profonde"),
        VxWorld <= 2000.0f + 0.5f);

    // Anti-blocage : volley parfait au centre a la vitesse plafond -> coup
    // lateral de 320 unites monde, alterne selon la parite des volleys.
    FRicocheySimulation Pin = MakeFeelSimulation(0);
    const float Cap = Pin.BallSpeedCap(0);
    Pin.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D::ZeroVector, 0.5f, -Cap);
    Pin.StepFixed(FRicocheyInputFrame{});
    const float FirstKick = static_cast<float>(Pin.GetState().BallVelocity.X) * ScaleX;
    TestEqual(TEXT("Le premier volley parfait au plafond recoit +320"),
        FirstKick, 320.0f, 1.0f);
    Pin.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D::ZeroVector, 0.5f, -Cap);
    Pin.StepFixed(FRicocheyInputFrame{});
    const float SecondKick = static_cast<float>(Pin.GetState().BallVelocity.X) * ScaleX;
    TestEqual(TEXT("Le deuxieme recoit -320 (parite alternee)"),
        SecondKick, -320.0f, 1.0f);
    return true;
}

#endif
