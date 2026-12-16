// Nen - the mouse cursor: a default image, and a pressed image while a mouse button is held

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NenCursorWidget.generated.h"

/**
 *  The game's mouse cursor. Make a Widget Blueprint with this as its parent and add:
 *    DefaultCursor  (any widget, required) - shown normally, e.g. an Image of the cursor
 *    PressedCursor  (any widget, required) - shown while the left mouse button is held
 *  Put both at the top-left of a Canvas Panel so the cursor's tip is at 0,0 (that's the click point),
 *  and make them Not Hit-Testable.
 *  Then use it: Project Settings -> Engine -> User Interface -> Software Cursors -> Default = this Widget Blueprint.
 */
UCLASS(Abstract)
class NEN_API UNenCursorWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintPure, Category="Cursor")
	bool IsPressed() const { return bPressed; }

protected:

	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Also show the pressed image while the right mouse button is held */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	bool bRightButtonPresses = false;

	/** Pressed or released: the images are already swapped. For a sound or an animation. */
	UFUNCTION(BlueprintImplementableEvent, Category="Cursor")
	void OnPressedChanged(bool bIsPressed);

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UWidget> DefaultCursor;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UWidget> PressedCursor;

private:

	void ApplyState();

	bool bPressed = false;
};
