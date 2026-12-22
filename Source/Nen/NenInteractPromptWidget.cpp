// Nen - the "[E] Pick Red Tulip" prompt shown while standing near an interactable

#include "NenInteractPromptWidget.h"
#include "NenAudio.h"
#include "CommonActionWidget.h"
#include "Components/TextBlock.h"

void UNenInteractPromptWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetVisibility(ESlateVisibility::Collapsed);   // hidden until the controller finds something
}

void UNenInteractPromptWidget::ShowPrompt(const FText& Prompt)
{
	if (PromptText && !PromptText->GetText().EqualTo(Prompt))
	{
		PromptText->SetText(Prompt);
	}
	if (!bShown)
	{
		bShown = true;
		NenAudio::Play2D(this, ShowSound);
		OnPromptShownChanged(true);
	}
}

void UNenInteractPromptWidget::HidePrompt()
{
	if (bShown)
	{
		bShown = false;
		OnPromptShownChanged(false);
	}
}

void UNenInteractPromptWidget::SetInteractAction(UInputAction* Action)
{
	if (KeyIcon)
	{
		KeyIcon->SetEnhancedInputAction(Action);
	}
}

void UNenInteractPromptWidget::OnPromptShownChanged_Implementation(bool bIsShown)
{
	// Not hit-testable: the prompt must never take clicks or focus
	SetVisibility(bIsShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}
