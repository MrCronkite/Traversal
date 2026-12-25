#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TraversalObstacleComponent.generated.h"

/** Defines which traversal actions are allowed on an obstacle. */
UCLASS(ClassGroup = (Traversal), meta = (BlueprintSpawnableComponent))
class TRAVERSAL_API UTraversalObstacleComponent : public UActorComponent
{
	GENERATED_BODY()

  public:
	UTraversalObstacleComponent();

	/** Returns whether this obstacle allows mantling. */
	UFUNCTION(BlueprintPure, Category = "Traversal")
	bool CanMantle() const;

	/** Returns whether this obstacle allows vaulting. */
	UFUNCTION(BlueprintPure, Category = "Traversal")
	bool CanVault() const;

  private:
	/** Allows characters to climb onto this obstacle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal", meta = (AllowPrivateAccess = "true"))
	bool bAllowMantle = true;

	/** Allows characters to vault over this obstacle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal", meta = (AllowPrivateAccess = "true"))
	bool bAllowVault = true;
};