#include "GA_Mantle.h"

#include "../TraversalCharacter.h"
#include "../Components/TraversalComponent.h"
#include "../Components/TraversalObstacleComponent.h"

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

	// Commit only after validating the obstacle
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("Mantle: Valid obstacle: %s, Distance: %.1f cm"), *ObstacleActor->GetName(),
	       ObstacleHit.Distance);

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}