// Nen - reusable push field (river current, waterfall, gust of wind)

#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "HikePushComponent.generated.h"

class UHikeMovementComponent;

/**
 *  A box-shaped field. Any Hike character whose capsule is inside it is
 *   - pushed along PushDirection at PushSpeed (carried like a conveyor, see UHikeMovementComponent::ApplyPush)
 *   - made wetter by WetnessPerSecond (leave at 0 for wind)
 *
 *  Add it to any actor, or drop an AHikePushVolume into the level. Typical setups:
 *   - river:     direction pointing downstream, speed 150, wetness 0.2
 *   - waterfall: direction (0,0,-1),            speed 600, wetness 0.5
 *   - puddle:    speed 0,                        wetness 0.1
 *   - gust:      direction across the path,     speed 300, wetness 0, PulsePeriod 6, PulseOnTime 1.5
 */
UCLASS(ClassGroup=(Nen), meta=(BlueprintSpawnableComponent))
class NEN_API UHikePushComponent : public UBoxComponent
{
	GENERATED_BODY()

public:

	UHikePushComponent();

	/** Direction of the push in this component's local space. Rotate the component (or its actor) to aim it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hike|Push")
	FVector PushDirection = FVector::ForwardVector;

	/** How fast a character is carried along the direction. Below walk speed it can still be walked against */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hike|Push", meta=(ClampMin=0, Units="cm/s"))
	float PushSpeed = 150.f;

	/** Master switch for the push (wetness is not affected) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hike|Push")
	bool bPushActive = true;

	/** 0 = push all the time. Otherwise the push repeats on this period (seconds), e.g. a gust every 6 s */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hike|Push", meta=(ClampMin=0, Units="s"))
	float PulsePeriod = 0.f;

	/** How long the push lasts at the start of each period (seconds). Only used when PulsePeriod > 0 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hike|Push", meta=(ClampMin=0, Units="s"))
	float PulseOnTime = 1.5f;

	/** Wetness added per second to a character inside the field (0.2 = soaked in 5 s). 0 = dry field such as wind */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hike|Wetness", meta=(ClampMin=0))
	float WetnessPerSecond = 0.f;

	UFUNCTION(BlueprintCallable, Category="Hike|Push")
	void SetPushActive(bool bActive) { bPushActive = bActive; }

	/** True when the field is pushing right now (switch on, and inside the on-part of a pulse if it pulses) */
	UFUNCTION(BlueprintPure, Category="Hike|Push")
	bool IsPushActive() const;

	/** World-space push in cm/s, or zero when the field is not pushing */
	UFUNCTION(BlueprintPure, Category="Hike|Push")
	FVector GetPushVelocity() const;

	virtual void BeginPlay() override;

protected:

	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

private:

	/** The Hike movement component of Actor, if OtherComp is that character's capsule */
	static UHikeMovementComponent* FindHikeMovement(AActor* Actor, const UPrimitiveComponent* OtherComp);
};
