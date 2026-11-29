// Nen - a box with a current flowing through it (wind, a river, an updraft)

#include "NenPushZone.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"

namespace
{
	constexpr float ArrowThickness = 4.f;     // UArrowComponent::ArrowSize scales head, shaft and length together
	constexpr float ArrowFillRatio = 0.9f;    // fraction of the box length the arrow covers
}

ANenPushZone::ANenPushZone()
{
	PrimaryActorTick.bCanEverTick = false;   // the movement component reads the zone; nothing to do per frame

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetupAttachment(Root);
	Box->InitBoxExtent(FVector(400.f, 200.f, 200.f));
	Box->SetCollisionProfileName(TEXT("Trigger"));   // overlaps everything, blocks nothing
	Box->SetGenerateOverlapEvents(true);
	Box->CanCharacterStepUpOn = ECB_No;
	Box->ShapeColor = FColor(255, 170, 40);

	Arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	Arrow->SetupAttachment(Box);
	Arrow->ArrowColor = FColor(255, 170, 40);
	Arrow->ArrowSize = ArrowThickness;
	Arrow->SetHiddenInGame(true);
	Arrow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FitArrowToBox();
}

FVector ANenPushZone::GetFlowDirection() const
{
	return Box->GetForwardVector();   // world space: includes the actor's rotation and the Box's own
}

void ANenPushZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	FitArrowToBox();   // re-fit whenever Box Extent changes in the editor
}

void ANenPushZone::FitArrowToBox()
{
	const float HalfLength = Box->GetUnscaledBoxExtent().X * ArrowFillRatio;
	Arrow->ArrowLength = (HalfLength * 2.f) / ArrowThickness;
	Arrow->SetRelativeLocation(FVector(-HalfLength, 0.f, 0.f));   // tail at the back, head at the front
	Arrow->MarkRenderStateDirty();
}

void ANenPushZone::BeginPlay()
{
	Super::BeginPlay();
	Arrow->SetHiddenInGame(!bShowArrowInGame);
}
