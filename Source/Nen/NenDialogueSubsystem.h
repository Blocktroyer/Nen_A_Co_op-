// Nen - the dialogue manager: shows one conversation at a time and holds the player still

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "NenDialogueSubsystem.generated.h"

class UNenDialogueWidget;
class AHikePlayerController;
class UNenDialogueVoice;

DECLARE_DYNAMIC_DELEGATE(FOnNenDialogueDone);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNenDialogueEvent);

/**
 *  Shows a conversation (lines, no choices) in the Dialogue Widget Class from Project Settings ->
 *  Game -> Nen. While it runs the player can't move; Interact or Jump
 *  finishes the typing, then moves to the next line. After the last line the box closes,
 *  the player can move again, and the On Done callback runs.
 *  Actors usually play their lines through a Nen Dialogue Component rather than calling this directly.
 */
UCLASS()
class NEN_API UNenDialogueSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** Start a conversation. False (and nothing happens) if one is already running. */
	bool StartDialogue(const FText& Speaker, const TArray<FText>& Lines, TFunction<void()> OnDone = nullptr, const UNenDialogueVoice* Voice = nullptr);

	UFUNCTION(BlueprintCallable, Category="Nen|Dialogue", meta=(DisplayName="Start Dialogue", AutoCreateRefTerm="OnDone"))
	bool StartDialogueBP(const FText& Speaker, const TArray<FText>& Lines, const FOnNenDialogueDone& OnDone, const UNenDialogueVoice* Voice = nullptr);

	UFUNCTION(BlueprintPure, Category="Nen|Dialogue")
	bool IsDialogueActive() const { return bActive; }

	/** Finish the typing, or go to the next line (what Interact / Jump do) */
	UFUNCTION(BlueprintCallable, Category="Nen|Dialogue")
	void Advance();

	/** Close the box now, skipping the rest. The On Done callback still runs. */
	UFUNCTION(BlueprintCallable, Category="Nen|Dialogue")
	void EndDialogue();

	UPROPERTY(BlueprintAssignable, Category="Nen|Dialogue")
	FOnNenDialogueEvent OnDialogueStarted;

	UPROPERTY(BlueprintAssignable, Category="Nen|Dialogue")
	FOnNenDialogueEvent OnDialogueEnded;

	virtual void Deinitialize() override;

private:

	UFUNCTION()
	void HandleContinuePressed();

	void ShowCurrentLine();
	AHikePlayerController* GetController() const;

	UPROPERTY(Transient)
	TObjectPtr<UNenDialogueWidget> Widget;

	UPROPERTY(Transient)
	TObjectPtr<const UNenDialogueVoice> Voice;

	TWeakObjectPtr<AHikePlayerController> Controller;
	FText Speaker;
	TArray<FText> Lines;
	int32 LineIndex = 0;
	bool bActive = false;
	TFunction<void()> OnDoneCallback;
};
