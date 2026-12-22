// Nen - a box with a current flowing through it (wind, a river, an updraft)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NenPushZone.generated.h"

class UArrowComponent;
class UBoxComponent;
class USoundBase;

/**
 *  A current flowing along the Box's forward (X) axis at CurrentSpeed.
 *  The Box sits under a plain scene root, so a Blueprint child can rotate the Box to set a default
 *  direction (e.g. BP_Updraft: Box pitch 90 = straight up), and placed copies can still be rotated
 *  as a whole in the level. The arrow shows the way.
 *  Resize the box with Box Extent (not scale) so the arrow stays sized to it.
 *
 *  The zone only describes the current. UHikeMovementComponent reads the zones it overlaps and
 *  moves the hiker relative to the flowing current: standing still drifts at CurrentSpeed,
 *  walking upstream against a current slower than walk speed still makes progress.
 */
UCLASS()
class NEN_API ANenPushZone : public AActor
{
	GENERATED_BODY()

public:

	ANenPushZone();

	virtual void OnConstruction(const FTransform& Transform) override;

	/** World direction the current flows: the Box's forward vector (actor rotation + Box rotation) */
	UFUNCTION(BlueprintPure, Category="Current")
	FVector GetFlowDirection() const;

	/** Direction × CurrentSpeed, in cm/s */
	UFUNCTION(BlueprintPure, Category="Current")
	FVector GetCurrentVelocity() const { return GetFlowDirection() * CurrentSpeed; }

	UFUNCTION(BlueprintPure, Category="Current")
	float GetAirAcceleration() const { return AirAcceleration; }

protected:

	virtual void BeginPlay() override;

	/** Plain root so the Box under it can be rotated in Blueprint children */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Current")
	TObjectPtr<USceneComponent> Root;

	/** Rotate this (not just the actor) to set the flow direction; the current follows its X axis */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Current")
	TObjectPtr<UBoxComponent> Box;

	/** Shows the flow direction across the whole box */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Current")
	TObjectPtr<UArrowComponent> Arrow;

	/** How fast the current flows, in cm/s. A character standing still drifts at this speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Current", meta=(ClampMin=0, UIMax=3000, Units="cm/s"))
	float CurrentSpeed = 400.f;

	/**
	 *  In the air (jumping, falling, gliding) there's no ground friction to carry you, so the current
	 *  speeds you up toward its own speed at this rate (cm/s²). Also how hard an updraft lifts,
	 *  on top of cancelling gravity.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Current", meta=(ClampMin=0, UIMax=10000))
	float AirAcceleration = 1500.f;

	/** Also draw the arrow while playing (it's always visible in the editor) */
	UPROPERTY(EditAnywhere, Category="Current|Debug")
	bool bShowArrowInGame = false;

	/** Loops across the whole box while playing (wind, an updraft). Leave empty for rivers. */
	UPROPERTY(EditAnywhere, Category="Current|Sound")
	TObjectPtr<USoundBase> LoopSound;

	/** Plays when the player enters (a gust's first whoosh) */
	UPROPERTY(EditAnywhere, Category="Current|Sound")
	TObjectPtr<USoundBase> EnterSound;

	UPROPERTY(EditAnywhere, Category="Current|Sound", meta=(ClampMin=0, ClampMax=2))
	float SoundVolume = 1.f;

	/** The loop fades to silence this far outside the box */
	UPROPERTY(EditAnywhere, Category="Current|Sound", meta=(ClampMin=1, Units="cm"))
	float SoundFalloff = 800.f;

private:

	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	                        int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	double LastEnterSoundTime = -100.0;

	// Stretch the arrow across the box's length
	void FitArrowToBox();
};
