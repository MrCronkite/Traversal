#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GA_Mantle.generated.h"

/** Handles climbing onto a valid ledge. */
UCLASS()
class TRAVERSAL_API UGA_Mantle : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_Mantle();

protected:
	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData
	) override;
};