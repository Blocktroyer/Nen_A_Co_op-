// Nen - the "[E] Pick Red Tulip" prompt shown while standing near an interactable

#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "NenInteractPromptWidget.generated.h"

class USoundBase;
class UCommonActionWidget;
class UInputAction;
class UTextBlock;

/**
 *  Base class for the interact prompt. Make a Widget Blueprint with this as its parent and add:
 *    PromptText  (Text or Common Text, required)            - "Pick Red Tulip"
 *    KeyIcon     (Common Action Widget, optional)           - the key or button for Interact; Common UI
 *                                                             swaps keyboard / gamepad icons by itself
 *  The Hike player controller creates it, keeps it updated and shows / hides it.
 */
UCLASS(Abstract)
class NEN_API UNenInteractPromptWidget : public UCommonUserWidget
{
	GENERATED_BODY()

public:

	/** Show the prompt with this text (the controller calls this; safe to call every update) */
	UFUNCTION(BlueprintCallable, Category="Interaction")
	void ShowPrompt(const FText& Prompt);

	UFUNCTION(BlueprintCallable, Category="Interaction")
	void HidePrompt();

	/** The input action whose key KeyIcon shows (the controller sets its Interact Action) */
	UFUNCTION(BlueprintCallable, Category="Interaction")
	void SetInteractAction(UInputAction* Action);

	UFUNCTION(BlueprintPure, Category="Interaction")
	bool IsPromptShown() const { return bShown; }

protected:

	virtual void NativeOnInitialized() override;

	/**
	 *  Called when the prompt appears or goes away. By default it just shows / collapses the widget;
	 *  override it to play a fade animation instead (call the parent, or set visibility yourself).
	 */
	UFUNCTION(BlueprintNativeEvent, Category="Interaction")
	void OnPromptShownChanged(bool bIsShown);

	/** The prompt popped up */
	UPROPERTY(EditAnywhere, Category="Interaction")
	TObjectPtr<USoundBase> ShowSound;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> PromptText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UCommonActionWidget> KeyIcon;

private:

	bool bShown = false;
};
