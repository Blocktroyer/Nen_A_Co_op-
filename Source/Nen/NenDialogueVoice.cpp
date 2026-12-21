// Nen - how a character sounds and talks: typing blips, speed and pauses

#include "NenDialogueVoice.h"
#include "Sound/SoundBase.h"
#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#endif

UNenDialogueVoice::UNenDialogueVoice()
{
	LetterSounds.SetNum(26);
}

USoundBase* UNenDialogueVoice::GetSoundFor(TCHAR Char, int32& InOutLastBlip) const
{
	if (!FChar::IsAlnum(Char))
	{
		return nullptr;
	}
	if (Style == ENenVoiceStyle::Letters)
	{
		const TCHAR Lower = FChar::ToLower(Char);
		const int32 Index = Lower - TEXT('a');
		if (Index >= 0 && Index < 26 && LetterSounds.IsValidIndex(Index) && LetterSounds[Index])
		{
			return LetterSounds[Index];
		}
	}
	// A random take, not the same one twice in a row
	const int32 Count = BlipSounds.Num();
	if (Count == 0)
	{
		return nullptr;
	}
	int32 Index = FMath::RandRange(0, Count - 1);
	if (Count > 1 && Index == InOutLastBlip)
	{
		Index = (Index + 1 + FMath::RandRange(0, Count - 2)) % Count;
	}
	InOutLastBlip = Index;
	return BlipSounds[Index];
}

#if WITH_EDITOR
void UNenDialogueVoice::FillLetterSounds()
{
	FString Folder = LetterFolder.Path;
	if (Folder.IsEmpty())
	{
		return;
	}
	if (!Folder.StartsWith(TEXT("/")))
	{
		Folder = TEXT("/Game/") + Folder;
	}
	TArray<FAssetData> Assets;
	FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get().GetAssetsByPath(FName(*Folder), Assets, false);

	Modify();
	LetterSounds.SetNum(26);
	for (const FAssetData& Asset : Assets)
	{
		const FString Name = Asset.AssetName.ToString().ToLower();
		TCHAR Letter = 0;
		if (Name.Len() == 1)
		{
			Letter = Name[0];
		}
		else if (Name.Len() >= 2 && Name[Name.Len() - 2] == TEXT('_'))
		{
			Letter = Name[Name.Len() - 1];
		}
		const int32 Index = Letter - TEXT('a');
		if (Index >= 0 && Index < 26)
		{
			if (USoundBase* Sound = Cast<USoundBase>(Asset.GetAsset()))
			{
				LetterSounds[Index] = Sound;
			}
		}
	}
	MarkPackageDirty();
}
#endif
