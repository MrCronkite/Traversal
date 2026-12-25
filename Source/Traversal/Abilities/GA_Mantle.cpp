#include "GA_Mantle.h"

#include "../TraversalCharacter.h"
#include "../Components/TraversalComponent.h"
#include "../Components/TraversalObstacleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimMontage.h"

UGA_Mantle::UGA_Mantle()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

void UGA_Mantle::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
                                 const FGameplayAbilityActivationInfo ActivationInfo,
                                 const FGameplayEventData* TriggerEventData)
{
	// Get the character executing this ability
	ATraversalCharacter* Character = Cast<ATraversalCharacter>(GetAvatarActorFromActorInfo());

	if (!Character)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Check whether the character must be grounded.
	if (bRequireGrounded && !Character->GetCharacterMovement()->IsMovingOnGround())
	{
		UE_LOG(LogTemp, Display, TEXT("Mantle: Character is not grounded"));

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Get the traversal detection component
	const UTraversalComponent* TraversalComponent = Character->GetTraversalComponent();

	if (!TraversalComponent)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Detect an obstacle in front of the character
	FHitResult ObstacleHit;

	if (!TraversalComponent->FindObstacle(ObstacleHit))
	{
		UE_LOG(LogTemp, Display, TEXT("Mantle: No obstacle detected"));

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Get the detected actor
	AActor* ObstacleActor = ObstacleHit.GetActor();

	if (!IsValid(ObstacleActor))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Check whether the obstacle allows mantling
	const UTraversalObstacleComponent* ObstacleComponent =
	    ObstacleActor->FindComponentByClass<UTraversalObstacleComponent>();

	if (!ObstacleComponent || !ObstacleComponent->CanMantle())
	{
		UE_LOG(LogTemp, Display, TEXT("Mantle: Obstacle is not allowed"));

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Find the upper surface of the obstacle.
	FHitResult TopHit;
	float ObstacleHeight = 0.0f;

	if (!TraversalComponent->FindObstacleTop(ObstacleHit, TopHit, ObstacleHeight))
	{
		UE_LOG(LogTemp, Display, TEXT("Mantle: No valid top surface"));

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("Mantle: Detected height: %.1f cm"), ObstacleHeight);

	// Validate the supported mantle height.
	if (ObstacleHeight < MinMantleHeight || ObstacleHeight > MaxMantleHeight)
	{
		UE_LOG(LogTemp, Display, TEXT("Mantle: Height out of range: %.1f cm"), ObstacleHeight);

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Find a safe landing position on top of the obstacle.
	FVector TargetFeetLocation;
	FVector TargetCapsuleLocation;

	if (!TraversalComponent->FindMantleLanding(ObstacleHit, TopHit, TargetFeetLocation, TargetCapsuleLocation))
	{
		UE_LOG(LogTemp, Display, TEXT("Mantle: No safe landing position"));

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Select the montage closest to the detected obstacle height.
	UAnimMontage* SelectedMontage = SelectMantleMontage(ObstacleHeight);

	if (!IsValid(SelectedMontage))
	{
		UE_LOG(LogTemp, Warning, TEXT("Mantle: No valid animation montage"));

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("Mantle: Selected montage: %s"), *SelectedMontage->GetName());

	// Commit only after validating the obstacle
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("Mantle: Landing feet: %s"), *TargetFeetLocation.ToString());

	UE_LOG(LogTemp, Display, TEXT("Mantle: Landing capsule: %s"), *TargetCapsuleLocation.ToString());

	UE_LOG(LogTemp, Display, TEXT("Mantle: Valid obstacle: %s, Distance: %.1f cm"), *ObstacleActor->GetName(),
	       ObstacleHit.Distance);

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

UAnimMontage* UGA_Mantle::SelectMantleMontage(float ObstacleHeight) const
{
	UAnimMontage* BestMontage = nullptr;
	float BestDifference = TNumericLimits<float>::Max();

	for (const FMantleAnimation& Animation : MantleAnimations)
	{
		if (!IsValid(Animation.Montage.Get()))
		{
			continue;
		}

		const float HeightDifference = FMath::Abs(ObstacleHeight - Animation.ReferenceHeight);

		if (HeightDifference < BestDifference)
		{
			BestDifference = HeightDifference;
			BestMontage = Animation.Montage.Get();
		}
	}

	return BestMontage;
}