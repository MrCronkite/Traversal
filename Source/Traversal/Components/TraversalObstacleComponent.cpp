#include "TraversalObstacleComponent.h"
#include "../Traversal.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"

UTraversalObstacleComponent::UTraversalObstacleComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UTraversalObstacleComponent::CanMantle() const
{
	return bAllowMantle;
}

bool UTraversalObstacleComponent::CanVault() const
{
	return bAllowVault;
}

void UTraversalObstacleComponent::BeginPlay()
{
	Super::BeginPlay();
	const auto* Root = Cast<UPrimitiveComponent>(GetOwner()->GetRootComponent());
	if (Root && Root->Mobility == EComponentMobility::Movable)
	{
		UE_LOG(LogTraversal, Verbose, TEXT("TraversalPhysics: %s Simulating=%d Mantle=%d Vault=%d Freeze=%d"),
		       *GetOwner()->GetActorNameOrLabel(), Root->IsSimulatingPhysics(), bAllowMantle, bAllowVault,
		       bFreezeDuringTraversal);
	}
}

bool UTraversalObstacleComponent::FreezeForTraversal(UPrimitiveComponent* Surface, ACharacter* Character)
{
	if (!bFreezeDuringTraversal || !IsValid(Surface) || !Surface->IsSimulatingPhysics() ||
	    Surface != GetOwner()->GetRootComponent() || FrozenSurface.IsValid())
	{
		return false;
	}

	Surface->SetSimulatePhysics(false);
	if (Surface->IsSimulatingPhysics())
	{
		return false;
	}
	FrozenSurface = Surface;
	TraversingCharacter = Character;
	bInTraversal = true;
	GetWorld()->GetTimerManager().SetTimer(SupportTimer, this, &UTraversalObstacleComponent::CheckSupport, 0.05f, true);
	UE_LOG(LogTraversal, Verbose, TEXT("TraversalPhysics: Frozen %s"), *GetOwner()->GetActorNameOrLabel());
	return true;
}

void UTraversalObstacleComponent::FinishTraversal(bool bWaitForLanding)
{
	bInTraversal = false;
	if (!bWaitForLanding)
	{
		RestorePhysics();
		return;
	}
	// Mantle ends in falling mode before the movement base is assigned.
	LandingDeadline = GetWorld()->GetTimeSeconds() + 0.25;
}

void UTraversalObstacleComponent::CheckSupport()
{
	const ACharacter* Character = TraversingCharacter.Get();
	if (!Character || !FrozenSurface.IsValid())
	{
		RestorePhysics();
		return;
	}
	if (bInTraversal)
	{
		return;
	}
	if (Character->GetMovementBase() == FrozenSurface.Get())
	{
		LandingDeadline = 0.0;
		return;
	}
	if (GetWorld()->GetTimeSeconds() >= LandingDeadline)
	{
		RestorePhysics();
	}
}

void UTraversalObstacleComponent::RestorePhysics()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SupportTimer);
	}
	if (UPrimitiveComponent* Surface = FrozenSurface.Get())
	{
		Surface->SetSimulatePhysics(true);
		UE_LOG(LogTraversal, Verbose, TEXT("TraversalPhysics: Released %s Simulating=%d"),
		       *GetOwner()->GetActorNameOrLabel(), Surface->IsSimulatingPhysics());
	}
	bInTraversal = false;
	FrozenSurface.Reset();
	TraversingCharacter.Reset();
}

void UTraversalObstacleComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RestorePhysics();
	Super::EndPlay(EndPlayReason);
}
