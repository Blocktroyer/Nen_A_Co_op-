// Nen - the dialogue box: a speaker, a line that types itself out, and a continue hint

#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "NenDialogueWidget.generated.h"

class UTextBlock;

/**
 *  Make a Widget Blueprint with this as its parent and set it in Project Settings -> Game -> Nen ->
 *  Dialogue Widget Class. The dialogue manager shows it, one line at a time.
 *    LineText       (Text, required)            - the line, typed out letter by letter
 *    SpeakerText    (Text, optional)            - who's talking; hidden when there's no speaker
 *    ContinueHint   (any widget, optional)      - shown once the whole line is out ("Press E", an arrow...)
 *    ContinueButton (Button or Common Button, optional) - click to continue; shows the mouse while talking
 *  Interact or Jump also continue: the first press finishes the line, the next goes on.
 */
UCLASS(Abstract)
class NEN_API UNenDialogueWidget : public UCommonUserWidget
{
	GENERATED_BODY()

public:

	/** Start typing out a line */
	void ShowLine(const FText& Speaker, const FText& Line);

	/** Still typing the current line? */
	UFUNCTION(BlueprintPure, Category="Dialogue")
	bool IsTyping() const { return bTyping; }

	/** Show the rest of the current line at once */
	UFUNCTION(BlueprintCallable, Category="Dialogue")
	void FinishTyping();

	/** True if it has a Continue Button (the manager then shows the mouse) */
	bool HasContinueButton() const { return ContinueButton != nullptr; }

	/** Fired by the Continue Button */
	FSimpleDelegate OnContinueClicked;

protected:

	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Letters per second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dialogue", meta=(ClampMin=1))
	float CharactersPerSecond = 40.f;

	/** Extra wait after . ! ? and , while typing (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dialogue", meta=(ClampMin=0, Units="s"))
	float PunctuationPause = 0.2f;

	/** A new line started (play an animation, a sound...) */
	UFUNCTION(BlueprintImplementableEvent, Category="Dialogue")
	void OnLineStarted(const FText& Speaker, const FText& Line);

	/** A letter appeared: for typing blips. Not called for spaces. */
	UFUNCTION(BlueprintImplementableEvent, Category="Dialogue")
	void OnCharacterTyped();

	/** The whole line is out */
	UFUNCTION(BlueprintImplementableEvent, Category="Dialogue")
	void OnLineFinished();

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> LineText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> SpeakerText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> ContinueHint;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> ContinueButton;

private:

	UFUNCTION()
	void HandleContinueButtonClicked();
	void HandleCommonContinueClicked();
	void SetShownCharacters(int32 Count);

	FString FullLine;
	int32 Shown = 0;
	float Wait = 0.f;
	bool bTyping = false;
};
