// Nen - the dialogue box: a speaker, a line that types itself out, and a continue hint

#include "NenDialogueWidget.h"
#include "Components/TextBlock.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "NenDialogueVoice.h"
#include "Components/AudioComponent.h"

void UNenDialogueWidget::ShowLine(const FText& Speaker, const FText& Line, const UNenDialogueVoice* InVoice)
{
	Voice = InVoice ? InVoice : DefaultVoice.Get();
	if (SpeakerText)
	{
		SpeakerText->SetText(Speaker);
		SpeakerText->SetVisibility(Speaker.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (ContinueHint)
	{
		ContinueHint->SetVisibility(ESlateVisibility::Hidden);
	}
	FullLine = Line.ToString();
	Wait = 0.f;
	bTyping = true;
	LettersSinceBlip = INT32_MAX / 2;   // the first letter of a line always blips
	SetShownCharacters(0);
	OnLineStarted(Speaker, Line);
	if (FullLine.IsEmpty())
	{
		FinishTyping();
	}
}

void UNenDialogueWidget::FinishTyping()
{
	if (!bTyping)
	{
		return;
	}
	bTyping = false;
	SetShownCharacters(FullLine.Len());
	if (ContinueHint)
	{
		ContinueHint->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	OnLineFinished();
}

void UNenDialogueWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bTyping)
	{
		return;
	}
	Wait -= InDeltaTime;
	const float PerCharacter = 1.f / FMath::Max(Voice ? Voice->CharactersPerSecond : 40.f, 1.f);
	int32 NewShown = Shown;
	bool bTyped = false;
	while (Wait <= 0.f && NewShown < FullLine.Len())
	{
		const TCHAR Char = FullLine[NewShown++];
		Wait += PerCharacter;
		if (!FChar::IsWhitespace(Char))
		{
			bTyped = true;
		}
		// Only letters and numbers make a sound, not spaces or punctuation
		if (FChar::IsAlnum(Char))
		{
			++LettersSinceBlip;
			LastLetter = Char;
		}
		Wait += GetRest(Char);
	}
	if (NewShown != Shown)
	{
		SetShownCharacters(NewShown);
		if (bTyped)
		{
			OnCharacterTyped();
			// At most one sound per frame, so a fast line doesn't stack sounds
			if (Voice && LettersSinceBlip >= FMath::Max(Voice->LettersPerBlip, 1))
			{
				LettersSinceBlip = 0;
				PlayBlip();
			}
		}
	}
	if (Shown >= FullLine.Len())
	{
		FinishTyping();
	}
}

float UNenDialogueWidget::GetRest(TCHAR Char) const
{
	if (!Voice)
	{
		return 0.f;
	}
	switch (Char)
	{
	case '.': case '!': case '?':
		return Voice->SentenceRest;
	case ',': case ';': case ':':
		return Voice->CommaRest;
	default:
		return 0.f;
	}
}

void UNenDialogueWidget::PlayBlip()
{
	USoundBase* Sound = Voice ? Voice->GetSoundFor(LastLetter, LastBlip) : nullptr;
	if (!Sound)
	{
		return;
	}
	const FVector2D V = Voice->VolumeRange, P = Voice->PitchRange;
	const float Volume = FMath::FRandRange(FMath::Min(V.X, V.Y), FMath::Max(V.X, V.Y));
	const float Pitch = FMath::FRandRange(FMath::Min(P.X, P.Y), FMath::Max(P.X, P.Y));
	if (Voice->bCutOffPrevious && CurrentBlip)
	{
		CurrentBlip->Stop();
	}
	CurrentBlip = UGameplayStatics::SpawnSound2D(this, Sound, Volume, Pitch);
}

void UNenDialogueWidget::SetShownCharacters(int32 Count)
{
	Shown = FMath::Clamp(Count, 0, FullLine.Len());
	if (LineText)
	{
		LineText->SetText(FText::FromString(FullLine.Left(Shown)));
	}
}
