#include "TraversalComponent.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CollisionShape.h"
#include "CollisionQueryParams.h"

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

bool UTraversalComponent::FindObstacleTop(const FHitResult& WallHit, FHitResult& OutTopHit, float& OutHeight) const
{
	OutTopHit = FHitResult();
	OutHeight = 0.0f;

	const ACharacter* Character = Cast<ACharacter>(GetOwner());

	if (!Character || !GetWorld() || !WallHit.IsValidBlockingHit())
	{
		return false;
	}

	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();

	const FVector FeetLocation =
	    Capsule->GetComponentLocation() - FVector::UpVector * Capsule->GetScaledCapsuleHalfHeight();

	// Move the probe slightly behind the obstacle's front edge.
	const FVector WallNormal = WallHit.ImpactNormal.GetSafeNormal2D();

	if (WallNormal.IsNearlyZero())
	{
		return false;
	}

	const FVector ProbePoint = WallHit.ImpactPoint - WallNormal * TopTraceInset;

	// Trace downward from above the obstacle.
	const FVector Start(ProbePoint.X, ProbePoint.Y, FeetLocation.Z + TopTraceHeight);

	const FVector End(ProbePoint.X, ProbePoint.Y, FeetLocation.Z);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Character);

	const bool bHit = GetWorld()->LineTraceSingleByChannel(OutTopHit, Start, End, ECC_Visibility, QueryParams);

	if (bShowDebug)
	{
		DrawDebugLine(GetWorld(), Start, bHit ? OutTopHit.ImpactPoint : End, bHit ? FColor::Cyan : FColor::Red, false,
		              3.0f, 0, 2.0f);

		if (bHit)
		{
			DrawDebugSphere(GetWorld(), OutTopHit.ImpactPoint, 7.0f, 12, FColor::Magenta, false, 3.0f);
		}
	}

	if (!bHit || !OutTopHit.IsValidBlockingHit())
	{
		return false;
	}

	// Ensure both traces detected the same obstacle.
	if (OutTopHit.GetActor() != WallHit.GetActor())
	{
		return false;
	}

	// Reject surfaces that are too steep to stand on.
	if (!Character->GetCharacterMovement()->IsWalkable(OutTopHit))
	{
		return false;
	}

	OutHeight = OutTopHit.ImpactPoint.Z - FeetLocation.Z;

	return OutHeight > 0.0f;
}

bool UTraversalComponent::FindMantleLanding(const FHitResult& WallHit, const FHitResult& TopHit,
                                            FVector& OutFeetLocation, FVector& OutCapsuleLocation) const
{
	OutFeetLocation = FVector::ZeroVector;
	OutCapsuleLocation = FVector::ZeroVector;

	const ACharacter* Character = Cast<ACharacter>(GetOwner());

	if (!Character || !GetWorld() || !WallHit.IsValidBlockingHit() || !TopHit.IsValidBlockingHit())
	{
		return false;
	}

	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();

	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();

	const FVector WallNormal = WallHit.ImpactNormal.GetSafeNormal2D();

	if (WallNormal.IsNearlyZero())
	{
		return false;
	}

	// Move the landing point inside the obstacle.
	const float LandingInset = Radius + LandingEdgeOffset;

	FVector LandingPoint = WallHit.ImpactPoint - WallNormal * LandingInset;

	LandingPoint.Z = TopHit.ImpactPoint.Z;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Character);

	// Verify that the landing point has a supporting surface.
	FHitResult FloorHit;

	const FVector FloorTraceStart = LandingPoint + FVector::UpVector * 20.0f;

	const FVector FloorTraceEnd = LandingPoint - FVector::UpVector * 20.0f;

	const bool bHasFloor =
	    GetWorld()->LineTraceSingleByChannel(FloorHit, FloorTraceStart, FloorTraceEnd, ECC_Visibility, QueryParams);

	if (!bHasFloor || !FloorHit.IsValidBlockingHit() || FloorHit.GetActor() != WallHit.GetActor() ||
	    !Character->GetCharacterMovement()->IsWalkable(FloorHit))
	{
		return false;
	}

	const FVector FeetLocation = FloorHit.ImpactPoint;

	const FVector CapsuleLocation = FeetLocation + FVector::UpVector * (HalfHeight + LandingFloorClearance);

	// Test the character's collision shape at the destination.
	const FCollisionShape CapsuleShape = FCollisionShape::MakeCapsule(Radius, HalfHeight);

	const bool bBlocked = GetWorld()->OverlapBlockingTestByChannel(
	    CapsuleLocation, FQuat::Identity, Capsule->GetCollisionObjectType(), CapsuleShape, QueryParams,
	    FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));

	if (bShowDebug)
	{
		DrawDebugCapsule(GetWorld(), CapsuleLocation, HalfHeight, Radius, FQuat::Identity,
		                 bBlocked ? FColor::Red : FColor::Green, false, 3.0f, 0, 2.0f);

		DrawDebugSphere(GetWorld(), FeetLocation, 7.0f, 12, FColor::White, false, 3.0f);
	}

	if (bBlocked)
	{
		return false;
	}

	OutFeetLocation = FeetLocation;
	OutCapsuleLocation = CapsuleLocation;

	return true;
}