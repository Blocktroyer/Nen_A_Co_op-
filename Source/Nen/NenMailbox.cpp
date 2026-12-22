// NenMailbox.cpp
#include "NenMailbox.h"
#include "NenAudio.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/ArrowComponent.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "NenPigeon.h"
#include "Engine/GameInstance.h"
#include "NenBackendSubsystem.h"
#include "NenInteractableComponent.h"

ANenMailbox::ANenMailbox()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;

	Interactable = CreateDefaultSubobject<UNenInteractableComponent>(TEXT("Interactable"));
	Interactable->SetupAttachment(Mesh);
	Interactable->Prompt = NSLOCTEXT("Nen", "OpenMailbox", "Open mailbox");

	PigeonRadius = CreateDefaultSubobject<USphereComponent>(TEXT("PigeonRadius"));
	PigeonRadius->SetupAttachment(Mesh);
	PigeonRadius->InitSphereRadius(1200.f);
	PigeonRadius->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	PigeonRadius->SetGenerateOverlapEvents(true);
	PigeonRadius->CanCharacterStepUpOn = ECB_No;
	PigeonRadius->SetHiddenInGame(true);
	PigeonRadius->ShapeColor = FColor(120, 200, 255);

	PigeonLandPoint = CreateDefaultSubobject<UArrowComponent>(TEXT("PigeonLandPoint"));
	PigeonLandPoint->SetupAttachment(Mesh);
	PigeonLandPoint->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	PigeonLandPoint->ArrowSize = 0.5f;
	PigeonLandPoint->ArrowColor = FColor(120, 200, 255);
}

UNenBackendSubsystem* ANenMailbox::GetBackend() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UNenBackendSubsystem>() : nullptr;
}

void ANenMailbox::BeginPlay()
{
	Super::BeginPlay();

	Interactable->OnInteracted.AddDynamic(this, &ANenMailbox::HandleInteracted);
	if (UNenBackendSubsystem* Backend = GetBackend())
	{
		Backend->OnInboxChanged.AddDynamic(this, &ANenMailbox::HandleInboxChanged);
		Backend->OnLetterSent.AddDynamic(this, &ANenMailbox::HandleLetterSent);
	}
	HandleInboxChanged();   // show the current state straight away

	PigeonRadius->OnComponentBeginOverlap.AddDynamic(this, &ANenMailbox::HandlePigeonRadiusBegin);
	PigeonRadius->OnComponentEndOverlap.AddDynamic(this, &ANenMailbox::HandlePigeonRadiusEnd);
	// The player may already be inside, or spawn inside before they're possessed
	StartLookingForPlayer();
}

void ANenMailbox::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The subsystem outlives this level, so stop listening before the mailbox goes away
	if (UNenBackendSubsystem* Backend = GetBackend())
	{
		Backend->OnInboxChanged.RemoveDynamic(this, &ANenMailbox::HandleInboxChanged);
		Backend->OnLetterSent.RemoveDynamic(this, &ANenMailbox::HandleLetterSent);
	}
	GetWorldTimerManager().ClearTimer(PigeonWaitTimer);
	GetWorldTimerManager().ClearTimer(ArrivalTimer);
	GetWorldTimerManager().ClearTimer(LookForPlayerTimer);
	if (Pigeon)
	{
		Pigeon->Destroy();
		Pigeon = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void ANenMailbox::HandleInteracted(AActor* Interactor)
{
	// Only one mail screen is open at a time
	for (TActorIterator<ANenMailbox> It(GetWorld()); It; ++It)
	{
		It->bOpen = false;
	}
	bOpen = true;
	bSentWhileOpen = false;
	NenAudio::Play2D(this, OpenSound);
	OnOpened(Interactor);
}

void ANenMailbox::HandleInboxChanged()
{
	const UNenBackendSubsystem* Backend = GetBackend();
	OnUnreadChanged(Backend && Backend->HasUnreadMail());
}

// ---------------------------------------------------------------- pigeon

bool ANenMailbox::IsPlayer(const AActor* Actor)
{
	const APawn* Pawn = Cast<APawn>(Actor);
	return Pawn && Pawn->IsPlayerControlled();
}

void ANenMailbox::HandlePigeonRadiusBegin(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	if (IsPlayer(OtherActor))
	{
		PlayerEntered();
	}
	else if (Cast<APawn>(OtherActor))
	{
		// A pawn that isn't controlled yet: the player's character fires this just before it's possessed
		StartLookingForPlayer();
	}
}

void ANenMailbox::StartLookingForPlayer()
{
	LookForPlayerTries = 0;
	GetWorldTimerManager().SetTimer(LookForPlayerTimer, this, &ANenMailbox::LookForPlayer, 0.2f, true, 0.01f);
}

void ANenMailbox::LookForPlayer()
{
	if (IsPlayerInsideRadius())
	{
		GetWorldTimerManager().ClearTimer(LookForPlayerTimer);
		PlayerEntered();
	}
	else if (++LookForPlayerTries >= 25)   // 5 seconds
	{
		GetWorldTimerManager().ClearTimer(LookForPlayerTimer);
	}
}

bool ANenMailbox::IsPlayerInsideRadius() const
{
	TArray<AActor*> Inside;
	PigeonRadius->GetOverlappingActors(Inside, APawn::StaticClass());
	return Inside.ContainsByPredicate([](const AActor* Actor) { return IsPlayer(Actor); });
}

void ANenMailbox::HandlePigeonRadiusEnd(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32)
{
	if (!IsPlayer(OtherActor))
	{
		return;
	}
	// If it's out delivering, a new one comes when they return
	bWaitForNextVisit = false;
	GetWorldTimerManager().ClearTimer(ArrivalTimer);   // left before it showed up: start over next time
	if (Pigeon)
	{
		// It waits on the mailbox for a while; coming back before then keeps it there
		GetWorldTimerManager().SetTimer(PigeonWaitTimer, this, &ANenMailbox::SendPigeonAway, FMath::Max(PigeonWaitTime, 0.01f));
	}
}

void ANenMailbox::PlayerEntered()
{
	GetWorldTimerManager().ClearTimer(PigeonWaitTimer);
	if (Pigeon || bWaitForNextVisit || !PigeonClass || GetWorldTimerManager().IsTimerActive(ArrivalTimer))
	{
		return;
	}
	const float Delay = FMath::FRandRange(ArrivalDelay.X, FMath::Max(ArrivalDelay.X, ArrivalDelay.Y));
	GetWorldTimerManager().SetTimer(ArrivalTimer, this, &ANenMailbox::SpawnPigeon, FMath::Max(Delay, 0.01f));
}

void ANenMailbox::SpawnPigeon()
{
	if (Pigeon || !PigeonClass)
	{
		return;
	}
	bDelivering = false;   // back from the last delivery
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Pigeon = GetWorld()->SpawnActor<ANenPigeon>(PigeonClass, PigeonLandPoint->GetComponentTransform(), Params);
	if (Pigeon)
	{
		FTransform Perch = PigeonLandPoint->GetComponentTransform();
		Perch.SetScale3D(FVector::OneVector);
		Pigeon->Arrive(Perch, GetPeakDirection());
	}
}

void ANenMailbox::HandleLetterSent()
{
	if (bOpen)
	{
		bSentWhileOpen = true;
		bDelivering = true;
	}
}

void ANenMailbox::MailboxClosed()
{
	if (bOpen)
	{
		NenAudio::Play2D(this, CloseSound);
	}
	const bool bSent = bOpen && bSentWhileOpen;
	bOpen = false;
	bSentWhileOpen = false;
	if (bSent)
	{
		SendPigeonAway();
	}
}

void ANenMailbox::SendPigeonAway()
{
	GetWorldTimerManager().ClearTimer(PigeonWaitTimer);
	GetWorldTimerManager().ClearTimer(ArrivalTimer);
	if (Pigeon)
	{
		// It removes itself once it's far away; forget it now so a new one can come next visit
		Pigeon->Leave();
		Pigeon = nullptr;
	}

	bWaitForNextVisit = IsPlayerInsideRadius();
}

FText ANenMailbox::GetDeliveryMessage() const
{
	FFormatNamedArguments Args;
	Args.Add(TEXT("Name"), PigeonName);
	return FText::Format(DeliveryMessage, Args);
}

ANenMailbox* ANenMailbox::GetOpenMailbox(const UObject* WorldContextObject)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (World)
	{
		for (TActorIterator<ANenMailbox> It(World); It; ++It)
		{
			if (It->bOpen)
			{
				return *It;
			}
		}
	}
	return nullptr;
}

FVector ANenMailbox::GetPeakDirection() const
{
	const AActor* Peak = FlightTarget;
	if (!Peak && !PeakTag.IsNone())
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(PeakTag))
			{
				Peak = *It;
				break;
			}
		}
	}
	if (!Peak)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: no Flight Target and no actor tagged %s, so the pigeon comes from behind the land point."),
			*GetName(), *PeakTag.ToString());
		return -PigeonLandPoint->GetForwardVector();
	}
	return (Peak->GetActorLocation() - PigeonLandPoint->GetComponentLocation()).GetSafeNormal2D();
}
