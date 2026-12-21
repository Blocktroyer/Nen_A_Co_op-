// Nen - the dialogue box: a speaker, a line that types itself out, and a continue hint

#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "NenDialogueWidget.generated.h"

class UTextBlock;
class UNenDialogueVoice;

/**
 *  Make a Widget Blueprint with this as its parent and set it in Project Settings -> Game -> Nen ->
 *  Dialogue Widget Class. The dialogue manager shows it, one line at a time.
 *    LineText       (Text, required)            - the line, typed out letter by letter
 *    SpeakerText    (Text, optional)            - who's talking; hidden when there's no speaker
 *    ContinueHint   (any widget, optional)      - shown once the whole line is out ("Press E", an arrow...)
 *  Interact or Jump continues: the first press finishes the line, the next goes on.
 */
UCLASS(Abstract)
class NEN_API UNenDialogueWidget : public UCommonUserWidget
{
	GENERATED_BODY()

public:

	/** Start typing out a line in a voice (none: the Default Voice) */
	void ShowLine(const FText& Speaker, const FText& Line, const UNenDialogueVoice* Voice = nullptr);

	/** Still typing the current line? */
	UFUNCTION(BlueprintPure, Category="Dialogue")
	bool IsTyping() const { return bTyping; }

	/** Show the rest of the current line at once */
	UFUNCTION(BlueprintCallable, Category="Dialogue")
	void FinishTyping();

protected:

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Used when the conversation has no voice of its own. None: 40 letters a second, silent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dialogue")
	TObjectPtr<const UNenDialogueVoice> DefaultVoice;

	/** The voice of the line being shown */
	UFUNCTION(BlueprintPure, Category="Dialogue")
	const UNenDialogueVoice* GetVoice() const { return Voice; }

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


private:

	void SetShownCharacters(int32 Count);
	void PlayBlip();
	float GetRest(TCHAR Char) const;

	UPROPERTY(Transient)
	TObjectPtr<const UNenDialogueVoice> Voice;
	int32 LettersSinceBlip = 0;
	int32 LastBlip = INDEX_NONE;
	TCHAR LastLetter = 0;

	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> CurrentBlip;

	FString FullLine;
	int32 Shown = 0;
	float Wait = 0.f;
	bool bTyping = false;
};
