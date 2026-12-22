// Nen - the hiker's sounds: footsteps, jumping, flapping, gliding, landing and water

#include "HikeAudioComponent.h"
#include "HikeCharacter.h"
#include "HikeMovementComponent.h"
#include "NenAudio.h"
#include "NenWetnessComponent.h"
#include "Components/AudioComponent.h"

UHikeAudioComponent::UHikeAudioComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;   // after the character has moved
}

void UHikeAudioComponent::BeginPlay()
{
	Super::BeginPlay();
	Hiker = Cast<AHikeCharacter>(GetOwner());
}

void UHikeAudioComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (UAudioComponent* Loop : { GlideAudio.Get(), SwimAudio.Get(), DrippingAudio.Get() })
	{
		if (Loop)
		{
			Loop->Stop();
		}
	}
	Super::EndPlay(EndPlayReason);
}

bool UHikeAudioComponent::ShouldPlay() const
{
	return Hiker && Hiker->IsLocallyControlled() && Hiker->IsPlayerControlled();
}

bool UHikeAudioComponent::IsWet() const
{
	const UNenWetnessComponent* Wetness = Hiker ? Hiker->GetWetness() : nullptr;
	return Wetness && (Wetness->IsInWetZone() || Wetness->GetWetness() >= FMath::Max(WetThreshold, 0.01f));
}

void UHikeAudioComponent::PlayOneShot(USoundBase* Sound, float VolumeScale)
{
	NenAudio::Play2D(this, Sound, Volume * VolumeScale, PitchVariation);
}

void UHikeAudioComponent::SetLoopPlaying(TObjectPtr<UAudioComponent>& Loop, USoundBase* Sound, bool bPlay, float FadeTime)
{
	const bool bPlaying = Loop && Loop->IsPlaying() && Loop->GetPlayState() != EAudioComponentPlayState::FadingOut;
	if (bPlay == bPlaying || (bPlay && !Sound))
	{
		return;
	}
	if (!bPlay)
	{
		Loop->FadeOut(FadeTime, 0.f);
		return;
	}
	if (!Loop)
	{
		Loop = UGameplayStatics::CreateSound2D(this, Sound, 1.f, 1.f, 0.f, nullptr, /*bPersistAcrossLevelTransition*/ false, /*bAutoDestroy*/ false);
	}
	if (Loop)
	{
		Loop->FadeIn(FadeTime, Volume);
	}
}

void UHikeAudioComponent::HandleJump(bool bWasFlap)
{
	if (!ShouldPlay())
	{
		return;
	}
	if (bWasFlap)
	{
		PlayOneShot(NenAudio::PickRandom(FlapSounds, LastFlap));
	}
	else
	{
		PlayOneShot(IsWet() && WetJumpSound ? WetJumpSound : JumpSound);
	}
}

void UHikeAudioComponent::HandleGlideChanged(bool bIsGliding)
{
	bGliding = bIsGliding;
}

void UHikeAudioComponent::PlayLanding(float FallSpeed)
{
	if (FallSpeed < SoftLandSpeed)
	{
		return;
	}
	const float LandVolume = FMath::GetMappedRangeValueClamped(FVector2f(SoftLandSpeed, FMath::Max(HardLandSpeed, SoftLandSpeed + 1.f)),
		FVector2f(0.4f, 1.f), FallSpeed);
	PlayOneShot(IsWet() && WetLandSound ? WetLandSound.Get() : NenAudio::PickRandom(LandSounds, LastLand), LandVolume);
	StepDistance = 0.f;   // no footstep right on top of the landing
}

void UHikeAudioComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const UHikeMovementComponent* Move = Hiker ? Hiker->GetHikeMovement() : nullptr;
	if (!Move || !ShouldPlay())
	{
		SetLoopPlaying(GlideAudio, GlideLoop, false, 0.2f);
		SetLoopPlaying(SwimAudio, SwimLoop, false, 0.2f);
		SetLoopPlaying(DrippingAudio, DrippingLoop, false, 0.2f);
		return;
	}

	const UNenWetnessComponent* Wetness = Hiker->GetWetness();
	const bool bInWater = Wetness && Wetness->IsInWetZone();
	const bool bFalling = Move->IsFalling();
	// How fast the hiker walks, not how fast the river carries them
	const bool bWalking = !Move->GetCurrentAcceleration().IsNearlyZero();
	const float Speed = Move->Velocity.Size2D();

	// Into the water. Rivers are rows of zones, so ignore the gap between one and the next.
	if (bInWater)
	{
		if (TimeOutOfWater > 0.5f)
		{
			PlayOneShot(SplashSound);
		}
		TimeOutOfWater = 0.f;
	}
	else
	{
		TimeOutOfWater += DeltaTime;
	}

	if (bFalling)
	{
		LastFallSpeed = FMath::Max(-Move->Velocity.Z, 0.f);
	}
	else if (bWasFalling && !bInWater)
	{
		PlayLanding(LastFallSpeed);
	}
	bWasFalling = bFalling;

	if (!bFalling && !bInWater && bWalking && Speed > 20.f)
	{
		StepDistance += Speed * DeltaTime;
		if (StepDistance >= (Move->IsRunning() ? RunStride : WalkStride))
		{
			StepDistance = 0.f;
			const bool bWetSteps = IsWet() && WetFootstepSounds.Num() > 0;
			PlayOneShot(NenAudio::PickRandom(bWetSteps ? WetFootstepSounds : FootstepSounds, LastStep), FootstepVolume);
		}
	}

	SetLoopPlaying(GlideAudio, GlideLoop, bGliding && bFalling, 0.25f);
	SetLoopPlaying(SwimAudio, SwimLoop, bInWater && !bFalling && bWalking, 0.3f);
	SetLoopPlaying(DrippingAudio, DrippingLoop, !bInWater && IsWet(), 0.5f);
}
