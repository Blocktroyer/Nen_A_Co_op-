// Nen - how a character sounds and talks: typing blips, speed and pauses

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NenDialogueVoice.generated.h"

class USoundBase;

UENUM(BlueprintType)
enum class ENenVoiceStyle : uint8
{
	/** A random Blip Sound each time (never the same twice in a row) */
	Blips,
	/** The sound for the letter that just appeared, from Letter Sounds (a-z) */
	Letters
};

/**
 *  A voice for the dialogue box. Make one with Content Browser -> Miscellaneous -> Data Asset ->
 *  Nen Dialogue Voice, then pick it on a Nen Dialogue Component.
 */
UCLASS(BlueprintType)
class NEN_API UNenDialogueVoice : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	UNenDialogueVoice();

	/** Blips: a random take each time. Letters: the sound of the letter that appeared. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	ENenVoiceStyle Style = ENenVoiceStyle::Letters;

	/** Takes of the same blip (blip_01..06). With Letters, used for letters that have no sound (é, 7...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TArray<TObjectPtr<USoundBase>> BlipSounds;

	/** One sound per letter: entry 0 is a, 1 is b ... 25 is z. Fill them all with Fill Letter Sounds. */
	UPROPERTY(EditAnywhere, EditFixedSize, BlueprintReadOnly, Category="Sound", meta=(EditCondition="Style == ENenVoiceStyle::Letters"))
	TArray<TObjectPtr<USoundBase>> LetterSounds;

#if WITH_EDITORONLY_DATA
	/** The folder with the a..z sounds, for Fill Letter Sounds */
	UPROPERTY(EditAnywhere, Category="Sound", meta=(ContentDir, EditCondition="Style == ENenVoiceStyle::Letters"))
	FDirectoryPath LetterFolder;
#endif

#if WITH_EDITOR
	/** Fill Letter Sounds from Letter Folder: sounds named a..z (or ending in _a.._z) */
	UFUNCTION(CallInEditor, Category="Sound")
	void FillLetterSounds();
#endif

	/** Stop the previous blip when the next starts, so they don't stack */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	bool bCutOffPrevious = true;

	/** The sound for a letter (any case), or a Blip Sound if it has none. Null for spaces and punctuation. */
	USoundBase* GetSoundFor(TCHAR Char, int32& InOutLastBlip) const;

	/** Play a sound every this many letters (1 = every letter). Spaces and punctuation don't count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=1))
	int32 LettersPerBlip = 2;

	/** Each blip's volume: a random value in this range */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=0))
	FVector2D VolumeRange = FVector2D(0.8f, 1.f);

	/** Each blip's pitch: a random value in this range (1 = normal) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=0.1))
	FVector2D PitchRange = FVector2D(0.95f, 1.05f);

	/** Talking speed, in letters per second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed", meta=(ClampMin=1))
	float CharactersPerSecond = 40.f;

	/** Extra rest after . ! and ? (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed", meta=(ClampMin=0, Units="s"))
	float SentenceRest = 0.3f;

	/** Extra rest after , ; and : (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed", meta=(ClampMin=0, Units="s"))
	float CommaRest = 0.15f;
};
