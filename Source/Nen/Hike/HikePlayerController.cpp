// Nen - A Short Hike style controls

#include "HikePlayerController.h"
#include "HikeCharacter.h"
#include "NenInteractableComponent.h"
#include "NenInteractPromptWidget.h"
#include "NenFlowerSubsystem.h"
#include "NenFlowerInventoryWidget.h"
#include "HikeMovementComponent.h"
#include "Engine/GameInstance.h"
#include "Blueprint/UserWidget.h"
#include "TimerManager.h"
#include "EnhancedInputComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "InputActionValue.h"
#include "Nen.h"
#include "GameFramework/Pawn.h"

void AHikePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		UE_LOG(LogNen, Error, TEXT("'%s' needs an Enhanced Input component."), *GetNameSafe(this));
		return;
	}

	if (MoveAction)
	{
		Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AHikePlayerController::HandleMove);
		Input->BindAction(MoveAction, ETriggerEvent::Completed, this, &AHikePlayerController::HandleMoveReleased);
		Input->BindAction(MoveAction, ETriggerEvent::Canceled, this, &AHikePlayerController::HandleMoveReleased);
	}
	if (LookAction)
	{
		Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AHikePlayerController::HandleLook);
	}
	if (MouseLookAction)
	{
		Input->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AHikePlayerController::HandleLook);
	}
	if (JumpAction)
	{
		Input->BindAction(JumpAction, ETriggerEvent::Started, this, &AHikePlayerController::HandleJumpPressed);
		Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &AHikePlayerController::HandleJumpReleased);
		Input->BindAction(JumpAction, ETriggerEvent::Canceled, this, &AHikePlayerController::HandleJumpReleased);
	}
	if (RunAction)
	{
		Input->BindAction(RunAction, ETriggerEvent::Started, this, &AHikePlayerController::HandleRunPressed);
		Input->BindAction(RunAction, ETriggerEvent::Completed, this, &AHikePlayerController::HandleRunReleased);
		Input->BindAction(RunAction, ETriggerEvent::Canceled, this, &AHikePlayerController::HandleRunReleased);
	}
	if (InteractAction)
	{
		Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AHikePlayerController::Interact);
	}
	if (InventoryAction)
	{
		Input->BindAction(InventoryAction, ETriggerEvent::Started, this, &AHikePlayerController::ToggleInventory);
	}
}

void AHikePlayerController::Interact()
{
	if (bGameplayInputLocked)
	{
		HandleContinuePressed();
		return;
	}
	if (IsInventoryOpen())
	{
		return;
	}
	if (UNenInteractableComponent* Interactable = GetBestInteractable())
	{
		UE_LOG(LogNen, Log, TEXT("Interact: %s (%s)"), *GetNameSafe(Interactable->GetOwner()), *Interactable->Prompt.ToString());
		Interactable->Interact(GetPawn());
	}
	else
	{
		UE_LOG(LogNen, Log, TEXT("Interact: nothing in range"));
	}
}

UNenInteractableComponent* AHikePlayerController::GetBestInteractable() const
{
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return nullptr;
	}

	TArray<UPrimitiveComponent*> Overlapping;
	ControlledPawn->GetOverlappingComponents(Overlapping);

	UNenInteractableComponent* Best = nullptr;
	float BestDistanceSq = TNumericLimits<float>::Max();
	for (UPrimitiveComponent* Component : Overlapping)
	{
		UNenInteractableComponent* Interactable = Cast<UNenInteractableComponent>(Component);
		if (!Interactable || !Interactable->bEnabled)
		{
			continue;
		}
		const float DistanceSq = FVector::DistSquared(Interactable->GetComponentLocation(), ControlledPawn->GetActorLocation());
		if (DistanceSq < BestDistanceSq)
		{
			Best = Interactable;
			BestDistanceSq = DistanceSq;
		}
	}
	return Best;
}

void AHikePlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (UNenFlowerSubsystem* Flowers = GetGameInstance() ? GetGameInstance()->GetSubsystem<UNenFlowerSubsystem>() : nullptr)
	{
		Flowers->OnInventoryChanged.AddUniqueDynamic(this, &AHikePlayerController::HandleInventoryChanged);
	}
	RefreshGoldenFlowers();

	// Only the local player sees UI
	if (!IsLocalPlayerController())
	{
		return;
	}
	if (!InteractPromptClass)
	{
		UE_LOG(LogNen, Warning, TEXT("%s: Interact Prompt Class isn't set in Class Defaults, so there's no interact prompt."), *GetName());
		return;
	}
	InteractPrompt = CreateWidget<UNenInteractPromptWidget>(this, InteractPromptClass);
	if (!InteractPrompt)
	{
		UE_LOG(LogNen, Warning, TEXT("%s: couldn't create %s"), *GetName(), *InteractPromptClass->GetName());
		return;
	}
	UE_LOG(LogNen, Log, TEXT("%s: interact prompt %s created"), *GetName(), *InteractPrompt->GetName());
	InteractPrompt->AddToPlayerScreen();
	InteractPrompt->SetInteractAction(InteractAction);
	GetWorldTimerManager().SetTimer(PromptTimer, this, &AHikePlayerController::UpdateInteractPrompt,
		PromptUpdateInterval, /*bLoop*/ true);
}

void AHikePlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PromptTimer);
	if (UNenFlowerSubsystem* Flowers = GetGameInstance() ? GetGameInstance()->GetSubsystem<UNenFlowerSubsystem>() : nullptr)
	{
		Flowers->OnInventoryChanged.RemoveDynamic(this, &AHikePlayerController::HandleInventoryChanged);
	}
	if (InteractPrompt)
	{
		InteractPrompt->RemoveFromParent();
		InteractPrompt = nullptr;
	}
	if (InventoryWidget)
	{
		InventoryWidget->OnInventoryClosed.RemoveDynamic(this, &AHikePlayerController::HandleInventoryClosed);
		InventoryWidget->RemoveFromParent();
		InventoryWidget = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AHikePlayerController::SetInteractPromptSuppressed(bool bSuppressed)
{
	bPromptSuppressed = bSuppressed;
	UpdateInteractPrompt();
}

void AHikePlayerController::UpdateInteractPrompt()
{
	if (!InteractPrompt)
	{
		return;
	}
	// Cutscene: only the "continue" prompt, when one is set
	if (bGameplayInputLocked)
	{
		if (ContinuePromptText.IsEmpty())
		{
			InteractPrompt->HidePrompt();
		}
		else
		{
			InteractPrompt->ShowPrompt(ContinuePromptText);
		}
		return;
	}

	// A shown cursor means a menu (mailbox, inventory) is open: no prompt over it
	UNenInteractableComponent* Best = (bPromptSuppressed || bShowMouseCursor) ? nullptr : GetBestInteractable();
	if (Best)
	{
		InteractPrompt->ShowPrompt(Best->Prompt);
	}
	else
	{
		InteractPrompt->HidePrompt();
	}

	// Log only when the reason changes, so the Output Log says why the prompt is or isn't there
	const FString State = bPromptSuppressed ? TEXT("hidden: suppressed by Set Interact Prompt Suppressed")
		: bShowMouseCursor ? TEXT("hidden: mouse cursor is shown (a menu is open?)")
		: Best ? FString::Printf(TEXT("shown: %s (%s)"), *GetNameSafe(Best->GetOwner()), *Best->Prompt.ToString())
		: TEXT("hidden: nothing in range");
	if (State != LastPromptState)
	{
		LastPromptState = State;
		UE_LOG(LogNen, Log, TEXT("Interact prompt %s"), *State);
	}
}

void AHikePlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// World sounds get louder as the hiker gets close, not the camera (it can be far away).
	// Left and right still follow the camera.
	if (InPawn && IsLocalController())
	{
		SetAudioListenerAttenuationOverride(InPawn->GetRootComponent(), FVector::ZeroVector);
	}
	RefreshGoldenFlowers();

	// next tick: by then the level's cameras have begun play and registered with Black Eye
	if (IsLocalController())
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &AHikePlayerController::ReplayCameraVolumeOverlaps);
	}
}

void AHikePlayerController::ReplayCameraVolumeOverlaps()
{
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return;
	}

	// found by path so Nen does not need to link against the Black Eye module
	static const TSoftClassPtr<AActor> VolumeClassPtr(FSoftObjectPath(TEXT("/Script/Black_Eye.BlackEyeTriggerVolume")));
	UClass* VolumeClass = VolumeClassPtr.Get();
	if (!VolumeClass)
	{
		return;
	}

	TArray<AActor*> Volumes;
	ControlledPawn->GetOverlappingActors(Volumes, VolumeClass);
	for (AActor* Volume : Volumes)
	{
		// the same event the volume would have received if the pawn had walked in
		Volume->OnActorBeginOverlap.Broadcast(Volume, ControlledPawn);
	}
}

void AHikePlayerController::HandleInventoryChanged()
{
	RefreshGoldenFlowers();
}

void AHikePlayerController::RefreshGoldenFlowers()
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UNenFlowerSubsystem* Flowers = GameInstance ? GameInstance->GetSubsystem<UNenFlowerSubsystem>() : nullptr;
	const APawn* ControlledPawn = GetPawn();
	UHikeMovementComponent* Move = ControlledPawn ? ControlledPawn->FindComponentByClass<UHikeMovementComponent>() : nullptr;
	if (Flowers && Move)
	{
		Move->SetGoldenFlowers(Flowers->GetGoldenFlowerCount());
	}
}

void AHikePlayerController::SetGameplayInputLocked(bool bLocked)
{
	if (bGameplayInputLocked == bLocked)
	{
		return;
	}
	bGameplayInputLocked = bLocked;
	if (bLocked)
	{
		CloseInventory();
		StopPawn();
	}
	else
	{
		ContinuePromptText = FText::GetEmpty();
	}
	UpdateInteractPrompt();
}

void AHikePlayerController::StopPawn()
{
	// Let go of everything and stand still
	if (AHikeCharacter* Hike = GetHikeCharacter())
	{
		Hike->HikeJumpReleased();
		Hike->SetWantsToRun(false);
		if (UCharacterMovementComponent* Move = Hike->GetCharacterMovement())
		{
			Move->StopMovementImmediately();
		}
	}
	bRunToggledOn = false;
	bMoveBasisValid = false;
}

// ---------------------------------------------------------------- inventory

bool AHikePlayerController::IsInventoryOpen() const
{
	return InventoryWidget && InventoryWidget->IsInViewport();
}

void AHikePlayerController::ToggleInventory()
{
	if (IsInventoryOpen())
	{
		CloseInventory();
	}
	else
	{
		OpenInventory();
	}
}

void AHikePlayerController::OpenInventory()
{
	OpenInventoryInMode(ENenFlowerInventoryMode::Browse);
}

bool AHikePlayerController::OpenInventoryToPlant()
{
	return OpenInventoryInMode(ENenFlowerInventoryMode::PickToPlant);
}

bool AHikePlayerController::OpenInventoryInMode(ENenFlowerInventoryMode InMode)
{
	if (IsInventoryOpen() || bGameplayInputLocked || !IsLocalPlayerController())
	{
		return false;
	}
	// Another menu (mailbox, letter) already has the mouse: leave it alone
	if (bShowMouseCursor)
	{
		UE_LOG(LogNen, Log, TEXT("Inventory: not opened, another menu is open (mouse cursor shown)"));
		return false;
	}
	if (!InventoryWidgetClass)
	{
		UE_LOG(LogNen, Warning, TEXT("%s: Inventory Widget Class isn't set in Class Defaults, so the inventory can't open."), *GetName());
		return false;
	}
	if (!InventoryWidget)
	{
		InventoryWidget = CreateWidget<UNenFlowerInventoryWidget>(this, InventoryWidgetClass);
		if (!InventoryWidget)
		{
			return false;
		}
		InventoryWidget->OnInventoryClosed.AddUniqueDynamic(this, &AHikePlayerController::HandleInventoryClosed);
	}

	StopPawn();
	if (InMode == ENenFlowerInventoryMode::PickToPlant)
	{
		InventoryWidget->OpenForPlanting();
	}
	else
	{
		InventoryWidget->OpenInventory();
	}
	InventoryWidget->AddToPlayerScreen(10);

	FInputModeGameAndUI Mode;
	Mode.SetWidgetToFocus(InventoryWidget->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);
	SetShowMouseCursor(true);
	InventoryWidget->FocusFirstFlower();
	UpdateInteractPrompt();
	return true;
}

void AHikePlayerController::CloseInventory()
{
	if (IsInventoryOpen())
	{
		// HandleInventoryClosed restores game input once it's off the screen
		InventoryWidget->CloseInventory();
	}
}

void AHikePlayerController::HandleInventoryClosed()
{
	// Closed by Esc / Menu, its Close button, or anything else
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
	UpdateInteractPrompt();
}

void AHikePlayerController::SetContinuePrompt(const FText& Prompt)
{
	ContinuePromptText = Prompt;
	UpdateInteractPrompt();
}

void AHikePlayerController::HandleContinuePressed()
{
	OnContinuePressed.Broadcast();
}

bool AHikePlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	const bool bHandled = Super::InputKey(Params);
	// Presses only: not releases or key repeat, and not analog input (sticks, triggers' axes, mouse movement)
	if (bGameplayInputLocked && Params.Event == IE_Pressed && !Params.Key.IsAnalog())
	{
		OnAnyKeyPressed.Broadcast();
	}
	return bHandled;
}

void AHikePlayerController::OnUnPossess()
{
	// don't leave a stuck jump/run on the pawn we're leaving
	if (AHikeCharacter* Hike = GetHikeCharacter())
	{
		Hike->HikeJumpReleased();
		Hike->SetWantsToRun(false);
	}
	bRunToggledOn = false;

	Super::OnUnPossess();
}

AHikeCharacter* AHikePlayerController::GetHikeCharacter() const
{
	return Cast<AHikeCharacter>(GetPawn());
}

void AHikePlayerController::HandleMove(const FInputActionValue& Value)
{
	if (IsGameplayBlocked())
	{
		return;
	}
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return;
	}

	// camera-relative: up on the stick = away from the camera that is rendering.
	// Black Eye cameras don't have to drive the control rotation, so read the real view.
	const float CameraYaw = PlayerCameraManager ? PlayerCameraManager->GetCameraRotation().Yaw : GetControlRotation().Yaw;

	if (!bMoveBasisValid || MoveBasisTurnRate <= 0.f)
	{
		MoveBasisYaw = CameraYaw;
		bMoveBasisValid = true;
	}
	else
	{
		const float MaxStep = MoveBasisTurnRate * GetWorld()->GetDeltaSeconds();
		MoveBasisYaw += FMath::Clamp(FMath::FindDeltaAngleDegrees(MoveBasisYaw, CameraYaw), -MaxStep, MaxStep);
	}

	const FVector2D Stick = Value.Get<FVector2D>();
	const FRotator YawOnly(0.f, MoveBasisYaw, 0.f);
	const FVector Forward = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);

	ControlledPawn->AddMovementInput(Forward, Stick.Y);
	ControlledPawn->AddMovementInput(Right, Stick.X);
}

void AHikePlayerController::HandleMoveReleased()
{
	// next press snaps straight to the current camera
	bMoveBasisValid = false;
}

void AHikePlayerController::HandleLook(const FInputActionValue& Value)
{
	if (IsGameplayBlocked())
	{
		return;
	}
	const FVector2D Look = Value.Get<FVector2D>();
	AddYawInput(Look.X);
	AddPitchInput(Look.Y);
}

void AHikePlayerController::HandleJumpPressed()
{
	if (bGameplayInputLocked)
	{
		HandleContinuePressed();
		return;
	}
	if (IsInventoryOpen())
	{
		return;
	}
	if (AHikeCharacter* Hike = GetHikeCharacter())
	{
		Hike->HikeJumpPressed();
	}
}

void AHikePlayerController::HandleJumpReleased()
{
	if (AHikeCharacter* Hike = GetHikeCharacter())
	{
		Hike->HikeJumpReleased();
	}
}

void AHikePlayerController::HandleRunPressed()
{
	if (IsGameplayBlocked())
	{
		return;
	}
	AHikeCharacter* Hike = GetHikeCharacter();
	if (!Hike)
	{
		return;
	}

	if (bToggleRun)
	{
		bRunToggledOn = !bRunToggledOn;
		Hike->SetWantsToRun(bRunToggledOn);
	}
	else
	{
		Hike->SetWantsToRun(true);
	}
}

void AHikePlayerController::HandleRunReleased()
{
	if (!bToggleRun)
	{
		if (AHikeCharacter* Hike = GetHikeCharacter())
		{
			Hike->SetWantsToRun(false);
		}
	}
}
