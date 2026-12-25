#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GA_Mantle.generated.h"

class AController;
class UAnimMontage;
class UTraversalObstacleComponent;

/** Associates a mantle montage with its authored obstacle height. */
USTRUCT(BlueprintType)
struct FMantleAnimation
{
	GENERATED_BODY()

	/** Obstacle height in centimeters for which the animation was authored. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mantle", meta = (ClampMin = "0.0"))
	float ReferenceHeight = 100.0f;

	/** Montage played when this animation is selected. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mantle")
	TObjectPtr<UAnimMontage> Montage = nullptr;
};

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

	/** Restores movement and removes the warp target when the ability ends. */
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                        const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility,
	                        bool bWasCancelled) override;

	/** Minimum supported mantle height in centimeters. */
	UPROPERTY(EditDefaultsOnly, Category = "Mantle|Settings", meta = (ClampMin = "0.0"))
	float MinMantleHeight = 70.0f;

	/** Maximum supported mantle height in centimeters. */
	UPROPERTY(EditDefaultsOnly, Category = "Mantle|Settings", meta = (ClampMin = "0.0"))
	float MaxMantleHeight = 170.0f;

	/** Requires the character to be grounded before mantling. */
	UPROPERTY(EditDefaultsOnly, Category = "Mantle|Settings")
	bool bRequireGrounded = true;

	/** Available mantle montages and their reference heights. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mantle|Animations")
	TArray<FMantleAnimation> MantleAnimations;

  private:
	TWeakObjectPtr<UTraversalObstacleComponent> FrozenObstacle;

	/** Returns the valid montage closest to the measured obstacle height. */
	UAnimMontage* SelectMantleMontage(float ObstacleHeight) const;

	/** Called when the mantle montage finishes successfully. */
	UFUNCTION()
	void OnMontageCompleted();

	/** Called when the mantle montage is interrupted or cancelled. */
	UFUNCTION()
	void OnMontageInterrupted();

	/** Tracks whether this ability changed the character's movement mode. */
	bool bMantleMovementActive = false;

	/** Expected capsule position used to measure mantle accuracy. */
	FVector ExpectedCapsuleLocation = FVector::ZeroVector;

	TWeakObjectPtr<AController> MantleController;
};