#include "Game/DoEGameMode.h"

#include "Game/DoEPlayerController.h"
#include "Game/DoEPlayerState.h"

ADoEGameMode::ADoEGameMode()
{
	PlayerControllerClass = ADoEPlayerController::StaticClass();
	PlayerStateClass = ADoEPlayerState::StaticClass();
}
