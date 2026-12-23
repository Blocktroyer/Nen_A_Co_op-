// Nen - how wet the character is, and how much that slows them down

#include "NenWetnessComponent.h"
#include "NenWetZone.h"
#include "Components/MeshComponent.h"
#include "GameFramework/Actor.h"

UNenWetnessComponent::UNenWetnessComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;   // woken by EnterZone / AddWetness

	// default: full speed when dry, linearly down to a stop when soaked
	FRichCurve* Curve = WetSpeedCurve.GetRichCurve();
	Curve->AddKey(0.f, 1.f);
	Curve->AddKey(1.f, 0.f);
}

void UNenWetnessComponent::BeginPlay()
{
	Super::BeginPlay();
	UpdateWetnessMaterials();
}

void UNenWetnessComponent::UpdateWetnessMaterials()
{
	AActor* Owner = GetOwner();
	if (!Owner || WetnessMaterialParameter.IsNone() || Owner->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// Per-character dynamic instances keep one doll's wetness from changing another's.
	TInlineComponentArray<UMeshComponent*> Meshes(Owner);
	for (UMeshComponent* Mesh : Meshes)
	{
		Mesh->SetScalarParameterValueOnMaterials(WetnessMaterialParameter, Wetness);
	}
}

void UNenWetnessComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                         FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// zones destroyed without an end-overlap (EndPlay normally removes them first)
	ActiveZones.RemoveAll([](const TWeakObjectPtr<ANenWetZone>& Zone) { return !Zone.IsValid(); });

	if (IsInWetZone())
	{
		float Rate = 0.f;
		for (const TWeakObjectPtr<ANenWetZone>& Zone : ActiveZones)
		{
			Rate = FMath::Max(Rate, Zone->GetWetRate());   // overlapping zones don't stack
		}
		TimeSinceLeftZone = 0.f;
		SetWetness(Wetness + Rate * DeltaTime);
		return;
	}

	TimeSinceLeftZone += DeltaTime;
	if (TimeSinceLeftZone > DryDelay)
	{
		SetWetness(Wetness - DryRate * DeltaTime);
	}

	if (Wetness <= 0.f)
	{
		SetComponentTickEnabled(false);   // dry and outside every zone: nothing to do
	}
}

float UNenWetnessComponent::GetSpeedMultiplier() const
{
	float Multiplier = FMath::Clamp(WetSpeedCurve.GetRichCurveConst()->Eval(Wetness, 1.f - Wetness), 0.f, 1.f);
	if (IsInWetZone())
	{
		Multiplier = FMath::Max(Multiplier, MinSpeedInZone);
	}
	return Multiplier;
}

void UNenWetnessComponent::AddWetness(float Amount)
{
	SetWetness(Wetness + Amount);
	if (Wetness > 0.f)
	{
		SetComponentTickEnabled(true);   // so it dries again
	}
}

void UNenWetnessComponent::SetWetness(float NewWetness)
{
	NewWetness = FMath::Clamp(NewWetness, 0.f, 1.f);
	if (NewWetness == Wetness)
	{
		return;
	}
	Wetness = NewWetness;
	UpdateWetnessMaterials();
	OnWetnessChanged.Broadcast(Wetness);

	const bool bNowSoaked = Wetness >= 1.f;
	if (bNowSoaked != bIsSoaked)
	{
		bIsSoaked = bNowSoaked;
		OnSoakedChanged.Broadcast(bIsSoaked);
	}
}

void UNenWetnessComponent::EnterZone(ANenWetZone* Zone)
{
	if (!Zone)
	{
		return;
	}
	ActiveZones.AddUnique(Zone);
	SetComponentTickEnabled(true);
}

void UNenWetnessComponent::ExitZone(ANenWetZone* Zone)
{
	ActiveZones.Remove(Zone);
}
