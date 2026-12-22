// Nen - writing a letter: "Dear <name>,", the letter, "Love, <name>", and a flower if you like

#include "NenLetterComposeWidget.h"
#include "NenAudio.h"
#include "NenAttachmentButtonWidget.h"
#include "NenBackendSubsystem.h"
#include "NenFlowerSubsystem.h"
#include "CommonButtonBase.h"
#include "Components/Button.h"
#include "Components/EditableText.h"
#include "Components/MultiLineEditableText.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"

namespace
{
	// Setting the text while a box is being typed in can move the cursor to the end, so only fix the
	// last letter live. Anything earlier in the name is fixed when the player leaves the box.
	void CapitalizeLastLetter(UEditableText* Box, const FString& Current)
	{
		const FString Wanted = UNenBackendSubsystem::CapitalizeName(Current);
		if (!Current.Equals(Wanted, ESearchCase::CaseSensitive)
			&& Current.LeftChop(1).Equals(Wanted.LeftChop(1), ESearchCase::CaseSensitive))
		{
			Box->SetText(FText::FromString(Wanted));
		}
	}

	void SetNameIfChanged(UEditableText* Box, const FString& Current, const FString& Wanted)
	{
		if (!Current.Equals(Wanted, ESearchCase::CaseSensitive))
		{
			Box->SetText(FText::FromString(Wanted));
		}
	}
}

void UNenLetterComposeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	To->OnTextChanged.AddUniqueDynamic(this, &UNenLetterComposeWidget::HandleToChanged);
	To->OnTextCommitted.AddUniqueDynamic(this, &UNenLetterComposeWidget::HandleToCommitted);
	From->OnTextChanged.AddUniqueDynamic(this, &UNenLetterComposeWidget::HandleFromChanged);
	From->OnTextCommitted.AddUniqueDynamic(this, &UNenLetterComposeWidget::HandleFromCommitted);
	Body->OnTextChanged.AddUniqueDynamic(this, &UNenLetterComposeWidget::HandleBodyChanged);
	WBP_AttachmentButton->OnAttachmentChanged.AddUniqueDynamic(this, &UNenLetterComposeWidget::HandleAttachmentChanged);

	if (UButton* Button = Cast<UButton>(Send))
	{
		Button->OnClicked.AddUniqueDynamic(this, &UNenLetterComposeWidget::HandleSendClicked);
	}
	else if (UCommonButtonBase* CommonButton = Cast<UCommonButtonBase>(Send))
	{
		CommonButton->OnClicked().AddUObject(this, &UNenLetterComposeWidget::HandleSendClicked);
	}
	if (UButton* Button = Cast<UButton>(Scrap))
	{
		Button->OnClicked.AddUniqueDynamic(this, &UNenLetterComposeWidget::HandleScrapClicked);
	}
	else if (UCommonButtonBase* CommonButton = Cast<UCommonButtonBase>(Scrap))
	{
		CommonButton->OnClicked().AddUObject(this, &UNenLetterComposeWidget::HandleScrapClicked);
	}

	UpdateFlowerDetails();
	UpdateSendButton();
}

bool UNenLetterComposeWidget::CanSend() const
{
	return !UNenBackendSubsystem::FormatName(To->GetText().ToString()).IsEmpty()
		&& !Body->GetText().ToString().TrimStartAndEnd().IsEmpty()
		&& !UNenBackendSubsystem::FormatName(From->GetText().ToString()).IsEmpty();
}

void UNenLetterComposeWidget::UpdateSendButton()
{
	Send->SetIsEnabled(!bSending && CanSend());
}

void UNenLetterComposeWidget::ClearFields()
{
	To->SetText(FText::GetEmpty());
	Body->SetText(FText::GetEmpty());
	From->SetText(FText::GetEmpty());
	WBP_AttachmentButton->ClearAttachment();
	UpdateSendButton();   // setting text from code doesn't fire On Text Changed
}

void UNenLetterComposeWidget::ScrapLetter()
{
	ClearFields();
	NenAudio::Play2D(this, ScrapSound);
	OnLetterScrapped.Broadcast();
}

void UNenLetterComposeWidget::SendLetter()
{
	UNenFlowerSubsystem* Flowers = GetGameInstance() ? GetGameInstance()->GetSubsystem<UNenFlowerSubsystem>() : nullptr;
	if (bSending || !Flowers || !CanSend())
	{
		return;
	}
	bSending = true;
	UpdateSendButton();

	// Empty when no flower was added: the letter then goes without one
	const TArray<FGuid> FlowerUids = WBP_AttachmentButton->GetAttachedFlowerUids();
	TWeakObjectPtr<UNenLetterComposeWidget> WeakThis(this);
	Flowers->SendLetter(
		UNenBackendSubsystem::FormatName(To->GetText().ToString()),
		Body->GetText().ToString(),
		UNenBackendSubsystem::FormatName(From->GetText().ToString()),
		FlowerUids,
		[WeakThis](bool bOk, const FString&)
		{
			UNenLetterComposeWidget* This = WeakThis.Get();
			if (!This)
			{
				return;   // the mailbox was closed meanwhile
			}
			This->bSending = false;
			This->UpdateSendButton();
			if (bOk)
			{
				This->ClearFields();
				NenAudio::Play2D(This, This->SendSound);
				This->OnLetterSent.Broadcast();
			}
			else
			{
				NenAudio::Play2D(This, This->SendFailedSound);
				This->OnSendFailed();
			}
		});
}

void UNenLetterComposeWidget::HandleSendClicked()
{
	SendLetter();
}

void UNenLetterComposeWidget::HandleScrapClicked()
{
	ScrapLetter();
}

void UNenLetterComposeWidget::HandleToChanged(const FText& Text)
{
	CapitalizeLastLetter(To, Text.ToString());
	UpdateSendButton();
}

void UNenLetterComposeWidget::HandleFromChanged(const FText& Text)
{
	CapitalizeLastLetter(From, Text.ToString());
	UpdateSendButton();
}

void UNenLetterComposeWidget::HandleBodyChanged(const FText&)
{
	UpdateSendButton();
}

// Leaving the box: also drop stray spaces and commas, or a "Dear" / "Love," typed out of habit
void UNenLetterComposeWidget::HandleToCommitted(const FText& Text, ETextCommit::Type)
{
	SetNameIfChanged(To, Text.ToString(), UNenBackendSubsystem::FormatName(Text.ToString()));
	UpdateSendButton();
}

void UNenLetterComposeWidget::HandleFromCommitted(const FText& Text, ETextCommit::Type)
{
	SetNameIfChanged(From, Text.ToString(), UNenBackendSubsystem::FormatName(Text.ToString()));
	UpdateSendButton();
}

void UNenLetterComposeWidget::HandleAttachmentChanged(bool, const FNenFlowerItem&)
{
	UpdateFlowerDetails();
}

void UNenLetterComposeWidget::UpdateFlowerDetails()
{
	FNenFlowerItem Flower;
	const bool bHasFlower = WBP_AttachmentButton->GetAttachedFlower(Flower);
	const ESlateVisibility Shown = bHasFlower ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed;
	if (FlowerDetails)
	{
		FlowerDetails->SetVisibility(Shown);
	}
	if (FlowerName)
	{
		FlowerName->SetText(bHasFlower ? UNenFlowerSubsystem::GetFlowerDisplayName(Flower.FlowerId, Flower.Color) : FText::GetEmpty());
		FlowerName->SetVisibility(Shown);
	}
	if (FlowerDescription)
	{
		FlowerDescription->SetText(bHasFlower ? UNenFlowerSubsystem::GetFlowerDescription(Flower.FlowerId, Flower.Color) : FText::GetEmpty());
		FlowerDescription->SetVisibility(Shown);
	}
}
