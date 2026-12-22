// Nen - a golden flower: picking it plays a short cutscene before it joins the inventory

#pragma once

#include "CoreMinimal.h"
#include "NenFlowerPickup.h"
#include "NenGoldenFlowerPickup.generated.h"

class USoundBase;
class AHikePlayerController;
class ALevelSequenceActor;
class ULevelSequence;

/** Where the golden flower cutscene is */
UENUM(BlueprintType)
enum class ENenGoldenFlowerStage : uint8
{
	None,
	Pickup,    // one shot, starts on Interact
	Waiting,   // loops until the player presses Interact / Jump
	Accept,    // one shot, then the flower goes into the inventory
};

/**
 *  The gold variant of a flower (Flower Id Tulip = Golden Tulip). Each gold flower held is a mid-air flap.
 *  A one-time pickup (it stays gone once picked) whose pick is a three-part cutscene:
 *    Pickup  (once)  ->  Waiting (loops until Interact / Jump)  ->  Accept (once)  ->  into the inventory
 *  Gameplay input is locked for the whole thing. Any of the three can be left empty: no Pickup starts
 *  on Waiting; no Waiting holds Pickup's last frame while it waits; no Accept finishes on the press.
 *
 *  Camera, audio and animation live in the sequences:
 *   - Camera Cut track: the cutscene camera. Attach the camera to the flower binding so it works anywhere.
 *   - Audio tracks: music and sounds
 *   - This flower: a binding tagged Flower Binding Tag. Use an Additive Transform section so it moves
 *     relative to where it stands, and set Pickup's and Waiting's sections to When Finished: Keep State
 *     so the next sequence carries on from the same pose.
 *  The controller shows Continue Prompt during Waiting; the events below are for anything else.
 */
UCLASS()
class NEN_API ANenGoldenFlowerPickup : public ANenFlowerPickup
{
	GENERATED_BODY()

public:

	ANenGoldenFlowerPickup();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void ResetPickup() override;

	/** True from the first press until Accept ends */
	UFUNCTION(BlueprintPure, Category="Golden Flower")
	bool IsPlayingCutscene() const { return Stage != ENenGoldenFlowerStage::None; }

	UFUNCTION(BlueprintPure, Category="Golden Flower")
	ENenGoldenFlowerStage GetStage() const { return Stage; }

protected:

	virtual void BeginPlay() override;
	virtual void BeginPick(AActor* Picker) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Plays once when the player presses Interact on the flower */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Golden Flower")
	TObjectPtr<ULevelSequence> PickupSequence;

	/** Loops after Pickup until the player presses Interact / Jump. Make its first and last frames match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Golden Flower")
	TObjectPtr<ULevelSequence> WaitingSequence;

	/** Plays once after the press; when it ends the flower goes into the inventory */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Golden Flower")
	TObjectPtr<ULevelSequence> AcceptSequence;

	/** Loops on the flower until it's picked, so players can find it */
	UPROPERTY(EditAnywhere, Category="Golden Flower|Sound")
	TObjectPtr<USoundBase> ShimmerLoop;

	/** The sparkle as the cutscene starts */
	UPROPERTY(EditAnywhere, Category="Golden Flower|Sound")
	TObjectPtr<USoundBase> PickupStageSound;

	/** The flower is yours: plays when the cutscene ends */
	UPROPERTY(EditAnywhere, Category="Golden Flower|Sound")
	TObjectPtr<USoundBase> RewardSound;

	/** Shown in the interact prompt (with the Interact key icon) during Waiting */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Golden Flower")
	FText ContinuePrompt = NSLOCTEXT("Nen", "GoldenFlowerContinue", "Continue");

	/** Sequence binding tag that this flower actor is put into */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Golden Flower")
	FName FlowerBindingTag = TEXT("GoldenFlower");

	/** A stage started (its sequence may be empty) */
	UFUNCTION(BlueprintImplementableEvent, Category="Golden Flower")
	void OnStageStarted(ENenGoldenFlowerStage NewStage);

	/** Waiting started: the game now waits for the player to press Interact / Jump */
	UFUNCTION(BlueprintImplementableEvent, Category="Golden Flower")
	void OnWaitingForInput();

	/** The cutscene is over, the flower is in the inventory and control is back with the player */
	UFUNCTION(BlueprintImplementableEvent, Category="Golden Flower")
	void OnGoldenFlowerAccepted(AActor* Picker);

private:

	void StartShimmer();

	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> ShimmerAudio;

	void StartStage(ENenGoldenFlowerStage NewStage);
	void FinishCutscene();
	void StopCurrentSequence();

	// Play a sequence on a new sequence actor (stopping the current one first). False if it couldn't.
	bool PlaySequence(ULevelSequence* Sequence, bool bLoop, bool bHoldLastFrame);

	UFUNCTION()
	void HandleSequenceFinished();

	UFUNCTION()
	void HandleContinuePressed();

	UPROPERTY(Transient)
	TObjectPtr<ALevelSequenceActor> SequenceActor;

	TWeakObjectPtr<AActor> CutscenePicker;
	TWeakObjectPtr<AHikePlayerController> CutsceneController;

	ENenGoldenFlowerStage Stage = ENenGoldenFlowerStage::None;
};
