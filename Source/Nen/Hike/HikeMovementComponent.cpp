// Nen - A Short Hike style movement ("Controls" in 3C)

#include "HikeMovementComponent.h"
#include "HikeCharacter.h"
#include "NenWetnessComponent.h"
#include "HikeAudioComponent.h"
#include "NenPushZone.h"
#include "GameFramework/Character.h"

UHikeMovementComponent::UHikeMovementComponent()
{
	// Ground: quick to start, quick to stop, turns almost instantly
	MaxWalkSpeed = 400.f;
	MinAnalogWalkSpeed = 40.f;
	MaxAcceleration = 3000.f;
	BrakingDecelerationWalking = 2600.f;
	GroundFriction = 10.f;
	bOrientRotationToMovement = true;
	RotationRate = FRotator(0.f, 900.f, 0.f);

	// Air: heavier than default gravity so the arc reads crisply
	GravityScale = 2.f;
	JumpZVelocity = 650.f;
	AirControl = NormalAirControl;
	BrakingDecelerationFalling = NormalAirBrakingDeceleration;
	FallingLateralFriction = 0.f;

	NavAgentProps.bCanJump = true;
}

void UHikeMovementComponent::BeginPlay()
{
	Super::BeginPlay();
	FlapsRemaining = GoldenFlowers;
	WetnessComponent = GetOwner() ? GetOwner()->FindComponentByClass<UNenWetnessComponent>() : nullptr;
}

// ------------------------------------------------------------------------------------------- input

void UHikeMovementComponent::SetJumpInput(bool bPressed)
{
	if (bPressed && !bJumpHeld)
	{
		bJumpPressedPending = true;
		JumpBufferRemaining = JumpBufferTime;
	}
	bJumpHeld = bPressed;
}

void UHikeMovementComponent::SetRunInput(bool bPressed)
{
	bWantsToRun = bPressed;
}

void UHikeMovementComponent::SetGoldenFlowers(int32 NewCount)
{
	GoldenFlowers = FMath::Max(0, NewCount);
	if (IsMovingOnGround())
	{
		FlapsRemaining = GoldenFlowers;
	}
	else
	{
		FlapsRemaining = FMath::Min(FlapsRemaining, GoldenFlowers);
	}
}

// ------------------------------------------------------------------------------------------- per-move logic

void UHikeMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	UpdateCurrent(DeltaSeconds);

	if (IsFalling())
	{
		CoyoteTimeRemaining = FMath::Max(0.f, CoyoteTimeRemaining - DeltaSeconds);
	}

	// Variable jump height: releasing jump while rising cuts the ascent
	if (bJumpRising)
	{
		JumpRiseTime += DeltaSeconds;
		if (!IsFalling() || Velocity.Z <= 0.f)
		{
			bJumpRising = false;
		}
		else if (!bJumpHeld && JumpRiseTime >= MinJumpRiseTime)
		{
			Velocity.Z *= JumpCutMultiplier;
			bJumpRising = false;
		}
	}

	// Jump / flap, with buffering
	if (bJumpPressedPending)
	{
		if (TryJump())
		{
			bJumpPressedPending = false;
		}
		else if (CharacterOwner && CharacterOwner->IsLocallyControlled() && !CharacterOwner->bClientUpdating)
		{
			// only the owning client ages the buffer; the server just follows the flag it receives
			JumpBufferRemaining -= DeltaSeconds;
			if (JumpBufferRemaining <= 0.f)
			{
				bJumpPressedPending = false;
			}
		}
	}

	// Glide: falling + jump held
	SetGliding(bCanGlide && IsFalling() && bJumpHeld && !bJumpRising && Velocity.Z <= 0.f);

	AirControl = bIsGliding ? GlideAirControl : NormalAirControl;
	BrakingDecelerationFalling = bIsGliding ? GlideBrakingDeceleration : NormalAirBrakingDeceleration;
}

void UHikeMovementComponent::UpdateCurrent(float DeltaSeconds)
{
	// Overlapping currents add up; the strongest air pull wins
	FVector Target = FVector::ZeroVector;
	CurrentAirAcceleration = 0.f;
	if (UpdatedPrimitive)
	{
		TArray<AActor*> Zones;
		UpdatedPrimitive->GetOverlappingActors(Zones, ANenPushZone::StaticClass());
		for (AActor* Actor : Zones)
		{
			const ANenPushZone* Zone = CastChecked<ANenPushZone>(Actor);
			Target += Zone->GetCurrentVelocity();
			CurrentAirAcceleration = FMath::Max(CurrentAirAcceleration, Zone->GetAirAcceleration());
		}
	}

	// ease in and out so stepping into a river doesn't snap your speed
	CurrentVelocity = CurrentBlendSpeed > 0.f
		? FMath::VInterpTo(CurrentVelocity, Target, DeltaSeconds, CurrentBlendSpeed)
		: Target;
	if (CurrentVelocity.IsNearlyZero(1.f) && Target.IsZero())
	{
		CurrentVelocity = FVector::ZeroVector;
	}

	// updraft: lift off the ground (NewFallVelocity then carries the hiker up)
	if (IsMovingOnGround() && CurrentVelocity.Z > UpdraftLiftSpeed)
	{
		SetMovementMode(MOVE_Falling);
	}
}

bool UHikeMovementComponent::TryJump()
{
	if (!CharacterOwner || !CanAttemptJump())
	{
		return false;
	}

	const bool bGrounded = IsMovingOnGround();
	const bool bInCoyote = IsFalling() && CoyoteTimeRemaining > 0.f;

	if (bGrounded || bInCoyote)
	{
		PerformJump(false);
		return true;
	}

	if (IsFalling() && FlapsRemaining > 0)
	{
		--FlapsRemaining;
		PerformJump(true);
		return true;
	}

	// in the air with no golden flowers: keep the press buffered (lands -> jumps), and holding it glides
	return false;
}

void UHikeMovementComponent::PerformJump(bool bIsFlap)
{
	if (bIsFlap)
	{
		// a flap overrides any downward speed, like a fresh little jump
		Velocity.Z = FlapZVelocity;
	}
	else
	{
		Velocity.Z = FMath::Max(Velocity.Z, JumpZVelocity);
	}

	if (!IsFalling())
	{
		SetMovementMode(MOVE_Falling);
	}

	CoyoteTimeRemaining = 0.f;
	bJumpRising = true;
	JumpRiseTime = 0.f;
	SetGliding(false);

	if (!CharacterOwner->bClientUpdating)
	{
		if (AHikeCharacter* HikeCharacter = Cast<AHikeCharacter>(CharacterOwner))
		{
			HikeCharacter->GetHikeAudio()->HandleJump(bIsFlap);
			HikeCharacter->OnHikeJump(bIsFlap);
		}
	}
}

void UHikeMovementComponent::SetGliding(bool bNewGliding)
{
	if (bIsGliding == bNewGliding)
	{
		return;
	}

	bIsGliding = bNewGliding;

	if (CharacterOwner && !CharacterOwner->bClientUpdating)
	{
		if (AHikeCharacter* HikeCharacter = Cast<AHikeCharacter>(CharacterOwner))
		{
			HikeCharacter->GetHikeAudio()->HandleGlideChanged(bIsGliding);
			HikeCharacter->OnGlideChanged(bIsGliding);
		}
	}
}

void UHikeMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);

	if (MovementMode == MOVE_Falling && PreviousMovementMode == MOVE_Walking)
	{
		// walked off a ledge (not launched upwards): grant coyote time
		CoyoteTimeRemaining = (Velocity.Z <= 10.f) ? CoyoteTime : 0.f;
	}
	else if (IsMovingOnGround())
	{
		// landed: golden flower flaps come back
		FlapsRemaining = GoldenFlowers;
		CoyoteTimeRemaining = 0.f;
		bJumpRising = false;
		SetGliding(false);
	}
}

// ------------------------------------------------------------------------------------------- physics hooks

float UHikeMovementComponent::GetMaxSpeed() const
{
	// wetness slows walking, running and gliding alike
	const float Base = GetBaseMaxSpeed();
	return WetnessComponent ? Base * WetnessComponent->GetSpeedMultiplier() : Base;
}

void UHikeMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	// Horizontal part of the current (CharacterMovement only calls this for horizontal velocity)
	const FVector Flow(CurrentVelocity.X, CurrentVelocity.Y, 0.f);
	if (Flow.IsNearlyZero())
	{
		Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
		return;
	}

	// Work in the current's frame: friction, braking and the speed cap now act on how the hiker
	// moves relative to the flowing current, so standing still means drifting with it.
	Velocity -= Flow;
	Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
	Velocity += Flow;

	// No ground friction in the air to bring you up to the current's speed: pull directly
	if (IsFalling() && CurrentAirAcceleration > 0.f)
	{
		const FVector Direction = Flow.GetSafeNormal();
		const float SpeedAlong = FVector::DotProduct(Velocity, Direction);
		const float Shortfall = Flow.Size() - SpeedAlong;
		if (Shortfall > 0.f)
		{
			Velocity += Direction * FMath::Min(CurrentAirAcceleration * DeltaTime, Shortfall);
		}
	}
}

float UHikeMovementComponent::GetBaseMaxSpeed() const
{
	const float RunOrWalk = (bWantsToRun && bCanRun) ? RunSpeed : MaxWalkSpeed;

	switch (MovementMode)
	{
	case MOVE_Walking:
	case MOVE_NavWalking:
		return IsCrouching() ? MaxWalkSpeedCrouched : RunOrWalk;
	case MOVE_Falling:
		return bIsGliding ? GlideSpeed : RunOrWalk;
	default:
		return Super::GetMaxSpeed();
	}
}

float UHikeMovementComponent::GetGravityZ() const
{
	float Gravity = Super::GetGravityZ();

	if (IsFalling())
	{
		if (bIsGliding)
		{
			Gravity *= GlideGravityScale;
		}
		else if (Velocity.Z < 0.f)
		{
			Gravity *= FallGravityMultiplier;
		}
	}

	return Gravity;
}

FVector UHikeMovementComponent::NewFallVelocity(const FVector& InitialVelocity, const FVector& Gravity, float DeltaTime) const
{
	FVector Result = Super::NewFallVelocity(InitialVelocity, Gravity, DeltaTime);

	if (bIsGliding && Result.Z < -GlideFallSpeed)
	{
		// ease into the glide instead of stopping dead
		Result.Z = FMath::FInterpTo(Result.Z, -GlideFallSpeed, DeltaTime, GlideCatchRate);
	}

	// Vertical current (a tilted zone): steer vertical speed toward the current's.
	// Going up, it also cancels gravity, so AirAcceleration is the net lift.
	const float TargetZ = CurrentVelocity.Z;
	if (FMath::Abs(TargetZ) > 1.f && CurrentAirAcceleration > 0.f)
	{
		if (Result.Z < TargetZ)
		{
			const float Lift = (CurrentAirAcceleration + FMath::Abs(Gravity.Z)) * DeltaTime;
			Result.Z = FMath::Min(Result.Z + Lift, TargetZ);
		}
		else if (TargetZ < 0.f && Result.Z > TargetZ)
		{
			Result.Z = FMath::Max(Result.Z - CurrentAirAcceleration * DeltaTime, TargetZ);
		}
	}

	Result.Z = FMath::Max(Result.Z, -MaxFallSpeed);
	return Result;
}

// ------------------------------------------------------------------------------------------- networking

void UHikeMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);

	bJumpHeld           = (Flags & FSavedMove_Hike::FLAG_HikeJumpHeld) != 0;
	bJumpPressedPending = (Flags & FSavedMove_Hike::FLAG_HikeJumpPressed) != 0;
	bWantsToRun         = (Flags & FSavedMove_Hike::FLAG_HikeRun) != 0;
}

FNetworkPredictionData_Client* UHikeMovementComponent::GetPredictionData_Client() const
{
	if (ClientPredictionData == nullptr)
	{
		UHikeMovementComponent* MutableThis = const_cast<UHikeMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FNetworkPredictionData_Client_Hike(*this);
	}
	return ClientPredictionData;
}

FSavedMovePtr FNetworkPredictionData_Client_Hike::AllocateNewMove()
{
	return FSavedMovePtr(new FSavedMove_Hike());
}

void FSavedMove_Hike::Clear()
{
	Super::Clear();

	bSavedJumpHeld = false;
	bSavedJumpPressed = false;
	bSavedWantsToRun = false;
	bSavedJumpRising = false;
	SavedFlapsRemaining = 0;
	SavedCoyoteTime = 0.f;
	SavedJumpRiseTime = 0.f;
	SavedCurrentVelocity = FVector::ZeroVector;
}

uint8 FSavedMove_Hike::GetCompressedFlags() const
{
	uint8 Result = Super::GetCompressedFlags();

	if (bSavedJumpHeld)    { Result |= FLAG_HikeJumpHeld; }
	if (bSavedJumpPressed) { Result |= FLAG_HikeJumpPressed; }
	if (bSavedWantsToRun)  { Result |= FLAG_HikeRun; }

	return Result;
}

bool FSavedMove_Hike::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_Hike* Other = static_cast<const FSavedMove_Hike*>(NewMove.Get());

	if (bSavedJumpPressed || Other->bSavedJumpPressed
		|| bSavedJumpHeld != Other->bSavedJumpHeld
		|| bSavedWantsToRun != Other->bSavedWantsToRun
		|| SavedFlapsRemaining != Other->SavedFlapsRemaining)
	{
		return false;
	}

	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FSavedMove_Hike::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);

	if (const UHikeMovementComponent* Move = Cast<UHikeMovementComponent>(C->GetCharacterMovement()))
	{
		bSavedJumpHeld = Move->bJumpHeld;
		bSavedJumpPressed = Move->bJumpPressedPending;
		bSavedWantsToRun = Move->bWantsToRun;
		bSavedJumpRising = Move->bJumpRising;
		SavedFlapsRemaining = Move->FlapsRemaining;
		SavedCoyoteTime = Move->CoyoteTimeRemaining;
		SavedJumpRiseTime = Move->JumpRiseTime;
		SavedCurrentVelocity = Move->CurrentVelocity;
	}
}

void FSavedMove_Hike::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);

	if (UHikeMovementComponent* Move = Cast<UHikeMovementComponent>(C->GetCharacterMovement()))
	{
		Move->bJumpRising = bSavedJumpRising;
		Move->FlapsRemaining = SavedFlapsRemaining;
		Move->CoyoteTimeRemaining = SavedCoyoteTime;
		Move->JumpRiseTime = SavedJumpRiseTime;
		Move->CurrentVelocity = SavedCurrentVelocity;
	}
}
