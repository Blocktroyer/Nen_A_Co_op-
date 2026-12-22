// Nen - the mail pigeon: flies in from the mountain peak, sits on the mailbox, and flies off with your letter

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NenPigeon.generated.h"

class USoundBase;
class UAnimMontage;
class USkeletalMeshComponent;

UENUM(BlueprintType)
enum class ENenPigeonState : uint8
{
	/** Not in the world yet */
	Away,
	/** Flying in from the peak's direction */
	Arriving,
	/** Just touched down on the mailbox: the Land Montage plays, standing on it */
	Landing,
	/** Sitting on the mailbox, with an idle break now and then */
	Idle,
	/** Taking off (Take Off Montage), then flying toward the peak until it's far enough to remove */
	Leaving,
	/** Idle for Sit Delay: it settles down and sits on the mailbox (the ABP's sit loop), with no idle breaks */
	Sitting,
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNenPigeonStateChanged, ENenPigeonState, NewState);

/**
 *  The mail pigeon. Mailboxes spawn it (their Pigeon Class) and call Arrive / Leave; you don't place it.
 *  Make a Blueprint child and set:
 *    Mesh's Skeletal Mesh, and its Anim Class to an Animation Blueprint of Nen Pigeon Anim Instance.
 *      Turn the Mesh so the bird faces the arrow (+X), and move it so its feet are at the actor's origin.
 *    Land Montage, Take Off Montage, Idle Breaks: montages using the DefaultSlot.
 *  Movement is done here; the animations only need to play in place.
 */
UCLASS(Abstract)
class NEN_API ANenPigeon : public AActor
{
	GENERATED_BODY()

public:

	ANenPigeon();

	virtual void Tick(float DeltaSeconds) override;

	/**
	 *  Fly in and land on Perch, facing its forward. AwayDirection points toward the peak:
	 *  the pigeon comes from there and leaves that way.
	 */
	void Arrive(const FTransform& InPerch, const FVector& InAwayDirection);

	/** Take off and fly toward the peak. If it hasn't landed yet, it lands first, then leaves. */
	UFUNCTION(BlueprintCallable, Category="Pigeon")
	void Leave();

	UFUNCTION(BlueprintPure, Category="Pigeon")
	ENenPigeonState GetState() const { return State; }

	/** True in the air (Arriving, and Leaving once it's taken off): the ABP plays the fly loop */
	UFUNCTION(BlueprintPure, Category="Pigeon")
	bool IsFlying() const;

	/** Sitting down on the mailbox: the ABP plays the sit loop */
	UFUNCTION(BlueprintPure, Category="Pigeon")
	bool IsSitting() const { return State == ENenPigeonState::Sitting; }

	UPROPERTY(BlueprintAssignable, Category="Pigeon")
	FOnNenPigeonStateChanged OnStateChanged;

protected:

	/** For sounds or effects on each state */
	UFUNCTION(BlueprintImplementableEvent, Category="Pigeon")
	void OnPigeonStateChanged(ENenPigeonState NewState);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Pigeon")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Pigeon")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	/** Played once after touching down, standing on the perch. Idle starts when it ends. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pigeon|Animation")
	TObjectPtr<UAnimMontage> LandMontage;

	/** Played once before flying off; the flight starts when it ends */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pigeon|Animation")
	TObjectPtr<UAnimMontage> TakeOffMontage;

	/** While sitting, one of these plays now and then (peck, preen, look around...) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pigeon|Animation")
	TArray<TObjectPtr<UAnimMontage>> IdleBreaks;

	/** Seconds of plain idle between breaks: a random time in this range */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pigeon|Animation", meta=(ClampMin=0))
	FVector2D IdleBreakInterval = FVector2D(4.f, 9.f);

	/** After this long idling on the mailbox, it sits down (0: never) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pigeon|Animation", meta=(ClampMin=0, Units="s"))
	float SitDelay = 60.f;

	/** Take-off time when there's no Take Off Montage */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pigeon|Animation", meta=(ClampMin=0, Units="s"))
	float TakeOffDuration = 0.5f;

	/**
	 *  Wing flaps, played on the pigeon as it flies. On arrival it starts early enough to end exactly
	 *  on touchdown (if the flight is shorter than the sound, it starts part-way in); on leaving it
	 *  starts with the take-off. Leave empty for no sound.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pigeon|Sound")
	TObjectPtr<USoundBase> FlapSound;

	/** Wing flaps when leaving. Empty: Flap Sound. */
	UPROPERTY(EditAnywhere, Category="Pigeon|Sound")
	TObjectPtr<USoundBase> DepartFlapSound;

	/** The mail bell: plays in 2D when the pigeon appears, before it's in view */
	UPROPERTY(EditAnywhere, Category="Pigeon|Sound")
	TObjectPtr<USoundBase> ArrivingSound;

	/** Feet touching down on the mailbox */
	UPROPERTY(EditAnywhere, Category="Pigeon|Sound")
	TObjectPtr<USoundBase> LandSound;

	/** The wing clap as it takes off */
	UPROPERTY(EditAnywhere, Category="Pigeon|Sound")
	TObjectPtr<USoundBase> TakeOffSound;

	/** One of these plays with each idle break (cooing, ruffling feathers) */
	UPROPERTY(EditAnywhere, Category="Pigeon|Sound")
	TArray<TObjectPtr<USoundBase>> IdleBreakSounds;

	/** Settling down to sit */
	UPROPERTY(EditAnywhere, Category="Pigeon|Sound")
	TObjectPtr<USoundBase> SitSound;

	/** Flying speed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pigeon|Flight", meta=(ClampMin=1, Units="cm/s"))
	float FlightSpeed = 900.f;

	/** How far toward the peak it appears from, and flies to before it's removed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pigeon|Flight", meta=(ClampMin=0, Units="cm"))
	float FlightDistance = 4000.f;

	/** How high above the mailbox it appears, and climbs to when leaving */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pigeon|Flight", meta=(ClampMin=0, Units="cm"))
	float FlightHeight = 1500.f;

	/** Where landing starts: this far from the perch, on the peak's side... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pigeon|Flight", meta=(ClampMin=0, Units="cm"))
	float LandingDistance = 150.f;

	/** ...and this far above it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pigeon|Flight", meta=(ClampMin=0, Units="cm"))
	float LandingHeight = 80.f;

	/** How quickly it turns to face where it's flying */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pigeon|Flight", meta=(ClampMin=0))
	float TurnSpeed = 6.f;

private:

	void SetState(ENenPigeonState NewState);
	void StartLanding();
	void StartIdle();
	void StartTakeOff();
	void StartFlyingAway();
	void PlayIdleBreak();
	void ScheduleIdleBreak();
	void StartSitting();
	void PlayFlapSound(float StartTime = 0.f);
	void PlayFlaps(USoundBase* Sound, float StartTime);
	void PlayOnPigeon(USoundBase* Sound);
	float GetFlapSoundLength() const;
	UFUNCTION()
	void HandleFlapSoundFinished();

	/** Plays the montage and returns how long it lasts, or Fallback if there isn't one */
	float PlayMontage(UAnimMontage* Montage, float Fallback);

	/** Follow the current flight curve; true once it's done */
	bool AdvanceFlight(float DeltaSeconds, bool bEaseOut);

	void FaceTowards(const FVector& Direction, float DeltaSeconds);

	ENenPigeonState State = ENenPigeonState::Away;
	FTransform Perch;
	FVector AwayDirection = FVector::ForwardVector;
	bool bLeaveWhenLanded = false;
	bool bAirborne = false;

	// Current flight: a cubic Bezier curve, walked over FlightTime seconds
	FVector Curve[4];
	float FlightTime = 1.f;
	float FlightElapsed = 0.f;

	// Landing: straight from LandStart onto the perch
	FVector LandStart = FVector::ZeroVector;
	float PhaseTime = 1.f;
	float PhaseElapsed = 0.f;

	FTimerHandle PhaseTimer;
	FTimerHandle IdleBreakTimer;
	FTimerHandle SitTimer;
	FTimerHandle FlapSoundTimer;
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> FlapAudio;
	int32 LastIdleBreak = INDEX_NONE;
	int32 LastIdleSound = INDEX_NONE;
};
