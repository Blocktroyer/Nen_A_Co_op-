// Nen - a push field you can drop straight into a level (river, waterfall, puddle, gust)

#include "HikePushVolume.h"
#include "HikePushComponent.h"
#include "Components/ArrowComponent.h"

AHikePushVolume::AHikePushVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	PushField = CreateDefaultSubobject<UHikePushComponent>(TEXT("PushField"));
	RootComponent = PushField;

	DirectionArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("DirectionArrow"));
	DirectionArrow->SetupAttachment(PushField);
	DirectionArrow->ArrowSize = 3.f;
}

void AHikePushVolume::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// keep the editor arrow pointing where the field pushes
	if (PushField && DirectionArrow)
	{
		const FVector Direction = PushField->PushDirection.GetSafeNormal();
		if (!Direction.IsNearlyZero())
		{
			DirectionArrow->SetRelativeRotation(Direction.Rotation());
		}
	}
}
