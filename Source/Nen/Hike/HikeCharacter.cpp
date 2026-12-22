// Nen - A Short Hike style character body

#include "HikeCharacter.h"
#include "HikeAudioComponent.h"
#include "HikeMovementComponent.h"
#include "NenWetnessComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Engine/Engine.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"

AHikeCharacter::AHikeCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UHikeMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

	// the body faces where it moves; the controller only steers the camera
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// placeholder follow camera (replaced in the camera pass)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 650.f;
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	Wetness = CreateDefaultSubobject<UNenWetnessComponent>(TEXT("Wetness"));
	HikeAudio = CreateDefaultSubobject<UHikeAudioComponent>(TEXT("HikeAudio"));
}

UHikeMovementComponent* AHikeCharacter::GetHikeMovement() const
{
	return Cast<UHikeMovementComponent>(GetCharacterMovement());
}

void AHikeCharacter::HikeJumpPressed()
{
	if (UHikeMovementComponent* Move = GetHikeMovement())
	{
		Move->SetJumpInput(true);
	}
}

void AHikeCharacter::HikeJumpReleased()
{
	if (UHikeMovementComponent* Move = GetHikeMovement())
	{
		Move->SetJumpInput(false);
	}
}

void AHikeCharacter::SetWantsToRun(bool bRun)
{
	if (UHikeMovementComponent* Move = GetHikeMovement())
	{
		Move->SetRunInput(bRun);
	}
}

void AHikeCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!IsLocallyControlled())
	{
		return;
	}

	DrawMovementDebug();
	DrawCameraDebug();
	UpdateJumpArc();
}

void AHikeCharacter::DrawMovementDebug()
{
	if (bShowMovementDebug && GEngine)
	{
		if (const UHikeMovementComponent* Move = GetHikeMovement())
		{
			const FVector Vel = Move->Velocity;
			const FString State = Move->IsGliding() ? TEXT("GLIDE")
				: Move->IsFalling() ? TEXT("AIR")
				: Move->IsRunning() ? TEXT("RUN") : TEXT("WALK");

			// wetness 0..1, then the speed multiplier it gives; "IN ZONE" while it can't dry, "SOAKED" at 1
			const FString WetText = Wetness
				? FString::Printf(TEXT("  wet %.2f (x%.2f)%s%s"), Wetness->GetWetness(), Wetness->GetSpeedMultiplier(),
					Wetness->IsInWetZone() ? TEXT(" IN ZONE") : TEXT(""),
					Wetness->IsSoaked() ? TEXT(" SOAKED") : TEXT(""))
				: FString();

			const FVector Current = Move->GetCurrentVelocity();
			const FString CurrentText = Current.IsZero() ? FString()
				: FString::Printf(TEXT("  current %.0f (up %.0f)"), Current.Size2D(), Current.Z);

			GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 0.f, FColor::Cyan,
				FString::Printf(TEXT("[%s] %s  speed %.0f  velZ %.0f  golden %d/%d  coyote %.2f%s%s"),
					*GetName(), *State, Vel.Size2D(), Vel.Z,
					Move->GetFlapsRemaining(), Move->GoldenFlowers, Move->GetCoyoteTimeRemaining(),
					*WetText, *CurrentText));
		}
	}
}

void AHikeCharacter::DrawCameraDebug()
{
	if (!bShowCameraDebug || !GEngine)
	{
		return;
	}

	const APlayerController* PC = Cast<APlayerController>(GetController());
	const APlayerCameraManager* CameraManager = PC ? PC->PlayerCameraManager.Get() : nullptr;
	if (!CameraManager)
	{
		return;
	}

	const AActor* Current = CameraManager->ViewTarget.Target;
	const AActor* Pending = CameraManager->PendingViewTarget.Target;

	FString Text = FString::Printf(TEXT("[%s] camera: %s"), *GetName(),
		Current ? *Current->GetActorNameOrLabel() : TEXT("none"));
	if (Pending && Pending != Current)
	{
		Text += FString::Printf(TEXT("  -> blending to %s"), *Pending->GetActorNameOrLabel());
	}

	// key one above the movement line so both lines stay put
	GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()) + 1, 0.f, FColor::Cyan, Text);
}

void AHikeCharacter::UpdateJumpArc()
{
#if ENABLE_DRAW_DEBUG
	const UHikeMovementComponent* Move = GetHikeMovement();
	UWorld* World = GetWorld();
	if (!bShowJumpArc || !Move || !World)
	{
		bArcActive = false;
		return;
	}

	// trail the feet, not the capsule centre
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

	if (Move->IsFalling())
	{
		if (!bArcActive)
		{
			// left the ground (jump, flap, walking off a ledge or an updraft)
			bArcActive = true;
			ArcStart = ArcLastPoint = ArcApex = Feet;
			DrawDebugSphere(World, ArcStart, 8.f, 8, FColor::White, false, JumpArcLifetime);
			return;
		}

		const FColor Color = Move->IsGliding() ? FColor::Cyan
			: Move->Velocity.Z > 0.f ? FColor::Green : FColor::Orange;
		DrawDebugLine(World, ArcLastPoint, Feet, Color, false, JumpArcLifetime, 0, 3.f);
		ArcLastPoint = Feet;

		if (Feet.Z > ArcApex.Z)
		{
			ArcApex = Feet;
		}
	}
	else if (bArcActive)
	{
		// landed: mark the apex and the landing, with how high and how far the jump went
		bArcActive = false;
		const float Height = ArcApex.Z - ArcStart.Z;
		const float Distance = FVector::Dist2D(ArcStart, Feet);

		DrawDebugLine(World, ArcLastPoint, Feet, FColor::Orange, false, JumpArcLifetime, 0, 3.f);
		DrawDebugSphere(World, ArcApex, 10.f, 8, FColor::Yellow, false, JumpArcLifetime);
		DrawDebugString(World, ArcApex + FVector(0.f, 0.f, 25.f),
			FString::Printf(TEXT("apex +%.0f cm"), Height), nullptr, FColor::Yellow, JumpArcLifetime, true);
		DrawDebugSphere(World, Feet, 8.f, 8, FColor::White, false, JumpArcLifetime);
		DrawDebugString(World, Feet + FVector(0.f, 0.f, 25.f),
			FString::Printf(TEXT("dist %.0f cm"), Distance), nullptr, FColor::White, JumpArcLifetime, true);
	}
#endif
}
