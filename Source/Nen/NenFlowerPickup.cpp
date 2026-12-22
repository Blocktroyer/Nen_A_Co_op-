// Nen - a flower in the world that the player can pick

#include "NenFlowerPickup.h"
#include "NenAudio.h"
#include "NenFlowerSubsystem.h"
#include "NenInteractableComponent.h"
#include "NenWiggleComponent.h"
#include "Nen.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"

ANenFlowerPickup::ANenFlowerPickup()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionProfileName(TEXT("NoCollision"));   // walk through flowers

	// Child of the flower so the flower stays the root (and placed pickups keep their transforms);
	// hiding the flower doesn't hide its children
	PlantMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlantMesh"));
	PlantMesh->SetupAttachment(Mesh);
	PlantMesh->SetCollisionProfileName(TEXT("NoCollision"));

	Interactable = CreateDefaultSubobject<UNenInteractableComponent>(TEXT("Interactable"));
	Interactable->SetupAttachment(Mesh);
	Interactable->InitSphereRadius(100.f);

	Wiggle = CreateDefaultSubobject<UNenWiggleComponent>(TEXT("Wiggle"));
	Wiggle->SetupAttachment(Mesh);
}

void ANenFlowerPickup::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	FNenFlowerDefinition Definition;
	if (bUseTableMesh && UNenFlowerSubsystem::FindFlowerDefinition(FlowerId, Definition))
	{
		if (!Definition.Mesh.IsNull())
		{
			Mesh->SetStaticMesh(Definition.Mesh.LoadSynchronous());
		}
		PlantMesh->SetStaticMesh(Definition.PlantMesh.LoadSynchronous());   // none clears it
	}
	ApplyColor();   // editor preview shows Color
}

void ANenFlowerPickup::BeginPlay()
{
	Super::BeginPlay();
	StartTransform = GetActorTransform();
	Interactable->OnInteracted.AddDynamic(this, &ANenFlowerPickup::HandleInteracted);
	Wiggle->OnWiggle.AddDynamic(this, &ANenFlowerPickup::HandleWiggle);
	ApplyColor();

	// Already picked in an earlier session: stay gone
	if (bRemoveOnceCollected)
	{
		const UGameInstance* GameInstance = GetGameInstance();
		const UNenFlowerSubsystem* Flowers = GameInstance ? GameInstance->GetSubsystem<UNenFlowerSubsystem>() : nullptr;
		if (Flowers && Flowers->IsPickupCollected(GetPickupKey()))
		{
			HideFlower();
		}
	}
}

FString ANenFlowerPickup::GetPickupKey() const
{
	const UWorld* World = GetWorld();
	const FString Map = World ? UWorld::RemovePIEPrefix(World->GetMapName()) : FString();
	return Map + TEXT(".") + GetName();
}

void ANenFlowerPickup::SetColor(ENenFlowerColor NewColor)
{
	Color = NewColor;
	ApplyColor();
}

void ANenFlowerPickup::ApplyColor()
{
	// Creates a dynamic material instance on each material that has the parameter; others are left alone
	if (bTintMaterial)
	{
		Mesh->SetVectorParameterValueOnMaterials(PetalColorParameter,
			FVector(UNenFlowerSubsystem::GetFlowerTint(FlowerId, Color)));
	}
	Interactable->Prompt = FText::Format(NSLOCTEXT("Nen", "PickFlower", "Pick {0}"),
		UNenFlowerSubsystem::GetFlowerDisplayName(FlowerId, Color));

	// Tell the server this flower is growing here, not picked yet (the partner's game can ask for it)
	if (!bPicked && (HasActorBegunPlay() || IsActorBeginningPlay()))
	{
		if (UGameInstance* GameInstance = GetGameInstance())
		{
			if (UNenFlowerSubsystem* Flowers = GameInstance->GetSubsystem<UNenFlowerSubsystem>())
			{
				Flowers->RegisterUnpickedFlower(GetPickupKey(), FlowerId, Color);
			}
		}
	}
}

void ANenFlowerPickup::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (EndPlayReason == EEndPlayReason::Destroyed || EndPlayReason == EEndPlayReason::RemovedFromWorld)
	{
		if (UGameInstance* GameInstance = GetGameInstance())
		{
			if (UNenFlowerSubsystem* Flowers = GameInstance->GetSubsystem<UNenFlowerSubsystem>())
			{
				Flowers->UnregisterUnpickedFlower(GetPickupKey());
			}
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ANenFlowerPickup::HandleInteracted(AActor* Interactor)
{
	BeginPick(Interactor);
}

void ANenFlowerPickup::HandleWiggle(AActor* Toucher, FVector Direction)
{
	if (!bPicked || PlantMesh->GetStaticMesh())   // nothing left to brush past once a flower without a plant is picked
	{
		NenAudio::PlayAt(this, NenAudio::PickRandom(RustleSounds, LastRustle), GetActorLocation(), 1.f, 0.08f);
	}
}

void ANenFlowerPickup::BeginPick(AActor* Picker)
{
	CompletePick(Picker);
}

void ANenFlowerPickup::HideFlower()
{
	if (bPicked)
	{
		return;
	}
	bPicked = true;
	Interactable->bEnabled = false;
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UNenFlowerSubsystem* Flowers = GameInstance->GetSubsystem<UNenFlowerSubsystem>())
		{
			Flowers->UnregisterUnpickedFlower(GetPickupKey());
		}
	}
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Everything except the plant (and the wiggle, which keeps the plant swaying): the flower mesh and
	// whatever the Blueprint added, like a Niagara sparkle, a light or a looping sound
	TInlineComponentArray<UActorComponent*> Components(this);
	for (UActorComponent* Component : Components)
	{
		if (Component == PlantMesh || Component == Wiggle || Component == Interactable)
		{
			continue;
		}
		if (USceneComponent* Scene = Cast<USceneComponent>(Component); Scene && Scene->IsVisible())
		{
			Scene->SetVisibility(false, /*bPropagateToChildren*/ false);
			HiddenByPick.Add(Scene);
		}
		if (Component->IsActive() && Component != Mesh)
		{
			Component->Deactivate();   // particles stop emitting, sounds stop
			DeactivatedByPick.Add(Component);
		}
	}
}

void ANenFlowerPickup::ResetPickup()
{
	if (!bPicked)
	{
		return;
	}
	bPicked = false;
	SetActorTransform(StartTransform);

	for (const TWeakObjectPtr<USceneComponent>& Scene : HiddenByPick)
	{
		if (Scene.IsValid())
		{
			Scene->SetVisibility(true, /*bPropagateToChildren*/ false);
		}
	}
	for (const TWeakObjectPtr<UActorComponent>& Component : DeactivatedByPick)
	{
		if (Component.IsValid())
		{
			Component->Activate(/*bReset*/ true);
		}
	}
	HiddenByPick.Reset();
	DeactivatedByPick.Reset();

	Interactable->bEnabled = true;
	ApplyColor();
}

bool ANenFlowerPickup::CompletePick(AActor* Picker)
{
	UGameInstance* GameInstance = GetGameInstance();
	UNenFlowerSubsystem* Flowers = GameInstance ? GameInstance->GetSubsystem<UNenFlowerSubsystem>() : nullptr;
	if (!Flowers)
	{
		UE_LOG(LogNen, Warning, TEXT("%s: no flower subsystem, can't pick"), *GetName());
		return false;
	}
	if (FlowerId.IsNone())
	{
		UE_LOG(LogNen, Warning, TEXT("%s: Flower Id isn't set, can't pick. Choose one in its Details panel."), *GetName());
		return false;
	}

	const FNenFlowerItem Item = Flowers->AddPickedFlower(FlowerId, Color);
	UE_LOG(LogNen, Log, TEXT("Picked %s"), *UNenFlowerSubsystem::GetFlowerDisplayName(FlowerId, Color).ToString());

	if (bRemoveOnceCollected)
	{
		Flowers->MarkPickupCollected(GetPickupKey());
	}

	// Hide only the flower: the plant (leaves, pads) stays. Not destroyed, so OnPicked can play effects here.
	HideFlower();
	NenAudio::Play2D(this, PickSound, 1.f, 0.04f);

	OnPicked(Picker, Item);
	return true;
}

TArray<FName> ANenFlowerPickup::GetFlowerIdOptions() const
{
	return UNenFlowerSubsystem::GetAllFlowerIds();
}
