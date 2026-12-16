// Nen - the letter's "add attachment" button: opens the flower inventory and shows the flower picked

#include "NenAttachmentButtonWidget.h"
#include "NenFlowerInventoryWidget.h"
#include "NenFlowerSubsystem.h"
#include "Components/Image.h"
#include "Engine/GameInstance.h"

namespace
{
	UNenFlowerSubsystem* GetAttachmentFlowers(const UUserWidget* Widget)
	{
		const UGameInstance* GameInstance = Widget ? Widget->GetGameInstance() : nullptr;
		return GameInstance ? GameInstance->GetSubsystem<UNenFlowerSubsystem>() : nullptr;
	}
}

void UNenAttachmentButtonWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UpdateIcon();
}

void UNenAttachmentButtonWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UNenFlowerSubsystem* Flowers = GetAttachmentFlowers(this))
	{
		Flowers->OnInventoryChanged.AddUniqueDynamic(this, &UNenAttachmentButtonWidget::HandleInventoryChanged);
	}
}

void UNenAttachmentButtonWidget::NativeDestruct()
{
	if (UNenFlowerSubsystem* Flowers = GetAttachmentFlowers(this))
	{
		Flowers->OnInventoryChanged.RemoveDynamic(this, &UNenAttachmentButtonWidget::HandleInventoryChanged);
	}
	// The compose screen closed: don't leave the picker open over the game
	if (Picker && Picker->IsInViewport())
	{
		Picker->RemoveFromParent();
	}
	Super::NativeDestruct();
}

void UNenAttachmentButtonWidget::NativeOnClicked()
{
	Super::NativeOnClicked();
	OpenFlowerPicker();
}

void UNenAttachmentButtonWidget::OpenFlowerPicker()
{
	if (Picker && Picker->IsInViewport())
	{
		return;
	}
	if (!InventoryWidgetClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: Inventory Widget Class isn't set in Class Defaults, so no inventory opens."), *GetName());
		return;
	}
	if (!Picker)
	{
		Picker = CreateWidget<UNenFlowerInventoryWidget>(GetOwningPlayer(), InventoryWidgetClass);
		if (!Picker)
		{
			return;
		}
		Picker->OnFlowerChosen.AddUniqueDynamic(this, &UNenAttachmentButtonWidget::HandleFlowerChosen);
	}

	// Only one flower per letter, so nothing to exclude: the attached one shows up pre-selected
	Picker->OpenForAttachment(TArray<FGuid>());
	// Viewport, not player screen: the mailbox is in the viewport layer, which always draws above player screens
	Picker->AddToViewport(InventoryZOrder);
	if (bHasFlower)
	{
		Picker->SelectFlower(Attached.Uid);
	}
	else
	{
		Picker->FocusFirstFlower();
	}
}

void UNenAttachmentButtonWidget::HandleFlowerChosen(const FNenFlowerItem& Flower)
{
	if (Flower.IsBlank())
	{
		ClearAttachment();   // the picker's blank slot: no flower
	}
	else
	{
		SetAttachedFlower(Flower);
	}
	// Back to this button for keyboard / gamepad
	SetFocus();
}

void UNenAttachmentButtonWidget::SetAttachedFlower(const FNenFlowerItem& Flower)
{
	Attached = Flower;
	bHasFlower = true;
	UpdateIcon();
	OnAttachmentChanged.Broadcast(true, Attached);
}

void UNenAttachmentButtonWidget::ClearAttachment()
{
	if (!bHasFlower)
	{
		return;
	}
	Attached = FNenFlowerItem();
	bHasFlower = false;
	UpdateIcon();
	OnAttachmentChanged.Broadcast(false, Attached);
}

bool UNenAttachmentButtonWidget::GetAttachedFlower(FNenFlowerItem& OutFlower) const
{
	if (bHasFlower)
	{
		OutFlower = Attached;
	}
	return bHasFlower;
}

TArray<FGuid> UNenAttachmentButtonWidget::GetAttachedFlowerUids() const
{
	TArray<FGuid> Uids;
	if (bHasFlower)
	{
		Uids.Add(Attached.Uid);
	}
	return Uids;
}

void UNenAttachmentButtonWidget::HandleInventoryChanged()
{
	// The attached flower left the inventory (sent, cleared): take it off the letter
	const UNenFlowerSubsystem* Flowers = GetAttachmentFlowers(this);
	if (bHasFlower && Flowers && !Flowers->Picked.ContainsByPredicate(
		[this](const FNenFlowerItem& Item) { return Item.Uid == Attached.Uid; }))
	{
		ClearAttachment();
	}
}

void UNenAttachmentButtonWidget::UpdateIcon()
{
	if (FlowerIcon)
	{
		if (bHasFlower)
		{
			UNenFlowerSubsystem::SetFlowerIcon(FlowerIcon, Attached.FlowerId, Attached.Color);
			FlowerIcon->SetColorAndOpacity(IconTint);
			FlowerIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			FlowerIcon->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (EmptyIcon)
	{
		EmptyIcon->SetVisibility(bHasFlower ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}
