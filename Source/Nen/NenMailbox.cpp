// NenMailbox.cpp
#include "NenMailbox.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/ArrowComponent.h"
#include "EngineUtils.h"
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
	// Overlaps from before BeginPlay (the player spawned next to the mailbox) don't fire the event
	TArray<AActor*> Inside;
	PigeonRadius->GetOverlappingActors(Inside, APawn::StaticClass());
	if (Inside.ContainsByPredicate([](const AActor* Actor) { return IsPlayer(Actor); }))
	{
		PlayerEntered();
	}
}

void ANenMailbox::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The subsystem outlives this level, so stop listening before the mailbox goes away
	if (UNenBackendSubsystem* Backend = GetBackend())
	{
		Backend->OnInboxChanged.RemoveDynamic(this, &ANenMailbox::HandleInboxChanged);
		Backend->OnLetterSent.RemoveDynamic(this, &ANenMailbox::HandleLetterSent);
	}
	GetWorldTimerManager().ClearTimer(PigeonLeaveTimer);
	if (Pigeon)
	{
		Pigeon->Destroy();
		Pigeon = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void ANenMailbox::HandleInteracted(AActor* Interactor)
{
	bOpen = true;
	bSentWhileOpen = false;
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
}

void ANenMailbox::HandlePigeonRadiusEnd(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32)
{
	if (!IsPlayer(OtherActor))
	{
		return;
	}
	bWaitForNextVisit = false;   // next time they walk in, the pigeon comes again
	if (Pigeon)
	{
		// Stepping out and back in within the delay keeps the pigeon here
		GetWorldTimerManager().SetTimer(PigeonLeaveTimer, this, &ANenMailbox::SendPigeonAway, FMath::Max(PigeonLeaveDelay, 0.01f));
	}
}

void ANenMailbox::PlayerEntered()
{
	GetWorldTimerManager().ClearTimer(PigeonLeaveTimer);
	if (Pigeon || bWaitForNextVisit || !PigeonClass)
	{
		return;
	}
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
	}
}

void ANenMailbox::MailboxClosed()
{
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
	GetWorldTimerManager().ClearTimer(PigeonLeaveTimer);
	if (!Pigeon)
	{
		return;
	}
	// It removes itself once it's far away; forget it now so a new one can come next visit
	Pigeon->Leave();
	Pigeon = nullptr;

	TArray<AActor*> Inside;
	PigeonRadius->GetOverlappingActors(Inside, APawn::StaticClass());
	bWaitForNextVisit = Inside.ContainsByPredicate([](const AActor* Actor) { return IsPlayer(Actor); });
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
