// Nen - a planter: interact, choose a flower from the inventory, and it grows here

#include "NenPlanter.h"
#include "NenDialogueComponent.h"
#include "NenFlowerInventoryWidget.h"
#include "NenFlowerSubsystem.h"
#include "NenInteractableComponent.h"
#include "HikePlayerController.h"
#include "Nen.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

ANenPlanter::ANenPlanter()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);

	PlantPoint = CreateDefaultSubobject<USceneComponent>(TEXT("PlantPoint"));
	PlantPoint->SetupAttachment(Root);
	PlantPoint->SetRelativeLocation(FVector(0.f, 0.f, 40.f));

	PlantedPlantMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlantedPlantMesh"));
	PlantedPlantMesh->SetupAttachment(PlantPoint);
	PlantedPlantMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlantedPlantMesh->SetHiddenInGame(true);

	PlantedFlowerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlantedFlowerMesh"));
	PlantedFlowerMesh->SetupAttachment(PlantPoint);
	PlantedFlowerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlantedFlowerMesh->SetHiddenInGame(true);

	Interactable = CreateDefaultSubobject<UNenInteractableComponent>(TEXT("Interactable"));
	Interactable->SetupAttachment(Root);
	Interactable->Prompt = NSLOCTEXT("Nen", "PlantFlower", "Plant a flower");

	BeforeChoosingDialogue = CreateDefaultSubobject<UNenDialogueComponent>(TEXT("BeforeChoosingDialogue"));

	WrongFlowerDialogue = CreateDefaultSubobject<UNenDialogueComponent>(TEXT("WrongFlowerDialogue"));
	WrongFlowerDialogue->Lines.Add(NSLOCTEXT("Nen", "PlanterWrongFlower", "This planter does not accept that type of flower."));
}

void ANenPlanter::BeginPlay()
{
	Super::BeginPlay();
	Interactable->OnInteracted.AddDynamic(this, &ANenPlanter::HandleInteracted);

	// Planted in an earlier session: show it, and stay used
	const UGameInstance* GameInstance = GetGameInstance();
	const UNenFlowerSubsystem* Flowers = GameInstance ? GameInstance->GetSubsystem<UNenFlowerSubsystem>() : nullptr;
	FNenFlowerRecord Saved;
	if (Flowers && Flowers->FindPlantedFlower(GetPlanterKey(), Saved))
	{
		bPlanted = true;
		PlantedFlower = Saved;
		Interactable->bEnabled = false;
		ShowPlantedFlower(Saved.FlowerId, Saved.Color);
	}
}

FString ANenPlanter::GetPlanterKey() const
{
	if (!PlanterId.IsEmpty())
	{
		return PlanterId;
	}
	const UWorld* World = GetWorld();
	const FString Map = World ? UWorld::RemovePIEPrefix(World->GetMapName()) : FString();
	return Map + TEXT(".") + GetName();
}

void ANenPlanter::SetRequirement(const FNenFlowerRequirement& NewRequirement)
{
	Requirement = NewRequirement;
}

void ANenPlanter::HandleInteracted(AActor* Interactor)
{
	if (bPlanted || bChoosing)
	{
		return;
	}
	if (BeforeChoosingDialogue->HasLines())
	{
		TWeakObjectPtr<ANenPlanter> WeakThis(this);
		BeforeChoosingDialogue->Play([WeakThis]()
		{
			if (WeakThis.IsValid())
			{
				WeakThis->OpenFlowerChoice();
			}
		});
	}
	else
	{
		OpenFlowerChoice();
	}
}

void ANenPlanter::OpenFlowerChoice()
{
	if (bPlanted || bChoosing)
	{
		return;
	}
	UWorld* World = GetWorld();
	AHikePlayerController* PC = World ? Cast<AHikePlayerController>(World->GetFirstPlayerController()) : nullptr;
	if (!PC || !PC->OpenInventoryToPlant())
	{
		UE_LOG(LogNen, Warning, TEXT("%s: couldn't open the inventory to choose a flower"), *GetName());
		return;
	}
	UNenFlowerInventoryWidget* Inventory = PC->GetInventoryWidget();
	if (!Inventory)
	{
		return;
	}
	bChoosing = true;
	bHasChosen = false;
	Inventory->OnFlowerChosen.AddUniqueDynamic(this, &ANenPlanter::HandleFlowerChosen);
	Inventory->OnInventoryClosed.AddUniqueDynamic(this, &ANenPlanter::HandleInventoryClosed);
}

void ANenPlanter::HandleFlowerChosen(const FNenFlowerItem& Flower)
{
	// Act once the inventory is off the screen and the player has control again
	Chosen = Flower;
	bHasChosen = !Flower.IsBlank();
}

void ANenPlanter::HandleInventoryClosed()
{
	UWorld* World = GetWorld();
	if (AHikePlayerController* PC = World ? Cast<AHikePlayerController>(World->GetFirstPlayerController()) : nullptr)
	{
		if (UNenFlowerInventoryWidget* Inventory = PC->GetInventoryWidget())
		{
			Inventory->OnFlowerChosen.RemoveDynamic(this, &ANenPlanter::HandleFlowerChosen);
			Inventory->OnInventoryClosed.RemoveDynamic(this, &ANenPlanter::HandleInventoryClosed);
		}
	}
	bChoosing = false;
	if (bHasChosen)
	{
		bHasChosen = false;
		TryPlant(Chosen);
	}
}

bool ANenPlanter::TryPlant(const FNenFlowerItem& Flower)
{
	if (bPlanted || Flower.IsBlank())
	{
		return false;
	}
	if (!Requirement.Matches(Flower.FlowerId, Flower.Color))
	{
		OnWrongFlower(Flower);
		return false;
	}
	UGameInstance* GameInstance = GetGameInstance();
	UNenFlowerSubsystem* Flowers = GameInstance ? GameInstance->GetSubsystem<UNenFlowerSubsystem>() : nullptr;
	FNenFlowerItem Planted;
	if (!Flowers || !Flowers->PlantFlower(Flower.Uid, GetPlanterKey(), Planted))
	{
		return false;
	}
	bPlanted = true;
	PlantedFlower.FlowerId = Planted.FlowerId;
	PlantedFlower.Color = Planted.Color;
	PlantedFlower.Key = GetPlanterKey();
	Interactable->bEnabled = false;
	ShowPlantedFlower(Planted.FlowerId, Planted.Color);
	OnFlowerPlanted(Planted);
	OnPlanted.Broadcast(Planted);
	return true;
}

void ANenPlanter::OnWrongFlower_Implementation(const FNenFlowerItem& Flower)
{
	WrongFlowerDialogue->SetArgument(TEXT("FlowerName"), UNenFlowerSubsystem::GetFlowerDisplayName(Flower.FlowerId, Flower.Color));
	WrongFlowerDialogue->Play();
}

void ANenPlanter::OnFlowerPlanted_Implementation(const FNenFlowerItem& Flower)
{
}

void ANenPlanter::ShowPlantedFlower(FName FlowerId, ENenFlowerColor Color)
{
	FNenFlowerDefinition Definition;
	if (!UNenFlowerSubsystem::FindFlowerDefinition(FlowerId, Definition))
	{
		UE_LOG(LogNen, Warning, TEXT("%s: flower %s isn't in the flower table, nothing to show"), *GetName(), *FlowerId.ToString());
		return;
	}
	if (UStaticMesh* FlowerMesh = Definition.Mesh.LoadSynchronous())
	{
		PlantedFlowerMesh->SetStaticMesh(FlowerMesh);
		PlantedFlowerMesh->SetHiddenInGame(false);
		if (!NenFlowerColor::IsGolden(Color))
		{
			PlantedFlowerMesh->SetVectorParameterValueOnMaterials(PetalColorParameter,
				FVector(UNenFlowerSubsystem::GetFlowerTint(FlowerId, Color)));
		}
	}
	if (UStaticMesh* PlantMesh = Definition.PlantMesh.LoadSynchronous())
	{
		PlantedPlantMesh->SetStaticMesh(PlantMesh);
		PlantedPlantMesh->SetHiddenInGame(false);
	}
}
