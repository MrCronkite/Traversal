#include "TraversalHUD.h"

#include "TraversalCharacter.h"
#include "Components/TraversalComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

void ATraversalHUD::DrawHUD()
{
	Super::DrawHUD();
	const auto* Character = PlayerOwner ? Cast<ATraversalCharacter>(PlayerOwner->GetPawn()) : nullptr;
	if (!bShowHints || !Canvas || !Character || !GEngine || Canvas->SizeX <= 0 || Canvas->SizeY <= 0)
	{
		return;
	}

	struct FHint
	{
		FString Key;
		FString Label;
		float KeyWidth = 0.f;
		float LabelWidth = 0.f;
	};

	const bool bDebug = Character->GetTraversalComponent()->IsDebugEnabled();
	FHint Hints[] = {
	    {Character->GetMantleKey(), TEXT("Взобраться")},
	    {Character->GetVaultKey(), TEXT("Перепрыгнуть")},
	    {Character->GetJumpKey(), TEXT("Прыжок")},
	    {TEXT("F3"), bDebug ? TEXT("Отладка вкл.") : TEXT("Отладка")},
	    {TEXT("H"), TEXT("Скрыть")}
	};

	UFont* Font = GEngine->GetMediumFont();
	float Width = 12.f;
	float TextHeight = 0.f;
	for (FHint& Hint : Hints)
	{
		if (Hint.Key.IsEmpty())
		{
			continue;
		}
		float Height = 0.f;
		GetTextSize(Hint.Key, Hint.KeyWidth, Height, Font);
		GetTextSize(Hint.Label, Hint.LabelWidth, Height, Font);
		TextHeight = FMath::Max(TextHeight, Height);
		Width += FMath::Max(Hint.KeyWidth + 14.f, 26.f) + 8.f + Hint.LabelWidth + 20.f;
	}

	const float Scale = FMath::Min(Canvas->SizeX * 0.96f / Width, FMath::Clamp(Canvas->SizeY / 800.f, 1.f, 2.f));
	const float PanelHeight = (TextHeight + 24.f) * Scale;
	const float Left = (Canvas->SizeX - Width * Scale) * 0.5f;
	const float Top = Canvas->SizeY - PanelHeight - 22.f * Scale;
	const FLinearColor Ink(0.008f, 0.016f, 0.03f, 0.9f);
	const FLinearColor Accent(0.29f, 0.90f, 0.81f);
	DrawRect(Ink, Left, Top, Width * Scale, PanelHeight);
	float X = Left + 16.f * Scale;
	for (const FHint& Hint : Hints)
	{
		if (Hint.Key.IsEmpty())
		{
			continue;
		}
		const float KeyWidth = FMath::Max(Hint.KeyWidth + 14.f, 26.f) * Scale;
		const float Y = Top + 12.f * Scale;
		const bool bSecondary = Hint.Key == TEXT("H") || (Hint.Key == TEXT("F3") && !bDebug);
		DrawRect(bSecondary ? FLinearColor::White : Accent, X, Top + 8.f * Scale, KeyWidth, PanelHeight - 16.f * Scale);
		DrawText(Hint.Key, FLinearColor::Black, X + (KeyWidth - Hint.KeyWidth * Scale) * 0.5f, Y, Font, Scale);
		X += KeyWidth + 8.f * Scale;
		DrawText(Hint.Label, FLinearColor::White, X, Y, Font, Scale);
		X += (Hint.LabelWidth + 20.f) * Scale;
	}
}
