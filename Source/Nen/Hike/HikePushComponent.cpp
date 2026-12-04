// Nen - reusable push field (river current, waterfall, gust of wind)

#include "HikePushComponent.h"
#include "HikeMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"

UHikePushComponent::UHikePushComponent()
{
	InitBoxExtent(FVector(200.f, 200.f, 100.f));

	// only characters matter: overlap pawns, ignore everything else, never block
	SetCollisionProfileName(TEXT("OverlapOnlyPawn"));
	SetGenerateOverlapEvents(true);
	SetCanEverAffectNavigation(false);

	ShapeColor = FColor(60, 160, 255);
}

void UHikePushComponent::BeginPlay()
{
	Super::BeginPlay();

	OnComponentBeginOverlap.AddDynamic(this, &UHikePushComponent::HandleBeginOverlap);
	OnComponentEndOverlap.AddDynamic(this, &UHikePushComponent::HandleEndOverlap);

	// characters that were already inside when play began do not fire a begin-overlap for us
	TArray<AActor*> Overlapping;
	GetOverlappingActors(Overlapping, ACharacter::StaticClass());
	for (AActor* Actor : Overlapping)
	{
		if (UHikeMovementComponent* Move = FindHikeMovement(Actor, nullptr))
		{
			Move->AddPushField(this);
		}
	}
}

bool UHikePushComponent::IsPushActive() const
{
	if (!bPushActive)
	{
		return false;
	}

	if (PulsePeriod <= 0.f)
	{
		return true;
	}

	// pulse on the server clock so every machine agrees on when the gust blows
	const UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return true;
	}

	const AGameStateBase* GameState = World->GetGameState();
	const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();

	return FMath::Fmod(Now, static_cast<double>(PulsePeriod)) < static_cast<double>(PulseOnTime);
}

FVector UHikePushComponent::GetPushVelocity() const
{
	if (!IsPushActive())
	{
		return FVector::ZeroVector;
	}

	const FVector WorldDirection = GetComponentTransform().TransformVectorNoScale(PushDirection.GetSafeNormal());
	return WorldDirection * PushSpeed;
}

UHikeMovementComponent* UHikePushComponent::FindHikeMovement(AActor* Actor, const UPrimitiveComponent* OtherComp)
{
	const ACharacter* Character = Cast<ACharacter>(Actor);
	if (Character == nullptr)
	{
		return nullptr;
	}

	// react to the capsule only, so a mesh or camera boom poking into the field does not count
	if (OtherComp != nullptr && OtherComp != Character->GetCapsuleComponent())
	{
		return nullptr;
	}

	return Cast<UHikeMovementComponent>(Character->GetCharacterMovement());
}

void UHikePushComponent::HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (UHikeMovementComponent* Move = FindHikeMovement(OtherActor, OtherComp))
	{
		Move->AddPushField(this);
	}
}

void UHikePushComponent::HandleEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (UHikeMovementComponent* Move = FindHikeMovement(OtherActor, OtherComp))
	{
		Move->RemovePushField(this);
	}
}
