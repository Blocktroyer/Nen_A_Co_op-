// Nen - a box that makes whoever stands in it wetter (rain, spray, a stream)

#include "NenWetZone.h"
#include "NenWetnessComponent.h"
#include "Components/BoxComponent.h"

ANenWetZone::ANenWetZone()
{
	PrimaryActorTick.bCanEverTick = false;   // the wetness component does the per-frame work

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	SetRootComponent(Box);
	Box->InitBoxExtent(FVector(200.f, 200.f, 200.f));
	Box->SetCollisionProfileName(TEXT("Trigger"));   // overlaps everything, blocks nothing
	Box->SetGenerateOverlapEvents(true);
	Box->CanCharacterStepUpOn = ECB_No;
	Box->ShapeColor = FColor(80, 160, 255);
}

void ANenWetZone::BeginPlay()
{
	Super::BeginPlay();
	Box->OnComponentBeginOverlap.AddDynamic(this, &ANenWetZone::HandleBeginOverlap);
	Box->OnComponentEndOverlap.AddDynamic(this, &ANenWetZone::HandleEndOverlap);
}

void ANenWetZone::EndPlay(const EEndPlayReason::Type Reason)
{
	// No end-overlap arrives when the zone itself goes away, so let go of anyone still inside
	TArray<AActor*> Inside;
	Box->GetOverlappingActors(Inside);
	for (AActor* Actor : Inside)
	{
		if (UNenWetnessComponent* Wetness = Actor ? Actor->FindComponentByClass<UNenWetnessComponent>() : nullptr)
		{
			Wetness->ExitZone(this);
		}
	}
	Super::EndPlay(Reason);
}

void ANenWetZone::HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (UNenWetnessComponent* Wetness = OtherActor ? OtherActor->FindComponentByClass<UNenWetnessComponent>() : nullptr)
	{
		Wetness->EnterZone(this);   // AddUnique: capsule and mesh overlapping only counts once
	}
}

void ANenWetZone::HandleEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	// The capsule and the mesh leave separately: only exit once no part of the actor is inside
	if (!OtherActor || Box->IsOverlappingActor(OtherActor))
	{
		return;
	}
	if (UNenWetnessComponent* Wetness = OtherActor->FindComponentByClass<UNenWetnessComponent>())
	{
		Wetness->ExitZone(this);
	}
}
