// Nen - small helpers for playing sound effects

#pragma once

#include "CoreMinimal.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace NenAudio
{
	/** A random sound from the list, not the same one twice in a row. Null if the list is empty. */
	inline USoundBase* PickRandom(const TArray<TObjectPtr<USoundBase>>& Sounds, int32& LastIndex)
	{
		if (Sounds.IsEmpty())
		{
			return nullptr;
		}
		int32 Index = FMath::RandRange(0, Sounds.Num() - 1);
		if (Sounds.Num() > 1 && Index == LastIndex)
		{
			Index = (Index + 1) % Sounds.Num();
		}
		LastIndex = Index;
		return Sounds[Index];
	}

	/** For the UI and the player's own sounds: same volume wherever the camera is */
	inline void Play2D(const UObject* WorldContext, USoundBase* Sound, float Volume = 1.f, float PitchVariation = 0.f)
	{
		if (Sound)
		{
			UGameplayStatics::PlaySound2D(WorldContext, Sound, Volume, FMath::FRandRange(1.f - PitchVariation, 1.f + PitchVariation));
		}
	}

	/** In the world, using the sound's own attenuation */
	inline void PlayAt(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, float Volume = 1.f, float PitchVariation = 0.f)
	{
		if (Sound)
		{
			UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, Location, Volume, FMath::FRandRange(1.f - PitchVariation, 1.f + PitchVariation));
		}
	}
}
