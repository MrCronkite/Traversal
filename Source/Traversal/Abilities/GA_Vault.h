#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GA_Vault.generated.h"

class AController;
class UAnimMontage;
class UTraversalObstacleComponent;

USTRUCT(BlueprintType)
struct FVaultAnimationSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vault", meta = (ClampMin = "0"))
	float ReferenceHeight = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vault")
	TObjectPtr<UAnimMontage> StandingMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vault")
	TObjectPtr<UAnimMontage> RunningMontage = nullptr;
};

UCLASS()
class TRAVERSAL_API UGA_Vault : public UGameplayAbility
{
	GENERATED_BODY()

  public:
	UGA_Vault();

  protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                             const FGameplayAbilityActivationInfo ActivationInfo,
	                             const FGameplayEventData* TriggerEventData) override;

	UPROPERTY(EditDefaultsOnly, Category = "Vault", meta = (ClampMin = "0", Units = "cm"))
	float HeightTolerance = 20.f;

	UPROPERTY(EditDefaultsOnly, Category = "Vault", meta = (ClampMin = "0"))
	float RunSpeedThreshold = 300.f;

	UPROPERTY(EditDefaultsOnly, Category = "Vault")
	TArray<FVaultAnimationSet> VaultAnimations;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                        const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility,
	                        bool bWasCancelled) override;

  private:
	TWeakObjectPtr<UTraversalObstacleComponent> FrozenObstacle;

	UFUNCTION()
	void OnVaultCompleted();

	UFUNCTION()
	void OnVaultInterrupted();

	TWeakObjectPtr<AController> VaultController;
	TWeakObjectPtr<AActor> IgnoredObstacle;
	FVector ExpectedFeet = FVector::ZeroVector;
	bool bVaultActive = false;

	UAnimMontage* SelectVaultMontage(float Height, float Speed) const;
};
