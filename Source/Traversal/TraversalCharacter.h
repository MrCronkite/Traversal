// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "AbilitySystemInterface.h"
#include "TraversalCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;
class UAbilitySystemComponent;
class UMotionWarpingComponent;
class UTraversalComponent;
class UGA_Mantle;
class UGA_Vault;


UCLASS(config = Game)
class ATraversalCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

	/** Manages the character's gameplay abilities and gameplay tags. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Abilities", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	/** Gameplay ability class granted to the character for mantling. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities", meta = (AllowPrivateAccess = "true"))
	TSubclassOf<UGA_Mantle> MantleAbilityClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities", meta = (AllowPrivateAccess = "true"))
	TSubclassOf<UGA_Vault> VaultAbilityClass;

	/** Adjusts root motion to match traversal target transforms. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Traversal", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMotionWarpingComponent> MotionWarpingComponent;

	/** Detects and evaluates nearby traversal obstacles. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Traversal", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTraversalComponent> TraversalComponent;

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Camera, meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Camera, meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;

	/** MappingContext */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = Input, meta = (AllowPrivateAccess = "true"))
	UInputMappingContext* DefaultMappingContext;

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = Input, meta = (AllowPrivateAccess = "true"))
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = Input, meta = (AllowPrivateAccess = "true"))
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = Input, meta = (AllowPrivateAccess = "true"))
	UInputAction* LookAction;

	/** Input action used to attempt mantling. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = Input, meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> MantleAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = Input, meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> VaultAction;

  public:
	ATraversalCharacter();

	const FString& GetMantleKey() const { return MantleKey; }
	const FString& GetVaultKey() const { return VaultKey; }
	const FString& GetJumpKey() const { return JumpKey; }

	/** Returns the character's Ability System Component. */
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	/** Returns the component used to adjust traversal root motion. */
	UMotionWarpingComponent* GetMotionWarpingComponent() const
	{
		return MotionWarpingComponent.Get();
	}

	/** Returns the character's traversal detection component. */
	UTraversalComponent* GetTraversalComponent() const
	{
		return TraversalComponent.Get();
	}

  protected:
	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

	/** Attempts to activate the mantle gameplay ability. */
	void TryMantle();
	void TryVault();
	void ToggleTraversalDebug();
	void ToggleHints();

  private:
	FString MantleKey;
	FString VaultKey;
	FString JumpKey;

  public:

	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

  private:
	UPROPERTY(EditDefaultsOnly, Category = "Camera|Obstruction", meta = (ClampMin = "0.0"))
	float CameraReturnSpeed = 8.f;

	UPROPERTY(EditDefaultsOnly, Category = "Camera|Obstruction", meta = (ClampMin = "0.0"))
	float CameraHideDistance = 85.f;

	float PreviousCameraDistance = -1.f;
	bool bMeshHiddenByCamera = false;

  protected:
	/** Grants the character's initial gameplay abilities. */
	virtual void BeginPlay() override;

	/** Reports movement mode changes for traversal debugging. */
	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode = 0) override;

	virtual void NotifyControllerChanged() override;

	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

  public:
	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const
	{
		return CameraBoom;
	}
	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const
	{
		return FollowCamera;
	}
};
