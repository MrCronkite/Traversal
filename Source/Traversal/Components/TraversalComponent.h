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

	/** Traces forward from the character to find a blocking surface. */
	bool FindObstacle(FHitResult& OutHit) const;

  private:
	/** Forward detection distance in centimeters. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Detection", meta = (ClampMin = "0.0"))
	float DetectionDistance = 150.0f;

	/** Height of the forward trace above the character's feet. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Detection", meta = (ClampMin = "0.0"))
	float DetectionHeight = 60.0f;

	/** Enables visualization of traversal traces. */
	UPROPERTY(EditAnywhere, Category = "Traversal|Debug")
	bool bShowDebug = true;
};