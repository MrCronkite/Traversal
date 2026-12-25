#include "GA_Mantle.h"
#include "../Traversal.h"

#include "../TraversalCharacter.h"
#include "../Components/TraversalComponent.h"
#include "../Components/TraversalObstacleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Animation/AnimMontage.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "MotionWarpingComponent.h"

namespace
{
const FName MantleWarpTargetName(TEXT("MantleTarget"));
}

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
		UE_LOG(LogTraversal, Verbose, TEXT("Mantle: Character is not grounded"));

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
		UE_LOG(LogTraversal, Verbose, TEXT("Mantle: No obstacle detected"));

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
	UTraversalObstacleComponent* ObstacleComponent =
	    ObstacleActor->FindComponentByClass<UTraversalObstacleComponent>();

	if (!ObstacleComponent || !ObstacleComponent->CanMantle())
	{
		UE_LOG(LogTraversal, Verbose, TEXT("Mantle: Obstacle is not allowed"));

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Find the upper surface of the obstacle.
	FHitResult TopHit;
	float ObstacleHeight = 0.0f;

	if (!TraversalComponent->FindObstacleTop(ObstacleHit, TopHit, ObstacleHeight))
	{
		UE_LOG(LogTraversal, Verbose, TEXT("Mantle: No valid top surface"));

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UE_LOG(LogTraversal, Verbose, TEXT("Mantle: Detected height: %.1f cm"), ObstacleHeight);

	// Validate the supported mantle height.
	if (ObstacleHeight < MinMantleHeight || ObstacleHeight > MaxMantleHeight)
	{
		UE_LOG(LogTraversal, Verbose, TEXT("Mantle: Height out of range: %.1f cm"), ObstacleHeight);

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Find a safe landing position on top of the obstacle.
	FVector TargetFeetLocation;
	FVector TargetCapsuleLocation;

	if (!TraversalComponent->FindMantleLanding(ObstacleHit, TopHit, TargetFeetLocation, TargetCapsuleLocation))
	{
		UE_LOG(LogTraversal, Verbose, TEXT("Mantle: No safe landing position"));

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Select the montage closest to the detected obstacle height.
	UAnimMontage* SelectedMontage = SelectMantleMontage(ObstacleHeight);

	if (!IsValid(SelectedMontage))
	{
		UE_LOG(LogTraversal, Warning, TEXT("Mantle: No valid animation montage"));

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UE_LOG(LogTraversal, Verbose, TEXT("Mantle: Selected montage: %s"), *SelectedMontage->GetName());

	// Validate the motion warping component before committing.
	UMotionWarpingComponent* MotionWarpingComponent = Character->GetMotionWarpingComponent();

	if (!IsValid(MotionWarpingComponent))
	{
		UE_LOG(LogTraversal, Error, TEXT("Mantle: Motion Warping Component is missing"));

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	TArray<FMotionWarpingWindowData> Windows;
	UMotionWarpingUtilities::GetMotionWarpingWindowsForWarpTargetFromAnimation(
	    SelectedMontage, MantleWarpTargetName, Windows);
	if (Windows.IsEmpty() || !SelectedMontage->HasRootMotion())
	{
		UE_LOG(LogTraversal, Warning, TEXT("Mantle: Check MantleTarget window and root motion on %s"),
		       *SelectedMontage->GetName());
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Commit only after validating the obstacle
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UE_LOG(LogTraversal, Verbose, TEXT("Mantle: Landing feet: %s"), *TargetFeetLocation.ToString());

	UE_LOG(LogTraversal, Verbose, TEXT("Mantle: Landing capsule: %s"), *TargetCapsuleLocation.ToString());

	UE_LOG(LogTraversal, Verbose, TEXT("Mantle: Valid obstacle: %s, Distance: %.1f cm"), *ObstacleActor->GetName(),
	       ObstacleHit.Distance);

	// Face the obstacle directly.
	if (ObstacleComponent->FreezeForTraversal(ObstacleHit.GetComponent(), Character))
	{
		FrozenObstacle = ObstacleComponent;
	}

	const FVector TargetDirection = -ObstacleHit.ImpactNormal.GetSafeNormal2D();

	const FRotator TargetRotation = TargetDirection.Rotation();

	// Set the target used by the Motion Warping notify state.
	MotionWarpingComponent->AddOrUpdateWarpTargetFromLocationAndRotation(MantleWarpTargetName, TargetFeetLocation,
	                                                                     TargetRotation);

	// Allow vertical root motion during mantling.
	UCharacterMovementComponent* MovementComponent = Character->GetCharacterMovement();

	MovementComponent->StopMovementImmediately();
	MovementComponent->SetMovementMode(MOVE_Flying);

	bMantleMovementActive = true;

	ExpectedCapsuleLocation = TargetCapsuleLocation;

	MantleController = Character->GetController();
	if (AController* Controller = MantleController.Get())
	{
		Controller->SetIgnoreMoveInput(true);
	}

	// Create the asynchronous montage task.
	UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
	    this, NAME_None, SelectedMontage, 1.0f, NAME_None, true, 1.0f, 0.0f, true);

	if (!MontageTask)
	{
		UE_LOG(LogTraversal, Error, TEXT("Mantle: Failed to create montage task"));

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Bind montage completion and interruption events.
	MontageTask->OnCompleted.AddDynamic(this, &UGA_Mantle::OnMontageCompleted);
	MontageTask->OnInterrupted.AddDynamic(this, &UGA_Mantle::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &UGA_Mantle::OnMontageInterrupted);

	UE_LOG(LogTraversal, Verbose, TEXT("Mantle: Starting montage"));

	MontageTask->ReadyForActivation();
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

void UGA_Mantle::OnMontageCompleted()
{
	if (!IsActive())
	{
		return;
	}

	UE_LOG(LogTraversal, Verbose, TEXT("Mantle: Montage completed"));

	const ATraversalCharacter* Character = Cast<ATraversalCharacter>(GetAvatarActorFromActorInfo());

	if (IsValid(Character))
	{
		const FVector ActualLocation = Character->GetActorLocation();

		const float HorizontalError = FVector::Dist2D(ExpectedCapsuleLocation, ActualLocation);

		const float VerticalError = ActualLocation.Z - ExpectedCapsuleLocation.Z;

		const float TotalError = FVector::Dist(ExpectedCapsuleLocation, ActualLocation);

		UE_LOG(LogTraversal, Verbose, TEXT("Mantle: Expected position: %s"), *ExpectedCapsuleLocation.ToString());

		UE_LOG(LogTraversal, Verbose, TEXT("Mantle: Actual position: %s"), *ActualLocation.ToString());

		UE_LOG(LogTraversal, Verbose, TEXT("Mantle: Error XY: %.2f cm | Z: %.2f cm | Total: %.2f cm"), HorizontalError,
		       VerticalError, TotalError);
	}

	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UGA_Mantle::OnMontageInterrupted()
{
	if (!IsActive())
	{
		return;
	}

	UE_LOG(LogTraversal, Warning, TEXT("Mantle: Montage interrupted"));

	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
}

void UGA_Mantle::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
                            const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility,
                            bool bWasCancelled)
{
	if (bMantleMovementActive)
	{
		bMantleMovementActive = false;

		if (AController* Controller = MantleController.Get())
		{
			Controller->SetIgnoreMoveInput(false);
		}
		MantleController.Reset();

		ATraversalCharacter* Character = Cast<ATraversalCharacter>(GetAvatarActorFromActorInfo());

		if (IsValid(Character))
		{
			UMotionWarpingComponent* MotionWarpingComponent = Character->GetMotionWarpingComponent();

			if (IsValid(MotionWarpingComponent))
			{
				MotionWarpingComponent->RemoveWarpTarget(MantleWarpTargetName);
			}

			UCharacterMovementComponent* MovementComponent = Character->GetCharacterMovement();

			if (IsValid(MovementComponent) && MovementComponent->MovementMode == MOVE_Flying)
			{
				MovementComponent->StopMovementImmediately();
				MovementComponent->SetMovementMode(MOVE_Falling);
			}
		}

		UE_LOG(LogTraversal, Verbose, TEXT("Mantle: Movement restored"));
	}

	if (auto* Frozen = FrozenObstacle.Get())
	{
		Frozen->FinishTraversal(!bWasCancelled);
	}
	FrozenObstacle.Reset();

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
