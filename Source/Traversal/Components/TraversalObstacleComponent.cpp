#include "TraversalObstacleComponent.h"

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