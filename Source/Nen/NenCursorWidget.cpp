// Nen - the mouse cursor: a default image, and a pressed image while a mouse button is held

#include "NenCursorWidget.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"

void UNenCursorWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	ApplyState();
}

void UNenCursorWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Ask Slate directly: game input doesn't see clicks that land on menus
	bool bNow = false;
	if (FSlateApplication::IsInitialized())
	{
		const TSet<FKey>& Buttons = FSlateApplication::Get().GetPressedMouseButtons();
		bNow = Buttons.Contains(EKeys::LeftMouseButton) || (bRightButtonPresses && Buttons.Contains(EKeys::RightMouseButton));
	}
	if (bNow != bPressed)
	{
		bPressed = bNow;
		ApplyState();
		OnPressedChanged(bPressed);
	}
}

void UNenCursorWidget::ApplyState()
{
	if (DefaultCursor)
	{
		DefaultCursor->SetVisibility(bPressed ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	}
	if (PressedCursor)
	{
		PressedCursor->SetVisibility(bPressed ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}
