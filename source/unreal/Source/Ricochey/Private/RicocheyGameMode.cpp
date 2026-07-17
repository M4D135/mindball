#include "RicocheyGameMode.h"

#include "RicocheyPlayerController.h"
#include "RicocheyTunnelPawn.h"

ARicocheyGameMode::ARicocheyGameMode()
{
    DefaultPawnClass = ARicocheyTunnelPawn::StaticClass();
    PlayerControllerClass = ARicocheyPlayerController::StaticClass();
}
