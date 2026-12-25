#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TraversalComponent.generated.h"

/** Detects and evaluates obstacles for traversal abilities. */
UCLASS(ClassGroup = (Traversal), meta = (BlueprintSpawnableComponent))
class TRAVERSAL_API UTraversalComponent : public UActorComponent
{
	GENERATED_BODY()

  public:
	UTraversalComponent();
	bool ToggleDebug();
	bool IsDebugEnabled() const { return bShowDebug; }

	/** Traces forward from the character to find a blocking surface. */
	bool FindObstacle(FHitResult& OutHit) const;

	/** Finds a walkable surface on top of the detected obstacle. */
	bool FindObstacleTop(const FHitResult& WallHit, FHitResult& OutTopHit, float& OutHeight) const;

	/** Finds a supported and unobstructed landing position for the character. */
	bool FindMantleLanding(const FHitResult& WallHit, const FHitResult& TopHit, FVector& OutFeetLocation,
	                       FVector& OutCapsuleLocation) const;

	/** Finds walkable ground beyond the rear face of the vault obstacle. */
	bool FindVaultLanding(const FHitResult& Wall, const FHitResult& Top, FVector& OutFeet) const;

  private:
	UPROPERTY(EditAnywhere, Category = "Traversal|Vault", meta = (ClampMin = "1"))
	float MaxVaultDepth = 150.f;

	UPROPERTY(EditAnywhere, Category = "Traversal|Vault", meta = (ClampMin = "0"))
	float MaxVaultFloorDelta = 40.f;

	/** Forward detection distance in centimeters. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Detection", meta = (ClampMin = "0.0"))
	float DetectionDistance = 150.0f;

	/** Height of the forward trace above the character's feet. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Detection", meta = (ClampMin = "0.0"))
	float DetectionHeight = 60.0f;

	/** Maximum height used to start the downward surface trace. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Detection", meta = (ClampMin = "1.0"))
	float TopTraceHeight = 300.0f;

	/** Horizontal distance from the obstacle edge to the downward trace. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Detection", meta = (ClampMin = "1.0"))
	float TopTraceInset = 15.0f;

	/** Additional clearance between the capsule and the ledge edge. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Landing", meta = (ClampMin = "0.0"))
	float LandingEdgeOffset = 10.0f;

	/** Small vertical clearance above the landing surface. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Landing", meta = (ClampMin = "0.0"))
	float LandingFloorClearance = 2.0f;

	/** Enables visualization of traversal traces. */
	bool bShowDebug = false;
	class ULineBatchComponent* GetDebugLines() const;
};