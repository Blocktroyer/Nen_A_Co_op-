// Nen - the dialogue manager: shows one conversation at a time and holds the player still

#include "NenDialogueSubsystem.h"
#include "NenDialogueWidget.h"
#include "NenSettings.h"
#include "HikePlayerController.h"
#include "Nen.h"
#include "Engine/World.h"

bool UNenDialogueSubsystem::StartDialogue(const FText& InSpeaker, const TArray<FText>& InLines, TFunction<void()> OnDone)
{
	if (bActive)
	{
		UE_LOG(LogNen, Log, TEXT("Dialogue: another conversation is running, this one is skipped"));
		return false;
	}

	TArray<FText> NonEmpty;
	for (const FText& Line : InLines)
	{
		if (!Line.IsEmptyOrWhitespace())
		{
			NonEmpty.Add(Line);
		}
	}
	AHikePlayerController* PC = GetController();
	TSubclassOf<UNenDialogueWidget> WidgetClass = GetDefault<UNenSettings>()->DialogueWidgetClass.LoadSynchronous();
	if (NonEmpty.Num() == 0 || !PC || !WidgetClass)
	{
		if (NonEmpty.Num() > 0)
		{
			UE_LOG(LogNen, Warning, TEXT("Dialogue: %s, so the lines are skipped"),
				!PC ? TEXT("no Hike player controller") : TEXT("Dialogue Widget Class isn't set in Project Settings -> Game -> Nen"));
		}
		if (OnDone)
		{
			OnDone();
		}
		return NonEmpty.Num() == 0;
	}

	if (!Widget || Widget->GetOwningPlayer() != PC)
	{
		Widget = CreateWidget<UNenDialogueWidget>(PC, WidgetClass);
		if (!Widget)
		{
			if (OnDone)
			{
				OnDone();
			}
			return false;
		}
		Widget->OnContinueClicked.BindUObject(this, &UNenDialogueSubsystem::Advance);
	}

	bActive = true;
	Controller = PC;
	Speaker = InSpeaker;
	Lines = MoveTemp(NonEmpty);
	LineIndex = 0;
	OnDoneCallback = MoveTemp(OnDone);

	// Hold the player still; Interact / Jump now arrive as Continue
	PC->SetGameplayInputLocked(true);
	PC->OnContinuePressed.AddUniqueDynamic(this, &UNenDialogueSubsystem::HandleContinuePressed);

	Widget->AddToPlayerScreen(20);
	bShowedCursor = Widget->HasContinueButton() && !PC->bShowMouseCursor;
	if (bShowedCursor)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);
	}

	OnDialogueStarted.Broadcast();
	ShowCurrentLine();
	return true;
}

bool UNenDialogueSubsystem::StartDialogueBP(const FText& InSpeaker, const TArray<FText>& InLines, const FOnNenDialogueDone& OnDone)
{
	return StartDialogue(InSpeaker, InLines, [OnDone]() { OnDone.ExecuteIfBound(); });
}

void UNenDialogueSubsystem::ShowCurrentLine()
{
	if (Widget && Lines.IsValidIndex(LineIndex))
	{
		Widget->ShowLine(Speaker, Lines[LineIndex]);
	}
}

void UNenDialogueSubsystem::Advance()
{
	if (!bActive || !Widget)
	{
		return;
	}
	if (Widget->IsTyping())
	{
		Widget->FinishTyping();
		return;
	}
	++LineIndex;
	if (Lines.IsValidIndex(LineIndex))
	{
		ShowCurrentLine();
	}
	else
	{
		EndDialogue();
	}
}

void UNenDialogueSubsystem::HandleContinuePressed()
{
	Advance();
}

void UNenDialogueSubsystem::EndDialogue()
{
	if (!bActive)
	{
		return;
	}
	bActive = false;
	if (Widget)
	{
		Widget->RemoveFromParent();
	}
	if (AHikePlayerController* PC = Controller.Get())
	{
		PC->OnContinuePressed.RemoveDynamic(this, &UNenDialogueSubsystem::HandleContinuePressed);
		if (bShowedCursor)
		{
			PC->SetInputMode(FInputModeGameOnly());
			PC->SetShowMouseCursor(false);
		}
		PC->SetGameplayInputLocked(false);
	}
	bShowedCursor = false;
	Lines.Reset();
	OnDialogueEnded.Broadcast();

	// Last, so the callback can start the next conversation or open a menu
	TFunction<void()> Callback = MoveTemp(OnDoneCallback);
	OnDoneCallback = nullptr;
	if (Callback)
	{
		Callback();
	}
}

AHikePlayerController* UNenDialogueSubsystem::GetController() const
{
	UWorld* World = GetWorld();
	return World ? Cast<AHikePlayerController>(World->GetFirstPlayerController()) : nullptr;
}

void UNenDialogueSubsystem::Deinitialize()
{
	OnDoneCallback = nullptr;
	bActive = false;
	Widget = nullptr;
	Super::Deinitialize();
}
