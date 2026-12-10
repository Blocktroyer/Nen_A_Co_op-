// Nen - a flower in the world that the player can pick

#include "NenFlowerPickup.h"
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
	Interactable->OnInteracted.AddDynamic(this, &ANenFlowerPickup::HandleInteracted);
	if (bRandomColor)
	{
		Color = NenFlowerColor::Random();
	}
	ApplyColor();
}

void ANenFlowerPickup::SetColor(ENenFlowerColor NewColor)
{
	Color = NewColor;
	ApplyColor();
}

void ANenFlowerPickup::ApplyColor()
{
	// Creates a dynamic material instance on each material that has the parameter; others are left alone
	Mesh->SetVectorParameterValueOnMaterials(PetalColorParameter,
		FVector(UNenFlowerSubsystem::GetFlowerTint(FlowerId, Color)));
	Interactable->Prompt = FText::Format(NSLOCTEXT("Nen", "PickFlower", "Pick {0}"),
		UNenFlowerSubsystem::GetFlowerDisplayName(FlowerId, Color));
}

void ANenFlowerPickup::HandleInteracted(AActor* Interactor)
{
	UGameInstance* GameInstance = GetGameInstance();
	UNenFlowerSubsystem* Flowers = GameInstance ? GameInstance->GetSubsystem<UNenFlowerSubsystem>() : nullptr;
	if (!Flowers)
	{
		UE_LOG(LogNen, Warning, TEXT("%s: no flower subsystem, can't pick"), *GetName());
		return;
	}
	if (FlowerId.IsNone())
	{
		UE_LOG(LogNen, Warning, TEXT("%s: Flower Id isn't set, can't pick. Choose one in its Details panel."), *GetName());
		return;
	}

	const FNenFlowerItem Item = Flowers->AddPickedFlower(FlowerId, Color);
	UE_LOG(LogNen, Log, TEXT("Picked %s"), *UNenFlowerSubsystem::GetFlowerDisplayName(FlowerId, Color).ToString());

	// Hide only the flower: the plant (leaves, pads) stays. Not destroyed, so OnPicked can play effects here.
	Interactable->bEnabled = false;
	Mesh->SetVisibility(false, /*bPropagateToChildren*/ false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	OnPicked(Interactor, Item);
}

TArray<FName> ANenFlowerPickup::GetFlowerIdOptions() const
{
	return UNenFlowerSubsystem::GetAllFlowerIds();
}
