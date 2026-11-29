// Nen - a box that makes whoever stands in it wetter (rain, spray, a stream)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NenWetZone.generated.h"

class UBoxComponent;

/**
 *  Anything with a UNenWetnessComponent that overlaps the box gets wetter at WetRate per second
 *  and can't dry until it leaves. Resize the box per instance in the level.
 */
UCLASS()
class NEN_API ANenWetZone : public AActor
{
	GENERATED_BODY()

public:

	ANenWetZone();

	/** Wetness added per second (0..1 scale: 0.2 = dry to soaked in 5 s) */
	UFUNCTION(BlueprintPure, Category="Wetness")
	float GetWetRate() const { return WetRate; }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Wetness")
	TObjectPtr<UBoxComponent> Box;

	/** Wetness added per second (0..1 scale: 0.2 = dry to soaked in 5 s) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wetness", meta=(ClampMin=0, ClampMax=10))
	float WetRate = 0.2f;

private:

	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	                        int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	                      int32 OtherBodyIndex);
};
