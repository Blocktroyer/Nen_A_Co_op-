// Nen - the letter's "add attachment" button: opens the flower inventory and shows the flower picked

#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "NenFlowerTypes.h"
#include "NenAttachmentButtonWidget.generated.h"

class UImage;
class UNenFlowerInventoryWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNenAttachmentChanged, bool, bHasFlower, const FNenFlowerItem&, Flower);

/**
 *  The attachment button on the letter compose screen. Built like the flower slot: make a Widget Blueprint
 *  with this as its parent (a Common Button) and add:
 *    FlowerIcon  (Image, required)          - the attached flower's icon; hidden while nothing is attached
 *    EmptyIcon   (any widget, optional)     - shown while nothing is attached (e.g. a "+")
 *  Clicking it opens Inventory Widget Class in attachment mode. Selecting a flower enables Select; Select
 *  attaches it, closes the inventory and shows its icon here. Clicking again lets you swap it.
 *  When sending, pass Get Attached Flower Uids to Send Letter BP's Flower Uids.
 */
UCLASS(Abstract)
class NEN_API UNenAttachmentButtonWidget : public UCommonButtonBase
{
	GENERATED_BODY()

public:

	/** Open the inventory to pick a flower (what clicking does) */
	UFUNCTION(BlueprintCallable, Category="Attachment")
	void OpenFlowerPicker();

	UFUNCTION(BlueprintPure, Category="Attachment")
	bool HasAttachment() const { return bHasFlower; }

	/** The attached flower. False if none. */
	UFUNCTION(BlueprintPure, Category="Attachment")
	bool GetAttachedFlower(FNenFlowerItem& OutFlower) const;

	/** For Send Letter BP's Flower Uids: the attached flower's Uid, or empty */
	UFUNCTION(BlueprintPure, Category="Attachment")
	TArray<FGuid> GetAttachedFlowerUids() const;

	/** Attach this flower (normally done by the inventory's Select) */
	UFUNCTION(BlueprintCallable, Category="Attachment")
	void SetAttachedFlower(const FNenFlowerItem& Flower);

	/** Take the flower off (e.g. after the letter is sent, or a "remove" button) */
	UFUNCTION(BlueprintCallable, Category="Attachment")
	void ClearAttachment();

	/** A flower was attached, swapped or taken off */
	UPROPERTY(BlueprintAssignable, Category="Attachment")
	FOnNenAttachmentChanged OnAttachmentChanged;

protected:

	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnClicked() override;

	/** The inventory screen to open (a Widget Blueprint of Nen Flower Inventory Widget, e.g. WBP_FlowerInventory) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachment")
	TSubclassOf<UNenFlowerInventoryWidget> InventoryWidgetClass;

	/** Z order of the inventory on screen: above the compose screen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachment")
	int32 InventoryZOrder = 50;

	/** Icon colour of the attached flower. White keeps the icon's own colours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachment")
	FLinearColor IconTint = FLinearColor::White;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UImage> FlowerIcon;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> EmptyIcon;

private:

	UFUNCTION()
	void HandleFlowerChosen(const FNenFlowerItem& Flower);

	UFUNCTION()
	void HandleInventoryChanged();

	void UpdateIcon();

	UPROPERTY(Transient)
	TObjectPtr<UNenFlowerInventoryWidget> Picker;

	FNenFlowerItem Attached;
	bool bHasFlower = false;
};
