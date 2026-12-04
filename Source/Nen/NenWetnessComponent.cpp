// Nen - how wet the character is, and how much that slows them down

#include "NenWetnessComponent.h"
#include "NenWetZone.h"

UNenWetnessComponent::UNenWetnessComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;   // woken by EnterZone / AddWetness

	// default (tuned on main's BP_HikeCharacter): a quick drop to ~41% speed by 11.6% wet,
	// then linearly down to a stop when soaked
	FRichCurve* Curve = WetSpeedCurve.GetRichCurve();
	Curve->SetKeyInterpMode(Curve->AddKey(0.f, 1.f), RCIM_Linear);
	Curve->SetKeyInterpMode(Curve->AddKey(0.1157389f, 0.4116334f), RCIM_Linear);
	Curve->SetKeyInterpMode(Curve->AddKey(1.f, 0.f), RCIM_Linear);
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
