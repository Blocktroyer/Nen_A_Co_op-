// Nen - a golden flower: picking it plays a short cutscene before it joins the inventory

#include "NenGoldenFlowerPickup.h"
#include "NenAudio.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "HikePlayerController.h"
#include "NenInteractableComponent.h"
#include "Nen.h"
#include "GameFramework/Pawn.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"

ANenGoldenFlowerPickup::ANenGoldenFlowerPickup()
{
	Color = ENenFlowerColor::Gold;   // Golden Tulip, Golden Lotus...
	bTintMaterial = false;           // the gold material comes from the Blueprint
	bRemoveOnceCollected = true;     // picked once, gone for good
}

void ANenGoldenFlowerPickup::OnConstruction(const FTransform& Transform)
{
	// Always gold, whatever is set in the Details panel (also for the editor preview)
	Color = ENenFlowerColor::Gold;
	Super::OnConstruction(Transform);
}

void ANenGoldenFlowerPickup::ResetPickup()
{
	if (Stage != ENenGoldenFlowerStage::None)
	{
		return;   // mid-cutscene: let it finish first
	}
	Super::ResetPickup();
	Color = ENenFlowerColor::Gold;
	StartShimmer();
}

void ANenGoldenFlowerPickup::BeginPlay()
{
	Super::BeginPlay();   // hides it if it was picked in an earlier session
	StartShimmer();
}

void ANenGoldenFlowerPickup::StartShimmer()
{
	if (!ShimmerLoop || IsPicked())
	{
		return;
	}
	if (!ShimmerAudio)
	{
		ShimmerAudio = UGameplayStatics::SpawnSoundAttached(ShimmerLoop, Mesh, NAME_None, FVector::ZeroVector,
			EAttachLocation::KeepRelativeOffset, /*bStopWhenAttachedToDestroyed*/ true, 1.f, 1.f, 0.f, nullptr, nullptr, /*bAutoDestroy*/ false);
	}
	else if (!ShimmerAudio->IsPlaying())
	{
		ShimmerAudio->Play();
	}
}

void ANenGoldenFlowerPickup::BeginPick(AActor* Picker)
{
	if (Stage != ENenGoldenFlowerStage::None)
	{
		return;
	}

	const APawn* PickerPawn = Cast<APawn>(Picker);
	AHikePlayerController* Controller = PickerPawn ? Cast<AHikePlayerController>(PickerPawn->GetController()) : nullptr;
	if (!Controller)
	{
		// No Hike controller to lock (or wait on): just pick it
		UE_LOG(LogNen, Warning, TEXT("%s: picker has no Hike player controller, skipping the cutscene"), *GetName());
		if (CompletePick(Picker))
		{
			NenAudio::Play2D(this, RewardSound);
			OnGoldenFlowerAccepted(Picker);
		}
		return;
	}

	CutscenePicker = Picker;
	CutsceneController = Controller;
	Interactable->bEnabled = false;   // can't start it twice

	Controller->SetGameplayInputLocked(true);
	Controller->OnContinuePressed.AddUniqueDynamic(this, &ANenGoldenFlowerPickup::HandleContinuePressed);

	StartStage(ENenGoldenFlowerStage::Pickup);
}

void ANenGoldenFlowerPickup::StartStage(ENenGoldenFlowerStage NewStage)
{
	Stage = NewStage;
	if (AHikePlayerController* Controller = CutsceneController.Get())
	{
		Controller->SetContinuePrompt(NewStage == ENenGoldenFlowerStage::Waiting ? ContinuePrompt : FText::GetEmpty());
	}
	if (NewStage == ENenGoldenFlowerStage::Pickup)
	{
		if (ShimmerAudio)
		{
			ShimmerAudio->FadeOut(0.5f, 0.f);
		}
		NenAudio::Play2D(this, PickupStageSound);
	}
	OnStageStarted(NewStage);

	switch (NewStage)
	{
	case ENenGoldenFlowerStage::Pickup:
		// Holds its last frame when it ends, in case there's no Waiting sequence to take over
		if (!PlaySequence(PickupSequence, /*bLoop*/ false, /*bHoldLastFrame*/ true))
		{
			StartStage(ENenGoldenFlowerStage::Waiting);
		}
		break;

	case ENenGoldenFlowerStage::Waiting:
		// No Waiting sequence: Pickup's held last frame stays on screen while we wait
		PlaySequence(WaitingSequence, /*bLoop*/ true, /*bHoldLastFrame*/ false);
		OnWaitingForInput();
		break;

	case ENenGoldenFlowerStage::Accept:
		if (!PlaySequence(AcceptSequence, /*bLoop*/ false, /*bHoldLastFrame*/ false))
		{
			FinishCutscene();
		}
		break;

	default:
		break;
	}
}

bool ANenGoldenFlowerPickup::PlaySequence(ULevelSequence* Sequence, bool bLoop, bool bHoldLastFrame)
{
	if (!Sequence)
	{
		return false;
	}

	FMovieSceneSequencePlaybackSettings Settings;
	Settings.bPauseAtEnd = bHoldLastFrame;
	if (bLoop)
	{
		Settings.LoopCount.Value = -1;   // forever, until the player presses
	}

	ALevelSequenceActor* NewActor = nullptr;
	ULevelSequencePlayer* Player = ULevelSequencePlayer::CreateLevelSequencePlayer(this, Sequence, Settings, NewActor);
	if (!Player || !NewActor)
	{
		UE_LOG(LogNen, Warning, TEXT("%s: couldn't create a player for %s, skipping it"), *GetName(), *Sequence->GetName());
		return false;
	}

	// The sequence's tagged flower binding becomes this flower
	NewActor->SetBindingByTag(FlowerBindingTag, { this });
	Player->OnFinished.AddDynamic(this, &ANenGoldenFlowerPickup::HandleSequenceFinished);

	// Stop the old one first, in the same frame: anything it set to Restore State goes back before the
	// new one starts, and anything set to Keep State is the pose the new one carries on from
	StopCurrentSequence();
	SequenceActor = NewActor;
	Player->Play();
	return true;
}

void ANenGoldenFlowerPickup::HandleSequenceFinished()
{
	switch (Stage)
	{
	case ENenGoldenFlowerStage::Pickup:
		StartStage(ENenGoldenFlowerStage::Waiting);
		break;
	case ENenGoldenFlowerStage::Accept:
		FinishCutscene();
		break;
	default:
		break;   // Waiting loops forever; nothing else should finish
	}
}

void ANenGoldenFlowerPickup::HandleContinuePressed()
{
	if (Stage == ENenGoldenFlowerStage::Waiting)
	{
		StartStage(ENenGoldenFlowerStage::Accept);
	}
	// pressed during Pickup or Accept: ignore
}

void ANenGoldenFlowerPickup::StopCurrentSequence()
{
	if (SequenceActor)
	{
		if (ULevelSequencePlayer* Player = SequenceActor->GetSequencePlayer())
		{
			Player->OnFinished.RemoveAll(this);
			Player->Stop();
		}
		SequenceActor->Destroy();
		SequenceActor = nullptr;
	}
}

void ANenGoldenFlowerPickup::FinishCutscene()
{
	StopCurrentSequence();   // camera goes back to the player
	Stage = ENenGoldenFlowerStage::None;

	if (AHikePlayerController* Controller = CutsceneController.Get())
	{
		Controller->OnContinuePressed.RemoveDynamic(this, &ANenGoldenFlowerPickup::HandleContinuePressed);
		Controller->SetGameplayInputLocked(false);
	}

	AActor* Picker = CutscenePicker.Get();
	CutscenePicker.Reset();
	CutsceneController.Reset();

	// Into the inventory: the controller hears the inventory change and adds a flap
	if (CompletePick(Picker))
	{
		NenAudio::Play2D(this, RewardSound);
		OnGoldenFlowerAccepted(Picker);
	}
}

void ANenGoldenFlowerPickup::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Level unloaded mid-cutscene: don't leave the player locked
	if (Stage != ENenGoldenFlowerStage::None)
	{
		StopCurrentSequence();
		if (AHikePlayerController* Controller = CutsceneController.Get())
		{
			Controller->OnContinuePressed.RemoveDynamic(this, &ANenGoldenFlowerPickup::HandleContinuePressed);
			Controller->SetGameplayInputLocked(false);
		}
		Stage = ENenGoldenFlowerStage::None;
	}
	Super::EndPlay(EndPlayReason);
}
