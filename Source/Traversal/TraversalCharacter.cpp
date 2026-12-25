// Copyright Epic Games, Inc. All Rights Reserved.

#include "TraversalCharacter.h"
#include "Traversal.h"
#include "TraversalHUD.h"
#include "InputMappingContext.h"
#include "GameFramework/PlayerController.h"
#include "Components/TraversalComponent.h"
#include "Abilities/GA_Mantle.h"
#include "Abilities/GA_Vault.h"
#include "AbilitySystemComponent.h"
#include "MotionWarpingComponent.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Components/SkeletalMeshComponent.h"
#include "InputCoreTypes.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"


//////////////////////////////////////////////////////////////////////////
// ATraversalCharacter

ATraversalCharacter::ATraversalCharacter()
{
	// Create the Ability System Component
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));

	// Create the Motion Warping Component
	MotionWarpingComponent = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarpingComponent"));

	// Create the traversal detection component
	TraversalComponent = CreateDefaultSubobject<UTraversalComponent>(TEXT("TraversalComponent"));

	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;            // Character moves in the direction of input...
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f); // ...at this rotation rate

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 700.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	// Keep the spring arm probe above low vault obstacles when landing.
	CameraBoom->TargetOffset.Z = 50.0f;
	CameraBoom->TargetArmLength = 400.0f;       // The camera follows at this distance behind the character
	CameraBoom->bUsePawnControlRotation = true; // Rotate the arm based on the controller

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(
	    CameraBoom, USpringArmComponent::SocketName); // Attach the camera to the end of the boom and let the boom
		                                              // adjust to match the controller orientation
	FollowCamera->bUsePawnControlRotation = false;    // Camera does not rotate relative to arm

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character)
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

void ATraversalCharacter::BeginPlay()
{
	Super::BeginPlay();
	AbilitySystemComponent->InitAbilityActorInfo(this, this);

	if (!HasAuthority())
	{
		return;
	}

	const auto GrantAbility = [this](TSubclassOf<UGameplayAbility> AbilityClass, const TCHAR* Label)
	{
		if (!AbilityClass)
		{
			UE_LOG(LogTraversal, Warning, TEXT("%s ability class is not assigned"), Label);
			return;
		}

		if (AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1)).IsValid())
		{
			UE_LOG(LogTraversal, Verbose, TEXT("%s ability granted: %s"), Label, *AbilityClass->GetName());
		}
		else
		{
			UE_LOG(LogTraversal, Error, TEXT("Failed to grant %s ability"), Label);
		}
	};

	GrantAbility(MantleAbilityClass, TEXT("Mantle"));
	GrantAbility(VaultAbilityClass, TEXT("Vault"));
}

UAbilitySystemComponent* ATraversalCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent.Get();
}

void ATraversalCharacter::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);

	const UCharacterMovementComponent* MovementComponent = GetCharacterMovement();

	if (!MovementComponent)
	{
		return;
	}

	UE_LOG(LogTraversal, Verbose, TEXT("Traversal: Movement mode changed from %s to %s"),
	       *UEnum::GetValueAsString(PrevMovementMode),
	       *UEnum::GetValueAsString(static_cast<EMovementMode>(MovementComponent->MovementMode)));
}

//////////////////////////////////////////////////////////////////////////
// Input

void ATraversalCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	// Refresh cached GAS references after a controller change
	AbilitySystemComponent->RefreshAbilityActorInfo();

	// Add Input Mapping Context
	if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
		        ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			if (!DefaultMappingContext)
			{
				return;
			}
			Subsystem->AddMappingContext(DefaultMappingContext, 0);
			// Cache keyboard labels once per possession, outside the HUD draw loop.
			const auto KeyLabel = [this](const UInputAction* Action) -> FString
			{
				for (const auto& Mapping : DefaultMappingContext->GetMappings())
				{
					if (Action && Mapping.Action == Action && Mapping.Key.IsValid() && !Mapping.Key.IsGamepadKey())
					{
						return Mapping.Key == EKeys::SpaceBar ? FString(TEXT("Space")) : Mapping.Key.GetDisplayName().ToString();
					}
				}
				return FString();
			};
			MantleKey = KeyLabel(MantleAction);
			VaultKey = KeyLabel(VaultAction);
			JumpKey = KeyLabel(JumpAction);
		}
	}
}

void ATraversalCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	PlayerInputComponent->BindKey(EKeys::H, IE_Pressed, this, &ATraversalCharacter::ToggleHints);
	PlayerInputComponent->BindKey(EKeys::F3, IE_Pressed, this, &ATraversalCharacter::ToggleTraversalDebug);

	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{

		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ATraversalCharacter::Move);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ATraversalCharacter::Look);

		// Mantling
		if (MantleAction)
		{
			EnhancedInputComponent->BindAction(MantleAction, ETriggerEvent::Started, this,
			                                   &ATraversalCharacter::TryMantle);
		}
		else
		{
			UE_LOG(LogTraversal, Warning, TEXT("MantleAction is not assigned"));
		}

		// Vaulting
		if (VaultAction)
		{
			EnhancedInputComponent->BindAction(VaultAction, ETriggerEvent::Started, this,
			                                   &ATraversalCharacter::TryVault);
		}
		else
		{
			UE_LOG(LogTraversal, Warning, TEXT("VaultAction is not assigned"));
		}
	}
	else
	{
		UE_LOG(LogTraversal, Error,
		       TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input "
		            "system. If you intend to use the legacy system, then you will need to update this C++ file."),
		       *GetNameSafe(this));
	}
}

void ATraversalCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	if (Controller != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement
		AddMovementInput(ForwardDirection, MovementVector.Y);
		AddMovementInput(RightDirection, MovementVector.X);
	}
}

void ATraversalCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	if (Controller != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(LookAxisVector.X);
		AddControllerPitchInput(LookAxisVector.Y);
	}
}

void ATraversalCharacter::TryMantle()
{
	if (!MantleAbilityClass)
	{
		UE_LOG(LogTraversal, Warning, TEXT("Mantle ability class is not assigned"));
		return;
	}

	UE_LOG(LogTraversal, Verbose, TEXT("Mantle input received"));

	const bool bActivated = AbilitySystemComponent->TryActivateAbilityByClass(MantleAbilityClass);

	if (!bActivated)
	{
		UE_LOG(LogTraversal, Warning, TEXT("Mantle activation failed"));
	}
}

void ATraversalCharacter::TryVault()
{
	if (VaultAbilityClass && !AbilitySystemComponent->TryActivateAbilityByClass(VaultAbilityClass))
	{
		UE_LOG(LogTraversal, Warning, TEXT("Vault activation failed"));
	}
}

void ATraversalCharacter::ToggleHints()
{
	if (const auto* Player = Cast<APlayerController>(Controller))
	{
		if (auto* HUD = Cast<ATraversalHUD>(Player->GetHUD()))
		{
			HUD->ToggleHints();
		}
	}
}

void ATraversalCharacter::ToggleTraversalDebug()
{
	const bool bEnabled = TraversalComponent->ToggleDebug();
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 1.25f, bEnabled ? FColor::Green : FColor::White,
		    bEnabled ? TEXT("Traversal debug ON") : TEXT("Traversal debug OFF"));
	}
}

void ATraversalCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	Super::CalcCamera(DeltaTime, OutResult);
	if (!IsLocallyControlled() || !FollowCamera->IsActive())
	{
		return;
	}

	// Retract immediately on impact. Ease out only along the spring arm's collision-tested segment.
	const FVector Pivot = CameraBoom->GetComponentLocation() + CameraBoom->TargetOffset;
	const FVector Offset = OutResult.Location - Pivot;
	const float SafeDistance = Offset.Size();
	float Distance = SafeDistance;
	if (PreviousCameraDistance >= 0.f && SafeDistance > PreviousCameraDistance && DeltaTime > 0.f)
	{
		Distance = FMath::FInterpTo(PreviousCameraDistance, SafeDistance, DeltaTime, CameraReturnSpeed);
		OutResult.Location = Pivot + Offset.GetSafeNormal() * Distance;
	}
	PreviousCameraDistance = Distance;

	// Use a wider exit threshold so the mesh cannot flicker at the boundary.
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (Distance < CameraHideDistance && !MeshComponent->bOwnerNoSee)
	{
		MeshComponent->SetOwnerNoSee(true);
		bMeshHiddenByCamera = true;
	}
	else if (bMeshHiddenByCamera && Distance >= CameraHideDistance + 25.f)
	{
		MeshComponent->SetOwnerNoSee(false);
		bMeshHiddenByCamera = false;
	}
}
