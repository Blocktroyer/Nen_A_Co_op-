// Nen - A Short Hike style controls

#pragma once

#include "CoreMinimal.h"
#include "NenPlayerController.h"
#include "HikePlayerController.generated.h"

class UInputAction;
class UNenInteractableComponent;
class UNenInteractPromptWidget;
class UNenFlowerInventoryWidget;
enum class ENenFlowerInventoryMode : uint8;
struct FInputActionValue;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNenContinuePressed);

/**
 *  Turns player input into intent for an AHikeCharacter:
 *  camera-relative movement, look, jump (press/hold), run and interact.
 *  Mapping contexts are added by the parent ANenPlayerController.
 */
UCLASS()
class NEN_API AHikePlayerController : public ANenPlayerController
{
	GENERATED_BODY()

public:

	/** Uses the nearest interactable (mailbox etc.) the pawn is standing in range of */
	UFUNCTION(BlueprintCallable, Category="Input")
	void Interact();

	/** Nearest enabled interactable overlapping the pawn, or null */
	UFUNCTION(BlueprintPure, Category="Interaction")
	UNenInteractableComponent* GetBestInteractable() const;

	/**
	 *  Hide the interact prompt (and keep it hidden) while true, e.g. during a cutscene.
	 *  It also hides by itself while the mouse cursor is shown, so open menus need no extra call.
	 */
	UFUNCTION(BlueprintCallable, Category="Interaction")
	void SetInteractPromptSuppressed(bool bSuppressed);

	UFUNCTION(BlueprintPure, Category="Interaction")
	UNenInteractPromptWidget* GetInteractPromptWidget() const { return InteractPrompt; }

	// ---------------------------------------------------------------- cutscenes

	/**
	 *  Lock gameplay input for a cutscene: move, look, jump and run do nothing, the pawn stops,
	 *  and Interact / Jump fire On Continue Pressed instead. Unlock with false.
	 */
	UFUNCTION(BlueprintCallable, Category="Cutscene")
	void SetGameplayInputLocked(bool bLocked);

	UFUNCTION(BlueprintPure, Category="Cutscene")
	bool IsGameplayInputLocked() const { return bGameplayInputLocked; }

	/**
	 *  While input is locked, show the interact prompt with this text ("Continue") to say the game
	 *  is waiting for a press. Empty text hides it.
	 */
	UFUNCTION(BlueprintCallable, Category="Cutscene")
	void SetContinuePrompt(const FText& Prompt);

	/** Interact or Jump pressed while gameplay input is locked */
	UPROPERTY(BlueprintAssignable, Category="Cutscene")
	FOnNenContinuePressed OnContinuePressed;

	/** Any key, mouse button or gamepad button pressed while gameplay input is locked (sticks and mouse movement don't count) */
	UPROPERTY(BlueprintAssignable, Category="Cutscene")
	FOnNenContinuePressed OnAnyKeyPressed;

	// ---------------------------------------------------------------- golden flowers

	/** Set the pawn's flaps to the golden flowers in the inventory (called on possess and whenever the inventory changes) */
	UFUNCTION(BlueprintCallable, Category="Golden Flowers")
	void RefreshGoldenFlowers();

	// ---------------------------------------------------------------- inventory

	/** Open the flower inventory if it's closed, close it if it's open (the Inventory action: Esc / Menu) */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	void ToggleInventory();

	/**
	 *  Open the flower inventory (Inventory Widget Class): shows the mouse, focuses the first flower,
	 *  and stops the character until it closes. Does nothing during a cutscene.
	 */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	void OpenInventory();

	/**
	 *  Open the inventory to choose a held flower to plant (picked or received). Bind the widget's
	 *  On Flower Chosen / On Inventory Closed (Get Inventory Widget) to hear the choice. False if it can't open.
	 */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool OpenInventoryToPlant();

	UFUNCTION(BlueprintCallable, Category="Inventory")
	void CloseInventory();

	UFUNCTION(BlueprintPure, Category="Inventory")
	bool IsInventoryOpen() const;

	UFUNCTION(BlueprintPure, Category="Inventory")
	UNenFlowerInventoryWidget* GetInventoryWidget() const { return InventoryWidget; }

protected:

	/** Widget Blueprint (parent class: Nen Flower Inventory Widget) opened by the Inventory action */
	UPROPERTY(EditAnywhere, Category="Inventory")
	TSubclassOf<UNenFlowerInventoryWidget> InventoryWidgetClass;

	/** Widget Blueprint (parent class: Nen Interact Prompt Widget) shown near interactables */
	UPROPERTY(EditAnywhere, Category="Interaction")
	TSubclassOf<UNenInteractPromptWidget> InteractPromptClass;

	/** How often to look for the nearest interactable, in seconds */
	UPROPERTY(EditAnywhere, Category="Interaction", meta=(ClampMin="0.02", Units="s"))
	float PromptUpdateInterval = 0.1f;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnPossess(APawn* InPawn) override;

	UPROPERTY(EditAnywhere, Category="Input|Actions")
	UInputAction* MoveAction;

	UPROPERTY(EditAnywhere, Category="Input|Actions")
	UInputAction* LookAction;

	UPROPERTY(EditAnywhere, Category="Input|Actions")
	UInputAction* MouseLookAction;

	UPROPERTY(EditAnywhere, Category="Input|Actions")
	UInputAction* JumpAction;

	UPROPERTY(EditAnywhere, Category="Input|Actions")
	UInputAction* RunAction;

	UPROPERTY(EditAnywhere, Category="Input|Actions")
	UInputAction* InteractAction;

	/** Opens and closes the flower inventory (map it to Escape and the gamepad Menu button) */
	UPROPERTY(EditAnywhere, Category="Input|Actions")
	UInputAction* InventoryAction;

	/** Tap run to toggle instead of holding it */
	UPROPERTY(EditAnywhere, Category="Input|Options")
	bool bToggleRun = false;

	/**
	 *  Movement is relative to the camera that is actually rendering (Black Eye or otherwise).
	 *  While the stick is held, the movement basis turns toward the camera at most this fast,
	 *  so a camera blend doesn't yank your direction. Degrees per second; 0 = follow the camera instantly.
	 */
	UPROPERTY(EditAnywhere, Category="Input|Options", meta=(ClampMin=0))
	float MoveBasisTurnRate = 120.f;

	virtual void SetupInputComponent() override;
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;
	virtual void OnUnPossess() override;

	void HandleMove(const FInputActionValue& Value);
	void HandleMoveReleased();
	void HandleLook(const FInputActionValue& Value);
	void HandleJumpPressed();
	void HandleJumpReleased();
	void HandleRunPressed();
	void HandleRunReleased();

private:
	bool OpenInventoryInMode(ENenFlowerInventoryMode InMode);

	class AHikeCharacter* GetHikeCharacter() const;

	/**
	 *  Black Eye trigger volumes ignore an overlap with a pawn nobody controls yet, so a player who spawns
	 *  inside one never gets its camera. Re-send that overlap once the pawn is possessed and the level has begun play.
	 */
	void ReplayCameraVolumeOverlaps();

	void UpdateInteractPrompt();

	UPROPERTY(Transient)
	TObjectPtr<UNenInteractPromptWidget> InteractPrompt;

	FTimerHandle PromptTimer;
	bool bPromptSuppressed = false;
	FString LastPromptState;

	bool bGameplayInputLocked = false;
	FText ContinuePromptText;

	/** Cutscene or open menu: move, look, jump and run do nothing */
	bool IsGameplayBlocked() const { return bGameplayInputLocked || IsInventoryOpen(); }

	UPROPERTY(Transient)
	TObjectPtr<UNenFlowerInventoryWidget> InventoryWidget;

	UFUNCTION()
	void HandleInventoryClosed();

	void StopPawn();

	UFUNCTION()
	void HandleInventoryChanged();

	void HandleContinuePressed();

	bool bRunToggledOn = false;

	float MoveBasisYaw = 0.f;
	bool bMoveBasisValid = false;
};
