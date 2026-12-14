// Nen - one flower in the inventory grid

#include "NenFlowerSlotWidget.h"
#include "NenFlowerInventoryWidget.h"
#include "NenFlowerSubsystem.h"
#include "Components/Image.h"

void UNenFlowerSlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// Gamepad / keyboard navigation moves focus rather than the mouse: treat focus like hover
	OnFocusReceived().AddUObject(this, &UNenFlowerSlotWidget::HandleFocusReceived);
	OnFocusLost().AddUObject(this, &UNenFlowerSlotWidget::HandleFocusLost);

	// Selected uses the button Style's Selected brushes, Not Selected its Normal ones.
	// The inventory decides which flower is selected, so it stays clickable and doesn't toggle off.
	SetIsSelectable(true);
	SetIsToggleable(false);
	SetIsInteractableWhenSelected(true);
	SetShouldSelectUponReceivingFocus(false);
	UpdateState();
}

void UNenFlowerSlotWidget::SetFlower(const FNenFlowerItem& InFlower, UNenFlowerInventoryWidget* InInventory)
{
	Flower = InFlower;
	Inventory = InInventory;
	UNenFlowerSubsystem::SetFlowerIcon(FlowerIcon, Flower.FlowerId, Flower.Color);
	bChosen = false;
	UpdateState();   // SetFlowerIcon reset the tint
}

void UNenFlowerSlotWidget::SetChosen(bool bInChosen)
{
	const bool bChanged = bChosen != bInChosen;
	bChosen = bInChosen;
	UpdateState();
	if (bChanged)
	{
		OnChosenChanged(bChosen);
	}
}

void UNenFlowerSlotWidget::NativeOnHovered()
{
	Super::NativeOnHovered();
	if (UNenFlowerInventoryWidget* Owner = Inventory.Get())
	{
		Owner->HandleSlotHovered(this);
	}
}

void UNenFlowerSlotWidget::NativeOnUnhovered()
{
	Super::NativeOnUnhovered();
	if (UNenFlowerInventoryWidget* Owner = Inventory.Get())
	{
		Owner->HandleSlotUnhovered(this);
	}
}

void UNenFlowerSlotWidget::HandleFocusReceived()
{
	if (UNenFlowerInventoryWidget* Owner = Inventory.Get())
	{
		Owner->HandleSlotHovered(this);
	}
}

void UNenFlowerSlotWidget::HandleFocusLost()
{
	if (UNenFlowerInventoryWidget* Owner = Inventory.Get())
	{
		Owner->HandleSlotUnhovered(this);
	}
}

void UNenFlowerSlotWidget::NativeOnClicked()
{
	Super::NativeOnClicked();
	if (UNenFlowerInventoryWidget* Owner = Inventory.Get())
	{
		Owner->HandleSlotClicked(this);
	}
}

void UNenFlowerSlotWidget::NativeOnDoubleClicked()
{
	Super::NativeOnDoubleClicked();
	if (UNenFlowerInventoryWidget* Owner = Inventory.Get())
	{
		Owner->HandleSlotDoubleClicked(this);
	}
}

void UNenFlowerSlotWidget::UpdateState()
{
	if (GetSelected() != bChosen)
	{
		if (bChosen)
		{
			SetIsSelected(true, /*bGiveClickFeedback*/ false);
		}
		else
		{
			// SetIsSelected(false) is ignored on non-toggleable buttons; this always deselects
			ClearSelection();
		}
	}
	if (FlowerIcon)
	{
		FlowerIcon->SetColorAndOpacity(bChosen ? SelectedIconTint : IconTint);
	}
	if (SelectedIcon)
	{
		SelectedIcon->SetVisibility(bChosen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (UnselectedIcon)
	{
		UnselectedIcon->SetVisibility(bChosen ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}
