// Nen - the mail pigeon: flies in from the mountain peak, sits on the mailbox, and flies off with your letter

#include "NenPigeon.h"
#include "NenAudio.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
	FVector EvalBezier(const FVector (&P)[4], float T)
	{
		const float U = 1.f - T;
		return U * U * U * P[0] + 3.f * U * U * T * P[1] + 3.f * U * T * T * P[2] + T * T * T * P[3];
	}

	float BezierLength(const FVector (&P)[4])
	{
		float Length = 0.f;
		FVector Previous = P[0];
		for (int32 i = 1; i <= 16; ++i)
		{
			const FVector Point = EvalBezier(P, i / 16.f);
			Length += FVector::Dist(Previous, Point);
			Previous = Point;
		}
		return Length;
	}
}

ANenPigeon::ANenPigeon()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->CanCharacterStepUpOn = ECB_No;
	Mesh->bReceivesDecals = false;
}

bool ANenPigeon::IsFlying() const
{
	// Flapping all the way until its feet touch the perch; Landing happens standing on it
	return State == ENenPigeonState::Arriving || (State == ENenPigeonState::Leaving && bAirborne);
}

void ANenPigeon::SetState(ENenPigeonState NewState)
{
	State = NewState;
	OnStateChanged.Broadcast(NewState);
	OnPigeonStateChanged(NewState);
}

float ANenPigeon::PlayMontage(UAnimMontage* Montage, float Fallback)
{
	UAnimInstance* Anim = Mesh->GetAnimInstance();
	if (Montage && Anim)
	{
		const float Length = Anim->Montage_Play(Montage);
		if (Length > 0.f)
		{
			return Length;
		}
	}
	return Fallback;
}

void ANenPigeon::Arrive(const FTransform& InPerch, const FVector& InAwayDirection)
{
	Perch = InPerch;
	AwayDirection = InAwayDirection.GetSafeNormal2D();
	if (AwayDirection.IsNearlyZero())
	{
		AwayDirection = -Perch.GetRotation().GetForwardVector().GetSafeNormal2D();
	}
	bLeaveWhenLanded = false;

	const FVector PerchLocation = Perch.GetLocation();
	LandStart = PerchLocation + AwayDirection * LandingDistance + FVector::UpVector * LandingHeight;

	// One smooth curve all the way onto the perch: high over the peak's side, gliding in level at first,
	// then dropping in from just above and behind it (Landing Distance / Height) to touch down
	Curve[0] = PerchLocation + AwayDirection * FlightDistance + FVector::UpVector * FlightHeight;
	Curve[1] = FMath::Lerp(Curve[0], LandStart, 0.5f);
	Curve[1].Z = Curve[0].Z;
	Curve[2] = LandStart;
	Curve[3] = PerchLocation;
	FlightTime = FMath::Max(BezierLength(Curve) / FlightSpeed, 0.1f);
	FlightElapsed = 0.f;
	// It turns to face the perch's way for this long before touching down
	PhaseTime = FMath::Min(0.6f, FlightTime);

	SetActorLocation(Curve[0]);
	SetActorRotation((-AwayDirection).Rotation());
	SetActorTickEnabled(true);
	SetState(ENenPigeonState::Arriving);
	NenAudio::Play2D(this, ArrivingSound);

	// Flaps that finish on touchdown
	if (FlapSound)
	{
		const float Delay = FlightTime - GetFlapSoundLength();
		if (Delay > 0.f)
		{
			GetWorldTimerManager().SetTimer(FlapSoundTimer, FTimerDelegate::CreateUObject(this, &ANenPigeon::PlayFlapSound, 0.f), Delay, false);
		}
		else
		{
			PlayFlapSound(-Delay);   // flight shorter than the sound: skip its start
		}
	}
}

float ANenPigeon::GetFlapSoundLength() const
{
	const float Length = FlapSound ? FlapSound->GetDuration() : 0.f;
	// Looping or procedural sounds report a huge or zero length; treat them as starting on take-off/at once
	return (Length > 0.f && Length < 60.f) ? Length : 0.f;
}

void ANenPigeon::PlayFlapSound(float StartTime)
{
	PlayFlaps(FlapSound, StartTime);
}

void ANenPigeon::PlayOnPigeon(USoundBase* Sound)
{
	if (Sound)
	{
		UGameplayStatics::SpawnSoundAttached(Sound, Mesh);
	}
}

void ANenPigeon::PlayFlaps(USoundBase* Sound, float StartTime)
{
	if (!Sound)
	{
		return;
	}
	if (FlapAudio)
	{
		FlapAudio->Stop();
	}
	FlapAudio = UGameplayStatics::SpawnSoundAttached(Sound, Mesh, NAME_None, FVector::ZeroVector,
		EAttachLocation::KeepRelativeOffset, /*bStopWhenAttachedToDestroyed*/ true, 1.f, 1.f, StartTime);
}

void ANenPigeon::HandleFlapSoundFinished()
{
	Destroy();
}

void ANenPigeon::Leave()
{
	switch (State)
	{
	case ENenPigeonState::Arriving:
	case ENenPigeonState::Landing:
		bLeaveWhenLanded = true;   // land first, so it doesn't turn around in mid-air
		break;
	case ENenPigeonState::Idle:
	case ENenPigeonState::Sitting:
		StartTakeOff();
		break;
	default:
		break;
	}
}

void ANenPigeon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	switch (State)
	{
	case ENenPigeonState::Arriving:
		if (AdvanceFlight(DeltaSeconds, /*bEaseOut*/ true))
		{
			StartLanding();   // touched down
		}
		break;

	case ENenPigeonState::Leaving:
		if (bAirborne && AdvanceFlight(DeltaSeconds, /*bEaseOut*/ false))
		{
			// Far away: nobody can see it any more. Let the flaps finish first, hidden.
			if (FlapAudio && FlapAudio->IsPlaying())
			{
				SetActorHiddenInGame(true);
				SetActorTickEnabled(false);
				FlapAudio->OnAudioFinished.AddDynamic(this, &ANenPigeon::HandleFlapSoundFinished);
				SetLifeSpan(10.f);   // in case it never reports finishing
			}
			else
			{
				Destroy();
			}
		}
		break;

	default:
		break;
	}
}

bool ANenPigeon::AdvanceFlight(float DeltaSeconds, bool bEaseOut)
{
	FlightElapsed += DeltaSeconds;
	const float Linear = FMath::Clamp(FlightElapsed / FlightTime, 0.f, 1.f);
	// Slow down to land, speed up to leave
	const float T = bEaseOut ? FMath::InterpEaseOut(0.f, 1.f, Linear, 1.6f) : FMath::InterpEaseIn(0.f, 1.f, Linear, 1.6f);
	const FVector Previous = GetActorLocation();
	const FVector Next = EvalBezier(Curve, T);
	SetActorLocation(Next);
	if (State == ENenPigeonState::Arriving && FlightTime - FlightElapsed <= PhaseTime)
	{
		// The last moment before touchdown: settle into the way the perch faces
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Perch.Rotator(), DeltaSeconds, TurnSpeed));
	}
	else
	{
		FaceTowards(Next - Previous, DeltaSeconds);
	}
	return Linear >= 1.f;
}

void ANenPigeon::FaceTowards(const FVector& Direction, float DeltaSeconds)
{
	const FVector Flat = Direction.GetSafeNormal2D();
	if (!Flat.IsNearlyZero())
	{
		// Yaw only: the bird stays level, the fly animation does the rest
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Flat.Rotation(), DeltaSeconds, TurnSpeed));
	}
}

void ANenPigeon::StartLanding()
{
	// Standing on the perch now: the Land Montage plays here, then it settles into the idle loop
	SetActorLocation(Perch.GetLocation());
	SetActorRotation(Perch.Rotator());
	SetActorTickEnabled(false);
	SetState(ENenPigeonState::Landing);
	PlayOnPigeon(LandSound);
	const float Length = LandMontage ? PlayMontage(LandMontage, 0.f) : 0.f;
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &ANenPigeon::StartIdle, FMath::Max(Length, 0.01f));
}

void ANenPigeon::StartIdle()
{
	SetActorLocation(Perch.GetLocation());
	SetActorRotation(Perch.Rotator());
	SetActorTickEnabled(false);   // nothing to move while sitting
	SetState(ENenPigeonState::Idle);
	if (bLeaveWhenLanded)
	{
		StartTakeOff();
		return;
	}
	ScheduleIdleBreak();
	if (SitDelay > 0.f)
	{
		GetWorldTimerManager().SetTimer(SitTimer, this, &ANenPigeon::StartSitting, SitDelay);
	}
}

void ANenPigeon::StartSitting()
{
	if (State != ENenPigeonState::Idle)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(IdleBreakTimer);
	if (UAnimInstance* Anim = Mesh->GetAnimInstance())
	{
		Anim->Montage_Stop(0.25f);   // let an idle break blend out into sitting
	}
	SetState(ENenPigeonState::Sitting);
	PlayOnPigeon(SitSound);
}

void ANenPigeon::ScheduleIdleBreak()
{
	if (IdleBreaks.Num() == 0)
	{
		return;
	}
	const float Delay = FMath::FRandRange(FMath::Max(IdleBreakInterval.X, 0.1f), FMath::Max(IdleBreakInterval.X, IdleBreakInterval.Y));
	GetWorldTimerManager().SetTimer(IdleBreakTimer, this, &ANenPigeon::PlayIdleBreak, Delay);
}

void ANenPigeon::PlayIdleBreak()
{
	if (State != ENenPigeonState::Idle)
	{
		return;
	}
	// A different break each time, when there's more than one
	int32 Index = FMath::RandRange(0, IdleBreaks.Num() - 1);
	if (IdleBreaks.Num() > 1 && Index == LastIdleBreak)
	{
		Index = (Index + 1) % IdleBreaks.Num();
	}
	LastIdleBreak = Index;
	const float Length = PlayMontage(IdleBreaks[Index], 0.f);
	PlayOnPigeon(NenAudio::PickRandom(IdleBreakSounds, LastIdleSound));
	// The next wait starts once this break has finished
	const float Delay = Length + FMath::FRandRange(FMath::Max(IdleBreakInterval.X, 0.1f), FMath::Max(IdleBreakInterval.X, IdleBreakInterval.Y));
	GetWorldTimerManager().SetTimer(IdleBreakTimer, this, &ANenPigeon::PlayIdleBreak, Delay);
}

void ANenPigeon::StartTakeOff()
{
	GetWorldTimerManager().ClearTimer(IdleBreakTimer);
	GetWorldTimerManager().ClearTimer(SitTimer);
	if (UAnimInstance* Anim = Mesh->GetAnimInstance())
	{
		Anim->Montage_Stop(0.15f);   // cut any idle break short
	}
	bAirborne = false;
	SetState(ENenPigeonState::Leaving);
	GetWorldTimerManager().ClearTimer(FlapSoundTimer);
	PlayFlaps(DepartFlapSound ? DepartFlapSound : FlapSound, 0.f);
	PlayOnPigeon(TakeOffSound);
	const float Length = PlayMontage(TakeOffMontage, TakeOffDuration);
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &ANenPigeon::StartFlyingAway, FMath::Max(Length, 0.01f));
}

void ANenPigeon::StartFlyingAway()
{
	// Up off the mailbox first, then out toward the peak, climbing
	const FVector Start = GetActorLocation();
	Curve[0] = Start;
	Curve[1] = Start + FVector::UpVector * LandingHeight * 2.f + AwayDirection * LandingDistance;
	Curve[3] = Start + AwayDirection * FlightDistance + FVector::UpVector * FlightHeight;
	Curve[2] = FMath::Lerp(Curve[1], Curve[3], 0.5f);
	FlightTime = FMath::Max(BezierLength(Curve) / FlightSpeed, 0.1f);
	FlightElapsed = 0.f;
	bAirborne = true;
	SetActorTickEnabled(true);
	OnStateChanged.Broadcast(State);   // same state, but the ABP now switches to the fly loop
}
