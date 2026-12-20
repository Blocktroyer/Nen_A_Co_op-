// Nen - the dialogue box: a speaker, a line that types itself out, and a continue hint

#include "NenDialogueWidget.h"
#include "CommonButtonBase.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

void UNenDialogueWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (UButton* Button = Cast<UButton>(ContinueButton))
	{
		Button->OnClicked.AddUniqueDynamic(this, &UNenDialogueWidget::HandleContinueButtonClicked);
	}
	else if (UCommonButtonBase* CommonButton = Cast<UCommonButtonBase>(ContinueButton))
	{
		CommonButton->OnClicked().AddUObject(this, &UNenDialogueWidget::HandleCommonContinueClicked);
	}
}

void UNenDialogueWidget::ShowLine(const FText& Speaker, const FText& Line)
{
	if (SpeakerText)
	{
		SpeakerText->SetText(Speaker);
		SpeakerText->SetVisibility(Speaker.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (ContinueHint)
	{
		ContinueHint->SetVisibility(ESlateVisibility::Hidden);
	}
	FullLine = Line.ToString();
	Wait = 0.f;
	bTyping = true;
	SetShownCharacters(0);
	OnLineStarted(Speaker, Line);
	if (FullLine.IsEmpty())
	{
		FinishTyping();
	}
}

void UNenDialogueWidget::FinishTyping()
{
	if (!bTyping)
	{
		return;
	}
	bTyping = false;
	SetShownCharacters(FullLine.Len());
	if (ContinueHint)
	{
		ContinueHint->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	OnLineFinished();
}

void UNenDialogueWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bTyping)
	{
		return;
	}
	Wait -= InDeltaTime;
	const float PerCharacter = 1.f / FMath::Max(CharactersPerSecond, 1.f);
	int32 NewShown = Shown;
	bool bTyped = false;
	while (Wait <= 0.f && NewShown < FullLine.Len())
	{
		const TCHAR Char = FullLine[NewShown++];
		Wait += PerCharacter;
		if (!FChar::IsWhitespace(Char))
		{
			bTyped = true;
		}
		if (Char == '.' || Char == '!' || Char == '?' || Char == ',')
		{
			Wait += PunctuationPause;
		}
	}
	if (NewShown != Shown)
	{
		SetShownCharacters(NewShown);
		if (bTyped)
		{
			OnCharacterTyped();
		}
	}
	if (Shown >= FullLine.Len())
	{
		FinishTyping();
	}
}

void UNenDialogueWidget::SetShownCharacters(int32 Count)
{
	Shown = FMath::Clamp(Count, 0, FullLine.Len());
	if (LineText)
	{
		LineText->SetText(FText::FromString(FullLine.Left(Shown)));
	}
}

void UNenDialogueWidget::HandleContinueButtonClicked()
{
	OnContinueClicked.ExecuteIfBound();
}

void UNenDialogueWidget::HandleCommonContinueClicked()
{
	OnContinueClicked.ExecuteIfBound();
}
