// Nen - reading a letter: the letter on the left, its flower (or the postcard back) on the right

#include "NenLetterViewWidget.h"
#include "NenFlowerSlotWidget.h"
#include "NenFlowerSubsystem.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"

namespace
{
	FText FormatLetterName(const FText& Format, const FText& NoName, const FString& Name)
	{
		if (Name.IsEmpty())
		{
			return NoName;
		}
		FFormatNamedArguments Args;
		Args.Add(TEXT("Name"), FText::FromString(Name));
		return FText::Format(Format, Args);
	}
}

void UNenLetterViewWidget::SetLetter(const FNenLetter& Letter)
{
	ShownLetter = Letter;
	DearText->SetText(FormatLetterName(DearFormat, DearNoName, ShownLetter.To));
	BodyText->SetText(FText::FromString(ShownLetter.Body));
	LoveText->SetText(FormatLetterName(LoveFormat, LoveNoName, ShownLetter.From));

	if (ShownLetter.Attachments.Num() == 0)
	{
		FlowerSwitcher->SetActiveWidget(NoFlowerPage);
		return;
	}
	const FNenAttachment& Flower = ShownLetter.Attachments[0];
	UNenFlowerSlotWidget::ShowFlowerOn(FlowerIcon, Flower.FlowerId, Flower.Color);
	FlowerName->SetText(UNenFlowerSubsystem::GetFlowerDisplayName(Flower.FlowerId, Flower.Color));
	FlowerDescription->SetText(UNenFlowerSubsystem::GetFlowerDescription(Flower.FlowerId, Flower.Color));
	FlowerSwitcher->SetActiveWidget(FlowerPage);
}
