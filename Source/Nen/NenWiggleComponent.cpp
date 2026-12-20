// Nen - makes plants wiggle when the player brushes through them

#include "NenWiggleComponent.h"
#include "Components/MeshComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"

UNenWiggleComponent::UNenWiggleComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	InitSphereRadius(60.f);
	SetCollisionProfileName(TEXT("Trigger"));
	SetGenerateOverlapEvents(true);
	ShapeColor = FColor(120, 220, 120);
}

void UNenWiggleComponent::BeginPlay()
{
	Super::BeginPlay();
	OnComponentBeginOverlap.AddDynamic(this, &UNenWiggleComponent::HandleBeginOverlap);
	OnComponentEndOverlap.AddDynamic(this, &UNenWiggleComponent::HandleEndOverlap);
}

bool UNenWiggleComponent::CountsAsToucher(const AActor* Actor) const
{
	const APawn* Pawn = Cast<APawn>(Actor);
	return Pawn && (!bOnlyPlayers || Pawn->IsPlayerControlled());
}

void UNenWiggleComponent::HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!CountsAsToucher(OtherActor))
	{
		return;
	}

	Touching.RemoveAll([](const TWeakObjectPtr<AActor>& Actor) { return !Actor.IsValid(); });
	const bool bWasEmpty = Touching.IsEmpty();
	Touching.AddUnique(OtherActor);   // capsule and mesh both overlap: count the actor once

	// Only a fresh touch wiggles: not a second player joining, not the same player's mesh after its capsule
	if (!bWasEmpty || GetWorld()->GetTimeSeconds() - LastWiggleTime < Cooldown)
	{
		return;
	}

	// Lean away from the player, flat; fall back to the way they're moving if they're dead centre
	FVector Away = GetComponentLocation() - OtherActor->GetActorLocation();
	Away.Z = 0.f;
	if (!Away.Normalize())
	{
		Away = OtherActor->GetVelocity().GetSafeNormal2D();
	}
	Wiggle(Away);
}

void UNenWiggleComponent::HandleEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	// Still inside with another of its components: keep counting it
	if (OtherActor && !IsOverlappingActor(OtherActor))
	{
		Touching.Remove(OtherActor);
	}
}

void UNenWiggleComponent::Wiggle(FVector Direction)
{
	const UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner)
	{
		return;
	}

	LastWiggleTime = World->GetTimeSeconds();
	const FVector Dir = Direction.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);

	// Only materials that have these parameters get them; the rest are left alone
	TArray<UMeshComponent*> Meshes;
	Owner->GetComponents(Meshes);
	for (UMeshComponent* Mesh : Meshes)
	{
		Mesh->SetScalarParameterValueOnMaterials(StartTimeParameter, static_cast<float>(LastWiggleTime));
		Mesh->SetVectorParameterValueOnMaterials(DirectionParameter, Dir);
		Mesh->SetScalarParameterValueOnMaterials(StrengthParameter, Strength);
	}

	OnWiggle.Broadcast(Touching.IsEmpty() ? nullptr : Touching.Last().Get(), Dir);
}
