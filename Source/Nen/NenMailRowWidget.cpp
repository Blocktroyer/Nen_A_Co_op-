// Nen - one letter in the mailbox list: the writer's icon, who it's from, and the first lines

#include "NenMailRowWidget.h"
#include "NenAudio.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"

void UNenMailRowWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	MailRow->OnClicked.AddUniqueDynamic(this, &UNenMailRowWidget::HandleClicked);
	MailRow->OnHovered.AddUniqueDynamic(this, &UNenMailRowWidget::HandleHovered);
	// Wrap long lines, and end with "..." where the text box runs out of height
	PreviewText->SetAutoWrapText(true);
	PreviewText->SetTextOverflowPolicy(ETextOverflowPolicy::MultilineEllipsis);
}

void UNenMailRowWidget::NativeConstruct()
{
	Super::NativeConstruct();
	UpdateRow();
}

void UNenMailRowWidget::SetLetter(const FNenLetter& NewLetter)
{
	Letter = NewLetter;
	UpdateRow();
}

void UNenMailRowWidget::HandleHovered()
{
	NenAudio::Play2D(this, HoverSound, 1.f, 0.05f);
}

void UNenMailRowWidget::HandleClicked()
{
	NenAudio::Play2D(this, ClickSound);
	OnRowClicked.Broadcast(Letter);
}

void UNenMailRowWidget::UpdateRow()
{
	const FText Sender = Letter.bSentByMe ? MeName
		: Letter.From.IsEmpty() ? UnnamedPartner
		: FText::FromString(Letter.From);
	FromText->SetText(Sender);

	TArray<FString> Lines;
	Letter.Body.ParseIntoArrayLines(Lines);
	Lines.RemoveAll([](const FString& Line) { return Line.TrimStartAndEnd().IsEmpty(); });
	const bool bMore = Lines.Num() > PreviewLines;
	if (bMore)
	{
		Lines.SetNum(PreviewLines);
	}
	FString Preview = FString::Join(Lines, TEXT("\n"));
	if (bMore)
	{
		Preview += TEXT("...");
	}
	PreviewText->SetText(FText::FromString(Preview));

	const UGameInstance* GameInstance = GetGameInstance();
	const UNenBackendSubsystem* Backend = GameInstance ? GameInstance->GetSubsystem<UNenBackendSubsystem>() : nullptr;
	const int32 Writer = Backend ? Backend->GetLetterPlayerNumber(Letter) : 0;
	UTexture2D* Texture = Writer == 1 ? PlayerOneIcon.Get() : Writer == 2 ? PlayerTwoIcon.Get() : nullptr;
	if (Texture)   // otherwise keep the image set in the Designer
	{
		Icon->SetBrushFromTexture(Texture);
	}
}
