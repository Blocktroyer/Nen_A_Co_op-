// Nen - writing a letter: "Dear <name>,", the letter, "Love, <name>", and a flower if you like

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NenFlowerTypes.h"
#include "Types/SlateEnums.h"
#include "NenLetterComposeWidget.generated.h"

class USoundBase;
class UEditableText;
class UMultiLineEditableText;
class UNenAttachmentButtonWidget;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNenLetterComposeEvent);

/**
 *  Base class of WBP_LetterCompose. Needs these widgets, by name:
 *  Left, the letter ("Dear", the commas and "Love," are plain Text widgets next to the name boxes):
 *    To                    (Editable Text)             - your partner's name only
 *    Body                  (Multi-Line Editable Text)  - the letter
 *    From                  (Editable Text)             - your name only
 *  Right, the flower:
 *    WBP_AttachmentButton  (Nen Attachment Button)     - the add flower button
 *    FlowerDetails         (any widget, optional)      - around the two below; hidden until a flower is added
 *    FlowerName            (Text, optional)
 *    FlowerDescription     (Text, optional)
 *  Buttons (a Button or a Common Button):
 *    Send                  - disabled until To, Body and From are all filled in
 *    Scrap                 (optional)
 *  Names get a capital first letter as they're typed. A letter doesn't need a flower.
 */
UCLASS(Abstract)
class NEN_API UNenLetterComposeWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Start over: empty the names, the letter and the flower */
	UFUNCTION(BlueprintCallable, Category="Letter")
	void ClearFields();

	/** Both names and the letter are filled in. A flower isn't needed. */
	UFUNCTION(BlueprintPure, Category="Letter")
	bool CanSend() const;

	/** Send the letter (what the Send button does), if Can Send. On Letter Sent fires once the server accepts it. */
	UFUNCTION(BlueprintCallable, Category="Letter")
	void SendLetter();

	/** Throw the letter away (what the Scrap button does) */
	UFUNCTION(BlueprintCallable, Category="Letter")
	void ScrapLetter();

	/** The server accepted the letter. The fields are already empty again. */
	UPROPERTY(BlueprintAssignable, Category="Letter")
	FOnNenLetterComposeEvent OnLetterSent;

	/** The letter was thrown away */
	UPROPERTY(BlueprintAssignable, Category="Letter")
	FOnNenLetterComposeEvent OnLetterScrapped;

protected:

	virtual void NativeOnInitialized() override;

	/** The server accepted the letter */
	UPROPERTY(EditAnywhere, Category="Letter|Sound")
	TObjectPtr<USoundBase> SendSound;

	/** The letter was scrapped */
	UPROPERTY(EditAnywhere, Category="Letter|Sound")
	TObjectPtr<USoundBase> ScrapSound;

	/** Sending failed */
	UPROPERTY(EditAnywhere, Category="Letter|Sound")
	TObjectPtr<USoundBase> SendFailedSound;

	/** Sending failed (offline, or not paired yet). The letter is still in the fields. */
	UFUNCTION(BlueprintImplementableEvent, Category="Letter")
	void OnSendFailed();

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidget))
	TObjectPtr<UEditableText> To;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidget))
	TObjectPtr<UMultiLineEditableText> Body;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidget))
	TObjectPtr<UEditableText> From;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidget))
	TObjectPtr<UNenAttachmentButtonWidget> WBP_AttachmentButton;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidget))
	TObjectPtr<UWidget> Send;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidgetOptional))
	TObjectPtr<UWidget> Scrap;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidgetOptional))
	TObjectPtr<UWidget> FlowerDetails;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> FlowerName;

	UPROPERTY(BlueprintReadOnly, Category="Letter", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> FlowerDescription;

private:

	UFUNCTION()
	void HandleToChanged(const FText& Text);

	UFUNCTION()
	void HandleFromChanged(const FText& Text);

	UFUNCTION()
	void HandleBodyChanged(const FText& Text);

	UFUNCTION()
	void HandleToCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	UFUNCTION()
	void HandleFromCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	UFUNCTION()
	void HandleAttachmentChanged(bool bHasFlower, const FNenFlowerItem& Flower);

	UFUNCTION()
	void HandleSendClicked();

	UFUNCTION()
	void HandleScrapClicked();

	void UpdateFlowerDetails();
	void UpdateSendButton();

	bool bSending = false;
};
