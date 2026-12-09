// Nen - makes plants wiggle when the player brushes through them

#pragma once

#include "CoreMinimal.h"
#include "Components/SphereComponent.h"
#include "NenWiggleComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNenWiggle, AActor*, Toucher, FVector, Direction);

/**
 *  The sphere is the touch area. When a player walks into it (and no player was already inside),
 *  the owner's meshes wiggle, then it waits Cooldown seconds before it can wiggle again.
 *
 *  No tick: the wiggle itself is vertex displacement (World Position Offset) in the material,
 *  driven by three parameters this sets on every mesh of the owner whose material has them:
 *    WiggleStartTime  (scalar)  world time the wiggle started; compare with the Time node
 *    WiggleDirection  (vector)  horizontal unit direction to lean, away from the player
 *    WiggleStrength   (scalar)  Strength, so one material can wiggle softly or hard per actor
 */
UCLASS(ClassGroup=(Nen), meta=(BlueprintSpawnableComponent))
class NEN_API UNenWiggleComponent : public USphereComponent
{
	GENERATED_BODY()

public:

	UNenWiggleComponent();

	/** Start a wiggle now, leaning along Direction (ignores Cooldown) */
	UFUNCTION(BlueprintCallable, Category="Wiggle")
	void Wiggle(FVector Direction);

	/** Fired whenever a wiggle starts (sound, a few falling petals...) */
	UPROPERTY(BlueprintAssignable, Category="Wiggle")
	FOnNenWiggle OnWiggle;

	/** Seconds after a wiggle starts before another can */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wiggle", meta=(ClampMin="0", Units="s"))
	float Cooldown = 1.f;

	/** Sent to the material as WiggleStrength */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wiggle", meta=(ClampMin="0"))
	float Strength = 1.f;

	/** Only players' pawns wiggle it. Turn off to let any pawn (animals, AI) wiggle it too. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wiggle")
	bool bOnlyPlayers = true;

	UPROPERTY(EditAnywhere, Category="Wiggle|Material")
	FName StartTimeParameter = TEXT("WiggleStartTime");

	UPROPERTY(EditAnywhere, Category="Wiggle|Material")
	FName DirectionParameter = TEXT("WiggleDirection");

	UPROPERTY(EditAnywhere, Category="Wiggle|Material")
	FName StrengthParameter = TEXT("WiggleStrength");

protected:

	virtual void BeginPlay() override;

private:

	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	bool CountsAsToucher(const AActor* Actor) const;

	// Players inside the sphere right now; a wiggle starts only when this goes from empty to one
	TArray<TWeakObjectPtr<AActor>> Touching;

	double LastWiggleTime = -1.0e6;
};
