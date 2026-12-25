#include "GA_Vault.h"
#include "../Traversal.h"

#include "../TraversalCharacter.h"
#include "../Components/TraversalComponent.h"
#include "../Components/TraversalObstacleComponent.h"
#include "Animation/AnimMontage.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MotionWarpingComponent.h"

namespace
{
const FName VaultTargetName(TEXT("VaultTarget"));
}

UGA_Vault::UGA_Vault()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	VaultAnimations.AddDefaulted();
}

UAnimMontage* UGA_Vault::SelectVaultMontage(float Height, float Speed) const
{
	const FVaultAnimationSet* Best = nullptr;
	float BestDifference = TNumericLimits<float>::Max();
	for (const FVaultAnimationSet& Set : VaultAnimations)
	{
		const float Difference = FMath::Abs(Height - Set.ReferenceHeight);
		if (Difference <= HeightTolerance && Difference < BestDifference)
		{
			Best = &Set;
			BestDifference = Difference;
		}
	}

	if (!Best)
	{
		return nullptr;
	}
	return Speed >= RunSpeedThreshold ? Best->RunningMontage.Get() : Best->StandingMontage.Get();
}

void UGA_Vault::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
                               const FGameplayAbilityActivationInfo ActivationInfo,
                               const FGameplayEventData* TriggerEventData)
{
	ATraversalCharacter* Character = Cast<ATraversalCharacter>(GetAvatarActorFromActorInfo());
	const UTraversalComponent* Traversal = IsValid(Character) ? Character->GetTraversalComponent() : nullptr;
	FHitResult Wall;
	if (!Traversal || !Character->GetCharacterMovement()->IsMovingOnGround() || !Traversal->FindObstacle(Wall))
	{
		UE_LOG(LogTraversal, Verbose, TEXT("Vault: No obstacle or character airborne"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	AActor* Obstacle = Wall.GetActor();
	auto* Rules = IsValid(Obstacle) ? Obstacle->FindComponentByClass<UTraversalObstacleComponent>() : nullptr;
	if (!Rules || !Rules->CanVault())
	{
		UE_LOG(LogTraversal, Verbose, TEXT("Vault: Obstacle is not allowed"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	FHitResult Top;
	float Height = 0.f;
	if (!Traversal->FindObstacleTop(Wall, Top, Height))
	{
		UE_LOG(LogTraversal, Verbose, TEXT("Vault: No valid top surface"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const float Speed = Character->GetVelocity().Size2D();
	UAnimMontage* Selected = SelectVaultMontage(Height, Speed);
	UE_LOG(LogTraversal, Verbose, TEXT("Vault: Height %.1f cm | Speed %.1f cm/s | Montage %s"),
	       Height, Speed, *GetNameSafe(Selected));

	FVector LandingFeet;
	UMotionWarpingComponent* Warping = Character->GetMotionWarpingComponent();
	if (!IsValid(Selected) || !IsValid(Warping) || !Traversal->FindVaultLanding(Wall, Top, LandingFeet))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	TArray<FMotionWarpingWindowData> Windows;
	UMotionWarpingUtilities::GetMotionWarpingWindowsForWarpTargetFromAnimation(Selected, VaultTargetName, Windows);
	if (Windows.IsEmpty() || !Selected->HasRootMotion())
	{
		UE_LOG(LogTraversal, Warning, TEXT("Vault: Check VaultTarget window and root motion on %s"), *Selected->GetName());
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	auto* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
	    this, NAME_None, Selected, 1.f, NAME_None, true, 1.f, 0.f, true);
	if (!Task)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (Rules->FreezeForTraversal(Wall.GetComponent(), Character))
	{
		FrozenObstacle = Rules;
	}

	bVaultActive = true;
	ExpectedFeet = LandingFeet;
	Warping->AddOrUpdateWarpTargetFromLocationAndRotation(VaultTargetName, LandingFeet,
	                                                     (-Wall.ImpactNormal.GetSafeNormal2D()).Rotation());
	UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	if (!Capsule->GetMoveIgnoreActors().Contains(Obstacle))
	{
		IgnoredObstacle = Obstacle;
		Capsule->IgnoreActorWhenMoving(Obstacle, true);
	}
	VaultController = Character->GetController();
	if (AController* Controller = VaultController.Get())
	{
		Controller->SetIgnoreMoveInput(true);
	}
	Character->GetCharacterMovement()->StopMovementImmediately();
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	Task->OnCompleted.AddDynamic(this, &UGA_Vault::OnVaultCompleted);
	Task->OnInterrupted.AddDynamic(this, &UGA_Vault::OnVaultInterrupted);
	Task->OnCancelled.AddDynamic(this, &UGA_Vault::OnVaultInterrupted);
	Task->ReadyForActivation();
}

void UGA_Vault::OnVaultCompleted()
{
	if (!IsActive())
	{
		return;
	}
	if (const auto* Character = Cast<ATraversalCharacter>(GetAvatarActorFromActorInfo()))
	{
		const FVector Feet = Character->GetActorLocation() -
		    FVector::UpVector * Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		UE_LOG(LogTraversal, Verbose, TEXT("Vault: Landing delta %s"), *(Feet - ExpectedFeet).ToString());
		UE_LOG(LogTraversal, Verbose, TEXT("Vault: Completed | Error XY %.2f cm | Z %.2f cm"),
		       FVector::Dist2D(Feet, ExpectedFeet), Feet.Z - ExpectedFeet.Z);
	}
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UGA_Vault::OnVaultInterrupted()
{
	if (IsActive())
	{
		UE_LOG(LogTraversal, Verbose, TEXT("Vault: Interrupted"));
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
	}
}

void UGA_Vault::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
                           const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility,
                           bool bWasCancelled)
{
	if (bVaultActive)
	{
		bVaultActive = false;
		if (AController* Controller = VaultController.Get())
		{
			Controller->SetIgnoreMoveInput(false);
		}
		if (auto* Character = Cast<ATraversalCharacter>(GetAvatarActorFromActorInfo()))
		{
			if (AActor* Obstacle = IgnoredObstacle.Get())
			{
				Character->GetCapsuleComponent()->IgnoreActorWhenMoving(Obstacle, false);
			}
			if (auto* Warping = Character->GetMotionWarpingComponent())
			{
				Warping->RemoveWarpTarget(VaultTargetName);
			}
			auto* Movement = Character->GetCharacterMovement();
			if (Movement && Movement->MovementMode == MOVE_Flying)
			{
				Movement->StopMovementImmediately();
				// Skip a single falling frame only when the capsule has reached walkable ground.
				FFindFloorResult Floor;
				Movement->FindFloor(Character->GetActorLocation(), Floor, false);
				const bool bGrounded = !bWasCancelled && Floor.IsWalkableFloor() &&
				                       Floor.GetDistanceToFloor() <= UCharacterMovementComponent::MAX_FLOOR_DIST;
				UE_LOG(LogTraversal, Verbose, TEXT("Vault: Exit %s | Floor distance %.2f cm"),
				       bGrounded ? TEXT("Walking") : TEXT("Falling"), Floor.GetDistanceToFloor());
				Movement->SetMovementMode(bGrounded ? MOVE_Walking : MOVE_Falling);
			}
		}
		VaultController.Reset();
		IgnoredObstacle.Reset();
	}
	if (auto* Frozen = FrozenObstacle.Get())
	{
		Frozen->FinishTraversal(false);
	}
	FrozenObstacle.Reset();

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
