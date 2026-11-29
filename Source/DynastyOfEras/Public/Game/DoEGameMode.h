#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DoEGameMode.generated.h"

/** GameMode C++ base: uses the project PlayerController and PlayerState. Turn flow (#6) is added here later. */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API ADoEGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADoEGameMode();
};
