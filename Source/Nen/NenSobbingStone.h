// Nen - the sobbing stone: a planter on a platform that wants a flower from the other side of the mountain

#pragma once

#include "CoreMinimal.h"
#include "NenPlanter.h"
#include "NenSobbingStone.generated.h"

class USoundBase;
class UAudioComponent;
class UBoxComponent;
class USphereComponent;
struct FNenPartnerFlowers;

/**
 *  1. Landing on the platform (Platform Trigger) plays Meet Dialogue, once.
 *  2. Meanwhile it picks the flower it wants from the OTHER player's flowers on the server:
 *     one not picked yet in their level, else one in their inventory, else one they've sent
 *     (Fallback Requirement if there's no partner data). The choice is saved and never changes.
 *  3. Then its planter can be used: Before Choosing Dialogue (the reminder), then the inventory.
 *     The wrong flower plays Wrong Flower Dialogue; the right one is planted, the weeping and
 *     waterfall fade out, On Stop Crying runs, and Thank You Dialogue plays.
 *  Lines can use {StoneName}, {PartnerName}, {FlowerName} (the flower it wants) and, in Wrong Flower
 *  Dialogue, {ChosenFlower}. Which name is whose depends on the player: player 1 meets
 *  Stone Name Player 1, whose partner is Stone Name Player 2, and the other way round.
 */
UCLASS(Blueprintable)
class NEN_API ANenSobbingStone : public ANenPlanter
{
	GENERATED_BODY()

public:

	ANenSobbingStone();

	/** The stone player 1 meets (and player 2's stone's lost partner) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sobbing Stone")
	FText StoneNamePlayer1 = NSLOCTEXT("Nen", "StoneName1", "Pebble");

	/** The stone player 2 meets (and player 1's stone's lost partner) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sobbing Stone")
	FText StoneNamePlayer2 = NSLOCTEXT("Nen", "StoneName2", "Cobble");

	/** Wanted when the partner's flowers can't be read (not paired, offline, playing alone) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sobbing Stone")
	FNenFlowerRequirement FallbackRequirement;

	/** After landing on the platform, wait this long before the story starts. Stepping off cancels it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sobbing Stone", meta=(ClampMin=0, Units="s"))
	float MeetDelay = 1.f;

	/** The weeping and waterfall fade in over this long when the player comes into Sound Range */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sobbing Stone|Sound", meta=(ClampMin=0, Units="s"))
	float SoundFadeInTime = 2.f;

	/** ...and fade out over this long when they leave it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sobbing Stone|Sound", meta=(ClampMin=0, Units="s"))
	float SoundFadeOutTime = 2.f;

	/** How long the weeping and waterfall take to fade out once it stops crying */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sobbing Stone", meta=(ClampMin=0, Units="s"))
	float FadeOutTime = 3.f;

	/** The success sound once it stops crying */
	UPROPERTY(EditAnywhere, Category="Sobbing Stone|Sound")
	TObjectPtr<USoundBase> StopCryingSound;

	/** Seconds after it stops crying before Stop Crying Sound plays */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sobbing Stone|Sound", meta=(ClampMin=0, Units="s"))
	float StopCryingSoundDelay = 1.f;

	UFUNCTION(BlueprintPure, Category="Sobbing Stone")
	bool HasMet() const { return bMet; }

	UFUNCTION(BlueprintPure, Category="Sobbing Stone")
	FText GetStoneName() const;

	UFUNCTION(BlueprintPure, Category="Sobbing Stone")
	FText GetPartnerName() const;

	/** Start the meeting now, as if the player landed on the platform */
	UFUNCTION(BlueprintCallable, Category="Sobbing Stone")
	void StartMeeting();

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnWrongFlower_Implementation(const FNenFlowerItem& Flower) override;
	virtual void OnFlowerPlanted_Implementation(const FNenFlowerItem& Flower) override;

	/** The right flower was planted: stop the crying animation, play a sparkle... Called before Thank You Dialogue. */
	UFUNCTION(BlueprintImplementableEvent, Category="Sobbing Stone")
	void OnStopCrying();

	/** Thank You Dialogue has finished */
	UFUNCTION(BlueprintImplementableEvent, Category="Sobbing Stone")
	void OnThankYouFinished();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Sobbing Stone")
	TObjectPtr<UStaticMeshComponent> StoneMesh;

	/** Landing inside this starts the meeting; size it over the platform's top */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Sobbing Stone")
	TObjectPtr<UBoxComponent> PlatformTrigger;

	/** The weeping and waterfall play while the player is inside this (checked by distance, 4 times a second). Without attenuation set on a sound,
	 *  it gets louder from this edge to a quarter of the way in. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Sobbing Stone")
	TObjectPtr<USphereComponent> SoundRange;

	/** Looping weeping, heard nearby (set the sound and attenuation) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Sobbing Stone")
	TObjectPtr<UAudioComponent> WeepingSound;

	/** Looping waterfall of tears (set the sound and attenuation) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Sobbing Stone")
	TObjectPtr<UAudioComponent> WaterfallSound;

	/** Said the first time the player lands on the platform */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Sobbing Stone")
	TObjectPtr<UNenDialogueComponent> MeetDialogue;

	/** Said after the right flower is planted */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Sobbing Stone")
	TObjectPtr<UNenDialogueComponent> ThankYouDialogue;

private:

	UFUNCTION()
	void HandlePlatformBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	                                int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
	UFUNCTION()
	void HandlePlatformEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	                              int32 OtherBodyIndex);

	void CheckSoundRange();
	FTimerHandle SoundRangeTimer;
	void SetCryingAudible(bool bAudible);
	void FitAttenuationToRange(UAudioComponent* Sound) const;
	bool bCrying = true;
	bool bAudible = false;

	void CheckLanded();
	void FetchWantedFlower();
	void ChooseWantedFlower(bool bOk, const FNenPartnerFlowers& Partner);
	void FinishMeeting();
	void UpdateArguments();
	FString StoryKey(const TCHAR* Field) const;

	TWeakObjectPtr<APawn> PawnOnPlatform;
	FTimerHandle LandedTimer;
	FTimerHandle FetchTimeout;
	bool bMet = false;
	bool bMeeting = false;
	bool bMeetDialogueDone = false;
	bool bHasWantedFlower = false;
	bool bFetching = false;
};
