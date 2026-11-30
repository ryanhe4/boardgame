#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "DoEMcpProbeTypes.generated.h"

/**
 * Probe classes for checking the built-in Unreal MCP toolsets end to end (#19, docs/agents/unreal-mcp.md).
 * They live in the editor module, so no game or Shipping build contains them.
 * Assets made from them are temporary and deleted after each check.
 */

/** An enum property for the DataAsset probe. */
UENUM()
enum class EDoEMcpProbeKind : uint8
{
	First,
	Second,
	Third,
};

/** A struct property for the DataAsset probe. */
USTRUCT()
struct FDoEMcpProbeEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Probe")
	FName Label;

	UPROPERTY(EditAnywhere, Category = "Probe")
	int32 Count = 0;
};

/** A C++ base actor to make a Blueprint child of over MCP. */
UCLASS(Blueprintable, NotPlaceable)
class ADoEMcpProbeActor : public AActor
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Probe")
	int32 ProbeValue = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Probe")
	EDoEMcpProbeKind ProbeKind = EDoEMcpProbeKind::First;
};

/** A DataAsset with one property of each kind content DataAssets use. */
UCLASS()
class UDoEMcpProbeAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Probe")
	int32 Number = 0;

	UPROPERTY(EditAnywhere, Category = "Probe")
	EDoEMcpProbeKind Kind = EDoEMcpProbeKind::First;

	UPROPERTY(EditAnywhere, Category = "Probe")
	TArray<int32> Numbers;

	UPROPERTY(EditAnywhere, Category = "Probe")
	FDoEMcpProbeEntry Entry;

	UPROPERTY(EditAnywhere, Category = "Probe")
	TSoftObjectPtr<UObject> SoftRef;
};
