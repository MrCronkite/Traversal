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
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                             const FGameplayAbilityActivationInfo ActivationInfo,
	                             const FGameplayEventData* TriggerEventData) override;

	/** Minimum supported mantle height in centimeters. */
	UPROPERTY(EditDefaultsOnly, Category = "Mantle|Settings", meta = (ClampMin = "0.0"))
	float MinMantleHeight = 70.0f;

	/** Maximum supported mantle height in centimeters. */
	UPROPERTY(EditDefaultsOnly, Category = "Mantle|Settings", meta = (ClampMin = "0.0"))
	float MaxMantleHeight = 170.0f;

	/** Requires the character to be grounded before mantling. */
	UPROPERTY(EditDefaultsOnly, Category = "Mantle|Settings")
	bool bRequireGrounded = true;
};