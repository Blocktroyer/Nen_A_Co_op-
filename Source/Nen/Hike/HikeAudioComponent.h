// Nen - the hiker's sounds: footsteps, jumping, flapping, gliding, landing and water

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HikeAudioComponent.generated.h"

class AHikeCharacter;
class UAudioComponent;
class USoundBase;

/**
 *  Plays the local player's movement sounds. Set the sounds on BP_HikeCharacter -> Hike Audio.
 *  They play in 2D: the hiker is always the player, and the cameras sit at very different distances.
 *  Any sound left empty is simply silent.
 */
UCLASS(ClassGroup=(Nen))
class NEN_API UHikeAudioComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UHikeAudioComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// Called by the movement component
	void HandleJump(bool bWasFlap);
	void HandleGlideChanged(bool bIsGliding);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Everything below, louder or quieter */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hike Audio", meta=(ClampMin=0, ClampMax=2))
	float Volume = 1.f;

	/** One-shots play this much higher or lower in pitch, at random (0.05 = 5%) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hike Audio", meta=(ClampMin=0, ClampMax=0.5))
	float PitchVariation = 0.05f;

	/** Wet footsteps, wet jumps, wet landings and dripping from this wetness up (0 = dry, 1 = soaked) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hike Audio", meta=(ClampMin=0, ClampMax=1))
	float WetThreshold = 0.3f;

	// ---- on the ground

	UPROPERTY(EditAnywhere, Category="Hike Audio|Footsteps")
	TArray<TObjectPtr<USoundBase>> FootstepSounds;

	UPROPERTY(EditAnywhere, Category="Hike Audio|Footsteps")
	TArray<TObjectPtr<USoundBase>> WetFootstepSounds;

	/** Distance between steps at walking speed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hike Audio|Footsteps", meta=(ClampMin=20, Units="cm"))
	float WalkStride = 160.f;

	/** Distance between steps while running */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hike Audio|Footsteps", meta=(ClampMin=20, Units="cm"))
	float RunStride = 230.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hike Audio|Footsteps", meta=(ClampMin=0, ClampMax=2))
	float FootstepVolume = 0.6f;

	// ---- in the air

	UPROPERTY(EditAnywhere, Category="Hike Audio|Air")
	TObjectPtr<USoundBase> JumpSound;

	UPROPERTY(EditAnywhere, Category="Hike Audio|Air")
	TObjectPtr<USoundBase> WetJumpSound;

	/** Golden-flower flaps in mid-air */
	UPROPERTY(EditAnywhere, Category="Hike Audio|Air")
	TArray<TObjectPtr<USoundBase>> FlapSounds;

	/** Loops while gliding */
	UPROPERTY(EditAnywhere, Category="Hike Audio|Air")
	TObjectPtr<USoundBase> GlideLoop;

	UPROPERTY(EditAnywhere, Category="Hike Audio|Air")
	TArray<TObjectPtr<USoundBase>> LandSounds;

	UPROPERTY(EditAnywhere, Category="Hike Audio|Air")
	TObjectPtr<USoundBase> WetLandSound;

	/** Landings slower than this are silent (walking down steps); from here to Hard Land Speed they get louder */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hike Audio|Air", meta=(ClampMin=0, Units="cm/s"))
	float SoftLandSpeed = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hike Audio|Air", meta=(ClampMin=1, Units="cm/s"))
	float HardLandSpeed = 1500.f;

	// ---- water (Nen Wet Zones)

	/** Entering the water */
	UPROPERTY(EditAnywhere, Category="Hike Audio|Water")
	TObjectPtr<USoundBase> SplashSound;

	/** Loops while moving through the water, in place of footsteps */
	UPROPERTY(EditAnywhere, Category="Hike Audio|Water")
	TObjectPtr<USoundBase> SwimLoop;

	/** Loops while wet and out of the water */
	UPROPERTY(EditAnywhere, Category="Hike Audio|Water")
	TObjectPtr<USoundBase> DrippingLoop;

private:

	bool IsWet() const;
	bool ShouldPlay() const;
	void PlayOneShot(USoundBase* Sound, float VolumeScale = 1.f);
	// Fade a loop in or out, making its audio component the first time it's needed
	void SetLoopPlaying(TObjectPtr<UAudioComponent>& Loop, USoundBase* Sound, bool bPlay, float FadeTime);
	void PlayLanding(float FallSpeed);

	UPROPERTY(Transient)
	TObjectPtr<AHikeCharacter> Hiker;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> GlideAudio;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> SwimAudio;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> DrippingAudio;

	float StepDistance = 0.f;
	float LastFallSpeed = 0.f;
	float TimeOutOfWater = 100.f;   // starts long, so spawning in water counts as entering it
	bool bWasFalling = false;
	bool bGliding = false;
	int32 LastStep = INDEX_NONE;
	int32 LastFlap = INDEX_NONE;
	int32 LastLand = INDEX_NONE;
};
