// Nen - reading a letter: the letter on the left, its flower (or the postcard back) on the right

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NenBackendSubsystem.h"
#include "NenLetterViewWidget.generated.h"

class UTextBlock;
class UWidgetSwitcher;

/**
 *  Base class of WBP_LetterView. Needs these widgets, by name:
 *  Left, the letter:
 *    DearText           (Text)             - "Dear Yoon,"
 *    BodyText           (Text)             - the letter
 *    LoveText           (Text)             - "Love, Sam"
 *  Right:
 *    FlowerSwitcher     (Widget Switcher)  - with these two as its children, in any order:
 *      FlowerPage       (any widget)       - shown when the letter has a flower
 *      NoFlowerPage     (any widget)       - shown when it doesn't
 *  Inside FlowerPage:
 *    FlowerIcon         (a flower slot, e.g. WBP_FlowerSlot, or an Image) - a slot only shows the
 *                        flower here: it can't be hovered, clicked or focused
 *    FlowerName         (Text)
 *    FlowerDescription  (Text)
 *  Call Set Letter to show a letter.
 */
UCLASS(Abstract)
class NEN_API UNenLetterViewWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Show this letter */
	UFUNCTION(BlueprintCallable, Category="Letter")
	void SetLetter(const FNenLetter& Letter);

	/** The letter on screen */
	UPROPERTY(BlueprintReadOnly, Category="Letter")
	FNenLetter ShownLetter;

protected:

	/** {Name} is who the letter is to */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letter")
	FText DearFormat = NSLOCTEXT("NenLetter", "Dear", "Dear {Name},");

	/** {Name} is who signed it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letter")
	FText LoveFormat = NSLOCTEXT("NenLetter", "Love", "Love, {Name}");

	/** Used instead when the name was left empty */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letter")
	FText DearNoName = NSLOCTEXT("NenLetter", "DearNoName", "Dear,");

	/** Used instead when the letter wasn't signed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letter")
	FText LoveNoName = NSLOCTEXT("NenLetter", "LoveNoName", "Love,");

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidget))
	TObjectPtr<UTextBlock> DearText;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidget))
	TObjectPtr<UTextBlock> BodyText;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidget))
	TObjectPtr<UTextBlock> LoveText;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidget))
	TObjectPtr<UWidgetSwitcher> FlowerSwitcher;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidget))
	TObjectPtr<UWidget> FlowerPage;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidget))
	TObjectPtr<UWidget> NoFlowerPage;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidget))
	TObjectPtr<UWidget> FlowerIcon;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidget))
	TObjectPtr<UTextBlock> FlowerName;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidget))
	TObjectPtr<UTextBlock> FlowerDescription;
};
