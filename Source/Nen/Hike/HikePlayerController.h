// Nen - A Short Hike style controls

#pragma once

#include "CoreMinimal.h"
#include "NenPlayerController.h"
#include "HikePlayerController.generated.h"

class UInputAction;
class UNenInteractableComponent;
class UNenInteractPromptWidget;
struct FInputActionValue;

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

protected:

	/** Widget Blueprint (parent class: Nen Interact Prompt Widget) shown near interactables */
	UPROPERTY(EditAnywhere, Category="Interaction")
	TSubclassOf<UNenInteractPromptWidget> InteractPromptClass;

	/** How often to look for the nearest interactable, in seconds */
	UPROPERTY(EditAnywhere, Category="Interaction", meta=(ClampMin="0.02", Units="s"))
	float PromptUpdateInterval = 0.1f;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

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
	virtual void OnUnPossess() override;

	void HandleMove(const FInputActionValue& Value);
	void HandleMoveReleased();
	void HandleLook(const FInputActionValue& Value);
	void HandleJumpPressed();
	void HandleJumpReleased();
	void HandleRunPressed();
	void HandleRunReleased();

private:

	class AHikeCharacter* GetHikeCharacter() const;

	void UpdateInteractPrompt();

	UPROPERTY(Transient)
	TObjectPtr<UNenInteractPromptWidget> InteractPrompt;

	FTimerHandle PromptTimer;
	bool bPromptSuppressed = false;
	FString LastPromptState;

	bool bRunToggledOn = false;

	float MoveBasisYaw = 0.f;
	bool bMoveBasisValid = false;
};
