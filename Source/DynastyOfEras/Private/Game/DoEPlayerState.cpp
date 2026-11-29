#include "Game/DoEPlayerState.h"

#include "AbilitySystemComponent.h"
#include "GAS/DoEActionAbility.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"

ADoEPlayerState::ADoEPlayerState()
{
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	// Turn-based and server-only: no GameplayEffect replication needed; attributes and tags still replicate to all.
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	AttributeSet = CreateDefaultSubobject<UDoEAttributeSet>(TEXT("AttributeSet"));

	// PlayerState defaults to a low update rate; attributes and tags should reach clients promptly.
	SetNetUpdateFrequency(100.f);
}

UAbilitySystemComponent* ADoEPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ADoEPlayerState::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
}

void ADoEPlayerState::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		for (const TSubclassOf<UDoEActionAbility>& Ability : ActionAbilities)
		{
			if (Ability)
			{
				AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(Ability, 1, INDEX_NONE, this));
			}
		}
	}
}

FDoEActionResult ADoEPlayerState::ServerHandleAction(FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)
{
	FDoEActionResult Result;

	if (!HasAuthority())
	{
		Result.Rejection = EDoEActionRejection::NotServer;
		return Result;
	}

	if (!EventTag.MatchesTag(DoETags::Event_Action) || EventTag == DoETags::Event_Action)
	{
		Result.Rejection = EDoEActionRejection::NotActionEvent;
		return Result;
	}

	FGameplayEventData Payload;
	Payload.EventTag = EventTag;
	Payload.Instigator = this;
	Payload.Target = this;
	Payload.TargetData = TargetData;

	Result.bActivated = AbilitySystemComponent->HandleGameplayEvent(EventTag, &Payload) > 0;
	if (!Result.bActivated)
	{
		// The turn gate itself lives on the action Abilities (ActivationRequiredTags); this only names the reason.
		Result.Rejection = AbilitySystemComponent->HasMatchingGameplayTag(DoETags::State_Turn_Active)
			? EDoEActionRejection::NoAbilityActivated
			: EDoEActionRejection::TurnNotActive;
	}
	return Result;
}
