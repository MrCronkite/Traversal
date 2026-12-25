#include "TraversalComponent.h"

#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

UTraversalComponent::UTraversalComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UTraversalComponent::FindObstacle(FHitResult& OutHit) const
{
	OutHit = FHitResult();

	const ACharacter* Character = Cast<ACharacter>(GetOwner());

	if (!Character || !GetWorld())
	{
		return false;
	}

	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();

	const float CapsuleHalfHeight = Capsule->GetScaledCapsuleHalfHeight();

	const FVector FeetLocation = Capsule->GetComponentLocation() - FVector::UpVector * CapsuleHalfHeight;

	const FVector Start = FeetLocation + FVector::UpVector * DetectionHeight;

	const FVector End = Start + Character->GetActorForwardVector() * DetectionDistance;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Character);

	const bool bHit = GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, QueryParams);

	if (bShowDebug)
	{
		const FColor DebugColor = bHit ? FColor::Green : FColor::Red;

		DrawDebugLine(GetWorld(), Start, bHit ? OutHit.ImpactPoint : End, DebugColor, false, 3.0f, 0, 2.0f);

		if (bHit)
		{
			DrawDebugSphere(GetWorld(), OutHit.ImpactPoint, 7.0f, 12, FColor::Yellow, false, 3.0f);
		}
	}

	return bHit;
}