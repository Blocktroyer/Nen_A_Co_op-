// Nen - a box with a current flowing through it (wind, a river, an updraft)

#include "NenPushZone.h"
#include "NenAudio.h"
#include "Components/ArrowComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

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

	if (LoopSound)
	{
		// Full volume anywhere in the box, fading out around it
		UAudioComponent* Loop = NewObject<UAudioComponent>(this, TEXT("LoopAudio"));
		Loop->bAutoActivate = false;
		Loop->SetupAttachment(Box);
		Loop->SetSound(LoopSound);
		Loop->SetVolumeMultiplier(SoundVolume);
		Loop->bOverrideAttenuation = true;
		Loop->AttenuationOverrides.AttenuationShape = EAttenuationShape::Box;
		Loop->AttenuationOverrides.AttenuationShapeExtents = Box->GetScaledBoxExtent();
		Loop->AttenuationOverrides.FalloffDistance = SoundFalloff;
		Loop->RegisterComponent();
		Loop->FadeIn(1.f);
	}
	if (EnterSound)
	{
		Box->OnComponentBeginOverlap.AddDynamic(this, &ANenPushZone::HandleBeginOverlap);
	}
}

void ANenPushZone::HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	const double Now = GetWorld()->GetTimeSeconds();
	// Capsule and mesh both overlap, and players hop in and out: one whoosh every couple of seconds
	if (Pawn && Pawn->IsPlayerControlled() && Now - LastEnterSoundTime > 2.0)
	{
		LastEnterSoundTime = Now;
		NenAudio::Play2D(this, EnterSound, SoundVolume, 0.05f);
	}
}
