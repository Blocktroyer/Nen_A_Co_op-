// Nen - the sobbing stone: a planter on a platform that wants a flower from the other side of the mountain

#include "NenSobbingStone.h"
#include "NenAudio.h"
#include "NenBackendSubsystem.h"
#include "NenDialogueComponent.h"
#include "NenFlowerSubsystem.h"
#include "NenInteractableComponent.h"
#include "Nen.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/CollisionProfile.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	TArray<FText> StoneLines(std::initializer_list<FText> Lines)
	{
		return TArray<FText>(Lines);
	}

	UNenFlowerSubsystem* GetStoneFlowers(const AActor* Actor)
	{
		const UGameInstance* GameInstance = Actor ? Actor->GetGameInstance() : nullptr;
		return GameInstance ? GameInstance->GetSubsystem<UNenFlowerSubsystem>() : nullptr;
	}
}

ANenSobbingStone::ANenSobbingStone()
{
	StoneMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StoneMesh"));
	StoneMesh->SetupAttachment(Root);

	PlatformTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("PlatformTrigger"));
	PlatformTrigger->SetupAttachment(Root);
	PlatformTrigger->SetBoxExtent(FVector(300.f, 300.f, 100.f));
	PlatformTrigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	PlatformTrigger->SetGenerateOverlapEvents(true);

	SoundRange = CreateDefaultSubobject<USphereComponent>(TEXT("SoundRange"));
	SoundRange->SetupAttachment(Root);
	SoundRange->SetSphereRadius(3000.f);
	SoundRange->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);   // only its radius is used
	SoundRange->SetCanEverAffectNavigation(false);

	WeepingSound = CreateDefaultSubobject<UAudioComponent>(TEXT("WeepingSound"));
	WeepingSound->SetupAttachment(StoneMesh);
	WeepingSound->bAutoActivate = false;   // starts when the player comes into Sound Range

	WaterfallSound = CreateDefaultSubobject<UAudioComponent>(TEXT("WaterfallSound"));
	WaterfallSound->SetupAttachment(StoneMesh);
	WaterfallSound->bAutoActivate = false;

	Interactable->Prompt = NSLOCTEXT("Nen", "TalkToStone", "Talk");

	MeetDialogue = CreateDefaultSubobject<UNenDialogueComponent>(TEXT("MeetDialogue"));
	MeetDialogue->Lines = StoneLines({
		NSLOCTEXT("Nen", "StoneMeet1", "*Sobs*"),
		NSLOCTEXT("Nen", "StoneMeet2", "Hullo."),
		NSLOCTEXT("Nen", "StoneMeet3", "Oh."),
		NSLOCTEXT("Nen", "StoneMeet4", "You want to know why I'm crying?"),
		NSLOCTEXT("Nen", "StoneMeet5", "*Sniffles*"),
		NSLOCTEXT("Nen", "StoneMeet6", "Me and my beautiful partner, {PartnerName}, have lived together happily for 100,000,000 years."),
		NSLOCTEXT("Nen", "StoneMeet7", "All of a sudden, 50,000 years ago, there was a huge earthquake."),
		NSLOCTEXT("Nen", "StoneMeet8", "Rock shot from beneath the ground, as a huge mountain rose."),
		NSLOCTEXT("Nen", "StoneMeet9", "We got separated, and now live apart on opposite sides of this mountain."),
	});

	BeforeChoosingDialogue->Lines = StoneLines({
		NSLOCTEXT("Nen", "StoneAsk1", "If only I had a {FlowerName}, {PartnerName}'s favorite flower. It's the last thing on this mountain that reminds me of her."),
		NSLOCTEXT("Nen", "StoneAsk2", "*Hiccup*"),
		NSLOCTEXT("Nen", "StoneAsk3", "However, it only grows on the other side of this mountain."),
		NSLOCTEXT("Nen", "StoneAsk4", "*Continues sobbing*"),
	});

	WrongFlowerDialogue->Lines = StoneLines({
		NSLOCTEXT("Nen", "StoneWrong1", "*Sniffles*"),
		NSLOCTEXT("Nen", "StoneWrong2", "A {ChosenFlower}... It's lovely, but it isn't a {FlowerName}."),
		NSLOCTEXT("Nen", "StoneWrong3", "*Continues sobbing*"),
	});

	ThankYouDialogue = CreateDefaultSubobject<UNenDialogueComponent>(TEXT("ThankYouDialogue"));
	ThankYouDialogue->Lines = StoneLines({
		NSLOCTEXT("Nen", "StoneThanks1", "A {FlowerName}! I can't believe you found one!"),
		NSLOCTEXT("Nen", "StoneThanks2", "..."),
		NSLOCTEXT("Nen", "StoneThanks3", "It's so beautiful. It shines just as bright as her."),
		NSLOCTEXT("Nen", "StoneThanks4", "This flower will make me a little less lonely, and make the distance between us feel a little less far."),
		NSLOCTEXT("Nen", "StoneThanks5", "Thank you so much, my little napkin."),
	});
}

FString ANenSobbingStone::StoryKey(const TCHAR* Field) const
{
	return GetPlanterKey() + TEXT(".") + Field;
}

FText ANenSobbingStone::GetStoneName() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UNenBackendSubsystem* Backend = GameInstance ? GameInstance->GetSubsystem<UNenBackendSubsystem>() : nullptr;
	return Backend && Backend->GetPlayerNumber() == 2 ? StoneNamePlayer2 : StoneNamePlayer1;
}

FText ANenSobbingStone::GetPartnerName() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UNenBackendSubsystem* Backend = GameInstance ? GameInstance->GetSubsystem<UNenBackendSubsystem>() : nullptr;
	return Backend && Backend->GetPlayerNumber() == 2 ? StoneNamePlayer1 : StoneNamePlayer2;
}

void ANenSobbingStone::BeginPlay()
{
	Super::BeginPlay();   // shows a flower planted in an earlier session
	PlatformTrigger->OnComponentBeginOverlap.AddDynamic(this, &ANenSobbingStone::HandlePlatformBeginOverlap);
	PlatformTrigger->OnComponentEndOverlap.AddDynamic(this, &ANenSobbingStone::HandlePlatformEndOverlap);
	FitAttenuationToRange(WeepingSound);
	FitAttenuationToRange(WaterfallSound);
	// Stop them even if the Blueprint has Auto Activate on; overlaps start them
	WeepingSound->Stop();
	WaterfallSound->Stop();

	UNenFlowerSubsystem* Flowers = GetStoneFlowers(this);
	FString State, Wanted;
	if (Flowers)
	{
		Flowers->GetStoryValue(StoryKey(TEXT("state")), State);
		if (Flowers->GetStoryValue(StoryKey(TEXT("flower")), Wanted))
		{
			FString Id, Color;
			if (Wanted.Split(TEXT("|"), &Id, &Color))
			{
				FNenFlowerRequirement Saved;
				Saved.bRequireFlower = true;
				Saved.FlowerId = FName(*Id);
				Saved.bRequireColor = true;
				Saved.Color = NenFlowerColor::FromString(Color);
				SetRequirement(Saved);
				bHasWantedFlower = true;
			}
		}
	}

	// Who's who depends on the player number, which comes with the couple
	if (UNenBackendSubsystem* Backend = GetGameInstance()->GetSubsystem<UNenBackendSubsystem>())
	{
		if (Backend->GetPlayerNumber() == 0)
		{
			TWeakObjectPtr<UNenBackendSubsystem> WeakBackend(Backend);
			TWeakObjectPtr<ANenSobbingStone> WeakThis(this);
			Backend->EnsureLoggedIn([WeakBackend, WeakThis](bool bOk)
			{
				if (bOk && WeakBackend.IsValid())
				{
					WeakBackend->FetchCouple([WeakThis](bool, bool, const FString&, bool)
					{
						if (WeakThis.IsValid())
						{
							WeakThis->UpdateArguments();   // the names depend on the player number
						}
					});
				}
			});
		}
	}

	if (IsPlanted() || State == TEXT("done"))
	{
		// Already comforted
		bMet = true;
		Interactable->bEnabled = false;
		bCrying = false;
	}
	else if (State == TEXT("met"))
	{
		bMet = true;
		Interactable->bEnabled = true;
		if (!bHasWantedFlower)
		{
			FetchWantedFlower();
		}
	}
	else
	{
		Interactable->bEnabled = false;   // talk to it by landing on the platform first
		if (!bHasWantedFlower)
		{
			FetchWantedFlower();   // early, so it's ready by the time the story ends
		}
	}
	UpdateArguments();

	// Checked by distance, so starting inside the range (or the player spawning late) still works
	if (bCrying)
	{
		GetWorldTimerManager().SetTimer(SoundRangeTimer, this, &ANenSobbingStone::CheckSoundRange, 0.25f, true, 0.f);
	}
}

void ANenSobbingStone::CheckSoundRange()
{
	if (!bCrying)
	{
		GetWorldTimerManager().ClearTimer(SoundRangeTimer);
		return;
	}
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return;
	}
	const float Radius = SoundRange->GetScaledSphereRadius();
	SetCryingAudible(FVector::DistSquared(Pawn->GetActorLocation(), SoundRange->GetComponentLocation()) <= Radius * Radius);
}

void ANenSobbingStone::SetCryingAudible(bool bInAudible)
{
	if (!bCrying || bAudible == bInAudible)
	{
		return;
	}
	bAudible = bInAudible;
	for (UAudioComponent* Sound : { WeepingSound.Get(), WaterfallSound.Get() })
	{
		if (!Sound)
		{
			continue;
		}
		if (bAudible)
		{
			Sound->FadeIn(SoundFadeInTime, 1.f);
		}
		else
		{
			Sound->FadeOut(SoundFadeOutTime, 0.f);
		}
	}
}

void ANenSobbingStone::FitAttenuationToRange(UAudioComponent* Sound) const
{
	// Only when nothing is set, so an Attenuation asset or override in the Blueprint wins
	if (!Sound || Sound->AttenuationSettings || Sound->bOverrideAttenuation)
	{
		return;
	}
	const float Radius = SoundRange->GetScaledSphereRadius();
	Sound->bOverrideAttenuation = true;
	Sound->AttenuationOverrides.bAttenuate = true;
	Sound->AttenuationOverrides.bSpatialize = true;
	Sound->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
	Sound->AttenuationOverrides.AttenuationShapeExtents = FVector(Radius * 0.25f, 0.f, 0.f);
	Sound->AttenuationOverrides.FalloffDistance = Radius * 0.75f;
}

void ANenSobbingStone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(LandedTimer);
	GetWorldTimerManager().ClearTimer(FetchTimeout);
	GetWorldTimerManager().ClearTimer(SoundRangeTimer);
	Super::EndPlay(EndPlayReason);
}

void ANenSobbingStone::HandlePlatformBeginOverlap(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	APawn* Pawn = Cast<APawn>(OtherActor);
	if (bMet || bMeeting || !Pawn || !Pawn->IsPlayerControlled())
	{
		return;
	}
	PawnOnPlatform = Pawn;
	// Wait for the feet to touch down
	GetWorldTimerManager().SetTimer(LandedTimer, this, &ANenSobbingStone::CheckLanded, 0.1f, true, 0.f);
}

void ANenSobbingStone::HandlePlatformEndOverlap(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32)
{
	if (OtherActor == PawnOnPlatform.Get())
	{
		PawnOnPlatform.Reset();
		GetWorldTimerManager().ClearTimer(LandedTimer);
	}
}

void ANenSobbingStone::CheckLanded()
{
	APawn* Pawn = PawnOnPlatform.Get();
	if (!Pawn || bMet || bMeeting)
	{
		GetWorldTimerManager().ClearTimer(LandedTimer);
		return;
	}
	const UPawnMovementComponent* Movement = Pawn->GetMovementComponent();
	if (Movement && Movement->IsFalling())
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(LandedTimer);
	if (MeetDelay > 0.f)
	{
		// Stepping off the platform before it runs out clears this timer (see HandlePlatformEndOverlap)
		GetWorldTimerManager().SetTimer(LandedTimer, this, &ANenSobbingStone::StartMeeting, MeetDelay, false);
	}
	else
	{
		StartMeeting();
	}
}

void ANenSobbingStone::StartMeeting()
{
	if (bMet || bMeeting || IsPlanted())
	{
		return;
	}
	bMeeting = true;
	bMeetDialogueDone = false;
	if (!bHasWantedFlower)
	{
		FetchWantedFlower();
	}
	UpdateArguments();
	TWeakObjectPtr<ANenSobbingStone> WeakThis(this);
	const bool bStarted = MeetDialogue->Play([WeakThis]()
	{
		if (WeakThis.IsValid())
		{
			WeakThis->bMeetDialogueDone = true;
			WeakThis->FinishMeeting();
		}
	});
	if (!bStarted)
	{
		bMeeting = false;   // another conversation was running: try again next landing
	}
}

void ANenSobbingStone::FetchWantedFlower()
{
	if (bHasWantedFlower || bFetching)
	{
		return;
	}
	UNenFlowerSubsystem* Flowers = GetStoneFlowers(this);
	if (!Flowers)
	{
		ChooseWantedFlower(false, FNenPartnerFlowers());
		return;
	}
	bFetching = true;
	// Don't wait forever on a slow connection
	GetWorldTimerManager().SetTimer(FetchTimeout, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (bFetching)
		{
			UE_LOG(LogNen, Warning, TEXT("%s: the partner's flowers didn't arrive in time, using the Fallback Requirement"), *GetName());
			ChooseWantedFlower(false, FNenPartnerFlowers());
		}
	}), 8.f, false);

	TWeakObjectPtr<ANenSobbingStone> WeakThis(this);
	Flowers->FetchPartnerFlowers([WeakThis](bool bOk, const FNenPartnerFlowers& Partner)
	{
		if (WeakThis.IsValid() && WeakThis->bFetching)
		{
			WeakThis->ChooseWantedFlower(bOk, Partner);
		}
	});
}

void ANenSobbingStone::ChooseWantedFlower(bool bOk, const FNenPartnerFlowers& Partner)
{
	bFetching = false;
	GetWorldTimerManager().ClearTimer(FetchTimeout);
	if (bHasWantedFlower)
	{
		return;
	}

	// The other player's flowers: one still growing in their level, else one they hold, else one they sent
	const FNenFlowerRecord* Pick = nullptr;
	if (bOk)
	{
		for (const TArray<FNenFlowerRecord>* List : { &Partner.Unpicked, &Partner.Inventory, &Partner.Sent })
		{
			TArray<const FNenFlowerRecord*> Usable;
			for (const FNenFlowerRecord& Record : *List)
			{
				if (!Record.FlowerId.IsNone())
				{
					Usable.Add(&Record);
				}
			}
			if (Usable.Num() > 0)
			{
				Pick = Usable[FMath::RandRange(0, Usable.Num() - 1)];
				break;
			}
		}
	}

	FNenFlowerRequirement Wanted;
	if (Pick)
	{
		Wanted.bRequireFlower = true;
		Wanted.FlowerId = Pick->FlowerId;
		Wanted.bRequireColor = true;
		Wanted.Color = Pick->Color;
	}
	else
	{
		UE_LOG(LogNen, Log, TEXT("%s: no partner flowers to ask for, using the Fallback Requirement"), *GetName());
		Wanted = FallbackRequirement;
	}
	SetRequirement(Wanted);
	bHasWantedFlower = true;

	// Saved, so it asks for the same flower forever (only a specific flower can be saved)
	if (UNenFlowerSubsystem* Flowers = GetStoneFlowers(this); Flowers && Wanted.bRequireFlower)
	{
		Flowers->SetStoryValue(StoryKey(TEXT("flower")),
			Wanted.FlowerId.ToString() + TEXT("|") + NenFlowerColor::ToString(Wanted.Color));
	}
	UE_LOG(LogNen, Log, TEXT("%s wants a %s"), *GetName(),
		Wanted.bRequireFlower ? *UNenFlowerSubsystem::GetFlowerDisplayName(Wanted.FlowerId, Wanted.Color).ToString() : TEXT("(any flower)"));
	UpdateArguments();
	FinishMeeting();
}

void ANenSobbingStone::FinishMeeting()
{
	// Needs both the story told and the flower chosen
	if (!bMeeting || !bMeetDialogueDone || !bHasWantedFlower)
	{
		return;
	}
	bMeeting = false;
	bMet = true;
	if (UNenFlowerSubsystem* Flowers = GetStoneFlowers(this))
	{
		Flowers->SetStoryValue(StoryKey(TEXT("state")), TEXT("met"));
	}
	Interactable->bEnabled = true;
}

void ANenSobbingStone::UpdateArguments()
{
	const FText Stone = GetStoneName();
	const FText Partner = GetPartnerName();
	const FText Flower = Requirement.bRequireFlower
		? (Requirement.bRequireColor
			? UNenFlowerSubsystem::GetFlowerDisplayName(Requirement.FlowerId, Requirement.Color)
			: FText::FromName(Requirement.FlowerId))
		: NSLOCTEXT("Nen", "StoneAnyFlower", "flower");
	for (UNenDialogueComponent* Dialogue : { MeetDialogue.Get(), BeforeChoosingDialogue.Get(), WrongFlowerDialogue.Get(), ThankYouDialogue.Get() })
	{
		Dialogue->Speaker = Stone;   // the name above the text box
		Dialogue->SetArgument(TEXT("StoneName"), Stone);
		Dialogue->SetArgument(TEXT("PartnerName"), Partner);
		Dialogue->SetArgument(TEXT("FlowerName"), Flower);
	}
}

void ANenSobbingStone::OnWrongFlower_Implementation(const FNenFlowerItem& Flower)
{
	UpdateArguments();
	WrongFlowerDialogue->SetArgument(TEXT("ChosenFlower"), UNenFlowerSubsystem::GetFlowerDisplayName(Flower.FlowerId, Flower.Color));
	WrongFlowerDialogue->Play();
}

void ANenSobbingStone::OnFlowerPlanted_Implementation(const FNenFlowerItem& Flower)
{
	if (UNenFlowerSubsystem* Flowers = GetStoneFlowers(this))
	{
		Flowers->SetStoryValue(StoryKey(TEXT("state")), TEXT("done"));
	}
	bCrying = false;
	bAudible = false;
	WeepingSound->FadeOut(FadeOutTime, 0.f);
	WaterfallSound->FadeOut(FadeOutTime, 0.f);
	FTimerHandle SuccessTimer;
	GetWorldTimerManager().SetTimer(SuccessTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		NenAudio::Play2D(this, StopCryingSound);
	}), FMath::Max(StopCryingSoundDelay, 0.01f), false);
	OnStopCrying();

	UpdateArguments();
	ThankYouDialogue->SetArgument(TEXT("FlowerName"), UNenFlowerSubsystem::GetFlowerDisplayName(Flower.FlowerId, Flower.Color));
	TWeakObjectPtr<ANenSobbingStone> WeakThis(this);
	ThankYouDialogue->Play([WeakThis]()
	{
		if (WeakThis.IsValid())
		{
			WeakThis->OnThankYouFinished();
		}
	});
}
