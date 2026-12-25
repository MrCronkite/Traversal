#include "TraversalComponent.h"
#include "../Traversal.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/LineBatchComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CollisionShape.h"
#include "CollisionQueryParams.h"

UTraversalComponent::UTraversalComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

ULineBatchComponent* UTraversalComponent::GetDebugLines() const
{
	return bShowDebug && GetWorld() ? GetWorld()->PersistentLineBatcher.Get() : nullptr;
}

bool UTraversalComponent::ToggleDebug()
{
	if (ULineBatchComponent* Lines = GetDebugLines())
	{
		Lines->ClearBatch(GetUniqueID());
	}
	bShowDebug = !bShowDebug;
	return bShowDebug;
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

	if (ULineBatchComponent* Lines = GetDebugLines())
	{
		const FColor DebugColor = bHit ? FColor::Green : FColor::Red;

		Lines->DrawLine(Start, bHit ? OutHit.ImpactPoint : End, DebugColor, 0, 2.f, 3.f, GetUniqueID());

		if (bHit)
		{
			Lines->DrawSphere(OutHit.ImpactPoint, 7.0f, 12, FColor::Yellow, 3.f, 0, 0.f, GetUniqueID());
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

	if (ULineBatchComponent* Lines = GetDebugLines())
	{
		Lines->DrawLine(Start, bHit ? OutTopHit.ImpactPoint : End, bHit ? FColor::Cyan : FColor::Red, 0, 2.f, 3.f, GetUniqueID());

		if (bHit)
		{
			Lines->DrawSphere(OutTopHit.ImpactPoint, 7.0f, 12, FColor::Magenta, 3.f, 0, 0.f, GetUniqueID());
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

	if (ULineBatchComponent* Lines = GetDebugLines())
	{
		Lines->DrawCapsule(CapsuleLocation, HalfHeight, Radius, FQuat::Identity, bBlocked ? FColor::Red : FColor::Green, 3.f, 0, 2.f, GetUniqueID());

		Lines->DrawSphere(FeetLocation, 7.0f, 12, FColor::White, 3.f, 0, 0.f, GetUniqueID());
	}

	if (bBlocked)
	{
		return false;
	}

	OutFeetLocation = FeetLocation;
	OutCapsuleLocation = CapsuleLocation;

	return true;
}

bool UTraversalComponent::FindVaultLanding(const FHitResult& Wall, const FHitResult& Top, FVector& OutFeet) const
{
	OutFeet = FVector::ZeroVector;
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UPrimitiveComponent* Surface = Wall.GetComponent();
	UWorld* World = GetWorld();
	const FVector Forward = -Wall.ImpactNormal.GetSafeNormal2D();
	if (!Character || !World || !Surface || !Wall.IsValidBlockingHit() || !Top.IsValidBlockingHit() ||
	    Wall.GetActor() != Top.GetActor() || Forward.IsNearlyZero())
	{
		return false;
	}

	FCollisionQueryParams Params;
	Params.AddIgnoredActor(Character);
	// Trace only the obstacle so other objects behind it cannot become the rear face.
	const FBoxSphereBounds& Bounds = Surface->Bounds;
	const double FarExtent = FVector::DotProduct(Bounds.Origin - Wall.ImpactPoint, Forward) +
	                         FVector::DotProduct(Bounds.BoxExtent, Forward.GetAbs());
	const FVector Probe = Wall.ImpactPoint + Forward * (FarExtent + 5.0);
	FHitResult Rear;
	if (!Surface->LineTraceComponent(Rear, Probe, Wall.ImpactPoint - Forward, Params) ||
	    Rear.bStartPenetrating || FVector::DotProduct(Rear.ImpactNormal, Forward) <= 0.f)
	{
		UE_LOG(LogTraversal, Verbose, TEXT("Vault: No rear face on %s"), *Surface->GetName());
		return false;
	}

	const float Depth = FVector::DotProduct(Rear.ImpactPoint - Wall.ImpactPoint, Forward);
	if (Depth <= 0.f || Depth > MaxVaultDepth)
	{
		UE_LOG(LogTraversal, Verbose, TEXT("Vault: Depth %.1f cm outside limit %.1f cm"), Depth, MaxVaultDepth);
		return false;
	}

	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const float FeetZ = Capsule->GetComponentLocation().Z - HalfHeight;
	FVector Start = Rear.ImpactPoint + Forward * (Radius + LandingEdgeOffset);
	Start.Z = Top.ImpactPoint.Z + 10.f;
	FVector End = Start;
	End.Z = FeetZ - MaxVaultFloorDelta - LandingFloorClearance - 1.f;

	FHitResult Floor;
	const ECollisionChannel Channel = Capsule->GetCollisionObjectType();
	const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
	const bool bHit = World->LineTraceSingleByChannel(Floor, Start, End, Channel, Params, Responses);
	const bool bSupported = bHit && Floor.IsValidBlockingHit() && Floor.GetActor() != Wall.GetActor() &&
	    Character->GetCharacterMovement()->IsWalkable(Floor) &&
	    FMath::Abs(Floor.ImpactPoint.Z - FeetZ) <= MaxVaultFloorDelta + LandingFloorClearance;
	if (ULineBatchComponent* Lines = GetDebugLines())
	{
		Lines->DrawLine(Wall.ImpactPoint, Rear.ImpactPoint, FColor::Orange, 0, 2.f, 3.f, GetUniqueID());
		Lines->DrawLine(Start, bHit ? Floor.ImpactPoint : End, bSupported ? FColor::Cyan : FColor::Red, 0, 2.f, 3.f, GetUniqueID());
	}
	if (!bSupported)
	{
		UE_LOG(LogTraversal, Verbose, TEXT("Vault: No walkable landing floor"));
		return false;
	}

	const FVector Center = Floor.ImpactPoint + FVector::UpVector * (HalfHeight + LandingFloorClearance);
	const bool bBlocked = World->OverlapBlockingTestByChannel(Center, FQuat::Identity, Channel,
	    FCollisionShape::MakeCapsule(Radius, HalfHeight), Params, Responses);
	if (ULineBatchComponent* Lines = GetDebugLines())
	{
		Lines->DrawCapsule(Center, HalfHeight, Radius, FQuat::Identity, bBlocked ? FColor::Red : FColor::Green, 3.f, 0, 2.f, GetUniqueID());
	}
	UE_LOG(LogTraversal, Verbose, TEXT("Vault: Depth %.1f cm | Landing %s | %s"), Depth,
	       *Floor.ImpactPoint.ToString(), bBlocked ? TEXT("Blocked") : TEXT("Clear"));
	if (bBlocked)
	{
		return false;
	}
	OutFeet = Floor.ImpactPoint;
	return true;
}
