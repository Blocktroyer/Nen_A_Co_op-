// Nen - one conversation an actor can say (a stone's story, a planter's "wrong flower" line...)

#include "NenDialogueComponent.h"
#include "NenDialogueSubsystem.h"
#include "Engine/World.h"

bool UNenDialogueComponent::Play()
{
	return Play(nullptr);
}

bool UNenDialogueComponent::Play(TFunction<void()> OnDone)
{
	UWorld* World = GetWorld();
	UNenDialogueSubsystem* Dialogue = World ? World->GetSubsystem<UNenDialogueSubsystem>() : nullptr;
	if (!Dialogue)
	{
		return false;
	}
	TWeakObjectPtr<UNenDialogueComponent> WeakThis(this);
	return Dialogue->StartDialogue(Speaker, GetFormattedLines(), [WeakThis, OnDone]()
	{
		if (WeakThis.IsValid())
		{
			WeakThis->OnDialogueFinished.Broadcast();
		}
		if (OnDone)
		{
			OnDone();
		}
	}, Voice);
}

void UNenDialogueComponent::SetArgument(const FString& Name, const FText& Value)
{
	Arguments.Add(Name, Value);
}

bool UNenDialogueComponent::HasLines() const
{
	return Lines.ContainsByPredicate([](const FText& Line) { return !Line.IsEmptyOrWhitespace(); });
}

TArray<FText> UNenDialogueComponent::GetFormattedLines() const
{
	FFormatNamedArguments Named;
	for (const TPair<FString, FText>& Pair : Arguments)
	{
		Named.Add(Pair.Key, Pair.Value);
	}
	TArray<FText> Out;
	for (const FText& Line : Lines)
	{
		Out.Add(Named.Num() > 0 ? FText::Format(Line, Named) : Line);
	}
	return Out;
}
