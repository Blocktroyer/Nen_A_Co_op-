// Nen - one letter in the mailbox list: the writer's icon, who it's from, and the first lines

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NenBackendSubsystem.h"
#include "NenMailRowWidget.generated.h"

class UButton;
class UImage;
class UTextBlock;
class UTexture2D;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNenMailRowClicked, FNenLetter, Letter);

/**
 *  Base class of WBP_MailRow. Needs these widgets, by name:
 *    MailRow      (Button) - the whole row; clicking it fires On Row Clicked
 *    Icon         (Image)  - Player One Icon or Player Two Icon, whoever wrote the letter
 *    FromText     (Text)   - "From: Me" or "From: <name>"
 *    PreviewText  (Text)   - the first lines of the letter
 *  Create it with Letter set, or call Set Letter.
 */
UCLASS(Abstract)
class NEN_API UNenMailRowWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** The letter this row shows. To change it after creating the row, use Set Letter. */
	UPROPERTY(BlueprintReadOnly, Category="Mail Row", meta=(ExposeOnSpawn="true"))
	FNenLetter Letter;

	/** Show this letter */
	UFUNCTION(BlueprintCallable, Category="Mail Row")
	void SetLetter(const FNenLetter& NewLetter);

	/** The row was pressed */
	UPROPERTY(BlueprintAssignable, Category="Mail Row")
	FOnNenMailRowClicked OnRowClicked;

protected:

	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

	/** Icon for letters written by player 1 (who created the invite code) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mail Row")
	TObjectPtr<UTexture2D> PlayerOneIcon;

	/** Icon for letters written by player 2 (who joined with the code) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mail Row")
	TObjectPtr<UTexture2D> PlayerTwoIcon;

	/** {Sender} becomes the sender's name */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mail Row")
	FText FromFormat = NSLOCTEXT("NenMailRow", "From", "From: {Sender}");

	/** Sender shown on letters you wrote */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mail Row")
	FText MeName = NSLOCTEXT("NenMailRow", "Me", "Me");

	/** Sender shown when your partner left From empty */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mail Row")
	FText UnnamedPartner = NSLOCTEXT("NenMailRow", "Partner", "Partner");

	/** How many lines of the letter to show. Blank lines are skipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mail Row", meta=(ClampMin="1"))
	int32 PreviewLines = 2;

	UPROPERTY(BlueprintReadOnly, Category="Mail Row", meta=(BindWidget))
	TObjectPtr<UButton> MailRow;

	UPROPERTY(BlueprintReadOnly, Category="Mail Row", meta=(BindWidget))
	TObjectPtr<UImage> Icon;

	UPROPERTY(BlueprintReadOnly, Category="Mail Row", meta=(BindWidget))
	TObjectPtr<UTextBlock> FromText;

	UPROPERTY(BlueprintReadOnly, Category="Mail Row", meta=(BindWidget))
	TObjectPtr<UTextBlock> PreviewText;

private:

	UFUNCTION()
	void HandleClicked();

	void UpdateRow();
};
