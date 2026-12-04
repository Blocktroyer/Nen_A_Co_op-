// Nen - a push field you can drop straight into a level (river, waterfall, puddle, gust)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HikePushVolume.generated.h"

class UHikePushComponent;
class UArrowComponent;

/**
 *  Level actor wrapping one UHikePushComponent.
 *  Scale the actor (or edit Box Extent on the Push Field) to size it, rotate it to aim it.
 *  The arrow shows the push direction in the editor and is hidden in game.
 */
UCLASS()
class NEN_API AHikePushVolume : public AActor
{
	GENERATED_BODY()

public:

	AHikePushVolume();

	virtual void OnConstruction(const FTransform& Transform) override;

	FORCEINLINE UHikePushComponent* GetPushField() const { return PushField; }

private:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	UHikePushComponent* PushField;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UArrowComponent* DirectionArrow;
};
