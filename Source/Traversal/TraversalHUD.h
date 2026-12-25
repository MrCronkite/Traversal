#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TraversalHUD.generated.h"

UCLASS()
class TRAVERSAL_API ATraversalHUD : public AHUD
{
	GENERATED_BODY()

  public:
	virtual void DrawHUD() override;
	void ToggleHints() { bShowHints = !bShowHints; }

  private:
	bool bShowHints = true;
};
