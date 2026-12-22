// Nen - the flower inventory: a grid of flowers on the left, the hovered flower's details on the right

#include "NenFlowerInventoryWidget.h"
#include "NenAudio.h"
#include "NenFlowerSlotWidget.h"
#include "NenFlowerSubsystem.h"
#include "CommonButtonBase.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Engine/GameInstance.h"

namespace
{
	// The blank slot's Uid, so it can be found and selected like any flower
	const FGuid BlankSlotUid(0x4E656E, 0x426C616E, 0x6B, 1);

	UNenFlowerSubsystem* GetInventoryFlowers(const UUserWidget* Widget)
	{
		const UGameInstance* GameInstance = Widget ? Widget->GetGameInstance() : nullptr;
		return GameInstance ? GameInstance->GetSubsystem<UNenFlowerSubsystem>() : nullptr;
	}
}

void UNenFlowerInventoryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (SelectButton)
	{
		SelectButton->OnClicked().AddUObject(this, &UNenFlowerInventoryWidget::HandleSelectClicked);
	}
	if (CloseButton)
	{
		CloseButton->OnClicked().AddUObject(this, &UNenFlowerInventoryWidget::HandleCloseClicked);
	}
}

void UNenFlowerInventoryWidget::NativeConstruct()
{
	Super::NativeConstruct();
	NenAudio::Play2D(this, OpenSound);
	if (UNenFlowerSubsystem* Flowers = GetInventoryFlowers(this))
	{
		Flowers->OnInventoryChanged.AddUniqueDynamic(this, &UNenFlowerInventoryWidget::HandleInventoryChanged);
	}
	Refresh();
	FocusFirstFlower();
}

void UNenFlowerInventoryWidget::NativeDestruct()
{
	if (UNenFlowerSubsystem* Flowers = GetInventoryFlowers(this))
	{
		Flowers->OnInventoryChanged.RemoveDynamic(this, &UNenFlowerInventoryWidget::HandleInventoryChanged);
	}
	if (const UWorld* World = GetWorld(); World && !World->bIsTearingDown)
	{
		NenAudio::Play2D(this, CloseSound);
	}
	OnInventoryClosed.Broadcast();
	Super::NativeDestruct();
}

void UNenFlowerInventoryWidget::OpenInventory()
{
	Mode = ENenFlowerInventoryMode::Browse;
	Excluded.Reset();
	ChosenUid.Invalidate();
	Refresh();
	FocusFirstFlower();
}

void UNenFlowerInventoryWidget::OpenForAttachment(const TArray<FGuid>& ExcludeUids)
{
	Mode = ENenFlowerInventoryMode::PickAttachment;
	Excluded = ExcludeUids;
	ChosenUid.Invalidate();
	Refresh();
	FocusFirstFlower();
}

void UNenFlowerInventoryWidget::OpenForPlanting()
{
	Mode = ENenFlowerInventoryMode::PickToPlant;
	Excluded.Reset();
	ChosenUid.Invalidate();
	Refresh();
	FocusFirstFlower();
}

void UNenFlowerInventoryWidget::HandleInventoryChanged()
{
	Refresh();
}

void UNenFlowerInventoryWidget::Refresh()
{
	if (!FlowerGrid)
	{
		return;
	}
	FlowerGrid->ClearChildren();
	Slots.Reset();

	UNenFlowerSubsystem* Flowers = GetInventoryFlowers(this);
	TArray<FNenFlowerItem> Items;
	if (Flowers)
	{
		if (Mode == ENenFlowerInventoryMode::PickAttachment)
		{
			// Only picked flowers can be sent (received ones can't be re-gifted)
			for (const FNenFlowerItem& Item : Flowers->Picked)
			{
				if (!Excluded.Contains(Item.Uid))
				{
					Items.Add(Item);
				}
			}
		}
		else
		{
			Items = Flowers->GetAllFlowers();
		}
	}

	const bool bHasFlowers = Items.Num() > 0;
	if (bHasFlowers && Mode == ENenFlowerInventoryMode::PickAttachment)
	{
		FNenFlowerItem Blank;
		Blank.Uid = BlankSlotUid;
		Items.Insert(Blank, 0);
	}

	if (SlotClass)
	{
		const int32 PerRow = FMath::Max(1, Columns);
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			UNenFlowerSlotWidget* SlotWidget = CreateWidget<UNenFlowerSlotWidget>(this, SlotClass);
			SlotWidget->SetFlower(Items[i], this);
			FlowerGrid->AddChildToUniformGrid(SlotWidget, i / PerRow, i % PerRow);
			Slots.Add(SlotWidget);
		}
	}
	else if (Items.Num() > 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: Slot Class isn't set, so no flowers are shown"), *GetName());
	}

	if (EmptyMessage)
	{
		EmptyMessage->SetVisibility(bHasFlowers ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}

	// The chosen flower may have gone (sent, cleared): forget it
	UNenFlowerSlotWidget* Chosen = FindChosenSlot();
	if (!Chosen)
	{
		ChosenUid.Invalidate();
	}
	else
	{
		Chosen->SetChosen(true);
	}

	// Keep showing the same flower if it's still there, else the chosen one, else the first
	const FNenFlowerItem* ToShow = Items.FindByPredicate([this](const FNenFlowerItem& Item) { return Item.Uid == ShownUid && ShownUid.IsValid(); });
	if (!ToShow && Chosen)
	{
		ToShow = Items.FindByPredicate([this](const FNenFlowerItem& Item) { return Item.Uid == ChosenUid; });
	}
	if (!ToShow && Items.Num() > 0)
	{
		ToShow = &Items[0];
	}
	ShowDetails(ToShow);

	if (SelectButton)
	{
		SelectButton->SetVisibility(Mode != ENenFlowerInventoryMode::Browse
			? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	UpdateSelectButton();
}

void UNenFlowerInventoryWidget::SelectFlower(const FGuid& Uid)
{
	if (UNenFlowerSlotWidget* SlotWidget = FindSlot(Uid))
	{
		HandleSlotClicked(SlotWidget);
		SlotWidget->SetFocus();
	}
}

void UNenFlowerInventoryWidget::FocusFirstFlower()
{
	if (Slots.Num() > 0 && Slots[0])
	{
		Slots[0]->SetFocus();
	}
}

bool UNenFlowerInventoryWidget::GetChosenFlower(FNenFlowerItem& OutFlower) const
{
	if (const UNenFlowerSlotWidget* Chosen = FindChosenSlot())
	{
		OutFlower = Chosen->GetFlower();
		return true;
	}
	return false;
}

UNenFlowerSlotWidget* UNenFlowerInventoryWidget::FindChosenSlot() const
{
	return FindSlot(ChosenUid);
}

UNenFlowerSlotWidget* UNenFlowerInventoryWidget::FindSlot(const FGuid& Uid) const
{
	if (!Uid.IsValid())
	{
		return nullptr;
	}
	for (UNenFlowerSlotWidget* SlotWidget : Slots)
	{
		if (SlotWidget && SlotWidget->GetFlower().Uid == Uid)
		{
			return SlotWidget;
		}
	}
	return nullptr;
}

void UNenFlowerInventoryWidget::HandleSlotHovered(UNenFlowerSlotWidget* SlotWidget)
{
	if (SlotWidget)
	{
		const FNenFlowerItem Flower = SlotWidget->GetFlower();
		ShowDetails(&Flower);
	}
}

void UNenFlowerInventoryWidget::HandleSlotUnhovered(UNenFlowerSlotWidget* SlotWidget)
{
	// Details go back to the selected flower, if there is one; otherwise stay on the last one hovered
	if (const UNenFlowerSlotWidget* Chosen = FindChosenSlot())
	{
		const FNenFlowerItem Flower = Chosen->GetFlower();
		ShowDetails(&Flower);
	}
}

void UNenFlowerInventoryWidget::HandleSlotClicked(UNenFlowerSlotWidget* SlotWidget)
{
	if (!SlotWidget)
	{
		return;
	}
	if (UNenFlowerSlotWidget* Previous = FindChosenSlot())
	{
		Previous->SetChosen(false);
	}
	ChosenUid = SlotWidget->GetFlower().Uid;
	SlotWidget->SetChosen(true);
	const FNenFlowerItem Flower = SlotWidget->GetFlower();
	ShowDetails(&Flower);
	UpdateSelectButton();
}

void UNenFlowerInventoryWidget::HandleSlotDoubleClicked(UNenFlowerSlotWidget* SlotWidget)
{
	if (Mode != ENenFlowerInventoryMode::Browse)
	{
		HandleSlotClicked(SlotWidget);
		ConfirmSelection();
	}
}

void UNenFlowerInventoryWidget::HandleSelectClicked()
{
	ConfirmSelection();
}

void UNenFlowerInventoryWidget::HandleCloseClicked()
{
	CloseInventory();
}

void UNenFlowerInventoryWidget::ConfirmSelection()
{
	FNenFlowerItem Flower;
	if (Mode == ENenFlowerInventoryMode::Browse || !GetChosenFlower(Flower))
	{
		return;
	}
	if (Mode == ENenFlowerInventoryMode::PickAttachment && !Flower.IsBlank())
	{
		NenAudio::Play2D(this, AttachSound);
	}
	OnFlowerChosen.Broadcast(Flower);
	CloseInventory();
}

void UNenFlowerInventoryWidget::CloseInventory_Implementation()
{
	RemoveFromParent();
}

void UNenFlowerInventoryWidget::UpdateSelectButton()
{
	if (SelectButton)
	{
		SelectButton->SetIsEnabled(FindChosenSlot() != nullptr);
	}
}

void UNenFlowerInventoryWidget::ShowDetails(const FNenFlowerItem* Flower)
{
	if (Flower && Flower->IsBlank())
	{
		Flower = nullptr;   // the blank slot has nothing to show
	}
	if (DetailPanel)
	{
		DetailPanel->SetVisibility(Flower ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Hidden);
	}
	if (!Flower)
	{
		ShownUid.Invalidate();
		return;
	}
	ShownUid = Flower->Uid;

	if (DetailIcon)
	{
		UNenFlowerSlotWidget::ShowFlowerOn(DetailIcon, Flower->FlowerId, Flower->Color);
	}
	if (DetailName)
	{
		DetailName->SetText(UNenFlowerSubsystem::GetFlowerDisplayName(Flower->FlowerId, Flower->Color));
	}
	if (DetailDescription)
	{
		DetailDescription->SetText(UNenFlowerSubsystem::GetFlowerDescription(Flower->FlowerId, Flower->Color));
	}
	if (DetailFrom)
	{
		FFormatNamedArguments Args;
		Args.Add(TEXT("From"), FText::FromString(Flower->From));
		DetailFrom->SetText(Flower->bReceived ? FText::Format(FromText, Args) : PickedByYouText);
	}
	if (DetailNote)
	{
		DetailNote->SetText(FText::FromString(Flower->Note));
		DetailNote->SetVisibility(Flower->bReceived && !Flower->Note.IsEmpty()
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	OnDetailsShown(*Flower);
}
