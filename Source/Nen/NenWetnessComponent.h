// Nen - how wet the character is, and how much that slows them down

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Curves/CurveFloat.h"
#include "NenWetnessComponent.generated.h"

class ANenWetZone;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNenWetnessChanged, float, Wetness);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNenSoakedChanged, bool, bIsSoaked);

/**
 *  Wetness from 0 (dry) to 1 (soaked).
 *  Inside any ANenWetZone it rises at the zone's rate and never dries; after leaving every zone
 *  it waits DryDelay seconds, then dries at DryRate. UHikeMovementComponent scales speed by
 *  GetSpeedMultiplier(). Ticks only while wet or inside a zone.
 */
UCLASS(ClassGroup=(Nen), meta=(BlueprintSpawnableComponent))
class NEN_API UNenWetnessComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UNenWetnessComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;

	/** 0 = dry, 1 = soaked */
	UFUNCTION(BlueprintPure, Category="Wetness")
	float GetWetness() const { return Wetness; }

	UFUNCTION(BlueprintPure, Category="Wetness")
	bool IsSoaked() const { return bIsSoaked; }

	UFUNCTION(BlueprintPure, Category="Wetness")
	bool IsInWetZone() const { return ActiveZones.Num() > 0; }

	/** Multiplier for movement speed: WetSpeedCurve at the current wetness */
	UFUNCTION(BlueprintPure, Category="Wetness")
	float GetSpeedMultiplier() const;

	/** The one way to change wetness from outside (towel, campfire, splash). Negative dries. */
	UFUNCTION(BlueprintCallable, Category="Wetness")
	void AddWetness(float Amount);

	// Called by ANenWetZone on overlap
	void EnterZone(ANenWetZone* Zone);
	void ExitZone(ANenWetZone* Zone);

	/** Fires whenever wetness changes (0..1): drive a wet material, drips, a UI meter */
	UPROPERTY(BlueprintAssignable, Category="Wetness")
	FOnNenWetnessChanged OnWetnessChanged;

	/** Fires when the character becomes fully soaked, and again when they start drying out of it */
	UPROPERTY(BlueprintAssignable, Category="Wetness")
	FOnNenSoakedChanged OnSoakedChanged;

protected:

	virtual void BeginPlay() override;

	/** Scalar on the owner's mesh materials: 0 = dry, 1 = soaked. None disables material updates. */
	UPROPERTY(EditAnywhere, Category="Wetness|Appearance")
	FName WetnessMaterialParameter = TEXT("Wetness");

	/** Wetness lost per second once drying starts (0.1 = dry from soaked in 10 s) */
	UPROPERTY(EditAnywhere, Category="Wetness", meta=(ClampMin=0, ClampMax=1))
	float DryRate = 0.1f;

	/** Seconds after leaving the last wet zone before drying starts */
	UPROPERTY(EditAnywhere, Category="Wetness", meta=(ClampMin=0, ClampMax=5))
	float DryDelay = 0.7f;

	/** Speed multiplier (Y) by wetness (X, 0..1). Defaults to a straight line from 1 down to 0. */
	UPROPERTY(EditAnywhere, Category="Wetness")
	FRuntimeFloatCurve WetSpeedCurve;

	/**
	 *  Lowest speed multiplier while standing in a wet zone, so a soaked player can always crawl out
	 *  (inside a zone they can't dry, so a full stop would trap them). Outside zones, soaked = stopped.
	 */
	UPROPERTY(EditAnywhere, Category="Wetness", meta=(ClampMin=0, ClampMax=1))
	float MinSpeedInZone = 0.1f;

private:

	void SetWetness(float NewWetness);
	void UpdateWetnessMaterials();

	UPROPERTY(VisibleInstanceOnly, Category="Wetness|State")
	float Wetness = 0.f;

	UPROPERTY(VisibleInstanceOnly, Category="Wetness|State")
	bool bIsSoaked = false;

	// Zones the owner is standing in. Weak: a destroyed zone just becomes invalid and is dropped.
	TArray<TWeakObjectPtr<ANenWetZone>> ActiveZones;

	float TimeSinceLeftZone = 0.f;
};
