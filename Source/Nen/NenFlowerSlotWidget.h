// Nen - one flower in the inventory grid

#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "NenFlowerTypes.h"
#include "NenFlowerSlotWidget.generated.h"

class UImage;
class UNenFlowerInventoryWidget;

/**
 *  One cell of the flower inventory grid: a Common UI button, so mouse hover, gamepad focus and clicks
 *  all work. Make a Widget Blueprint with this as its parent and add:
 *    FlowerIcon      (Image, required)        - the flower's icon (its colour's own icon from the table)
 *    SelectedIcon    (any widget, optional)   - shown only while this flower is selected (e.g. the white box)
 *    UnselectedIcon  (any widget, optional)   - shown only while it isn't (e.g. the normal frame)
 *    EmptyIcon       (any widget, optional)   - shown only on the blank "no flower" slot (e.g. an X)
 *  Two states: selected (pressed) and not selected. The button Style's Selected brushes are used while
 *  selected and its Normal brushes otherwise; the icon uses Selected Icon Tint / Icon Tint to match.
 *  The inventory widget creates these; you don't place them yourself.
 */
UCLASS(Abstract)
class NEN_API UNenFlowerSlotWidget : public UCommonButtonBase
{
	GENERATED_BODY()

public:

	/** Show this flower (the inventory calls this) */
	void SetFlower(const FNenFlowerItem& InFlower, UNenFlowerInventoryWidget* InInventory);

	UFUNCTION(BlueprintPure, Category="Flower Inventory")
	FNenFlowerItem GetFlower() const { return Flower; }

	/**
	 *  Show a flower on Widget, which is either an Image or a flower slot used only for display:
	 *  the slot then can't be hovered, clicked or focused.
	 */
	static void ShowFlowerOn(UWidget* Widget, FName FlowerId, ENenFlowerColor Color);

	/** The pressed flower: shows Selected Icon */
	void SetChosen(bool bInChosen);

	UFUNCTION(BlueprintPure, Category="Flower Inventory")
	bool IsChosen() const { return bChosen; }

protected:

	virtual void NativeOnInitialized() override;
	virtual void NativeOnHovered() override;
	virtual void NativeOnUnhovered() override;
	virtual void NativeOnClicked() override;
	virtual void NativeOnDoubleClicked() override;

	/** Icon colour while not selected. White keeps the icon's own colours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower Inventory")
	FLinearColor IconTint = FLinearColor::White;

	/** Icon colour while selected. White keeps the icon's own colours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower Inventory")
	FLinearColor SelectedIconTint = FLinearColor::White;

	/** Selected or deselected: the icons and tint are already switched. For an animation or sound. */
	UFUNCTION(BlueprintImplementableEvent, Category="Flower Inventory")
	void OnChosenChanged(bool bIsChosen);

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UImage> FlowerIcon;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> SelectedIcon;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> UnselectedIcon;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> EmptyIcon;

private:

	void HandleFocusReceived();
	void HandleFocusLost();
	void UpdateState();

	FNenFlowerItem Flower;
	TWeakObjectPtr<UNenFlowerInventoryWidget> Inventory;

	bool bChosen = false;
};
