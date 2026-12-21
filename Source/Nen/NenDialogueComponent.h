// Nen - one conversation an actor can say (a stone's story, a planter's "wrong flower" line...)

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NenDialogueComponent.generated.h"

class UNenDialogueVoice;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNenDialogueFinished);

/**
 *  Lines an actor says, played through the dialogue manager. Add one per conversation.
 *  Lines can use {Name} placeholders, filled from Set Argument (e.g. {FlowerName}, {PartnerName}).
 */
UCLASS(ClassGroup=(Nen), meta=(BlueprintSpawnableComponent))
class NEN_API UNenDialogueComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	/** Shown above the text; leave empty for none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	FText Speaker;

	/** One entry per box. {Name} is replaced by the argument set with that name. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue", meta=(MultiLine=true))
	TArray<FText> Lines;

	/** How the speaker sounds and talks (blips, speed, rests). None: the dialogue box's Default Voice. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	TObjectPtr<UNenDialogueVoice> Voice;

	/** After the last line, once the box has closed */
	UPROPERTY(BlueprintAssignable, Category="Dialogue")
	FOnNenDialogueFinished OnDialogueFinished;

	/** Say the lines. False if another conversation is running (nothing happens then). */
	UFUNCTION(BlueprintCallable, Category="Dialogue")
	bool Play();

	/** Say the lines, then call OnDone (also called straight away if there are no lines) */
	bool Play(TFunction<void()> OnDone);

	/** Fill a {Name} placeholder in the lines */
	UFUNCTION(BlueprintCallable, Category="Dialogue")
	void SetArgument(const FString& Name, const FText& Value);

	UFUNCTION(BlueprintPure, Category="Dialogue")
	bool HasLines() const;

	/** The lines with their placeholders filled */
	UFUNCTION(BlueprintPure, Category="Dialogue")
	TArray<FText> GetFormattedLines() const;

private:

	TMap<FString, FText> Arguments;
};
