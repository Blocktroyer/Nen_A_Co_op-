// Nen - the flower inventory: a grid of flowers on the left, the hovered flower's details on the right

#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "NenFlowerTypes.h"
#include "NenFlowerInventoryWidget.generated.h"

class USoundBase;
class UCommonButtonBase;
class UNenFlowerSlotWidget;
class UTextBlock;
class UUniformGridPanel;

/** What the inventory screen is open for */
UENUM(BlueprintType)
enum class ENenFlowerInventoryMode : uint8
{
	/** Look at every flower, picked and received */
	Browse,
	/** Choose a picked flower to attach to a letter: click one, then Select */
	PickAttachment,
	/** Choose any held flower (picked or received) to plant: click one, then Select */
	PickToPlant,
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNenFlowerChosen, const FNenFlowerItem&, Flower);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNenInventoryClosed);

/**
 *  The flower inventory screen. Make a Widget Blueprint with this as its parent, with two columns:
 *  Left:
 *    FlowerGrid        (Uniform Grid Panel, required)  - filled with Slot Class widgets, Columns per row
 *    EmptyMessage      (any widget, optional)          - shown instead when there are no flowers
 *  Right (the details of the hovered flower; all optional):
 *    DetailPanel       (any widget)    - hidden while no flower is shown
 *    DetailIcon        (a flower slot, e.g. WBP_FlowerSlot, or an Image) - big icon; a slot is display only
 *    DetailName        (Text)          - "Blue Tulip"
 *    DetailDescription (Text)          - the description plus the colour's text
 *    DetailFrom        (Text)          - "Picked by you" / "From Sam"
 *    DetailNote        (Text)          - received flowers: the letter they came in
 *    SelectButton      (Common Button) - bottom right; only shown when picking an attachment
 *    CloseButton       (Common Button) - closes the screen
 *
 *  Picking an attachment also shows a blank slot first: choosing it takes the flower off the letter.
 *
 *  Browse: Open Inventory. Picking an attachment: Open For Attachment; the player clicks a flower and
 *  then Select (or double-clicks it), On Flower Chosen fires with that flower and the screen closes.
 *  Add it to the screen yourself (Create Widget -> Add to Viewport, or push it on a Common UI stack).
 */
UCLASS(Abstract)
class NEN_API UNenFlowerInventoryWidget : public UCommonUserWidget
{
	GENERATED_BODY()

public:

	/** Show every flower (picked and received) */
	UFUNCTION(BlueprintCallable, Category="Flower Inventory")
	void OpenInventory();

	/**
	 *  Show picked flowers to choose one to attach. Exclude Uids: flowers already attached to the letter.
	 *  Bind On Flower Chosen first.
	 */
	UFUNCTION(BlueprintCallable, Category="Flower Inventory", meta=(AutoCreateRefTerm="ExcludeUids"))
	void OpenForAttachment(const TArray<FGuid>& ExcludeUids);

	/** Show every held flower (picked and received) to choose one to plant. Bind On Flower Chosen first. */
	UFUNCTION(BlueprintCallable, Category="Flower Inventory")
	void OpenForPlanting();

	/** Rebuild the grid (happens by itself when the inventory changes) */
	UFUNCTION(BlueprintCallable, Category="Flower Inventory")
	void Refresh();

	/** Picking an attachment: send the chosen flower out through On Flower Chosen and close */
	UFUNCTION(BlueprintCallable, Category="Flower Inventory")
	void ConfirmSelection();

	/** Select this flower, as if it were clicked (e.g. the one already attached). Nothing if it isn't shown. */
	UFUNCTION(BlueprintCallable, Category="Flower Inventory")
	void SelectFlower(const FGuid& Uid);

	/** Give keyboard / gamepad focus to the first flower (done when the screen opens) */
	UFUNCTION(BlueprintCallable, Category="Flower Inventory")
	void FocusFirstFlower();

	UFUNCTION(BlueprintPure, Category="Flower Inventory")
	ENenFlowerInventoryMode GetMode() const { return Mode; }

	/** The flower pressed (selected) so far, which shows its Selected Icon. False if none. */
	UFUNCTION(BlueprintPure, Category="Flower Inventory")
	bool GetChosenFlower(FNenFlowerItem& OutFlower) const;

	/** Picking an attachment: the player chose this flower, or the blank slot (Flower Id is None). The screen closes right after. */
	UPROPERTY(BlueprintAssignable, Category="Flower Inventory")
	FOnNenFlowerChosen OnFlowerChosen;

	/** The screen was closed (removed from the screen), however that happened */
	UPROPERTY(BlueprintAssignable, Category="Flower Inventory")
	FOnNenInventoryClosed OnInventoryClosed;

	/** Closes the screen. By default removes it from its parent; override it if you push it on a stack. */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="Flower Inventory")
	void CloseInventory();

	// Called by the slots
	void HandleSlotHovered(UNenFlowerSlotWidget* SlotWidget);
	void HandleSlotUnhovered(UNenFlowerSlotWidget* SlotWidget);
	void HandleSlotClicked(UNenFlowerSlotWidget* SlotWidget);
	void HandleSlotDoubleClicked(UNenFlowerSlotWidget* SlotWidget);

protected:

	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** The details panel now shows this flower: for anything extra (a 3D preview, a sound...) */
	UFUNCTION(BlueprintImplementableEvent, Category="Flower Inventory")
	void OnDetailsShown(const FNenFlowerItem& Flower);

	/** The widget used for each flower in the grid (a Widget Blueprint of Nen Flower Slot Widget) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower Inventory")
	TSubclassOf<UNenFlowerSlotWidget> SlotClass;

	/** The book opens */
	UPROPERTY(EditAnywhere, Category="Flower Inventory|Sound")
	TObjectPtr<USoundBase> OpenSound;

	/** The book closes */
	UPROPERTY(EditAnywhere, Category="Flower Inventory|Sound")
	TObjectPtr<USoundBase> CloseSound;

	/** A flower was chosen for a letter */
	UPROPERTY(EditAnywhere, Category="Flower Inventory|Sound")
	TObjectPtr<USoundBase> AttachSound;

	/** Flowers per row */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower Inventory", meta=(ClampMin="1"))
	int32 Columns = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower Inventory")
	FText PickedByYouText = NSLOCTEXT("Nen", "FlowerPickedByYou", "Picked by you");

	/** {From} is the sender's name */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flower Inventory")
	FText FromText = NSLOCTEXT("Nen", "FlowerFrom", "From {From}");

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UUniformGridPanel> FlowerGrid;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> EmptyMessage;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> DetailPanel;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> DetailIcon;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> DetailName;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> DetailDescription;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> DetailFrom;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> DetailNote;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UCommonButtonBase> SelectButton;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UCommonButtonBase> CloseButton;

private:

	UFUNCTION()
	void HandleInventoryChanged();

	void HandleSelectClicked();
	void HandleCloseClicked();

	void ShowDetails(const FNenFlowerItem* Flower);
	void UpdateSelectButton();
	UNenFlowerSlotWidget* FindChosenSlot() const;
	UNenFlowerSlotWidget* FindSlot(const FGuid& Uid) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UNenFlowerSlotWidget>> Slots;

	ENenFlowerInventoryMode Mode = ENenFlowerInventoryMode::Browse;
	TArray<FGuid> Excluded;
	FGuid ChosenUid;
	FGuid ShownUid;   // the flower in the details panel
};
